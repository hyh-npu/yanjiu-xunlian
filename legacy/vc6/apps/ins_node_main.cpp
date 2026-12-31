#include "rt_sensor_common.hpp"

#include <math.h>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

mil1553::InsData sample_ins(double t) {
    mil1553::InsData data;
    data.pitch_deg = static_cast<float>(4.0 * sin(t * 0.20));
    data.roll_deg = static_cast<float>(12.0 * sin(t * 0.33));
    data.heading_deg = static_cast<float>(fmod(180.0 + 50.0 * sin(t * 0.13) + 360.0, 360.0));
    data.speed_kts = static_cast<float>(450.0 + 20.0 * sin(t * 0.19));
    data.latitude_deg = static_cast<float>(34.26 + 0.01 * sin(t * 0.05));
    data.longitude_deg = static_cast<float>(108.95 + 0.02 * sin(t * 0.06));
    return data;
}

} // namespace

int main(int argc, char** argv) {
    std::string host = "127.0.0.1";
    mil1553::U16 port = 55553;
    double rate_hz = 20.0;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "INS RT2 node: --bus-host H --bus-port P --rate HZ\n";
            return 0;
        }
        if (arg == "--bus-host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--bus-port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], port)) {
                std::cerr << "invalid bus port\n";
                return 2;
            }
        } else if (arg == "--rate" && i + 1 < argc) {
            rate_hz = atof(argv[++i]);
            if (rate_hz <= 0.0 || rate_hz > 200.0) {
                std::cerr << "invalid rate\n";
                return 2;
            }
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            return 2;
        }
    }

    return mil1553::app::run_rt_sensor_node<mil1553::InsData>(2, "INS", host, port, rate_hz,
                                                              sample_ins);
}
