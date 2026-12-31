#include "mil1553/serial_port.hpp"

namespace mil1553 {
namespace {

const unsigned long kSerialReadTimeoutMs = 50UL;

} // namespace

TcpSerialPort* TcpSerialPort::listen(const std::string& bind_address, U16 port,
                                     std::string* error) {
    TcpSocket listener;
    if (!listener.bind_listen(bind_address, port, 1, error)) {
        return 0;
    }
    return new TcpSerialPort(listener, TcpSocket());
}

TcpSerialPort* TcpSerialPort::listen_and_accept(const std::string& bind_address, U16 port,
                                                std::string* error) {
    TcpSerialPort* serial = listen(bind_address, port, error);
    if (serial == 0) return 0;
    TcpSocket connection;
    if (!serial->listener_.accept(connection, error)) {
        delete serial;
        return 0;
    }
    serial->socket_ = connection;
    return serial;
}

TcpSerialPort* TcpSerialPort::connect(const std::string& host, U16 port, std::string* error) {
    TcpSocket socket;
    if (!socket.connect(host, port, error)) {
        return 0;
    }
    return new TcpSerialPort(socket);
}

bool TcpSerialPort::write_all(const void* data, size_t length, std::string* error) {
    return socket_.send_all(data, length, error);
}

bool TcpSerialPort::read_some(void* data, size_t max_length, size_t& received,
                              std::string* error) {
    received = 0;
    if (error != 0) *error = "";

    if (!socket_.valid()) {
        if (!listener_.valid()) {
            if (error != 0) *error = "socket is closed";
            return false;
        }
        TcpSocket accepted;
        bool accept_timed_out = false;
        if (!listener_.accept_timeout(accepted, kSerialReadTimeoutMs, accept_timed_out,
                                      error)) {
            return false;
        }
        if (accept_timed_out) return true;
        socket_ = accepted;
        ++stream_id_;
    }

    bool timed_out = false;
    if (!socket_.recv_some_timeout(data, max_length, received, kSerialReadTimeoutMs,
                                   timed_out, error)) {
        if (listener_.valid()) {
            // Drop only the peer connection; keep listening for a restarted BC.
            socket_.close();
            received = 0;
            if (error != 0) *error = "";
            return true;
        }
        return false;
    }
    if (timed_out) {
        received = 0;
        if (error != 0) *error = "";
    }
    return true;
}

void TcpSerialPort::close() {
    socket_.close();
    listener_.close();
}

U16 TcpSerialPort::local_port(std::string* error) const {
    if (listener_.valid()) return listener_.local_port(error);
    if (socket_.valid()) return socket_.local_port(error);
    if (error != 0) *error = "socket is closed";
    return 0;
}

} // namespace mil1553
