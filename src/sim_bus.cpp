#include "mil1553/sim_bus.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstring>
#include <map>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>

namespace mil1553::sim_bus {
namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kTransferTimeout = std::chrono::milliseconds(200);

void append_u8(std::vector<std::uint8_t>& out, std::uint8_t value) {
    out.push_back(value);
}

void append_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFU));
}

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

void append_u64(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

bool read_u8(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint8_t& value) {
    if (offset + 1 > size) return false;
    value = data[offset++];
    return true;
}

bool read_u16(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint16_t& value) {
    if (offset + 2 > size) return false;
    value = static_cast<std::uint16_t>(data[offset]) |
            (static_cast<std::uint16_t>(data[offset + 1]) << 8);
    offset += 2;
    return true;
}

bool read_u32(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint32_t& value) {
    if (offset + 4 > size) return false;
    value = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<std::uint32_t>(data[offset + static_cast<std::size_t>(shift / 8)]) << shift;
    }
    offset += 4;
    return true;
}

bool read_u64(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint64_t& value) {
    if (offset + 8 > size) return false;
    value = 0;
    for (int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<std::uint64_t>(data[offset + static_cast<std::size_t>(shift / 8)]) << shift;
    }
    offset += 8;
    return true;
}

bool read_string8(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::string& value) {
    std::uint8_t len = 0;
    if (!read_u8(data, size, offset, len) || offset + len > size) return false;
    value.assign(reinterpret_cast<const char*>(data + offset), len);
    offset += len;
    return true;
}

void append_string8(std::vector<std::uint8_t>& out, const std::string& value) {
    const std::size_t len = std::min<std::size_t>(value.size(), 255);
    append_u8(out, static_cast<std::uint8_t>(len));
    out.insert(out.end(), value.begin(), value.begin() + static_cast<std::ptrdiff_t>(len));
}

void append_words(std::vector<std::uint8_t>& out, const std::vector<Word>& words) {
    append_u8(out, static_cast<std::uint8_t>(words.size()));
    for (Word word : words) {
        append_u16(out, word);
    }
}

bool read_words(const std::uint8_t* data, std::size_t size, std::size_t& offset,
                std::vector<Word>& words, std::size_t expected_max = kMaxDataWords) {
    std::uint8_t count = 0;
    if (!read_u8(data, size, offset, count) || count > expected_max) return false;
    if (offset + static_cast<std::size_t>(count) * 2 > size) return false;
    words.clear();
    words.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        Word word = 0;
        if (!read_u16(data, size, offset, word)) return false;
        words.push_back(word);
    }
    return true;
}

bool is_valid_role(std::uint8_t value) {
    return value <= static_cast<std::uint8_t>(Role::Node);
}

bool is_valid_message_type(std::uint8_t value) {
    return value >= static_cast<std::uint8_t>(MessageType::Register) &&
           value <= static_cast<std::uint8_t>(MessageType::NodeStatus);
}

std::vector<std::uint8_t> make_error(std::uint8_t code, const std::string& text) {
    return encode_error_payload(code, text);
}

bool send_message(TcpSocket& socket, MessageType type, std::uint32_t request_id,
                  const std::vector<std::uint8_t>& payload, std::string* error) {
    return write_wire_message(socket, type, request_id, payload, error);
}

struct Connection {
    TcpSocket socket;
    std::mutex write_mutex;
    Role role = Role::Rt;
    std::uint8_t rt_address = 0;
    std::string name;
    bool registered = false;
};

struct PendingTransfer {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    bool success = false;
    Clock::time_point started{};
    TransferResponse response;
};

} // namespace

// ---------------------------------------------------------------------------
// Payload codecs

std::vector<std::uint8_t> encode_register_payload(const RegisterRequest& request) {
    if (!is_valid_role(static_cast<std::uint8_t>(request.role)) || request.name.size() > 255) {
        return {};
    }
    std::vector<std::uint8_t> payload;
    append_u8(payload, static_cast<std::uint8_t>(request.role));
    append_u8(payload, request.rt_address);
    append_string8(payload, request.name);
    return payload;
}

bool decode_register_payload(const std::vector<std::uint8_t>& payload, RegisterRequest& request) {
    if (payload.size() < 3) return false;
    std::size_t offset = 0;
    std::uint8_t role = 0;
    std::uint8_t address = 0;
    std::string name;
    if (!read_u8(payload.data(), payload.size(), offset, role) ||
        !read_u8(payload.data(), payload.size(), offset, address) ||
        !read_string8(payload.data(), payload.size(), offset, name)) {
        return false;
    }
    if (!is_valid_role(role) || offset != payload.size()) return false;
    request.role = static_cast<Role>(role);
    request.rt_address = address;
    request.name = name;
    return true;
}

std::vector<std::uint8_t> encode_register_ack_payload(const RegisterAck& ack) {
    if (ack.message.size() > 255) return {};
    std::vector<std::uint8_t> payload;
    append_u8(payload, ack.status);
    append_string8(payload, ack.message);
    return payload;
}

bool decode_register_ack_payload(const std::vector<std::uint8_t>& payload, RegisterAck& ack) {
    if (payload.size() < 2) return false;
    std::size_t offset = 0;
    std::uint8_t status = 0;
    std::string message;
    if (!read_u8(payload.data(), payload.size(), offset, status) ||
        !read_string8(payload.data(), payload.size(), offset, message) ||
        offset != payload.size()) {
        return false;
    }
    ack.status = status;
    ack.message = message;
    return true;
}

std::vector<std::uint8_t> encode_transfer_request_payload(const TransferRequest& request) {
    if (request.rt_address > 31 || request.subaddress > 31 ||
        request.word_count < 1 || request.word_count > 32 || request.data.size() > 32) {
        return {};
    }
    if (request.transmit && !request.data.empty()) {
        return {};
    }
    if (!request.transmit && request.data.size() != request.word_count) {
        return {};
    }

    std::vector<std::uint8_t> payload;
    append_u8(payload, request.rt_address);
    append_u8(payload, request.subaddress);
    append_u8(payload, request.transmit ? 1U : 0U);
    append_u8(payload, request.word_count);
    append_u16(payload, request.command_word);
    append_words(payload, request.data);
    return payload;
}

bool decode_transfer_request_payload(const std::vector<std::uint8_t>& payload, TransferRequest& request) {
    if (payload.size() < 7) return false;
    std::size_t offset = 0;
    std::uint8_t address = 0;
    std::uint8_t subaddress = 0;
    std::uint8_t transmit = 0;
    std::uint8_t word_count = 0;
    std::uint16_t command_word = 0;
    std::vector<Word> data;
    if (!read_u8(payload.data(), payload.size(), offset, address) ||
        !read_u8(payload.data(), payload.size(), offset, subaddress) ||
        !read_u8(payload.data(), payload.size(), offset, transmit) ||
        !read_u8(payload.data(), payload.size(), offset, word_count) ||
        !read_u16(payload.data(), payload.size(), offset, command_word) ||
        !read_words(payload.data(), payload.size(), offset, data) ||
        offset != payload.size()) {
        return false;
    }
    if (address > 31 || subaddress > 31 || word_count < 1 || word_count > 32 || transmit > 1) {
        return false;
    }
    if (transmit == 1 && !data.empty()) return false;
    if (transmit == 0 && data.size() != word_count) return false;

    request.rt_address = address;
    request.subaddress = subaddress;
    request.transmit = transmit == 1;
    request.word_count = word_count;
    request.command_word = command_word;
    request.data = std::move(data);
    return true;
}

std::vector<std::uint8_t> encode_transfer_response_payload(const TransferResponse& response) {
    if (response.data.size() > 32) return {};
    std::vector<std::uint8_t> payload;
    append_u16(payload, response.status_word);
    append_words(payload, response.data);
    return payload;
}

bool decode_transfer_response_payload(const std::vector<std::uint8_t>& payload, TransferResponse& response) {
    if (payload.size() < 3) return false;
    std::size_t offset = 0;
    std::uint16_t status = 0;
    std::vector<Word> data;
    if (!read_u16(payload.data(), payload.size(), offset, status) ||
        !read_words(payload.data(), payload.size(), offset, data) ||
        offset != payload.size()) {
        return false;
    }
    response.status_word = status;
    response.data = std::move(data);
    return true;
}

std::vector<std::uint8_t> encode_trace_event(const TraceEvent& event) {
    if (event.word_count > 32 || event.data.size() > 32 || event.error.size() > 255) {
        return {};
    }
    std::vector<std::uint8_t> payload;
    append_u32(payload, event.request_id);
    append_u8(payload, event.rt_address);
    append_u8(payload, event.subaddress);
    append_u8(payload, event.transmit ? 1U : 0U);
    append_u8(payload, event.word_count);
    append_u16(payload, event.command_word);
    append_u16(payload, event.status_word);
    append_u8(payload, event.success ? 1U : 0U);
    append_u32(payload, event.latency_us);
    append_string8(payload, event.error);
    append_words(payload, event.data);
    return payload;
}

bool decode_trace_event(const std::vector<std::uint8_t>& payload, TraceEvent& event) {
    if (payload.size() < 18) return false;
    std::size_t offset = 0;
    std::uint8_t rt = 0;
    std::uint8_t sa = 0;
    std::uint8_t transmit = 0;
    std::uint8_t word_count = 0;
    std::uint16_t command = 0;
    std::uint16_t status = 0;
    std::uint8_t success = 0;
    std::string error;
    std::vector<Word> data;
    if (!read_u32(payload.data(), payload.size(), offset, event.request_id) ||
        !read_u8(payload.data(), payload.size(), offset, rt) ||
        !read_u8(payload.data(), payload.size(), offset, sa) ||
        !read_u8(payload.data(), payload.size(), offset, transmit) ||
        !read_u8(payload.data(), payload.size(), offset, word_count) ||
        !read_u16(payload.data(), payload.size(), offset, command) ||
        !read_u16(payload.data(), payload.size(), offset, status) ||
        !read_u8(payload.data(), payload.size(), offset, success) ||
        !read_u32(payload.data(), payload.size(), offset, event.latency_us) ||
        !read_string8(payload.data(), payload.size(), offset, error) ||
        !read_words(payload.data(), payload.size(), offset, data) ||
        offset != payload.size()) {
        return false;
    }
    if (rt > 31 || sa > 31 || transmit > 1 || success > 1 || word_count > 32) return false;
    event.rt_address = rt;
    event.subaddress = sa;
    event.transmit = transmit == 1;
    event.word_count = word_count;
    event.command_word = command;
    event.status_word = status;
    event.success = success == 1;
    event.error = std::move(error);
    event.data = std::move(data);
    return true;
}

std::vector<std::uint8_t> encode_node_status(const NodeStatus& status) {
    if (status.source.size() > 255 || status.text.size() > 255) return {};
    std::vector<std::uint8_t> payload;
    append_string8(payload, status.source);
    append_u64(payload, status.timestamp_ms);
    append_string8(payload, status.text);
    return payload;
}

bool decode_node_status(const std::vector<std::uint8_t>& payload, NodeStatus& status) {
    std::size_t offset = 0;
    std::string source;
    std::string text;
    std::uint64_t timestamp = 0;
    if (!read_string8(payload.data(), payload.size(), offset, source) ||
        !read_u64(payload.data(), payload.size(), offset, timestamp) ||
        !read_string8(payload.data(), payload.size(), offset, text) ||
        offset != payload.size()) {
        return false;
    }
    status.source = std::move(source);
    status.timestamp_ms = timestamp;
    status.text = std::move(text);
    return true;
}

std::vector<std::uint8_t> encode_error_payload(std::uint8_t code, const std::string& message) {
    std::vector<std::uint8_t> payload;
    append_u8(payload, code);
    append_string8(payload, message);
    return payload;
}

bool decode_error_payload(const std::vector<std::uint8_t>& payload, std::uint8_t& code,
                          std::string& message) {
    if (payload.size() < 2) return false;
    std::size_t offset = 0;
    if (!read_u8(payload.data(), payload.size(), offset, code) ||
        !read_string8(payload.data(), payload.size(), offset, message) ||
        offset != payload.size()) {
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Wire envelope

std::vector<std::uint8_t> encode_wire_message(MessageType type, std::uint32_t request_id,
                                              const std::vector<std::uint8_t>& payload,
                                              std::uint16_t flags) {
    if (payload.size() > kMaxPayload) {
        return {};
    }
    std::vector<std::uint8_t> out;
    out.reserve(14 + payload.size());
    append_u32(out, kMagic);
    append_u8(out, kProtocolVersion);
    append_u8(out, static_cast<std::uint8_t>(type));
    append_u16(out, flags);
    append_u32(out, request_id);
    append_u16(out, static_cast<std::uint16_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

bool write_wire_message(TcpSocket& socket, MessageType type, std::uint32_t request_id,
                        const std::vector<std::uint8_t>& payload, std::string* error,
                        std::uint16_t flags) {
    const auto wire = encode_wire_message(type, request_id, payload, flags);
    if (wire.empty()) {
        if (error != nullptr) *error = "invalid payload";
        return false;
    }
    return socket.send_all(wire.data(), wire.size(), error);
}

bool read_wire_message(TcpSocket& socket, WireMessage& message, std::string* error) {
    std::uint8_t header[14]{};
    if (!socket.recv_exact(header, sizeof(header), error)) {
        return false;
    }

    std::size_t offset = 0;
    std::uint32_t magic = 0;
    std::uint8_t version = 0;
    std::uint8_t type = 0;
    std::uint16_t flags = 0;
    std::uint32_t request_id = 0;
    std::uint16_t length = 0;
    if (!read_u32(header, sizeof(header), offset, magic) ||
        !read_u8(header, sizeof(header), offset, version) ||
        !read_u8(header, sizeof(header), offset, type) ||
        !read_u16(header, sizeof(header), offset, flags) ||
        !read_u32(header, sizeof(header), offset, request_id) ||
        !read_u16(header, sizeof(header), offset, length)) {
        if (error != nullptr) *error = "malformed header";
        return false;
    }
    if (magic != kMagic || version != kProtocolVersion || !is_valid_message_type(type) ||
        length > kMaxPayload) {
        if (error != nullptr) *error = "invalid 1553-sim message header";
        return false;
    }

    message.type = static_cast<MessageType>(type);
    message.flags = flags;
    message.request_id = request_id;
    message.payload.resize(length);
    if (length != 0 && !socket.recv_exact(message.payload.data(), length, error)) {
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Client

bool BusClient::connect_register(const std::string& host, std::uint16_t port, Role role,
                                 std::uint8_t rt_address, const std::string& name,
                                 std::string* error) {
    close();
    if (!socket_.connect(host, port, error)) {
        return false;
    }
    role_ = role;
    rt_address_ = rt_address;
    if (!send_register({role, rt_address, name}, error)) {
        close();
        return false;
    }
    if (!read_register_ack(error)) {
        close();
        return false;
    }
    return true;
}

bool BusClient::send_register(const RegisterRequest& request, std::string* error) {
    const auto payload = encode_register_payload(request);
    if (payload.empty()) {
        if (error != nullptr) *error = "invalid register payload";
        return false;
    }
    return send_message(socket_, MessageType::Register, 1, payload, error);
}

bool BusClient::read_register_ack(std::string* error) {
    WireMessage message;
    if (!read_wire_message(socket_, message, error)) {
        return false;
    }
    if (message.type != MessageType::RegisterAck) {
        if (error != nullptr) *error = "expected RegisterAck";
        return false;
    }
    RegisterAck ack;
    if (!decode_register_ack_payload(message.payload, ack)) {
        if (error != nullptr) *error = "invalid RegisterAck";
        return false;
    }
    if (ack.status != 0) {
        if (error != nullptr) *error = ack.message.empty() ? "registration rejected" : ack.message;
        return false;
    }
    return true;
}

bool BusClient::transfer(const TransferRequest& request, TransferResponse& response,
                         std::string* error) {
    const std::uint32_t id = next_request_id_++;
    const auto payload = encode_transfer_request_payload(request);
    if (payload.empty()) {
        if (error != nullptr) *error = "invalid transfer request";
        return false;
    }
    if (!send_message(socket_, MessageType::TransferRequest, id, payload, error)) {
        return false;
    }

    while (true) {
        WireMessage message;
        if (!read_wire_message(socket_, message, error)) {
            return false;
        }
        if (message.request_id != id) {
            continue; // Ignore stale/unrelated messages.
        }
        if (message.type == MessageType::Error) {
            std::uint8_t code = 0;
            std::string text;
            if (decode_error_payload(message.payload, code, text) && error != nullptr) {
                *error = "sim_bus error " + std::to_string(code) + ": " + text;
            }
            return false;
        }
        if (message.type == MessageType::TransferResponse) {
            if (!decode_transfer_response_payload(message.payload, response)) {
                if (error != nullptr) *error = "invalid transfer response";
                return false;
            }
            return true;
        }
    }
}

bool BusClient::read_message(WireMessage& message, std::string* error) {
    return read_wire_message(socket_, message, error);
}

bool BusClient::send_status(const NodeStatus& status, std::string* error) {
    const auto payload = encode_node_status(status);
    if (payload.empty()) {
        if (error != nullptr) *error = "invalid node status";
        return false;
    }
    return send_message(socket_, MessageType::NodeStatus, next_request_id_++, payload, error);
}

bool BusClient::serve_rt(const RtHandler& handler, const std::atomic<bool>* stop,
                         std::string* error) {
    while (stop == nullptr || !stop->load()) {
        WireMessage message;
        if (!read_wire_message(socket_, message, error)) {
            return false;
        }
        switch (message.type) {
        case MessageType::TransferRequest: {
            TransferRequest request;
            if (!decode_transfer_request_payload(message.payload, request)) {
                if (error != nullptr) *error = "invalid transfer request";
                return false;
            }
            TransferResponse response = handler(request);
            const auto payload = encode_transfer_response_payload(response);
            if (payload.empty() ||
                !send_message(socket_, MessageType::TransferResponse, message.request_id, payload,
                              error)) {
                return false;
            }
            break;
        }
        case MessageType::Ping: {
            if (!send_message(socket_, MessageType::Pong, message.request_id, {}, error)) {
                return false;
            }
            break;
        }
        case MessageType::Error: {
            if (error != nullptr) *error = "sim_bus returned Error";
            return false;
        }
        default:
            break;
        }
    }
    return true;
}

void BusClient::close() {
    socket_.close();
}

void BusClient::interrupt() {
    socket_.shutdown();
}

// ---------------------------------------------------------------------------
// Server

struct BusServer::Impl {
    TcpSocket listener;
    std::atomic<bool> running{false};
    std::mutex connections_mutex;
    std::shared_ptr<Connection> bc;
    std::map<std::uint8_t, std::shared_ptr<Connection>> rts;
    std::vector<std::shared_ptr<Connection>> monitors;
    std::mutex pending_mutex;
    std::map<std::uint32_t, std::shared_ptr<PendingTransfer>> pending;

    bool send_connection(Connection& connection, MessageType type, std::uint32_t request_id,
                         const std::vector<std::uint8_t>& payload, std::string* error) {
        std::lock_guard<std::mutex> lock(connection.write_mutex);
        return send_message(connection.socket, type, request_id, payload, error);
    }

    void send_error(Connection& connection, std::uint32_t request_id, std::uint8_t code,
                    const std::string& text) {
        std::string ignored;
        const auto payload = make_error(code, text);
        send_connection(connection, MessageType::Error, request_id, payload, &ignored);
    }

    void broadcast_trace(const TraceEvent& event) {
        const auto payload = encode_trace_event(event);
        if (payload.empty()) return;
        std::vector<std::shared_ptr<Connection>> targets;
        {
            std::lock_guard<std::mutex> lock(connections_mutex);
            targets = monitors;
        }
        for (const auto& monitor : targets) {
            std::string ignored;
            send_connection(*monitor, MessageType::Trace, event.request_id, payload, &ignored);
        }
    }

    void broadcast_status(const std::vector<std::uint8_t>& payload) {
        if (payload.empty()) return;
        std::vector<std::shared_ptr<Connection>> targets;
        {
            std::lock_guard<std::mutex> lock(connections_mutex);
            targets = monitors;
        }
        for (const auto& monitor : targets) {
            std::string ignored;
            send_connection(*monitor, MessageType::NodeStatus, 0, payload, &ignored);
        }
    }

    void complete_pending(const WireMessage& message) {
        TransferResponse response;
        if (!decode_transfer_response_payload(message.payload, response)) {
            return;
        }
        std::shared_ptr<PendingTransfer> transfer;
        {
            std::lock_guard<std::mutex> lock(pending_mutex);
            auto it = pending.find(message.request_id);
            if (it == pending.end()) return;
            transfer = it->second;
        }
        {
            std::lock_guard<std::mutex> lock(transfer->mutex);
            transfer->response = std::move(response);
            transfer->success = true;
            transfer->done = true;
        }
        transfer->cv.notify_one();
    }

    void handle_transfer_request(const std::shared_ptr<Connection>& connection,
                                 const WireMessage& message) {
        TransferRequest request;
        if (!decode_transfer_request_payload(message.payload, request)) {
            send_error(*connection, message.request_id, 2, "invalid transfer request");
            return;
        }
        if (request.rt_address == 0 || request.rt_address > 31) {
            send_error(*connection, message.request_id, 2, "invalid RT address");
            return;
        }

        std::shared_ptr<Connection> rt;
        {
            std::lock_guard<std::mutex> lock(connections_mutex);
            auto it = rts.find(request.rt_address);
            if (it != rts.end()) rt = it->second;
        }
        if (!rt) {
            send_error(*connection, message.request_id, 1, "RT not registered");
            return;
        }

        auto transfer = std::make_shared<PendingTransfer>();
        transfer->started = Clock::now();
        {
            std::lock_guard<std::mutex> lock(pending_mutex);
            if (pending.find(message.request_id) != pending.end()) {
                send_error(*connection, message.request_id, 2, "duplicate request id");
                return;
            }
            pending[message.request_id] = transfer;
        }

        std::string send_error_text;
        if (!send_connection(*rt, MessageType::TransferRequest, message.request_id, message.payload,
                             &send_error_text)) {
            {
                std::lock_guard<std::mutex> lock(pending_mutex);
                pending.erase(message.request_id);
            }
            send_error(*connection, message.request_id, 3, "failed to send to RT");
            return;
        }

        bool success = false;
        TransferResponse response;
        {
            std::unique_lock<std::mutex> lock(transfer->mutex);
            if (transfer->cv.wait_for(lock, kTransferTimeout, [&] { return transfer->done; })) {
                success = transfer->success;
                response = transfer->response;
            }
        }
        {
            std::lock_guard<std::mutex> lock(pending_mutex);
            pending.erase(message.request_id);
        }

        const auto elapsed_us = static_cast<std::uint32_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - transfer->started)
                .count());

        if (!success) {
            TraceEvent event;
            event.request_id = message.request_id;
            event.rt_address = request.rt_address;
            event.subaddress = request.subaddress;
            event.transmit = request.transmit;
            event.word_count = request.word_count;
            event.command_word = request.command_word;
            event.success = false;
            event.latency_us = elapsed_us;
            event.error = "RT response timeout";
            event.data = request.data;
            broadcast_trace(event);
            send_error(*connection, message.request_id, 4, "RT response timeout");
            return;
        }

        TraceEvent event;
        event.request_id = message.request_id;
        event.rt_address = request.rt_address;
        event.subaddress = request.subaddress;
        event.transmit = request.transmit;
        event.word_count = request.word_count;
        event.command_word = request.command_word;
        event.status_word = response.status_word;
        event.success = true;
        event.latency_us = elapsed_us;
        event.data = request.transmit ? response.data : request.data;
        broadcast_trace(event);

        const auto payload = encode_transfer_response_payload(response);
        if (payload.empty() ||
            !send_connection(*connection, MessageType::TransferResponse, message.request_id, payload,
                             nullptr)) {
            return;
        }
    }

    void handle_connection(TcpSocket socket) {
        auto connection = std::make_shared<Connection>();
        connection->socket = std::move(socket);

        while (true) {
            WireMessage message;
            std::string error;
            if (!read_wire_message(connection->socket, message, &error)) {
                break;
            }
            switch (message.type) {
            case MessageType::Register: {
                if (connection->registered) {
                    send_error(*connection, message.request_id, 2, "already registered");
                    break;
                }
                RegisterRequest request;
                if (!decode_register_payload(message.payload, request)) {
                    RegisterAck ack{1, "invalid register request"};
                    send_connection(*connection, MessageType::RegisterAck, message.request_id,
                                    encode_register_ack_payload(ack), nullptr);
                    break;
                }

                bool accepted = false;
                std::string rejection;
                if (request.role == Role::Monitor) {
                    std::lock_guard<std::mutex> lock(connections_mutex);
                    connection->role = Role::Monitor;
                    connection->rt_address = 0;
                    connection->name = request.name;
                    connection->registered = true;
                    monitors.push_back(connection);
                    accepted = true;
                } else if (request.role == Role::Node) {
                    connection->role = Role::Node;
                    connection->rt_address = 0;
                    connection->name = request.name;
                    connection->registered = true;
                    accepted = true;
                } else if (request.role == Role::Bc) {
                    std::lock_guard<std::mutex> lock(connections_mutex);
                    if (bc) {
                        rejection = "a BC is already registered";
                    } else {
                        connection->role = Role::Bc;
                        connection->rt_address = 0;
                        connection->name = request.name;
                        connection->registered = true;
                        bc = connection;
                        accepted = true;
                    }
                } else {
                    if (request.rt_address == 0 || request.rt_address > 30) {
                        rejection = "RT address must be 1..30";
                    } else {
                        std::lock_guard<std::mutex> lock(connections_mutex);
                        if (rts.find(request.rt_address) != rts.end()) {
                            rejection = "RT address already registered";
                        } else {
                            connection->role = Role::Rt;
                            connection->rt_address = request.rt_address;
                            connection->name = request.name;
                            connection->registered = true;
                            rts[request.rt_address] = connection;
                            accepted = true;
                        }
                    }
                }

                RegisterAck ack;
                ack.status = accepted ? 0 : 1;
                ack.message = accepted ? "" : rejection;
                send_connection(*connection, MessageType::RegisterAck, message.request_id,
                                encode_register_ack_payload(ack), nullptr);
                if (!accepted) {
                    connection->socket.close();
                    return;
                }
                break;
            }
            case MessageType::TransferRequest:
                if (!connection->registered || connection->role != Role::Bc) {
                    send_error(*connection, message.request_id, 2, "BC required");
                    break;
                }
                handle_transfer_request(connection, message);
                break;
            case MessageType::TransferResponse:
                if (!connection->registered || connection->role != Role::Rt) {
                    send_error(*connection, message.request_id, 2, "RT required");
                    break;
                }
                complete_pending(message);
                break;
            case MessageType::NodeStatus:
                if (!connection->registered || connection->role != Role::Node) {
                    send_error(*connection, message.request_id, 2, "Node role required");
                    break;
                }
                broadcast_status(message.payload);
                break;
            case MessageType::Ping: {
                std::string ignored;
                send_connection(*connection, MessageType::Pong, message.request_id, {}, &ignored);
                break;
            }
            case MessageType::Pong:
            case MessageType::RegisterAck:
            case MessageType::Trace:
                break;
            case MessageType::Error:
                break;
            }
        }

        if (connection->registered) {
            std::lock_guard<std::mutex> lock(connections_mutex);
            if (connection->role == Role::Bc && bc == connection) {
                bc.reset();
            } else if (connection->role == Role::Rt) {
                auto it = rts.find(connection->rt_address);
                if (it != rts.end() && it->second == connection) {
                    rts.erase(it);
                }
            } else if (connection->role == Role::Monitor) {
                monitors.erase(
                    std::remove(monitors.begin(), monitors.end(), connection), monitors.end());
            }
        }
    }

    void serve() {
        while (running.load()) {
            std::string error;
            auto client = listener.accept(&error);
            if (!client) {
                if (!running.load()) break;
                continue;
            }
            std::thread([this, socket = std::move(*client)]() mutable {
                handle_connection(std::move(socket));
            }).detach();
        }
    }
};

BusServer::BusServer() : impl_(std::make_unique<Impl>()) {}
BusServer::~BusServer() = default;

bool BusServer::start(const std::string& bind_address, std::uint16_t port, std::string* error) {
    if (impl_->running.load()) {
        if (error != nullptr) *error = "server already running";
        return false;
    }
    if (!impl_->listener.bind_listen(bind_address, port, 16, error)) {
        return false;
    }
    impl_->running.store(true);
    return true;
}

std::uint16_t BusServer::port() const {
    return impl_->listener.local_port();
}

void BusServer::serve_forever() {
    impl_->serve();
}

} // namespace mil1553::sim_bus
