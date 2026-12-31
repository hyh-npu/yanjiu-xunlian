#pragma once

#include "mil1553/compat.hpp"

#include <string>

namespace mil1553 {

typedef U16 Word;

const size_t kMaxDataWords = 32;

// MIL-STD-1553B command word (sync and parity bits are outside the 16-bit field):
// bits 15..11 RT address, bit 10 T/R, bits 9..5 subaddress/mode, bits 4..0 word count.
struct CommandWord {
    U8 rt_address;
    bool transmit; // false = receive (BC -> RT), true = transmit (RT -> BC)
    U8 subaddress;
    U8 word_count; // 1..32; the 5-bit field stores 0 for 32.

    CommandWord() : rt_address(0), transmit(false), subaddress(0), word_count(1) {}

    static CommandWord decode(Word raw);
    Word encode() const;

    bool valid() const;
    std::string to_string() const;
};

// MIL-STD-1553B status word, 16-bit field.
struct StatusWord {
    U8 rt_address;
    bool message_error;
    bool instrumentation;
    bool service_request;
    bool broadcast_command_received;
    bool busy;
    bool subsystem_flag;
    bool dynamic_bus_control;
    bool terminal_flag;

    StatusWord()
        : rt_address(0),
          message_error(false),
          instrumentation(false),
          service_request(false),
          broadcast_command_received(false),
          busy(false),
          subsystem_flag(false),
          dynamic_bus_control(false),
          terminal_flag(false) {}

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
