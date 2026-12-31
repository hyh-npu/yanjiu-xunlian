#pragma once

#include "mil1553/tcp.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace mil1553 {

// Byte-oriented serial link abstraction. The simulation implementation uses
// TCP raw bytes; a later Win32 implementation will expose the same interface
// over a real COM port.
class SerialPort {
public:
    virtual ~SerialPort() = default;
    virtual bool write_all(const void* data, std::size_t length, std::string* error) = 0;
    virtual bool read_some(void* data, std::size_t max_length, std::size_t& received,
                           std::string* error) = 0;
    virtual void close() = 0;
};

class TcpSerialPort : public SerialPort {
public:
    // MFD side: bind/listen then block until the BC connects.
    static std::unique_ptr<TcpSerialPort> listen_and_accept(const std::string& bind_address,
                                                            std::uint16_t port,
                                                            std::string* error);
    // BC side: connect to the MFD listener.
    static std::unique_ptr<TcpSerialPort> connect(const std::string& host, std::uint16_t port,
                                                  std::string* error);

    bool write_all(const void* data, std::size_t length, std::string* error) override;
    bool read_some(void* data, std::size_t max_length, std::size_t& received,
                   std::string* error) override;
    void close() override;

private:
    explicit TcpSerialPort(TcpSocket socket) : socket_(std::move(socket)) {}
    TcpSocket socket_;
};

} // namespace mil1553
