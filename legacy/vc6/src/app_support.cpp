#include "mil1553/app_support.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace mil1553 {
namespace app {

bool set_env(const char* name, const std::string& value) {
#if defined(_WIN32)
    const std::string assignment = std::string(name) + "=" + value;
    return _putenv(assignment.c_str()) == 0;
#else
    return setenv(name, value.c_str(), 1) == 0;
#endif
}

bool parse_u16(const std::string& text, U16& value) {
    if (text.empty()) return false;
    char* end = 0;
    errno = 0;
    const unsigned long parsed = strtoul(text.c_str(), &end, 10);
    if (errno != 0 || end == text.c_str() || *end != '\0' || parsed > 65535UL) {
        return false;
    }
    value = static_cast<U16>(parsed);
    return true;
}

namespace {
bool parse_decimal_range(const char* text, unsigned long max_value, U16& value) {
    if (text == 0 || *text == '\0') return false;
    unsigned long parsed = 0;
    for (const char* p = text; *p != '\0'; ++p) {
        if (*p < '0' || *p > '9') return false;
        const unsigned long digit = static_cast<unsigned long>(*p - '0');
        if (parsed > max_value / 10UL ||
            (parsed == max_value / 10UL && digit > max_value % 10UL)) {
            return false;
        }
        parsed = parsed * 10UL + digit;
    }
    value = static_cast<U16>(parsed);
    return true;
}
} // namespace

bool parse_device_number(const char* text, U16& value) {
    return parse_decimal_range(text, 65534UL, value);
}

bool parse_module_number(const char* text, U16& value) {
    return parse_decimal_range(text, 3UL, value);
}

double monotonic_seconds() {
#if defined(_MSC_VER) && _MSC_VER < 1300
    return static_cast<double>(static_cast<__int64>(now_us())) / 1000000.0;
#else
    return static_cast<double>(now_us()) / 1000000.0;
#endif
}

namespace {
unsigned short env_u16(const char* name, unsigned short fallback) {
    const char* value = getenv(name);
    if (value == 0 || *value == '\0') return fallback;
    char* end = 0;
    const unsigned long parsed = strtoul(value, &end, 10);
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

bool load_mch_numbers(const char* role, bool require_explicit, U16& device, U16& module) {
    if (!require_explicit) {
        device = device_number();
        module = module_number();
        return true;
    }
    const char* label = (role != 0 && *role != '\0') ? role : "MCH";
    const char* device_text = getenv("MIL1553_DEVICE_NUM");
    const char* module_text = getenv("MIL1553_MODULE_NUM");
    bool ok = true;
    if (device_text == 0) {
        std::cerr << "[" << label << "] MIL1553_DEVICE_NUM is required "
                  << "(decimal 0..65534)\n";
        ok = false;
    } else if (!parse_device_number(device_text, device)) {
        std::cerr << "[" << label << "] invalid MIL1553_DEVICE_NUM: "
                  << "decimal 0..65534 required\n";
        ok = false;
    }
    if (module_text == 0) {
        std::cerr << "[" << label << "] MIL1553_MODULE_NUM is required "
                  << "(decimal 0..3)\n";
        ok = false;
    } else if (!parse_module_number(module_text, module)) {
        std::cerr << "[" << label << "] invalid MIL1553_MODULE_NUM: "
                  << "decimal 0..3 required\n";
        ok = false;
    }
    return ok;
}

} // namespace app
} // namespace mil1553
