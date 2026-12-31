#include "rt_sensor_common.hpp"

#include <math.h>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

mil1553::AdcData sample_adc(double t) {
    mil1553::AdcData data;
    data.alpha_deg = static_cast<float>(0.5 + 3.0 * sin(t * 0.50));
    data.beta_deg = static_cast<float>(1.2 * sin(t * 0.31 + 0.7));
    data.mach = static_cast<float>(0.78 + 0.05 * sin(t * 0.17));
    data.true_airspeed_kts = static_cast<float>(450.0 + 30.0 * sin(t * 0.11));
    data.pressure_altitude_ft = static_cast<float>(30000.0 + 500.0 * sin(t * 0.07));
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
            std::cout << "ADC RT1 node: --bus-host H --bus-port P --rate HZ\n";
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

    return mil1553::app::run_rt_sensor_node<mil1553::AdcData>(1, "ADC", host, port, rate_hz,
                                                              sample_adc);
}
