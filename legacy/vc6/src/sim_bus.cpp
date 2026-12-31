#include "mil1553/sim_bus.hpp"

#include <cstddef>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace mil1553 {
namespace sim_bus {
namespace {

void append_u8(std::vector<U8>& out, U8 value) { out.push_back(value); }

void append_u16(std::vector<U8>& out, U16 value) {
    out.push_back(static_cast<U8>(value & 0xFFU));
    out.push_back(static_cast<U8>((value >> 8) & 0xFFU));
}

void append_u32(std::vector<U8>& out, U32 value) {
    for (int shift = 0; shift < 32; shift += 8) {
        out.push_back(static_cast<U8>((value >> shift) & 0xFFU));
    }
}

bool read_u8(const U8* data, size_t size, size_t& offset, U8& value) {
    if (offset + 1 > size) return false;
    value = data[offset++];
    return true;
}

bool read_u16(const U8* data, size_t size, size_t& offset, U16& value) {
    if (offset + 2 > size) return false;
    value = static_cast<U16>(data[offset]) |
            static_cast<U16>(static_cast<U16>(data[offset + 1]) << 8);
    offset += 2;
    return true;
}

bool read_u32(const U8* data, size_t size, size_t& offset, U32& value) {
    if (offset + 4 > size) return false;
    value = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<U32>(data[offset + static_cast<size_t>(shift / 8)]) << shift;
    }
    offset += 4;
    return true;
}

bool read_string8(const U8* data, size_t size, size_t& offset, std::string& value) {
    U8 len = 0;
    if (!read_u8(data, size, offset, len) || offset + len > size) return false;
    value.assign(reinterpret_cast<const char*>(data + offset), len);
    offset += len;
    return true;
}

void append_string8(std::vector<U8>& out, const std::string& value) {
    const size_t len = value.size() < 255 ? value.size() : 255;
    append_u8(out, static_cast<U8>(len));
    for (size_t i = 0; i < len; ++i) {
        out.push_back(static_cast<U8>(value[i]));
    }
}

void append_words(std::vector<U8>& out, const std::vector<Word>& words) {
    append_u8(out, static_cast<U8>(words.size()));
    for (size_t i = 0; i < words.size(); ++i) {
        append_u16(out, words[i]);
    }
}

bool read_words(const U8* data, size_t size, size_t& offset,
                std::vector<Word>& words, size_t expected_max = kMaxDataWords) {
    U8 count = 0;
    if (!read_u8(data, size, offset, count) || count > expected_max) return false;
    if (offset + static_cast<size_t>(count) * 2 > size) return false;
    words.clear();
    words.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        Word word = 0;
        if (!read_u16(data, size, offset, word)) return false;
        words.push_back(word);
    }
    return true;
}

bool is_valid_role(U8 value) {
    return value == static_cast<U8>(kRoleBc) || value == static_cast<U8>(kRoleRt);
}

bool is_valid_message_type(U8 value) {
    return value >= static_cast<U8>(kMessageRegister) &&
           value <= static_cast<U8>(kMessagePong);
}

std::vector<U8> make_error(U8 code, const std::string& text) {
    return encode_error_payload(code, text);
}

bool send_message(TcpSocket& socket, MessageType type, U32 request_id,
                  const std::vector<U8>& payload, std::string* error) {
    return write_wire_message(socket, type, request_id, payload, error);
}

struct Connection {
    TcpSocket socket;
    Mutex write_mutex;
    Role role;
    U8 rt_address;
    std::string name;
    bool registered;

    Connection() : role(kRoleRt), rt_address(0), registered(false) {}
};

struct PendingTransfer {
    Mutex mutex;
    Event event;
    bool done;
    bool success;
    TransferResponse response;

    PendingTransfer() : done(false), success(false) {}
};

} // namespace

// ---------------------------------------------------------------------------
// Payload codecs

std::vector<U8> encode_register_payload(const RegisterRequest& request) {
    if (!is_valid_role(static_cast<U8>(request.role)) || request.name.size() > 255) {
        return std::vector<U8>();
    }
    std::vector<U8> payload;
    append_u8(payload, static_cast<U8>(request.role));
    append_u8(payload, request.rt_address);
    append_string8(payload, request.name);
    return payload;
}

bool decode_register_payload(const std::vector<U8>& payload, RegisterRequest& request) {
    if (payload.size() < 3) return false;
    size_t offset = 0;
    U8 role = 0;
    U8 address = 0;
    std::string name;
    if (!read_u8(&payload[0], payload.size(), offset, role) ||
        !read_u8(&payload[0], payload.size(), offset, address) ||
        !read_string8(&payload[0], payload.size(), offset, name)) {
        return false;
    }
    if (!is_valid_role(role) || offset != payload.size()) return false;
    request.role = static_cast<Role>(role);
    request.rt_address = address;
    request.name = name;
    return true;
}

std::vector<U8> encode_register_ack_payload(const RegisterAck& ack) {
    if (ack.message.size() > 255) return std::vector<U8>();
    std::vector<U8> payload;
    append_u8(payload, ack.status);
    append_string8(payload, ack.message);
    return payload;
}

bool decode_register_ack_payload(const std::vector<U8>& payload, RegisterAck& ack) {
    if (payload.size() < 2) return false;
    size_t offset = 0;
    U8 status = 0;
    std::string message;
    if (!read_u8(&payload[0], payload.size(), offset, status) ||
        !read_string8(&payload[0], payload.size(), offset, message) ||
        offset != payload.size()) {
        return false;
    }
    ack.status = status;
    ack.message = message;
    return true;
}

std::vector<U8> encode_transfer_request_payload(const TransferRequest& request) {
    if (request.rt_address > 31 || request.subaddress > 31 ||
        request.word_count < 1 || request.word_count > 32 || request.data.size() > 32) {
        return std::vector<U8>();
    }
    if (request.transmit && !request.data.empty()) {
        return std::vector<U8>();
    }
    if (!request.transmit && request.data.size() != request.word_count) {
        return std::vector<U8>();
    }

    std::vector<U8> payload;
    append_u8(payload, request.rt_address);
    append_u8(payload, request.subaddress);
    append_u8(payload, request.transmit ? 1U : 0U);
    append_u8(payload, request.word_count);
    append_u16(payload, request.command_word);
    append_words(payload, request.data);
    return payload;
}

bool decode_transfer_request_payload(const std::vector<U8>& payload, TransferRequest& request) {
    if (payload.size() < 7) return false;
    size_t offset = 0;
    U8 address = 0;
    U8 subaddress = 0;
    U8 transmit = 0;
    U8 word_count = 0;
    U16 command_word = 0;
    std::vector<Word> data;
    if (!read_u8(&payload[0], payload.size(), offset, address) ||
        !read_u8(&payload[0], payload.size(), offset, subaddress) ||
        !read_u8(&payload[0], payload.size(), offset, transmit) ||
        !read_u8(&payload[0], payload.size(), offset, word_count) ||
        !read_u16(&payload[0], payload.size(), offset, command_word) ||
        !read_words(&payload[0], payload.size(), offset, data) ||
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
    request.data = data;
    return true;
}

std::vector<U8> encode_transfer_response_payload(const TransferResponse& response) {
    if (response.data.size() > 32) return std::vector<U8>();
    std::vector<U8> payload;
    append_u16(payload, response.status_word);
    append_words(payload, response.data);
    return payload;
}

bool decode_transfer_response_payload(const std::vector<U8>& payload, TransferResponse& response) {
    if (payload.size() < 3) return false;
    size_t offset = 0;
    U16 status = 0;
    std::vector<Word> data;
    if (!read_u16(&payload[0], payload.size(), offset, status) ||
        !read_words(&payload[0], payload.size(), offset, data) ||
        offset != payload.size()) {
        return false;
    }
    response.status_word = status;
    response.data = data;
    return true;
}

std::vector<U8> encode_error_payload(U8 code, const std::string& message) {
    std::vector<U8> payload;
    append_u8(payload, code);
    append_string8(payload, message);
    return payload;
}

bool decode_error_payload(const std::vector<U8>& payload, U8& code, std::string& message) {
    if (payload.size() < 2) return false;
    size_t offset = 0;
    if (!read_u8(&payload[0], payload.size(), offset, code) ||
        !read_string8(&payload[0], payload.size(), offset, message) ||
        offset != payload.size()) {
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Wire envelope

std::vector<U8> encode_wire_message(MessageType type, U32 request_id,
                                    const std::vector<U8>& payload, U16 flags) {
    if (payload.size() > kMaxPayload) return std::vector<U8>();
    std::vector<U8> out;
    out.reserve(14 + payload.size());
    append_u32(out, kMagic);
    append_u8(out, kProtocolVersion);
    append_u8(out, static_cast<U8>(type));
    append_u16(out, flags);
    append_u32(out, request_id);
    append_u16(out, static_cast<U16>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

bool write_wire_message(TcpSocket& socket, MessageType type, U32 request_id,
                        const std::vector<U8>& payload, std::string* error, U16 flags) {
    const std::vector<U8> wire = encode_wire_message(type, request_id, payload, flags);
    if (wire.empty()) {
        if (error != 0) *error = "invalid payload";
        return false;
    }
    return socket.send_all(&wire[0], wire.size(), error);
}

bool read_wire_message(TcpSocket& socket, WireMessage& message, std::string* error) {
    U8 header[14] = {0};
    if (!socket.recv_exact(header, sizeof(header), error)) {
        return false;
    }

    size_t offset = 0;
    U32 magic = 0;
    U8 version = 0;
    U8 type = 0;
    U16 flags = 0;
    U32 request_id = 0;
    U16 length = 0;
    if (!read_u32(header, sizeof(header), offset, magic) ||
        !read_u8(header, sizeof(header), offset, version) ||
        !read_u8(header, sizeof(header), offset, type) ||
        !read_u16(header, sizeof(header), offset, flags) ||
        !read_u32(header, sizeof(header), offset, request_id) ||
        !read_u16(header, sizeof(header), offset, length)) {
        if (error != 0) *error = "malformed header";
        return false;
    }
    if (magic != kMagic || version != kProtocolVersion || !is_valid_message_type(type) ||
        length > kMaxPayload) {
        if (error != 0) *error = "invalid 1553-sim message header";
        return false;
    }

    message.type = static_cast<MessageType>(type);
    message.flags = flags;
    message.request_id = request_id;
    message.payload.resize(length);
    if (length != 0 && !socket.recv_exact(&message.payload[0], length, error)) {
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Client

BusClient::BusClient() : role_(kRoleRt), rt_address_(0), next_request_id_(1) {}

BusClient::~BusClient() {}

bool BusClient::connect_register(const std::string& host, U16 port, Role role, U8 rt_address,
                                 const std::string& name, std::string* error) {
    close();
    if (!socket_.connect(host, port, error)) {
        return false;
    }
    role_ = role;
    rt_address_ = rt_address;
    RegisterRequest request;
    request.role = role;
    request.rt_address = rt_address;
    request.name = name;
    if (!send_register(request, error)) {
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
    const std::vector<U8> payload = encode_register_payload(request);
    if (payload.empty()) {
        if (error != 0) *error = "invalid register payload";
        return false;
    }
    return send_message(socket_, kMessageRegister, 1, payload, error);
}

bool BusClient::read_register_ack(std::string* error) {
    WireMessage message;
    if (!read_wire_message(socket_, message, error)) {
        return false;
    }
    if (message.type != kMessageRegisterAck) {
        if (error != 0) *error = "expected RegisterAck";
        return false;
    }
    RegisterAck ack;
    if (!decode_register_ack_payload(message.payload, ack)) {
        if (error != 0) *error = "invalid RegisterAck";
        return false;
    }
    if (ack.status != 0) {
        if (error != 0) *error = ack.message.empty() ? "registration rejected" : ack.message;
        return false;
    }
    return true;
}

bool BusClient::transfer(const TransferRequest& request, TransferResponse& response,
                         std::string* error) {
    const U32 id = next_request_id_++;
    const std::vector<U8> payload = encode_transfer_request_payload(request);
    if (payload.empty()) {
        if (error != 0) *error = "invalid transfer request";
        return false;
    }
    if (!send_message(socket_, kMessageTransferRequest, id, payload, error)) {
        return false;
    }

    for (;;) {
        WireMessage message;
        if (!read_wire_message(socket_, message, error)) {
            return false;
        }
        if (message.request_id != id) {
            continue; // Ignore stale/unrelated messages.
        }
        if (message.type == kMessageError) {
            U8 code = 0;
            std::string text;
            if (decode_error_payload(message.payload, code, text) && error != 0) {
                *error = "sim_bus error " + toString(code) + ": " + text;
            }
            return false;
        }
        if (message.type == kMessageTransferResponse) {
            if (!decode_transfer_response_payload(message.payload, response)) {
                if (error != 0) *error = "invalid transfer response";
                return false;
            }
            return true;
        }
    }
}

bool BusClient::read_message(WireMessage& message, std::string* error) {
    return read_wire_message(socket_, message, error);
}

bool BusClient::serve_rt(RtHandler& handler, AtomicBool* stop, std::string* error) {
    while (stop == 0 || !stop->load()) {
        WireMessage message;
        if (!read_wire_message(socket_, message, error)) {
            return false;
        }
        switch (message.type) {
        case kMessageTransferRequest: {
            TransferRequest request;
            if (!decode_transfer_request_payload(message.payload, request)) {
                if (error != 0) *error = "invalid transfer request";
                return false;
            }
            TransferResponse response = handler.handle(request);
            const std::vector<U8> payload = encode_transfer_response_payload(response);
            if (payload.empty() ||
                !send_message(socket_, kMessageTransferResponse, message.request_id, payload,
                              error)) {
                return false;
            }
            break;
        }
        case kMessagePing: {
            if (!send_message(socket_, kMessagePong, message.request_id, std::vector<U8>(),
                              error)) {
                return false;
            }
            break;
        }
        case kMessageError: {
            if (error != 0) *error = "sim_bus returned Error";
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
    AtomicBool running;
    Mutex connections_mutex;
    SharedPtr<Connection> bc;
    std::map<U8, SharedPtr<Connection> > rts;
    Mutex pending_mutex;
    std::map<U32, SharedPtr<PendingTransfer> > pending;

    struct ConnectionTask {
        Impl* server;
        TcpSocket socket;
    };

    Impl() : running(false) {}

    bool send_connection(Connection& connection, MessageType type, U32 request_id,
                         const std::vector<U8>& payload, std::string* error) {
        LockGuard lock(connection.write_mutex);
        return send_message(connection.socket, type, request_id, payload, error);
    }

    void send_error(Connection& connection, U32 request_id, U8 code, const std::string& text) {
        std::string ignored;
        const std::vector<U8> payload = make_error(code, text);
        send_connection(connection, kMessageError, request_id, payload, &ignored);
    }

    void complete_pending(const WireMessage& message) {
        TransferResponse response;
        if (!decode_transfer_response_payload(message.payload, response)) {
            return;
        }
        SharedPtr<PendingTransfer> transfer;
        {
            LockGuard lock(pending_mutex);
            std::map<U32, SharedPtr<PendingTransfer> >::iterator it =
                pending.find(message.request_id);
            if (it == pending.end()) return;
            transfer = it->second;
        }
        {
            LockGuard lock(transfer->mutex);
            transfer->response = response;
            transfer->success = true;
            transfer->done = true;
        }
        transfer->event.signal();
    }

    void handle_transfer_request(const SharedPtr<Connection>& connection,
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

        SharedPtr<Connection> rt;
        {
            LockGuard lock(connections_mutex);
            std::map<U8, SharedPtr<Connection> >::iterator it = rts.find(request.rt_address);
            if (it != rts.end()) rt = it->second;
        }
        if (!rt) {
            send_error(*connection, message.request_id, 1, "RT not registered");
            return;
        }

        SharedPtr<PendingTransfer> transfer = makeShared<PendingTransfer>();
        {
            LockGuard lock(pending_mutex);
            if (pending.find(message.request_id) != pending.end()) {
                send_error(*connection, message.request_id, 2, "duplicate request id");
                return;
            }
            pending[message.request_id] = transfer;
        }

        std::string send_error_text;
        if (!send_connection(*rt, kMessageTransferRequest, message.request_id, message.payload,
                             &send_error_text)) {
            {
                LockGuard lock(pending_mutex);
                pending.erase(message.request_id);
            }
            send_error(*connection, message.request_id, 3, "failed to send to RT");
            return;
        }

        bool success = false;
        bool timed_out = true;
        TransferResponse response;
        if (transfer->event.wait(200)) {
            timed_out = false;
            LockGuard lock(transfer->mutex);
            success = transfer->success;
            response = transfer->response;
        }
        {
            LockGuard lock(pending_mutex);
            pending.erase(message.request_id);
        }

        if (!success) {
            (void)timed_out;
            send_error(*connection, message.request_id, 4, "RT response timeout");
            return;
        }

        const std::vector<U8> payload = encode_transfer_response_payload(response);
        if (payload.empty() ||
            !send_connection(*connection, kMessageTransferResponse, message.request_id, payload,
                             0)) {
            return;
        }
    }

    void handle_connection(TcpSocket socket) {
        SharedPtr<Connection> connection = makeShared<Connection>();
        connection->socket = socket;

        while (true) {
            WireMessage message;
            std::string error;
            if (!read_wire_message(connection->socket, message, &error)) {
                break;
            }
            switch (message.type) {
            case kMessageRegister: {
                if (connection->registered) {
                    send_error(*connection, message.request_id, 2, "already registered");
                    break;
                }
                RegisterRequest request;
                if (!decode_register_payload(message.payload, request)) {
                    RegisterAck ack;
                    ack.status = 1;
                    ack.message = "invalid register request";
                    send_connection(*connection, kMessageRegisterAck, message.request_id,
                                    encode_register_ack_payload(ack), 0);
                    break;
                }

                bool accepted = false;
                std::string rejection;
                if (request.role == kRoleBc) {
                    LockGuard lock(connections_mutex);
                    if (bc) {
                        rejection = "a BC is already registered";
                    } else {
                        connection->role = kRoleBc;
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
                        LockGuard lock(connections_mutex);
                        if (rts.find(request.rt_address) != rts.end()) {
                            rejection = "RT address already registered";
                        } else {
                            connection->role = kRoleRt;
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
                send_connection(*connection, kMessageRegisterAck, message.request_id,
                                encode_register_ack_payload(ack), 0);
                if (!accepted) {
                    connection->socket.close();
                    return;
                }
                break;
            }
            case kMessageTransferRequest:
                if (!connection->registered || connection->role != kRoleBc) {
                    send_error(*connection, message.request_id, 2, "BC required");
                    break;
                }
                handle_transfer_request(connection, message);
                break;
            case kMessageTransferResponse:
                if (!connection->registered || connection->role != kRoleRt) {
                    send_error(*connection, message.request_id, 2, "RT required");
                    break;
                }
                complete_pending(message);
                break;
            case kMessagePing: {
                std::string ignored;
                send_connection(*connection, kMessagePong, message.request_id,
                                std::vector<U8>(), &ignored);
                break;
            }
            case kMessagePong:
            case kMessageRegisterAck:
            case kMessageError:
                break;
            }
        }

        if (connection->registered) {
            LockGuard lock(connections_mutex);
            if (connection->role == kRoleBc && bc == connection) {
                bc = SharedPtr<Connection>();
            } else if (connection->role == kRoleRt) {
                std::map<U8, SharedPtr<Connection> >::iterator it =
                    rts.find(connection->rt_address);
                if (it != rts.end() && it->second == connection) {
                    rts.erase(it);
                }
            }
        }
    }

    static void connection_entry(void* argument) {
        ConnectionTask* task = static_cast<ConnectionTask*>(argument);
        task->server->handle_connection(task->socket);
        delete task;
    }

    void serve() {
        while (running.load()) {
            std::string error;
            TcpSocket client;
            if (!listener.accept(client, &error)) {
                if (!running.load()) break;
                continue;
            }
            ConnectionTask* task = new ConnectionTask;
            task->server = this;
            task->socket = client;
            start_detached_thread(&Impl::connection_entry, task);
        }
    }
};

BusServer::BusServer() : impl_(new Impl()) {}

BusServer::~BusServer() {
    delete impl_;
}

bool BusServer::start(const std::string& bind_address, U16 port, std::string* error) {
    if (impl_->running.load()) {
        if (error != 0) *error = "server already running";
        return false;
    }
    if (!impl_->listener.bind_listen(bind_address, port, 16, error)) {
        return false;
    }
    impl_->running.store(true);
    return true;
}

U16 BusServer::port() const {
    return impl_->listener.local_port(0);
}

void BusServer::serve_forever() {
    impl_->serve();
}

} // namespace sim_bus
} // namespace mil1553
