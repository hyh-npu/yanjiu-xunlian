#pragma once

#include <cstdint>
#include <string>

namespace mil1553::app {

bool set_env(const char* name, const std::string& value);
bool parse_u16(const std::string& text, std::uint16_t& value);
double monotonic_seconds();

// Simulation default is SIMULATE (0xFFFF). Real builds can set
// MIL1553_DEVICE_NUM / MIL1553_MODULE_NUM to the values from ExcConfig.
unsigned short device_number();
unsigned short module_number();

} // namespace mil1553::app
