#include "mil1553/data.hpp"

#include <cstring>
#include <iomanip>
#include <sstream>

namespace mil1553 {
namespace {

std::uint32_t float_bits(float value) {
    std::uint32_t bits = 0;
    static_assert(sizeof(bits) == sizeof(value), "float must be 32 bits");
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

float bits_float(std::uint32_t bits) {
    float value = 0.0F;
    static_assert(sizeof(bits) == sizeof(value), "float must be 32 bits");
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

} // namespace

std::string to_string(const AdcData& data) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << "alpha=" << data.alpha_deg
       << " beta=" << data.beta_deg << " mach=" << data.mach
       << " tas=" << data.true_airspeed_kts << " hp=" << data.pressure_altitude_ft;
    return os.str();
}

std::string to_string(const InsData& data) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << "pitch=" << data.pitch_deg
       << " roll=" << data.roll_deg << " hdg=" << data.heading_deg
       << " speed=" << data.speed_kts << " lat=" << data.latitude_deg
       << " lon=" << data.longitude_deg;
    return os.str();
}

std::string to_string(const McData& data) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << "wp=" << data.waypoint_id
       << " flags=" << data.flags << " dist=" << data.distance_nm
       << " brg=" << data.bearing_deg;
    return os.str();
}

std::array<Word, 2> float_to_words(float value) {
    const std::uint32_t bits = float_bits(value);
    return {static_cast<Word>((bits >> 16) & 0xFFFFU), static_cast<Word>(bits & 0xFFFFU)};
}

float words_to_float(const std::array<Word, 2>& words) {
    const std::uint32_t bits = (static_cast<std::uint32_t>(words[0]) << 16) |
                               static_cast<std::uint32_t>(words[1]);
    return bits_float(bits);
}

std::array<Word, AdcData::kWordCount> AdcData::to_words() const {
    std::array<Word, kWordCount> words{};
    const std::array<float, 5> values{alpha_deg, beta_deg, mach, true_airspeed_kts,
                                      pressure_altitude_ft};
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto packed = float_to_words(values[i]);
        words[2 * i] = packed[0];
        words[2 * i + 1] = packed[1];
    }
    return words;
}

AdcData AdcData::from_words(const std::array<Word, AdcData::kWordCount>& words) {
    AdcData data;
    data.alpha_deg = words_to_float({words[0], words[1]});
    data.beta_deg = words_to_float({words[2], words[3]});
    data.mach = words_to_float({words[4], words[5]});
    data.true_airspeed_kts = words_to_float({words[6], words[7]});
    data.pressure_altitude_ft = words_to_float({words[8], words[9]});
    return data;
}

std::array<Word, InsData::kWordCount> InsData::to_words() const {
    std::array<Word, kWordCount> words{};
    const std::array<float, 6> values{pitch_deg, roll_deg, heading_deg, speed_kts,
                                      latitude_deg, longitude_deg};
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto packed = float_to_words(values[i]);
        words[2 * i] = packed[0];
        words[2 * i + 1] = packed[1];
    }
    return words;
}

InsData InsData::from_words(const std::array<Word, InsData::kWordCount>& words) {
    InsData data;
    data.pitch_deg = words_to_float({words[0], words[1]});
    data.roll_deg = words_to_float({words[2], words[3]});
    data.heading_deg = words_to_float({words[4], words[5]});
    data.speed_kts = words_to_float({words[6], words[7]});
    data.latitude_deg = words_to_float({words[8], words[9]});
    data.longitude_deg = words_to_float({words[10], words[11]});
    return data;
}

std::array<Word, McData::kWordCount> McData::to_words() const {
    std::array<Word, kWordCount> words{};
    words[0] = waypoint_id;
    words[1] = flags;
    const auto distance = float_to_words(distance_nm);
    const auto bearing = float_to_words(bearing_deg);
    words[2] = distance[0];
    words[3] = distance[1];
    words[4] = bearing[0];
    words[5] = bearing[1];
    return words;
}

McData McData::from_words(const std::array<Word, McData::kWordCount>& words) {
    McData data;
    data.waypoint_id = words[0];
    data.flags = words[1];
    data.distance_nm = words_to_float({words[2], words[3]});
    data.bearing_deg = words_to_float({words[4], words[5]});
    return data;
}

} // namespace mil1553
