#pragma once

#include "mil1553/compat.hpp"
#include "mil1553/tcp.hpp"
#include "mil1553/words.hpp"

#include <map>
#include <string>
#include <vector>

namespace mil1553 {
namespace sim_bus {

const U32 kMagic = 0x33353531U; // ASCII "1553" stored little-endian
const U8 kProtocolVersion = 1;
const size_t kMaxPayload = 4096;

enum MessageType {
    kMessageRegister = 1,
    kMessageRegisterAck = 2,
    kMessageTransferRequest = 3,
    kMessageTransferResponse = 4,
    kMessageError = 5,
    kMessagePing = 6,
    kMessagePong = 7,
};

enum Role {
    kRoleBc = 0,
    kRoleRt = 1,
};

struct WireMessage {
    MessageType type;
    U16 flags;
    U32 request_id;
    std::vector<U8> payload;

    WireMessage() : type(kMessageError), flags(0), request_id(0) {}
};

struct RegisterRequest {
    Role role;
    U8 rt_address;
    std::string name;

    RegisterRequest() : role(kRoleRt), rt_address(0) {}
};

struct TransferRequest {
    U8 rt_address;
    U8 subaddress;
    bool transmit; // true = RT -> BC, false = BC -> RT
    U8 word_count;
    Word command_word;
    std::vector<Word> data; // BC -> RT data; empty for RT -> BC

    TransferRequest()
        : rt_address(0), subaddress(0), transmit(false), word_count(1), command_word(0) {}
};

struct TransferResponse {
    Word status_word;
    std::vector<Word> data; // RT -> BC data; empty for BC -> RT

    TransferResponse() : status_word(0) {}
};

struct RegisterAck {
    U8 status; // 0 = ok, 1 = rejected
    std::string message;

    RegisterAck() : status(0) {}
};

std::vector<U8> encode_register_payload(const RegisterRequest& request);
bool decode_register_payload(const std::vector<U8>& payload, RegisterRequest& request);

std::vector<U8> encode_register_ack_payload(const RegisterAck& ack);
bool decode_register_ack_payload(const std::vector<U8>& payload, RegisterAck& ack);

std::vector<U8> encode_transfer_request_payload(const TransferRequest& request);
bool decode_transfer_request_payload(const std::vector<U8>& payload, TransferRequest& request);

std::vector<U8> encode_transfer_response_payload(const TransferResponse& response);
bool decode_transfer_response_payload(const std::vector<U8>& payload, TransferResponse& response);

std::vector<U8> encode_error_payload(U8 code, const std::string& message);
bool decode_error_payload(const std::vector<U8>& payload, U8& code, std::string& message);

std::vector<U8> encode_wire_message(MessageType type, U32 request_id,
                                    const std::vector<U8>& payload, U16 flags = 0);
bool write_wire_message(TcpSocket& socket, MessageType type, U32 request_id,
                        const std::vector<U8>& payload, std::string* error,
                        U16 flags = 0);
bool read_wire_message(TcpSocket& socket, WireMessage& message, std::string* error);

class RtHandler {
public:
    virtual ~RtHandler() {}
    virtual TransferResponse handle(const TransferRequest& request) = 0;
};

class BusClient {
public:
    BusClient();
    ~BusClient();
    BusClient(const BusClient&);
    BusClient& operator=(const BusClient&);

    bool connect_register(const std::string& host, U16 port, Role role, U8 rt_address,
                          const std::string& name, std::string* error);
    bool transfer(const TransferRequest& request, TransferResponse& response, std::string* error);
    bool read_message(WireMessage& message, std::string* error);

    // RT path: reads requests and invokes handler until stop is set or the
    // connection closes.
    bool serve_rt(RtHandler& handler, AtomicBool* stop, std::string* error);

    void close();
    void interrupt();
    bool connected() const { return socket_.valid(); }

private:
    bool send_register(const RegisterRequest& request, std::string* error);
    bool read_register_ack(std::string* error);

    TcpSocket socket_;
    Role role_;
    U8 rt_address_;
    U32 next_request_id_;
};

class BusServer {
public:
    BusServer();
    ~BusServer();
    BusServer(const BusServer&);
    BusServer& operator=(const BusServer&);

    bool start(const std::string& bind_address, U16 port, std::string* error);
    U16 port() const;
    void serve_forever();

private:
    struct Impl;
    Impl* impl_;
};

} // namespace sim_bus
} // namespace mil1553
