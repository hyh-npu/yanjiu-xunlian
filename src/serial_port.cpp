#include "mil1553/serial_port.hpp"

#include <utility>

namespace mil1553 {

std::unique_ptr<TcpSerialPort> TcpSerialPort::listen_and_accept(const std::string& bind_address,
                                                               std::uint16_t port,
                                                               std::string* error) {
    TcpSocket listener;
    if (!listener.bind_listen(bind_address, port, 1, error)) {
        return nullptr;
    }
    auto client = listener.accept(error);
    if (!client) {
        return nullptr;
    }
    return std::unique_ptr<TcpSerialPort>(new TcpSerialPort(std::move(*client)));
}

std::unique_ptr<TcpSerialPort> TcpSerialPort::connect(const std::string& host,
                                                      std::uint16_t port,
                                                      std::string* error) {
    TcpSocket socket;
    if (!socket.connect(host, port, error)) {
        return nullptr;
    }
    return std::unique_ptr<TcpSerialPort>(new TcpSerialPort(std::move(socket)));
}

bool TcpSerialPort::write_all(const void* data, std::size_t length, std::string* error) {
    return socket_.send_all(data, length, error);
}

bool TcpSerialPort::read_some(void* data, std::size_t max_length, std::size_t& received,
                              std::string* error) {
    return socket_.recv_some(data, max_length, received, error);
}

void TcpSerialPort::close() {
    socket_.close();
}

} // namespace mil1553
