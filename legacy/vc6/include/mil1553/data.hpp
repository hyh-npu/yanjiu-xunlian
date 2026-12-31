#pragma once

#include "mil1553/words.hpp"

#include "mil1553/compat.hpp"

#include <string>

namespace mil1553 {

// 32-bit IEEE-754 float split into two 16-bit words; high word first.
Array<Word, 2> float_to_words(float value);
float words_to_float(const Array<Word, 2>& words);

struct AdcData {
    enum { kWordCount = 10 };

    float alpha_deg;             // angle of attack
    float beta_deg;              // sideslip
    float mach;
    float true_airspeed_kts;
    float pressure_altitude_ft;

    AdcData()
        : alpha_deg(0.0F), beta_deg(0.0F), mach(0.0F), true_airspeed_kts(0.0F),
          pressure_altitude_ft(0.0F) {}

    Array<Word, kWordCount> to_words() const;
    static AdcData from_words(const Array<Word, kWordCount>& words);
};

struct InsData {
    enum { kWordCount = 12 };

    float pitch_deg;
    float roll_deg;
    float heading_deg;
    float speed_kts;
    float latitude_deg;
    float longitude_deg;

    InsData()
        : pitch_deg(0.0F), roll_deg(0.0F), heading_deg(0.0F), speed_kts(0.0F),
          latitude_deg(0.0F), longitude_deg(0.0F) {}

    Array<Word, kWordCount> to_words() const;
    static InsData from_words(const Array<Word, kWordCount>& words);
};

struct McData {
    enum { kWordCount = 6 };

    U16 waypoint_id;
    U16 flags;
    float distance_nm;
    float bearing_deg;

    McData() : waypoint_id(0), flags(0), distance_nm(0.0F), bearing_deg(0.0F) {}

    Array<Word, kWordCount> to_words() const;
    static McData from_words(const Array<Word, kWordCount>& words);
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
    U32 sequence;
    U64 timestamp_ms;

    NavSnapshot() : sequence(0), timestamp_ms(0) {}
};

} // namespace mil1553
