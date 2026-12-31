#pragma once

#include "mil1553/compat.hpp"
#include "mil1553/tcp.hpp"

#include <string>

namespace mil1553 {

// Byte-oriented serial link abstraction. The simulation implementation uses
// TCP raw bytes; Win32SerialPort exposes the same interface over a real COM
// port in the VC6 build.
class SerialPort {
public:
    // Incremented on each new inbound TCP stream. Never join partial frames across peers.
    virtual unsigned long stream_id() const { return 0; }
    virtual ~SerialPort() {}
    virtual bool write_all(const void* data, size_t length, std::string* error) = 0;
    virtual bool read_some(void* data, size_t max_length, size_t& received,
                           std::string* error) = 0;
    virtual void close() = 0;
};

class TcpSerialPort : public SerialPort {
public:
    // MFD side: bind/listen immediately; reads poll for peers and reconnect.
    static TcpSerialPort* listen(const std::string& bind_address, U16 port,
                                 std::string* error);
    // MFD side compatibility: bind/listen then block until the BC connects.
    static TcpSerialPort* listen_and_accept(const std::string& bind_address, U16 port,
                                            std::string* error);
    // BC side: connect to the MFD listener.
    static TcpSerialPort* connect(const std::string& host, U16 port, std::string* error);

    virtual bool write_all(const void* data, size_t length, std::string* error);
    virtual bool read_some(void* data, size_t max_length, size_t& received,
                           std::string* error);
    virtual void close();
    unsigned long stream_id() const { return stream_id_; }
    U16 local_port(std::string* error) const;

private:
    explicit TcpSerialPort(TcpSocket socket) : listener_(), socket_(socket), stream_id_(0) {}
    TcpSerialPort(TcpSocket listener, TcpSocket socket)
        : listener_(listener), socket_(socket), stream_id_(0) {}
    TcpSocket listener_;
    TcpSocket socket_;
    unsigned long stream_id_;
};

} // namespace mil1553
