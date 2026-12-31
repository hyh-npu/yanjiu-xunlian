#include "mil1553/serial_frame.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace mil1553 {
namespace {

constexpr size_t kHeaderSize = 8; // magic + version + type + seq + len
constexpr size_t kCrcSize = 2;
constexpr size_t kMinFrameSize = kHeaderSize + kCrcSize;

void append_u16_le(std::vector<U8>& out, U16 value) {
    out.push_back(static_cast<U8>(value & 0xFFU));
    out.push_back(static_cast<U8>((value >> 8) & 0xFFU));
}

void append_u32_le(std::vector<U8>& out, U32 value) {
    for (int shift = 0; shift < 32; shift += 8) {
        out.push_back(static_cast<U8>((value >> shift) & 0xFFU));
    }
}

void append_u64_le(std::vector<U8>& out, U64 value) {
    for (int shift = 0; shift < 64; shift += 8) {
        out.push_back(static_cast<U8>((value >> shift) & 0xFFU));
    }
}

U16 read_u16_le(const U8* data) {
    return static_cast<U16>(static_cast<U16>(data[0]) |
                                      (static_cast<U16>(data[1]) << 8));
}

U32 read_u32_le(const U8* data) {
    U32 value = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<U32>(data[shift / 8]) << shift;
    }
    return value;
}

U64 read_u64_le(const U8* data) {
    U64 value = 0;
    for (int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<U64>(data[shift / 8]) << shift;
    }
    return value;
}

void append_words(std::vector<U8>& out, const Word* words, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        append_u16_le(out, words[i]);
    }
}

void read_words(const U8* data, Word* words, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        words[i] = read_u16_le(data + 2 * i);
    }
}

} // namespace

U16 crc16_ccitt_false(const U8* data, size_t length) {
    U16 crc = 0xFFFFU;
    for (size_t i = 0; i < length; ++i) {
        crc ^= static_cast<U16>(data[i]) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 0x8000U) != 0U) {
                crc = static_cast<U16>((crc << 1) ^ 0x1021U);
            } else {
                crc = static_cast<U16>(crc << 1);
            }
        }
    }
    return crc;
}

std::vector<U8> encode_serial_frame(const SerialFrame& frame) {
    if (frame.payload.size() > kSerialMaxPayload) {
        return std::vector<U8>();
    }

    std::vector<U8> out;
    out.reserve(kMinFrameSize + frame.payload.size());
    out.push_back(static_cast<U8>((kSerialFrameMagic >> 8) & 0xFFU));
    out.push_back(static_cast<U8>(kSerialFrameMagic & 0xFFU));
    out.push_back(frame.version);
    out.push_back(frame.type);
    append_u16_le(out, frame.sequence);
    append_u16_le(out, static_cast<U16>(frame.payload.size()));
    out.insert(out.end(), frame.payload.begin(), frame.payload.end());

    // CRC covers version through the end of payload, excluding magic and CRC.
    const U16 crc = crc16_ccitt_false(&out[0] + 2, out.size() - 2);
    append_u16_le(out, crc);
    return out;
}

std::vector<SerialFrame> FrameParser::feed(const U8* data, size_t length) {
    std::vector<SerialFrame> frames;
    if (data != nullptr && length != 0) {
        buffer_.insert(buffer_.end(), data, data + length);
    }

    while (!buffer_.empty()) {
        // Search for magic and discard garbage before it.
        bool magic_found = false;
        for (size_t i = 0; i + 1 < buffer_.size(); ++i) {
            if (buffer_[i] == 0xA5U && buffer_[i + 1] == 0x5AU) {
                if (i != 0) {
                    buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<ptrdiff_t>(i));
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
            const U16 payload_len = read_u16_le(&buffer_[0] + 6);
            if (payload_len <= kSerialMaxPayload) {
                const size_t total = kHeaderSize + payload_len + kCrcSize;
                if (buffer_.size() < total) {
                    break;
                }
            }
        }

        SerialFrame frame;
        size_t consumed = 0;
        if (try_decode(frame, consumed)) {
            frames.push_back(frame);
            buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<ptrdiff_t>(consumed));
        } else {
            // Drop one byte to resynchronize on the next possible magic.
            buffer_.erase(buffer_.begin());
        }
    }
    return frames;
}

std::vector<SerialFrame> FrameParser::feed(const std::vector<U8>& bytes) {
    return feed(bytes.empty() ? 0 : &bytes[0], bytes.size());
}

void FrameParser::clear() {
    buffer_.clear();
}

bool FrameParser::try_decode(SerialFrame& frame, size_t& consumed) const {
    if (buffer_.size() < kMinFrameSize) {
        return false;
    }
    if (buffer_[0] != 0xA5U || buffer_[1] != 0x5AU) {
        return false;
    }

    const U8 version = buffer_[2];
    const U8 type = buffer_[3];
    const U16 sequence = read_u16_le(&buffer_[0] + 4);
    const U16 payload_len = read_u16_le(&buffer_[0] + 6);
    if (version != 1 || payload_len > kSerialMaxPayload) {
        return false;
    }

    const size_t total = kHeaderSize + payload_len + kCrcSize;
    if (buffer_.size() < total) {
        return false;
    }

    const U16 expected_crc = read_u16_le(&buffer_[0] + kHeaderSize + payload_len);
    const U16 actual_crc = crc16_ccitt_false(&buffer_[0] + 2, kHeaderSize - 2 + payload_len);
    if (expected_crc != actual_crc) {
        return false;
    }

    frame.version = version;
    frame.type = type;
    frame.sequence = sequence;
    frame.payload.assign(buffer_.begin() + kHeaderSize,
                         buffer_.begin() + static_cast<ptrdiff_t>(kHeaderSize + payload_len));
    consumed = total;
    return true;
}

std::vector<U8> encode_nav_payload(const NavSnapshot& snapshot) {
    std::vector<U8> payload;
    payload.reserve(12 + (AdcData::kWordCount + InsData::kWordCount + McData::kWordCount) * 2);
    append_u32_le(payload, snapshot.sequence);
    append_u64_le(payload, snapshot.timestamp_ms);

    const Array<Word, AdcData::kWordCount> adc = snapshot.adc.to_words();
    const Array<Word, InsData::kWordCount> ins = snapshot.ins.to_words();
    const Array<Word, McData::kWordCount> mc = snapshot.mc.to_words();
    append_words(payload, adc.data(), adc.size());
    append_words(payload, ins.data(), ins.size());
    append_words(payload, mc.data(), mc.size());
    return payload;
}

bool decode_nav_payload(const std::vector<U8>& payload, NavSnapshot& snapshot) {
    const size_t expected = 12 + (AdcData::kWordCount + InsData::kWordCount + McData::kWordCount) * 2;
    if (payload.size() != expected) {
        return false;
    }

    snapshot.sequence = read_u32_le(&payload[0]);
    snapshot.timestamp_ms = read_u64_le(&payload[0] + 4);

    Array<Word, AdcData::kWordCount> adc;
    Array<Word, InsData::kWordCount> ins;
    Array<Word, McData::kWordCount> mc;
    const U8* cursor = &payload[0] + 12;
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
