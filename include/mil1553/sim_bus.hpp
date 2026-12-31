#pragma once

#include "mil1553/tcp.hpp"
#include "mil1553/words.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace mil1553::sim_bus {

constexpr std::uint32_t kMagic = 0x33353531U; // ASCII "1553" stored little-endian
constexpr std::uint8_t kProtocolVersion = 1;
constexpr std::size_t kMaxPayload = 4096;

enum class MessageType : std::uint8_t {
    Register = 1,
    RegisterAck = 2,
    TransferRequest = 3,
    TransferResponse = 4,
    Error = 5,
    Ping = 6,
    Pong = 7,
    Trace = 8,
    NodeStatus = 9,
};

enum class Role : std::uint8_t {
    Bc = 0,
    Rt = 1,
    Monitor = 2,
    Node = 3,
};

struct WireMessage {
    MessageType type = MessageType::Error;
    std::uint16_t flags = 0;
    std::uint32_t request_id = 0;
    std::vector<std::uint8_t> payload;
};

struct RegisterRequest {
    Role role = Role::Rt;
    std::uint8_t rt_address = 0;
    std::string name;
};

struct TransferRequest {
    std::uint8_t rt_address = 0;
    std::uint8_t subaddress = 0;
    bool transmit = false; // true = RT -> BC, false = BC -> RT
    std::uint8_t word_count = 1;
    Word command_word = 0;
    std::vector<Word> data; // BC -> RT data; empty for RT -> BC
};

struct TransferResponse {
    Word status_word = 0;
    std::vector<Word> data; // RT -> BC data; empty for BC -> RT
};

struct RegisterAck {
    std::uint8_t status = 0; // 0 = ok, 1 = rejected
    std::string message;
};

struct TraceEvent {
    std::uint32_t request_id = 0;
    std::uint8_t rt_address = 0;
    std::uint8_t subaddress = 0;
    bool transmit = false;
    std::uint8_t word_count = 0;
    Word command_word = 0;
    Word status_word = 0;
    bool success = false;
    std::uint32_t latency_us = 0;
    std::string error;
    std::vector<Word> data;
};

// Telemetry used by the system TUI. It is not 1553 bus traffic and is
// forwarded only to Monitor clients.
struct NodeStatus {
    std::string source;
    std::uint64_t timestamp_ms = 0;
    std::string text;
};

std::vector<std::uint8_t> encode_register_payload(const RegisterRequest& request);
bool decode_register_payload(const std::vector<std::uint8_t>& payload, RegisterRequest& request);

std::vector<std::uint8_t> encode_register_ack_payload(const RegisterAck& ack);
bool decode_register_ack_payload(const std::vector<std::uint8_t>& payload, RegisterAck& ack);

std::vector<std::uint8_t> encode_transfer_request_payload(const TransferRequest& request);
bool decode_transfer_request_payload(const std::vector<std::uint8_t>& payload, TransferRequest& request);

std::vector<std::uint8_t> encode_transfer_response_payload(const TransferResponse& response);
bool decode_transfer_response_payload(const std::vector<std::uint8_t>& payload, TransferResponse& response);

std::vector<std::uint8_t> encode_trace_event(const TraceEvent& event);
bool decode_trace_event(const std::vector<std::uint8_t>& payload, TraceEvent& event);

std::vector<std::uint8_t> encode_node_status(const NodeStatus& status);
bool decode_node_status(const std::vector<std::uint8_t>& payload, NodeStatus& status);

std::vector<std::uint8_t> encode_error_payload(std::uint8_t code, const std::string& message);
bool decode_error_payload(const std::vector<std::uint8_t>& payload, std::uint8_t& code,
                          std::string& message);

std::vector<std::uint8_t> encode_wire_message(MessageType type, std::uint32_t request_id,
                                              const std::vector<std::uint8_t>& payload,
                                              std::uint16_t flags = 0);
bool write_wire_message(TcpSocket& socket, MessageType type, std::uint32_t request_id,
                        const std::vector<std::uint8_t>& payload, std::string* error,
                        std::uint16_t flags = 0);
bool read_wire_message(TcpSocket& socket, WireMessage& message, std::string* error);

class BusClient {
public:
    using RtHandler = std::function<TransferResponse(const TransferRequest&)>;

    BusClient() = default;
    ~BusClient() = default;
    BusClient(const BusClient&) = delete;
    BusClient& operator=(const BusClient&) = delete;

    bool connect_register(const std::string& host, std::uint16_t port, Role role,
                          std::uint8_t rt_address, const std::string& name, std::string* error);

    // BC path: sends one request and waits for its response.
    bool transfer(const TransferRequest& request, TransferResponse& response, std::string* error);
    bool read_message(WireMessage& message, std::string* error);
    bool send_status(const NodeStatus& status, std::string* error);

    // RT path: reads requests and invokes handler until stop is set or connection closes.
    bool serve_rt(const RtHandler& handler, const std::atomic<bool>* stop, std::string* error);

    void close();
    // Wake a blocked RT/BC read; used by Stop_Card/Release paths.
    void interrupt();
    bool connected() const { return socket_.valid(); }

private:
    bool send_register(const RegisterRequest& request, std::string* error);
    bool read_register_ack(std::string* error);

    TcpSocket socket_;
    Role role_ = Role::Rt;
    std::uint8_t rt_address_ = 0;
    std::uint32_t next_request_id_ = 1;
};

class BusServer {
public:
    BusServer();
    ~BusServer();
    BusServer(const BusServer&) = delete;
    BusServer& operator=(const BusServer&) = delete;

    bool start(const std::string& bind_address, std::uint16_t port, std::string* error);
    std::uint16_t port() const;
    void serve_forever();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace mil1553::sim_bus
