#include "mil1553/tcp.hpp"

#include <cerrno>
#include <cstring>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace mil1553 {
namespace {

using NativeSocket =
#ifdef _WIN32
    SOCKET;
#else
    int;
#endif

using SocketLength =
#ifdef _WIN32
    int;
#else
    socklen_t;
#endif

NativeSocket to_native(std::intptr_t handle) {
    return static_cast<NativeSocket>(handle);
}

bool valid_native(NativeSocket handle) {
#ifdef _WIN32
    return handle != INVALID_SOCKET;
#else
    return handle >= 0;
#endif
}

std::string error_text(const char* context) {
#ifdef _WIN32
    const int code = WSAGetLastError();
    return std::string(context) + " (Winsock error " + std::to_string(code) + ")";
#else
    return std::string(context) + ": " + std::strerror(errno);
#endif
}

void init_sockets() {
#ifdef _WIN32
    static bool initialized = false;
    if (!initialized) {
        WSADATA data{};
        const int result = WSAStartup(MAKEWORD(2, 2), &data);
        if (result != 0) {
            initialized = false;
        } else {
            initialized = true;
        }
    }
#endif
}

void close_native(NativeSocket handle) {
    if (!valid_native(handle)) {
        return;
    }
#ifdef _WIN32
    closesocket(handle);
#else
    ::close(handle);
#endif
}

} // namespace

TcpSocket::~TcpSocket() {
    close();
}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept : handle_(other.handle_) {
    other.handle_ = -1;
}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        other.handle_ = -1;
    }
    return *this;
}

bool TcpSocket::valid() const {
    return valid_native(to_native(handle_));
}

void TcpSocket::close() {
    close_native(to_native(handle_));
    handle_ = -1;
}

void TcpSocket::shutdown() {
    if (!valid()) {
        return;
    }
#ifdef _WIN32
    ::shutdown(to_native(handle_), SD_BOTH);
#else
    ::shutdown(to_native(handle_), SHUT_RDWR);
#endif
}

bool TcpSocket::connect(const std::string& host, std::uint16_t port, std::string* error) {
    init_sockets();
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* results = nullptr;
    const std::string port_text = std::to_string(port);
    const int resolve = getaddrinfo(host.c_str(), port_text.c_str(), &hints, &results);
    if (resolve != 0) {
        if (error != nullptr) {
            *error = "getaddrinfo failed: " +
#ifdef _WIN32
                     std::to_string(resolve);
#else
                     std::string(gai_strerror(resolve));
#endif
        }
        return false;
    }

    std::string last_error;
    for (addrinfo* candidate = results; candidate != nullptr; candidate = candidate->ai_next) {
        const NativeSocket sock = ::socket(candidate->ai_family, candidate->ai_socktype, candidate->ai_protocol);
        if (!valid_native(sock)) {
            last_error = error_text("socket");
            continue;
        }
        if (::connect(sock, candidate->ai_addr, static_cast<SocketLength>(candidate->ai_addrlen)) == 0) {
            close();
            handle_ = static_cast<std::intptr_t>(sock);
            freeaddrinfo(results);
            return true;
        }
        last_error = error_text("connect");
        close_native(sock);
    }
    freeaddrinfo(results);
    if (error != nullptr) {
        *error = last_error.empty() ? "connect failed" : last_error;
    }
    return false;
}

bool TcpSocket::bind_listen(const std::string& address, std::uint16_t port, int backlog, std::string* error) {
    init_sockets();
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    addrinfo* results = nullptr;
    const std::string port_text = std::to_string(port);
    const char* host = address.empty() ? nullptr : address.c_str();
    const int resolve = getaddrinfo(host, port_text.c_str(), &hints, &results);
    if (resolve != 0) {
        if (error != nullptr) {
            *error = "getaddrinfo failed";
        }
        return false;
    }

    const NativeSocket sock = ::socket(results->ai_family, results->ai_socktype, results->ai_protocol);
    if (!valid_native(sock)) {
        if (error != nullptr) {
            *error = error_text("socket");
        }
        freeaddrinfo(results);
        return false;
    }

    const int reuse = 1;
    ::setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    if (::bind(sock, results->ai_addr, static_cast<SocketLength>(results->ai_addrlen)) != 0) {
        if (error != nullptr) {
            *error = error_text("bind");
        }
        close_native(sock);
        freeaddrinfo(results);
        return false;
    }
    freeaddrinfo(results);

    if (::listen(sock, backlog) != 0) {
        if (error != nullptr) {
            *error = error_text("listen");
        }
        close_native(sock);
        return false;
    }

    close();
    handle_ = static_cast<std::intptr_t>(sock);
    return true;
}

std::optional<TcpSocket> TcpSocket::accept(std::string* error) const {
    if (!valid()) {
        if (error != nullptr) {
            *error = "accept on invalid socket";
        }
        return std::nullopt;
    }
    sockaddr_storage address{};
    SocketLength length = static_cast<SocketLength>(sizeof(address));
    const NativeSocket client = ::accept(to_native(handle_), reinterpret_cast<sockaddr*>(&address), &length);
    if (!valid_native(client)) {
        if (error != nullptr) {
            *error = error_text("accept");
        }
        return std::nullopt;
    }
    return TcpSocket(static_cast<std::intptr_t>(client));
}

bool TcpSocket::send_all(const void* data, std::size_t length, std::string* error) const {
    const auto* bytes = static_cast<const char*>(data);
    std::size_t sent = 0;
    while (sent < length) {
        int flags = 0;
#ifdef MSG_NOSIGNAL
        flags = MSG_NOSIGNAL;
#endif
        const auto result = ::send(to_native(handle_), bytes + sent,
                                   static_cast<int>(length - sent), flags);
        if (result <= 0) {
#ifdef _WIN32
            if (WSAGetLastError() == WSAEINTR) {
                continue;
            }
#else
            if (errno == EINTR) {
                continue;
            }
#endif
            if (error != nullptr) {
                *error = error_text("send");
            }
            return false;
        }
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

bool TcpSocket::recv_exact(void* data, std::size_t length, std::string* error) const {
    auto* bytes = static_cast<char*>(data);
    std::size_t received = 0;
    while (received < length) {
        const auto result = ::recv(to_native(handle_), bytes + received,
                                   static_cast<int>(length - received), 0);
        if (result == 0) {
            if (error != nullptr) {
                *error = "connection closed";
            }
            return false;
        }
        if (result < 0) {
#ifdef _WIN32
            if (WSAGetLastError() == WSAEINTR) {
                continue;
            }
#else
            if (errno == EINTR) {
                continue;
            }
#endif
            if (error != nullptr) {
                *error = error_text("recv");
            }
            return false;
        }
        received += static_cast<std::size_t>(result);
    }
    return true;
}

bool TcpSocket::recv_some(void* data, std::size_t max_length, std::size_t& received,
                          std::string* error) const {
    received = 0;
    auto* bytes = static_cast<char*>(data);
    while (true) {
        const auto result = ::recv(to_native(handle_), bytes,
                                   static_cast<int>(max_length), 0);
        if (result == 0) {
            if (error != nullptr) *error = "connection closed";
            return false;
        }
        if (result < 0) {
#ifdef _WIN32
            if (WSAGetLastError() == WSAEINTR) continue;
#else
            if (errno == EINTR) continue;
#endif
            if (error != nullptr) *error = error_text("recv");
            return false;
        }
        received = static_cast<std::size_t>(result);
        return true;
    }
}

std::uint16_t TcpSocket::local_port(std::string* error) const {
    sockaddr_storage address{};
    SocketLength length = static_cast<SocketLength>(sizeof(address));
    if (::getsockname(to_native(handle_), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        if (error != nullptr) {
            *error = error_text("getsockname");
        }
        return 0;
    }
    if (address.ss_family == AF_INET) {
        const auto* v4 = reinterpret_cast<const sockaddr_in*>(&address);
        return ntohs(v4->sin_port);
    }
    return 0;
}

} // namespace mil1553
