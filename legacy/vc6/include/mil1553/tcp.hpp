#pragma once

#include "mil1553/compat.hpp"

#include <string>

namespace mil1553 {

struct SocketHandle;

// Minimal blocking TCP wrapper used by sim_bus. Winsock on Windows (VC6, XP)
// and POSIX sockets on the Linux C++98 validation build. The handle is owned
// through a small reference-counted wrapper so TcpSocket copies are safe.
class TcpSocket {
public:
    TcpSocket();
    TcpSocket(const TcpSocket& other);
    TcpSocket& operator=(const TcpSocket& other);
    ~TcpSocket();

    bool valid() const;
    IntPtr native_handle() const;
    void close();
    void shutdown();

    bool connect(const std::string& host, U16 port, std::string* error);
    bool bind_listen(const std::string& address, U16 port, int backlog, std::string* error);
    bool accept(TcpSocket& out, std::string* error) const;
    bool accept_timeout(TcpSocket& out, unsigned long timeout_ms, bool& timed_out,
                        std::string* error) const;

    bool send_all(const void* data, size_t length, std::string* error) const;
    bool recv_exact(void* data, size_t length, std::string* error) const;
    bool recv_some(void* data, size_t max_length, size_t& received,
                   std::string* error) const;
    bool recv_some_timeout(void* data, size_t max_length, size_t& received,
                           unsigned long timeout_ms, bool& timed_out,
                           std::string* error) const;

    U16 local_port(std::string* error) const;

private:
    SharedPtr<SocketHandle> handle_;
};

} // namespace mil1553
