#include "mil1553/win32_serial_port.hpp"

#if defined(_WIN32)
#include <cstring>
#include <windows.h>
#endif

namespace mil1553 {

#if defined(_WIN32)

namespace {

std::string win32_error_text(const char* context) {
    const DWORD code = GetLastError();
    return std::string(context) + " (Win32 error " + toString(static_cast<unsigned long>(code)) + ")";
}

std::string normalize_port_name(const std::string& port_name) {
    if (port_name.size() >= 4 && port_name.substr(0, 4) == "\\\\.\\") {
        return port_name;
    }
    return "\\\\.\\" + port_name;
}

} // namespace

Win32SerialPort* Win32SerialPort::open(const std::string& port_name, unsigned long baud,
                                       std::string* error) {
    const std::string full_name = normalize_port_name(port_name);
    HANDLE handle = CreateFileA(full_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, 0,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (handle == INVALID_HANDLE_VALUE) {
        if (error != 0) *error = win32_error_text("CreateFile");
        return 0;
    }

    SetupComm(handle, 4096, 4096);

    DCB dcb;
    memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(handle, &dcb)) {
        if (error != 0) *error = win32_error_text("GetCommState");
        CloseHandle(handle);
        return 0;
    }
    dcb.BaudRate = static_cast<DWORD>(baud);
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fAbortOnError = FALSE;
    if (!SetCommState(handle, &dcb)) {
        if (error != 0) *error = win32_error_text("SetCommState");
        CloseHandle(handle);
        return 0;
    }

    COMMTIMEOUTS timeouts;
    memset(&timeouts, 0, sizeof(timeouts));
    // Reads wait at most 50 ms for one byte so callers can poll for link loss.
    timeouts.ReadIntervalTimeout = 50;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 1000;
    if (!SetCommTimeouts(handle, &timeouts)) {
        if (error != 0) *error = win32_error_text("SetCommTimeouts");
        CloseHandle(handle);
        return 0;
    }

    PurgeComm(handle, PURGE_RXCLEAR | PURGE_TXCLEAR);
    return new Win32SerialPort(reinterpret_cast<void*>(handle));
}

bool Win32SerialPort::write_all(const void* data, size_t length, std::string* error) {
    if (handle_ == 0) {
        if (error != 0) *error = "COM port is closed";
        return false;
    }
    const char* bytes = static_cast<const char*>(data);
    size_t written = 0;
    while (written < length) {
        DWORD count = 0;
        const DWORD remaining = static_cast<DWORD>(length - written);
        if (!WriteFile(static_cast<HANDLE>(handle_), bytes + written, remaining, &count, 0)) {
            if (error != 0) *error = win32_error_text("WriteFile");
            return false;
        }
        if (count == 0) {
            if (error != 0) *error = "WriteFile wrote zero bytes";
            return false;
        }
        written += static_cast<size_t>(count);
    }
    return true;
}

bool Win32SerialPort::read_some(void* data, size_t max_length, size_t& received,
                                std::string* error) {
    received = 0;
    if (handle_ == 0) {
        if (error != 0) *error = "COM port is closed";
        return false;
    }
    if (max_length == 0) return true;
    DWORD count = 0;
    // One byte per call: ReadFile would otherwise wait for the full requested
    // count. The serial parser is incremental and handles the small chunks.
    if (!ReadFile(static_cast<HANDLE>(handle_), data, 1, &count, 0)) {
        if (error != 0) *error = win32_error_text("ReadFile");
        return false;
    }
    if (count == 0) {
        if (error != 0) *error = "";
        received = 0;
        return true;
    }
    received = static_cast<size_t>(count);
    if (error != 0) *error = "";
    return true;
}

void Win32SerialPort::close() {
    if (handle_ != 0) {
        CloseHandle(static_cast<HANDLE>(handle_));
        handle_ = 0;
    }
}

#else

Win32SerialPort* Win32SerialPort::open(const std::string&, unsigned long, std::string* error) {
    if (error != 0) *error = "Win32SerialPort is only available on Windows";
    return 0;
}

bool Win32SerialPort::write_all(const void*, size_t, std::string* error) {
    if (error != 0) *error = "Win32SerialPort is only available on Windows";
    return false;
}

bool Win32SerialPort::read_some(void*, size_t, size_t& received, std::string* error) {
    received = 0;
    if (error != 0) *error = "Win32SerialPort is only available on Windows";
    return false;
}

void Win32SerialPort::close() {}

#endif

} // namespace mil1553
