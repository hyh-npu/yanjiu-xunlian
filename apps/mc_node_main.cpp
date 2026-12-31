#include "rt_sensor_common.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    std::string host = "127.0.0.1";
    std::uint16_t port = 55553;
    double rate_hz = 20.0;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "MC RT3 node: --bus-host H --bus-port P --rate HZ\n";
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
            rate_hz = std::atof(argv[++i]);
            if (rate_hz <= 0.0 || rate_hz > 200.0) {
                std::cerr << "invalid rate\n";
                return 2;
            }
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            return 2;
        }
    }

    const auto sample = [](double t) {
        mil1553::McData data;
        const int index = static_cast<int>(t / 12.0) % 3;
        data.waypoint_id = static_cast<std::uint16_t>(23 + index);
        data.flags = 1;
        data.distance_nm = static_cast<float>(120.0 + 60.0 * std::sin(t * 0.08));
        data.bearing_deg = static_cast<float>(std::fmod(45.0 + 90.0 * std::sin(t * 0.12) + 360.0,
                                                        360.0));
        return data;
    };

    return mil1553::app::run_rt_sensor_node<mil1553::McData>(3, "MC", host, port, rate_hz,
                                                              sample);
}
