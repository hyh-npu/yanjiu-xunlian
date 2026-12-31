#include "mil1553/tcp.hpp"

#include <cstring>
#include <cstdlib>
#include <string>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace mil1553 {

#if defined(_WIN32)
typedef SOCKET NativeSocket;
typedef int SocketLength;
static const NativeSocket kInvalidSocket = INVALID_SOCKET;
#else
typedef int NativeSocket;
typedef socklen_t SocketLength;
static const NativeSocket kInvalidSocket = -1;
#endif

namespace {

#if defined(_WIN32)
bool ensure_winsock(std::string* error) {
    static bool initialized = false;
    if (initialized) return true;
    WSADATA data;
    const int rc = WSAStartup(MAKEWORD(1, 1), &data);
    if (rc != 0) {
        if (error != 0) *error = "WSAStartup failed: " + toString(rc);
        return false;
    }
    initialized = true;
    return true;
}

std::string last_socket_error(const char* context) {
    const int code = WSAGetLastError();
    return std::string(context) + " (Winsock error " + toString(code) + ")";
}
#else
bool ensure_winsock(std::string*) { return true; }

std::string last_socket_error(const char* context) {
    return std::string(context) + ": " + strerror(errno);
}
#endif

// Returns 1 when readable, 0 on timeout, -1 on error.
int wait_socket_readable(IntPtr handle, unsigned long timeout_ms, std::string* error) {
    const unsigned long start = now_ms();
    for (;;) {
        fd_set read_set;
        FD_ZERO(&read_set);
        const NativeSocket native = static_cast<NativeSocket>(handle);
#ifndef _WIN32
        if (native < 0 || native >= FD_SETSIZE) {
            if (error) *error = "descriptor outside select range";
            return -1;
        }
#endif
        FD_SET(native, &read_set);
        const unsigned long elapsed = now_ms() - start;
        const unsigned long remaining =
            elapsed >= timeout_ms ? 0UL : (timeout_ms - elapsed);
        timeval timeout;
        timeout.tv_sec = static_cast<long>(remaining / 1000UL);
        timeout.tv_usec = static_cast<long>((remaining % 1000UL) * 1000UL);
#if defined(_WIN32)
        const int rc = ::select(0, &read_set, 0, 0, &timeout);
#else
        const int rc = ::select(static_cast<int>(native) + 1, &read_set, 0, 0, &timeout);
#endif
        if (rc > 0) return 1;
        if (rc == 0) return 0;
#if defined(_WIN32)
        const int code = WSAGetLastError();
        if (code == WSAEINTR && elapsed < timeout_ms) continue;
#else
        if (errno == EINTR && elapsed < timeout_ms) continue;
#endif
        if (error != 0) *error = last_socket_error("select");
        return -1;
    }
}

bool resolve_ipv4(const std::string& text, in_addr& address) {
    if (text.empty()) {
        address.s_addr = INADDR_ANY;
        return true;
    }
    const unsigned long parsed = inet_addr(text.c_str());
    if (parsed != INADDR_NONE) {
        address.s_addr = parsed;
        return true;
    }
    hostent* host = gethostbyname(text.c_str());
    if (host == 0 || host->h_addr_list == 0 || host->h_addr_list[0] == 0) return false;
    memcpy(&address.s_addr, host->h_addr_list[0], sizeof(address.s_addr));
    return true;
}

} // namespace

struct SocketHandle {
    IntPtr handle;
    explicit SocketHandle(IntPtr value) : handle(value) {}
    ~SocketHandle() {
        if (handle != kInvalidSocket) {
#if defined(_WIN32)
            ::closesocket(static_cast<NativeSocket>(handle));
#else
            ::close(static_cast<int>(handle));
#endif
        }
    }
};

TcpSocket::TcpSocket() : handle_() {}

TcpSocket::TcpSocket(const TcpSocket& other) : handle_(other.handle_) {}

TcpSocket& TcpSocket::operator=(const TcpSocket& other) {
    handle_ = other.handle_;
    return *this;
}

TcpSocket::~TcpSocket() {}

bool TcpSocket::valid() const {
    return handle_ && handle_->handle != kInvalidSocket;
}

IntPtr TcpSocket::native_handle() const {
    return (handle_ && handle_->handle != kInvalidSocket) ? handle_->handle : kInvalidSocket;
}

void TcpSocket::close() {
    handle_ = SharedPtr<SocketHandle>();
}

void TcpSocket::shutdown() {
    if (!valid()) return;
#if defined(_WIN32)
    ::shutdown(static_cast<NativeSocket>(handle_->handle), SD_BOTH);
#else
    ::shutdown(static_cast<int>(handle_->handle), SHUT_RDWR);
#endif
}

bool TcpSocket::connect(const std::string& host, U16 port, std::string* error) {
    if (!ensure_winsock(error)) return false;
    in_addr address;
    if (!resolve_ipv4(host, address)) {
        if (error != 0) *error = "cannot resolve host " + host;
        return false;
    }
#if defined(_WIN32)
    const NativeSocket native = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#else
    const NativeSocket native = ::socket(AF_INET, SOCK_STREAM, 0);
#endif
    if (native == kInvalidSocket) {
        if (error != 0) *error = last_socket_error("socket");
        return false;
    }
    sockaddr_in remote;
    memset(&remote, 0, sizeof(remote));
    remote.sin_family = AF_INET;
    remote.sin_port = htons(port);
    remote.sin_addr = address;
    if (::connect(static_cast<NativeSocket>(native), reinterpret_cast<sockaddr*>(&remote),
                  sizeof(remote)) != 0) {
        if (error != 0) *error = last_socket_error("connect");
#if defined(_WIN32)
        ::closesocket(native);
#else
        ::close(native);
#endif
        return false;
    }
    handle_ = SharedPtr<SocketHandle>(new SocketHandle(static_cast<IntPtr>(native)));
    return true;
}

bool TcpSocket::bind_listen(const std::string& address, U16 port, int backlog,
                            std::string* error) {
    if (!ensure_winsock(error)) return false;
    in_addr parsed;
    if (!resolve_ipv4(address, parsed)) {
        if (error != 0) *error = "cannot resolve bind address " + address;
        return false;
    }
#if defined(_WIN32)
    const NativeSocket native = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#else
    const NativeSocket native = ::socket(AF_INET, SOCK_STREAM, 0);
#endif
    if (native == kInvalidSocket) {
        if (error != 0) *error = last_socket_error("socket");
        return false;
    }
    int reuse = 1;
    ::setsockopt(static_cast<NativeSocket>(native), SOL_SOCKET, SO_REUSEADDR,
                 reinterpret_cast<const char*>(&reuse), sizeof(reuse));
    sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    local.sin_addr = parsed;
    if (::bind(static_cast<NativeSocket>(native), reinterpret_cast<sockaddr*>(&local),
               sizeof(local)) != 0) {
        if (error != 0) *error = last_socket_error("bind");
#if defined(_WIN32)
        ::closesocket(native);
#else
        ::close(native);
#endif
        return false;
    }
    if (::listen(static_cast<NativeSocket>(native), backlog) != 0) {
        if (error != 0) *error = last_socket_error("listen");
#if defined(_WIN32)
        ::closesocket(native);
#else
        ::close(native);
#endif
        return false;
    }
    handle_ = SharedPtr<SocketHandle>(new SocketHandle(static_cast<IntPtr>(native)));
    return true;
}

bool TcpSocket::accept(TcpSocket& out, std::string* error) const {
    if (!valid()) {
        if (error != 0) *error = "socket is not listening";
        return false;
    }
    sockaddr_in remote;
    SocketLength length = sizeof(remote);
#if defined(_WIN32)
    const NativeSocket accepted = ::accept(static_cast<NativeSocket>(handle_->handle),
                                     reinterpret_cast<sockaddr*>(&remote), &length);
#else
    const NativeSocket accepted = ::accept(static_cast<int>(handle_->handle),
                                  reinterpret_cast<sockaddr*>(&remote), &length);
#endif
    if (accepted == kInvalidSocket) {
        if (error != 0) *error = last_socket_error("accept");
        return false;
    }
    out.handle_ = SharedPtr<SocketHandle>(new SocketHandle(static_cast<IntPtr>(accepted)));
    return true;
}

bool TcpSocket::accept_timeout(TcpSocket& out, unsigned long timeout_ms, bool& timed_out,
                               std::string* error) const {
    timed_out = false;
    if (!valid()) {
        if (error != 0) *error = "socket is not listening";
        return false;
    }
    const int ready = wait_socket_readable(handle_->handle, timeout_ms, error);
    if (ready < 0) return false;
    if (ready == 0) {
        timed_out = true;
        return true;
    }
    sockaddr_in remote;
    SocketLength length = sizeof(remote);
#if defined(_WIN32)
    const NativeSocket accepted = ::accept(static_cast<NativeSocket>(handle_->handle),
                                     reinterpret_cast<sockaddr*>(&remote), &length);
#else
    const NativeSocket accepted = ::accept(static_cast<int>(handle_->handle),
                                  reinterpret_cast<sockaddr*>(&remote), &length);
#endif
    if (accepted == kInvalidSocket) {
        if (error != 0) *error = last_socket_error("accept");
        return false;
    }
    out.handle_ = SharedPtr<SocketHandle>(new SocketHandle(static_cast<IntPtr>(accepted)));
    return true;
}

bool TcpSocket::send_all(const void* data, size_t length, std::string* error) const {
    if (!valid()) {
        if (error != 0) *error = "socket is closed";
        return false;
    }
#ifdef MSG_NOSIGNAL
    const int send_flags = MSG_NOSIGNAL;
#else
    const int send_flags = 0;
#endif
    const char* bytes = static_cast<const char*>(data);
    size_t sent = 0;
    while (sent < length) {
        const int result = static_cast<int>(
            ::send(static_cast<NativeSocket>(handle_->handle), bytes + sent,
                   static_cast<int>(length - sent), send_flags));
        if (result <= 0) {
            if (error != 0) *error = last_socket_error("send");
            return false;
        }
        sent += static_cast<size_t>(result);
    }
    return true;
}

bool TcpSocket::recv_exact(void* data, size_t length, std::string* error) const {
    if (!valid()) {
        if (error != 0) *error = "socket is closed";
        return false;
    }
    char* bytes = static_cast<char*>(data);
    size_t received = 0;
    while (received < length) {
        const int result = static_cast<int>(
            ::recv(static_cast<NativeSocket>(handle_->handle), bytes + received,
                   static_cast<int>(length - received), 0));
        if (result == 0) {
            if (error != 0) *error = "connection closed";
            return false;
        }
        if (result < 0) {
            if (error != 0) *error = last_socket_error("recv");
            return false;
        }
        received += static_cast<size_t>(result);
    }
    return true;
}

bool TcpSocket::recv_some(void* data, size_t max_length, size_t& received,
                          std::string* error) const {
    received = 0;
    if (!valid()) {
        if (error != 0) *error = "socket is closed";
        return false;
    }
    const int result = static_cast<int>(
        ::recv(static_cast<NativeSocket>(handle_->handle), static_cast<char*>(data),
               static_cast<int>(max_length), 0));
    if (result == 0) {
        if (error != 0) *error = "connection closed";
        return false;
    }
    if (result < 0) {
        if (error != 0) *error = last_socket_error("recv");
        return false;
    }
    received = static_cast<size_t>(result);
    return true;
}

bool TcpSocket::recv_some_timeout(void* data, size_t max_length, size_t& received,
                                  unsigned long timeout_ms, bool& timed_out,
                                  std::string* error) const {
    received = 0;
    timed_out = false;
    if (!valid()) {
        if (error != 0) *error = "socket is closed";
        return false;
    }
    if (max_length == 0) return true;
    const int ready = wait_socket_readable(handle_->handle, timeout_ms, error);
    if (ready < 0) return false;
    if (ready == 0) {
        timed_out = true;
        return true;
    }
    const int result = static_cast<int>(
        ::recv(static_cast<NativeSocket>(handle_->handle), static_cast<char*>(data),
               static_cast<int>(max_length), 0));
    if (result == 0) {
        if (error != 0) *error = "connection closed";
        return false;
    }
    if (result < 0) {
#if defined(_WIN32)
        const int code = WSAGetLastError();
        if (code == WSAEWOULDBLOCK) {
            timed_out = true;
            return true;
        }
#else
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            timed_out = true;
            return true;
        }
#endif
        if (error != 0) *error = last_socket_error("recv");
        return false;
    }
    received = static_cast<size_t>(result);
    return true;
}

U16 TcpSocket::local_port(std::string* error) const {
    if (!valid()) {
        if (error != 0) *error = "socket is closed";
        return 0;
    }
    sockaddr_in address;
    SocketLength length = sizeof(address);
    memset(&address, 0, sizeof(address));
    if (::getsockname(static_cast<NativeSocket>(handle_->handle),
                      reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        if (error != 0) *error = last_socket_error("getsockname");
        return 0;
    }
    return ntohs(address.sin_port);
}

} // namespace mil1553
