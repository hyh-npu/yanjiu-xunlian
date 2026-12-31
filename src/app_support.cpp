#include "mil1553/app_support.hpp"

#include <cerrno>
#include <cstdint>
#include <chrono>
#include <cstdlib>

namespace mil1553::app {

bool set_env(const char* name, const std::string& value) {
    if (name == nullptr) return false;
#ifdef _WIN32
    return _putenv_s(name, value.c_str()) == 0;
#else
    return setenv(name, value.c_str(), 1) == 0;
#endif
}

bool parse_u16(const std::string& text, std::uint16_t& value) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long parsed = std::strtol(text.c_str(), &end, 10);
    if (errno != 0 || end == text.c_str() || *end != '\0' || parsed < 0 || parsed > 65535) {
        return false;
    }
    value = static_cast<std::uint16_t>(parsed);
    return true;
}

double monotonic_seconds() {
    using Clock = std::chrono::steady_clock;
    static const auto start = Clock::now();
    return std::chrono::duration<double>(Clock::now() - start).count();
}

namespace {
unsigned short env_u16(const char* name, unsigned short fallback) {
    const char* value = std::getenv(name);
    if (value == nullptr || *value == '\0') return fallback;
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(value, &end, 10);
    if (end == value || *end != '\0' || parsed > 65535UL) return fallback;
    return static_cast<unsigned short>(parsed);
}
} // namespace

unsigned short device_number() {
    return env_u16("MIL1553_DEVICE_NUM", 0xFFFFU);
}

unsigned short module_number() {
    return env_u16("MIL1553_MODULE_NUM", 0U);
}

} // namespace mil1553::app
