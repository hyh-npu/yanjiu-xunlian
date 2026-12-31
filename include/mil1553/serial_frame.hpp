#pragma once

#include "mil1553/data.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mil1553 {

constexpr std::uint16_t kSerialFrameMagic = 0xA55A;
constexpr std::size_t kSerialMaxPayload = 1024;

struct SerialFrame {
    std::uint8_t version = 1;
    std::uint8_t type = 1; // 1 = navigation snapshot
    std::uint16_t sequence = 0;
    std::vector<std::uint8_t> payload;
};

enum class FrameType : std::uint8_t {
    Navigation = 1,
    NavigationDegraded = 2, // navigation payload followed by invalid RT bit mask
};

std::uint16_t crc16_ccitt_false(const std::uint8_t* data, std::size_t length);

// Layout: magic(2) version(1) type(1) sequence(2 LE) length(2 LE) payload crc16(2 LE).
std::vector<std::uint8_t> encode_serial_frame(const SerialFrame& frame);

class FrameParser {
public:
    // Returns all complete, CRC-correct frames found after feeding bytes.
    // Partial frames stay buffered. Bad magic/version/length/CRC cause resync.
    std::vector<SerialFrame> feed(const std::uint8_t* data, std::size_t length);
    std::vector<SerialFrame> feed(const std::vector<std::uint8_t>& bytes);
    void clear();
    std::size_t buffered_bytes() const { return buffer_.size(); }

private:
    bool try_decode(SerialFrame& frame, std::size_t& consumed) const;
    std::vector<std::uint8_t> buffer_;
};

std::vector<std::uint8_t> encode_nav_payload(const NavSnapshot& snapshot);
bool decode_nav_payload(const std::vector<std::uint8_t>& payload, NavSnapshot& snapshot);

} // namespace mil1553
