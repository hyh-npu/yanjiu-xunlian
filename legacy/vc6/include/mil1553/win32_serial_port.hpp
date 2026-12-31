#pragma once

#include "mil1553/compat.hpp"
#include "mil1553/serial_port.hpp"

#include <string>

namespace mil1553 {

// Real COM port adapter for the VC6/XP build. It uses 8-N-1, no flow control,
// and a bounded one-byte read so the caller can poll and detect link loss.
class Win32SerialPort : public SerialPort {
public:
    // port_name examples: "COM1", "COM10", "\\.\COM10".
    static Win32SerialPort* open(const std::string& port_name, unsigned long baud,
                                 std::string* error);

    virtual bool write_all(const void* data, size_t length, std::string* error);
    virtual bool read_some(void* data, size_t max_length, size_t& received,
                           std::string* error);
    virtual void close();

private:
    explicit Win32SerialPort(void* handle) : handle_(handle) {}
    void* handle_;
};

} // namespace mil1553
