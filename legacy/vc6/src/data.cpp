#include "mil1553/data.hpp"

#include <cstring>
#include <iomanip>
#include <sstream>

namespace mil1553 {
namespace {

U32 float_bits(float value) {
    U32 bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

float bits_float(U32 bits) {
    float value = 0.0F;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

Array<Word, 2> pack_float(float value) {
    const U32 bits = float_bits(value);
    Array<Word, 2> packed;
    packed[0] = static_cast<Word>((bits >> 16) & 0xFFFFU);
    packed[1] = static_cast<Word>(bits & 0xFFFFU);
    return packed;
}

float unpack_float(const Array<Word, 2>& words) {
    const U32 bits = (static_cast<U32>(words[0]) << 16) | static_cast<U32>(words[1]);
    return bits_float(bits);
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

Array<Word, 2> float_to_words(float value) {
    return pack_float(value);
}

float words_to_float(const Array<Word, 2>& words) {
    return unpack_float(words);
}

Array<Word, AdcData::kWordCount> AdcData::to_words() const {
    Array<Word, kWordCount> words;
    const float values[5] = {alpha_deg, beta_deg, mach, true_airspeed_kts,
                             pressure_altitude_ft};
    for (size_t i = 0; i < 5; ++i) {
        const Array<Word, 2> packed = pack_float(values[i]);
        words[2 * i] = packed[0];
        words[2 * i + 1] = packed[1];
    }
    return words;
}

AdcData AdcData::from_words(const Array<Word, AdcData::kWordCount>& words) {
    AdcData data;
    Array<Word, 2> pair;
    pair[0] = words[0]; pair[1] = words[1]; data.alpha_deg = unpack_float(pair);
    pair[0] = words[2]; pair[1] = words[3]; data.beta_deg = unpack_float(pair);
    pair[0] = words[4]; pair[1] = words[5]; data.mach = unpack_float(pair);
    pair[0] = words[6]; pair[1] = words[7]; data.true_airspeed_kts = unpack_float(pair);
    pair[0] = words[8]; pair[1] = words[9]; data.pressure_altitude_ft = unpack_float(pair);
    return data;
}

Array<Word, InsData::kWordCount> InsData::to_words() const {
    Array<Word, kWordCount> words;
    const float values[6] = {pitch_deg, roll_deg, heading_deg, speed_kts, latitude_deg,
                             longitude_deg};
    for (size_t i = 0; i < 6; ++i) {
        const Array<Word, 2> packed = pack_float(values[i]);
        words[2 * i] = packed[0];
        words[2 * i + 1] = packed[1];
    }
    return words;
}

InsData InsData::from_words(const Array<Word, InsData::kWordCount>& words) {
    InsData data;
    Array<Word, 2> pair;
    pair[0] = words[0]; pair[1] = words[1]; data.pitch_deg = unpack_float(pair);
    pair[0] = words[2]; pair[1] = words[3]; data.roll_deg = unpack_float(pair);
    pair[0] = words[4]; pair[1] = words[5]; data.heading_deg = unpack_float(pair);
    pair[0] = words[6]; pair[1] = words[7]; data.speed_kts = unpack_float(pair);
    pair[0] = words[8]; pair[1] = words[9]; data.latitude_deg = unpack_float(pair);
    pair[0] = words[10]; pair[1] = words[11]; data.longitude_deg = unpack_float(pair);
    return data;
}

Array<Word, McData::kWordCount> McData::to_words() const {
    Array<Word, kWordCount> words;
    words[0] = waypoint_id;
    words[1] = flags;
    const Array<Word, 2> distance = pack_float(distance_nm);
    const Array<Word, 2> bearing = pack_float(bearing_deg);
    words[2] = distance[0];
    words[3] = distance[1];
    words[4] = bearing[0];
    words[5] = bearing[1];
    return words;
}

McData McData::from_words(const Array<Word, McData::kWordCount>& words) {
    McData data;
    data.waypoint_id = words[0];
    data.flags = words[1];
    Array<Word, 2> pair;
    pair[0] = words[2]; pair[1] = words[3]; data.distance_nm = unpack_float(pair);
    pair[0] = words[4]; pair[1] = words[5]; data.bearing_deg = unpack_float(pair);
    return data;
}

} // namespace mil1553
