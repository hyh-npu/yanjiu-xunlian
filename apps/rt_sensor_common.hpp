#pragma once

#include "mil1553/app_support.hpp"
#include "mil1553/data.hpp"
#include "mil1553/mch_api.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>
#include <thread>

namespace mil1553::app {

template <typename DataT>
int run_rt_sensor_node(int rt_address, const char* role, const std::string& bus_host,
                       std::uint16_t bus_port, double rate_hz,
                       const std::function<DataT(double)>& sample) {
    if (!set_env("MIL1553_SIM_BUS_HOST", bus_host) ||
        !set_env("MIL1553_SIM_BUS_PORT", std::to_string(bus_port))) {
        std::cerr << "[" << role << "] failed to set sim bus environment\n";
        return 1;
    }

    const int handle = Init_Module_MCH(device_number(), module_number());
    if (handle < 0) {
        std::cerr << "[" << role << "] Init_Module_MCH failed: " << handle << "\n";
        return 1;
    }
    if (Set_Mode_MCH(handle, RT_MODE_MCH) < 0 || Set_Protocol_MCH(handle, MIL_STD_1553B) < 0 ||
        Set_RT_Num_MCH(handle, static_cast<short>(rt_address)) < 0) {
        std::cerr << "[" << role << "] RT setup failed\n";
        Release_Module_MCH(handle);
        return 1;
    }
    Set_Status_Clear_MCH(handle, STATIC);

    std::array<usint, 32> block{};
    const auto load = [&](double seconds) {
        const DataT data = sample(seconds);
        const auto words = data.to_words();
        block.fill(0);
        for (std::size_t i = 0; i < words.size(); ++i) {
            block[i] = words[i];
        }
        const int rc = Load_Datablk_MCH(handle, 1, 0, block.data());
        if (rc < 0) {
            std::cerr << "[" << role << "] Load_Datablk failed: " << rc << "\n";
            return false;
        }
        std::cout << "[" << role << "] t=" << seconds << " " << to_string(data) << std::endl;
        return true;
    };

    if (!load(0.0)) {
        Release_Module_MCH(handle);
        return 1;
    }

    const int run_rc = Run_RT_MCH(handle);
    if (run_rc < 0) {
        std::cerr << "[" << role << "] Run_RT failed: " << run_rc
                  << " (sim_bus may not be running)\n";
        Release_Module_MCH(handle);
        return 1;
    }

    const auto period = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::duration<double>(1.0 / rate_hz));
    auto next = std::chrono::steady_clock::now();
    while (true) {
        next += period;
        std::this_thread::sleep_until(next);
        if (!load(monotonic_seconds())) {
            break;
        }
    }

    Stop_Card_MCH(handle);
    Release_Module_MCH(handle);
    return 0;
}

} // namespace mil1553::app
