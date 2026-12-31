#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace mil1553 {

using Word = std::uint16_t;

constexpr std::size_t kMaxDataWords = 32;

// MIL-STD-1553B command word (sync and parity bits are outside the 16-bit field):
// bits 15..11 RT address, bit 10 T/R, bits 9..5 subaddress/mode, bits 4..0 word count.
struct CommandWord {
    std::uint8_t rt_address = 0;
    bool transmit = false; // false = receive (BC -> RT), true = transmit (RT -> BC)
    std::uint8_t subaddress = 0;
    std::uint8_t word_count = 1; // 1..32; the 5-bit field stores 0 for 32.

    static CommandWord decode(Word raw);
    Word encode() const;

    bool valid() const;
    std::string to_string() const;
};

// MIL-STD-1553B status word, 16-bit field.
struct StatusWord {
    std::uint8_t rt_address = 0;
    bool message_error = false;
    bool instrumentation = false;
    bool service_request = false;
    bool broadcast_command_received = false;
    bool busy = false;
    bool subsystem_flag = false;
    bool dynamic_bus_control = false;
    bool terminal_flag = false;

    static StatusWord decode(Word raw);
    Word encode() const;

    bool valid() const;
    std::string to_string() const;
};

// 1553 words use odd parity: data bits plus the parity bit must contain an odd
// number of ones. This helper returns the parity bit to append.
bool odd_parity_bit(Word word);
bool parity_ok(Word word, bool parity_bit);

std::string hex_word(Word word);

} // namespace mil1553
