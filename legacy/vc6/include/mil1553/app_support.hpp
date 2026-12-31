#pragma once

#include "mil1553/compat.hpp"

#include <string>

namespace mil1553 {
namespace app {

bool set_env(const char* name, const std::string& value);
bool parse_u16(const std::string& text, U16& value);
double monotonic_seconds();

// Simulation default is SIMULATE (0xFFFF). Real builds can set
// MIL1553_DEVICE_NUM / MIL1553_MODULE_NUM to the values from ExcConfig.
unsigned short device_number();
unsigned short module_number();

// Strict decimal validators for real/vendor builds: digits only, no sign,
// whitespace or suffix. Device is 0..65534; module is 0..3. A null pointer is
// treated as missing and rejected.
bool parse_device_number(const char* text, U16& value);
bool parse_module_number(const char* text, U16& value);

// Loads MCH device/module numbers. When require_explicit is true (vendor
// builds) both environment variables must be present and strictly valid;
// otherwise the existing simulation defaults are used. Prints an error and
// returns false before Init_Module_MCH when strict validation fails.
bool load_mch_numbers(const char* role, bool require_explicit, U16& device, U16& module);

} // namespace app
} // namespace mil1553
