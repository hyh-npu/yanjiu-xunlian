#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace mil1553 {

// Minimal blocking TCP wrapper used by sim_bus. Uses POSIX sockets on Linux and
// Winsock2 on Windows. The native handle is stored as intptr_t to keep platform
// headers out of this public header.
class TcpSocket {
public:
    TcpSocket() = default;
    ~TcpSocket();

    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;
    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;

    bool valid() const;
    std::intptr_t native_handle() const { return handle_; }
    void close();
    void shutdown();

    bool connect(const std::string& host, std::uint16_t port, std::string* error);
    bool bind_listen(const std::string& address, std::uint16_t port, int backlog, std::string* error);
    std::optional<TcpSocket> accept(std::string* error) const;

    bool send_all(const void* data, std::size_t length, std::string* error) const;
    bool recv_exact(void* data, std::size_t length, std::string* error) const;
    bool recv_some(void* data, std::size_t max_length, std::size_t& received,
                   std::string* error) const;

    std::uint16_t local_port(std::string* error = nullptr) const;

private:
    explicit TcpSocket(std::intptr_t handle) : handle_(handle) {}
    std::intptr_t handle_ = -1;
};

} // namespace mil1553
