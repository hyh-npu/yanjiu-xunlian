#include "mil1553/serial_frame.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace mil1553 {
namespace {

constexpr std::size_t kHeaderSize = 8; // magic + version + type + seq + len
constexpr std::size_t kCrcSize = 2;
constexpr std::size_t kMinFrameSize = kHeaderSize + kCrcSize;

void append_u16_le(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFU));
}

void append_u32_le(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

void append_u64_le(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

std::uint16_t read_u16_le(const std::uint8_t* data) {
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      (static_cast<std::uint16_t>(data[1]) << 8));
}

std::uint32_t read_u32_le(const std::uint8_t* data) {
    std::uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<std::uint32_t>(data[shift / 8]) << shift;
    }
    return value;
}

std::uint64_t read_u64_le(const std::uint8_t* data) {
    std::uint64_t value = 0;
    for (int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<std::uint64_t>(data[shift / 8]) << shift;
    }
    return value;
}

void append_words(std::vector<std::uint8_t>& out, const Word* words, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        append_u16_le(out, words[i]);
    }
}

void read_words(const std::uint8_t* data, Word* words, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        words[i] = read_u16_le(data + 2 * i);
    }
}

} // namespace

std::uint16_t crc16_ccitt_false(const std::uint8_t* data, std::size_t length) {
    std::uint16_t crc = 0xFFFFU;
    for (std::size_t i = 0; i < length; ++i) {
        crc ^= static_cast<std::uint16_t>(data[i]) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 0x8000U) != 0U) {
                crc = static_cast<std::uint16_t>((crc << 1) ^ 0x1021U);
            } else {
                crc = static_cast<std::uint16_t>(crc << 1);
            }
        }
    }
    return crc;
}

std::vector<std::uint8_t> encode_serial_frame(const SerialFrame& frame) {
    if (frame.payload.size() > kSerialMaxPayload) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(kMinFrameSize + frame.payload.size());
    out.push_back(static_cast<std::uint8_t>((kSerialFrameMagic >> 8) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(kSerialFrameMagic & 0xFFU));
    out.push_back(frame.version);
    out.push_back(frame.type);
    append_u16_le(out, frame.sequence);
    append_u16_le(out, static_cast<std::uint16_t>(frame.payload.size()));
    out.insert(out.end(), frame.payload.begin(), frame.payload.end());

    // CRC covers version through the end of payload, excluding magic and CRC.
    const auto crc = crc16_ccitt_false(out.data() + 2, out.size() - 2);
    append_u16_le(out, crc);
    return out;
}

std::vector<SerialFrame> FrameParser::feed(const std::uint8_t* data, std::size_t length) {
    std::vector<SerialFrame> frames;
    if (data != nullptr && length != 0) {
        buffer_.insert(buffer_.end(), data, data + length);
    }

    while (!buffer_.empty()) {
        // Search for magic and discard garbage before it.
        bool magic_found = false;
        for (std::size_t i = 0; i + 1 < buffer_.size(); ++i) {
            if (buffer_[i] == 0xA5U && buffer_[i + 1] == 0x5AU) {
                if (i != 0) {
                    buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(i));
                }
                magic_found = true;
                break;
            }
        }
        if (!magic_found) {
            // Keep a trailing 0xA5 because it may be the first byte of magic.
            if (!buffer_.empty() && buffer_.back() == 0xA5U) {
                buffer_.erase(buffer_.begin(), buffer_.end() - 1);
            } else {
                buffer_.clear();
            }
            break;
        }

        if (buffer_.size() < kMinFrameSize) {
            break;
        }

        // A valid header whose payload has not arrived yet is not an error.
        // Wait for more bytes instead of treating it as a malformed frame.
        if (buffer_[2] == 1U) {
            const std::uint16_t payload_len = read_u16_le(buffer_.data() + 6);
            if (payload_len <= kSerialMaxPayload) {
                const std::size_t total = kHeaderSize + payload_len + kCrcSize;
                if (buffer_.size() < total) {
                    break;
                }
            }
        }

        SerialFrame frame;
        std::size_t consumed = 0;
        if (try_decode(frame, consumed)) {
            frames.push_back(std::move(frame));
            buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(consumed));
        } else {
            // Drop one byte to resynchronize on the next possible magic.
            buffer_.erase(buffer_.begin());
        }
    }
    return frames;
}

std::vector<SerialFrame> FrameParser::feed(const std::vector<std::uint8_t>& bytes) {
    return feed(bytes.data(), bytes.size());
}

void FrameParser::clear() {
    buffer_.clear();
}

bool FrameParser::try_decode(SerialFrame& frame, std::size_t& consumed) const {
    if (buffer_.size() < kMinFrameSize) {
        return false;
    }
    if (buffer_[0] != 0xA5U || buffer_[1] != 0x5AU) {
        return false;
    }

    const std::uint8_t version = buffer_[2];
    const std::uint8_t type = buffer_[3];
    const std::uint16_t sequence = read_u16_le(buffer_.data() + 4);
    const std::uint16_t payload_len = read_u16_le(buffer_.data() + 6);
    if (version != 1 || payload_len > kSerialMaxPayload) {
        return false;
    }

    const std::size_t total = kHeaderSize + payload_len + kCrcSize;
    if (buffer_.size() < total) {
        return false;
    }

    const std::uint16_t expected_crc = read_u16_le(buffer_.data() + kHeaderSize + payload_len);
    const std::uint16_t actual_crc = crc16_ccitt_false(buffer_.data() + 2, kHeaderSize - 2 + payload_len);
    if (expected_crc != actual_crc) {
        return false;
    }

    frame.version = version;
    frame.type = type;
    frame.sequence = sequence;
    frame.payload.assign(buffer_.begin() + kHeaderSize,
                         buffer_.begin() + static_cast<std::ptrdiff_t>(kHeaderSize + payload_len));
    consumed = total;
    return true;
}

std::vector<std::uint8_t> encode_nav_payload(const NavSnapshot& snapshot) {
    std::vector<std::uint8_t> payload;
    payload.reserve(12 + (AdcData::kWordCount + InsData::kWordCount + McData::kWordCount) * 2);
    append_u32_le(payload, snapshot.sequence);
    append_u64_le(payload, snapshot.timestamp_ms);

    const auto adc = snapshot.adc.to_words();
    const auto ins = snapshot.ins.to_words();
    const auto mc = snapshot.mc.to_words();
    append_words(payload, adc.data(), adc.size());
    append_words(payload, ins.data(), ins.size());
    append_words(payload, mc.data(), mc.size());
    return payload;
}

bool decode_nav_payload(const std::vector<std::uint8_t>& payload, NavSnapshot& snapshot) {
    const std::size_t expected = 12 + (AdcData::kWordCount + InsData::kWordCount + McData::kWordCount) * 2;
    if (payload.size() != expected) {
        return false;
    }

    snapshot.sequence = read_u32_le(payload.data());
    snapshot.timestamp_ms = read_u64_le(payload.data() + 4);

    std::array<Word, AdcData::kWordCount> adc{};
    std::array<Word, InsData::kWordCount> ins{};
    std::array<Word, McData::kWordCount> mc{};
    const std::uint8_t* cursor = payload.data() + 12;
    read_words(cursor, adc.data(), adc.size());
    cursor += adc.size() * 2;
    read_words(cursor, ins.data(), ins.size());
    cursor += ins.size() * 2;
    read_words(cursor, mc.data(), mc.size());

    snapshot.adc = AdcData::from_words(adc);
    snapshot.ins = InsData::from_words(ins);
    snapshot.mc = McData::from_words(mc);
    return true;
}

} // namespace mil1553
