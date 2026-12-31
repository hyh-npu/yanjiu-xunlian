#pragma once

#include "mil1553/data.hpp"

#include <vector>

namespace mil1553 {

const U16 kSerialFrameMagic = 0xA55A;
const size_t kSerialMaxPayload = 1024;

struct SerialFrame {
    U8 version;
    U8 type; // 1 = navigation snapshot
    U16 sequence;
    std::vector<U8> payload;

    SerialFrame() : version(1), type(1), sequence(0) {}
};

enum FrameTypeValue {
    kFrameNavigation = 1,
    kFrameNavigationDegraded = 2, // navigation payload followed by invalid RT bit mask
};

U16 crc16_ccitt_false(const U8* data, size_t length);

// Layout: magic(2) version(1) type(1) sequence(2 LE) length(2 LE) payload crc16(2 LE).
std::vector<U8> encode_serial_frame(const SerialFrame& frame);

class FrameParser {
public:
    // Returns all complete, CRC-correct frames found after feeding bytes.
    // Partial frames stay buffered. Bad magic/version/length/CRC cause resync.
    std::vector<SerialFrame> feed(const U8* data, size_t length);
    std::vector<SerialFrame> feed(const std::vector<U8>& bytes);
    void clear();
    size_t buffered_bytes() const { return buffer_.size(); }

private:
    bool try_decode(SerialFrame& frame, size_t& consumed) const;
    std::vector<U8> buffer_;
};

std::vector<U8> encode_nav_payload(const NavSnapshot& snapshot);
bool decode_nav_payload(const std::vector<U8>& payload, NavSnapshot& snapshot);

} // namespace mil1553
