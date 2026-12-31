#pragma once

#include "mil1553/words.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace mil1553 {

// 32-bit IEEE-754 float split into two 16-bit words; high word first.
std::array<Word, 2> float_to_words(float value);
float words_to_float(const std::array<Word, 2>& words);

struct AdcData {
    static constexpr std::size_t kWordCount = 10;

    float alpha_deg = 0.0F;             // angle of attack
    float beta_deg = 0.0F;              // sideslip
    float mach = 0.0F;
    float true_airspeed_kts = 0.0F;
    float pressure_altitude_ft = 0.0F;

    std::array<Word, kWordCount> to_words() const;
    static AdcData from_words(const std::array<Word, kWordCount>& words);
};

struct InsData {
    static constexpr std::size_t kWordCount = 12;

    float pitch_deg = 0.0F;
    float roll_deg = 0.0F;
    float heading_deg = 0.0F;
    float speed_kts = 0.0F;
    float latitude_deg = 0.0F;
    float longitude_deg = 0.0F;

    std::array<Word, kWordCount> to_words() const;
    static InsData from_words(const std::array<Word, kWordCount>& words);
};

struct McData {
    static constexpr std::size_t kWordCount = 6;

    std::uint16_t waypoint_id = 0;
    std::uint16_t flags = 0;
    float distance_nm = 0.0F;
    float bearing_deg = 0.0F;

    std::array<Word, kWordCount> to_words() const;
    static McData from_words(const std::array<Word, kWordCount>& words);
};

// Data that BC aggregates and sends to the MFD over the serial link.
// The transport/sequence fields are intentionally above the 1553 payload.
std::string to_string(const AdcData& data);
std::string to_string(const InsData& data);
std::string to_string(const McData& data);

struct NavSnapshot {
    AdcData adc;
    InsData ins;
    McData mc;
    std::uint32_t sequence = 0;
    std::uint64_t timestamp_ms = 0;
};

} // namespace mil1553
