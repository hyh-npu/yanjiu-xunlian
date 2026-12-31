#include "mil1553/words.hpp"

#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace mil1553 {
namespace {

constexpr Word kRtMask = 0xF800;
constexpr Word kTransmitBit = 0x0400;
constexpr Word kSubaddressMask = 0x03E0;
constexpr Word kWordCountMask = 0x001F;

std::string hex16(Word value) {
    std::ostringstream os;
    os << "0x" << std::hex << std::uppercase << std::setw(4) << std::setfill('0') << value;
    return os.str();
}

} // namespace

CommandWord CommandWord::decode(Word raw) {
    CommandWord command;
    command.rt_address = static_cast<std::uint8_t>((raw & kRtMask) >> 11);
    command.transmit = (raw & kTransmitBit) != 0;
    command.subaddress = static_cast<std::uint8_t>((raw & kSubaddressMask) >> 5);
    const std::uint8_t count = static_cast<std::uint8_t>(raw & kWordCountMask);
    command.word_count = (count == 0) ? 32 : count;
    return command;
}

Word CommandWord::encode() const {
    if (!valid()) {
        throw std::invalid_argument("invalid 1553 command word fields");
    }
    const Word count = (word_count == 32) ? 0 : word_count;
    return static_cast<Word>((static_cast<Word>(rt_address) << 11) |
                             (transmit ? kTransmitBit : 0) |
                             (static_cast<Word>(subaddress) << 5) |
                             static_cast<Word>(count));
}

bool CommandWord::valid() const {
    return rt_address <= 31 && subaddress <= 31 && word_count >= 1 && word_count <= 32;
}

std::string CommandWord::to_string() const {
    std::ostringstream os;
    os << "cmd(rt=" << static_cast<int>(rt_address)
       << ",sa=" << static_cast<int>(subaddress)
       << ",dir=" << (transmit ? "RT->BC" : "BC->RT")
       << ",wc=" << static_cast<int>(word_count)
       << ",raw=" << hex16(encode()) << ")";
    return os.str();
}

StatusWord StatusWord::decode(Word raw) {
    StatusWord status;
    status.rt_address = static_cast<std::uint8_t>((raw >> 11) & 0x1F);
    status.message_error = (raw & 0x0400) != 0;
    status.instrumentation = (raw & 0x0200) != 0;
    status.service_request = (raw & 0x0100) != 0;
    status.broadcast_command_received = (raw & 0x0010) != 0;
    status.busy = (raw & 0x0008) != 0;
    status.subsystem_flag = (raw & 0x0004) != 0;
    status.dynamic_bus_control = (raw & 0x0002) != 0;
    status.terminal_flag = (raw & 0x0001) != 0;
    return status;
}

Word StatusWord::encode() const {
    if (!valid()) {
        throw std::invalid_argument("invalid 1553 status word fields");
    }
    Word raw = static_cast<Word>(rt_address) << 11;
    if (message_error) raw |= 0x0400;
    if (instrumentation) raw |= 0x0200;
    if (service_request) raw |= 0x0100;
    if (broadcast_command_received) raw |= 0x0010;
    if (busy) raw |= 0x0008;
    if (subsystem_flag) raw |= 0x0004;
    if (dynamic_bus_control) raw |= 0x0002;
    if (terminal_flag) raw |= 0x0001;
    return raw;
}

bool StatusWord::valid() const {
    return rt_address <= 31;
}

std::string StatusWord::to_string() const {
    std::ostringstream os;
    os << "status(rt=" << static_cast<int>(rt_address)
       << ",me=" << message_error
       << ",ins=" << instrumentation
       << ",srq=" << service_request
       << ",bcr=" << broadcast_command_received
       << ",busy=" << busy
       << ",ssf=" << subsystem_flag
       << ",dbc=" << dynamic_bus_control
       << ",tf=" << terminal_flag
       << ",raw=" << hex16(encode()) << ")";
    return os.str();
}

bool odd_parity_bit(Word word) {
    unsigned ones = 0;
    Word value = word;
    while (value != 0) {
        ones += static_cast<unsigned>(value & 0x1U);
        value = static_cast<Word>(value >> 1);
    }
    return (ones % 2U) == 0U;
}

bool parity_ok(Word word, bool parity_bit) {
    return odd_parity_bit(word) == parity_bit;
}

std::string hex_word(Word word) {
    return hex16(word);
}

} // namespace mil1553
