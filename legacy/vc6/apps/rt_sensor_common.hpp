#pragma once

#include "mil1553/app_support.hpp"
#include "mil1553/data.hpp"
#include "mil1553/mch_api.hpp"
#include "mil1553/display.hpp"

#include <cstring>
#include <iostream>
#include <string>

namespace mil1553 {
namespace app {

template <typename DataT>
bool load_rt_sample(int handle, const char* role, double seconds, DataT (*sample)(double)) {
    const DataT data = sample(seconds);
    const Array<Word, DataT::kWordCount> words = data.to_words();
    Array<usint, 32> block;
    block.fill(0);
    for (size_t i = 0; i < words.size(); ++i) {
        block[i] = words[i];
    }
    const int rc = Load_Datablk_MCH(handle, 1, 0, block.data());
    if (rc < 0) {
        std::cerr << "[" << role << "] Load_Datablk failed: " << rc << "\n";
        return false;
    }
#ifdef _WIN32
    show_rt(data);
#endif
    std::cout << "[" << role << "] t=" << seconds << " " << to_string(data) << std::endl;
    return true;
}

template <typename DataT>
int run_rt_sensor_node(int rt_address, const char* role, const std::string& bus_host,
                       U16 bus_port, double rate_hz, DataT (*sample)(double)) {
    if (!set_env("MIL1553_SIM_BUS_HOST", bus_host) ||
        !set_env("MIL1553_SIM_BUS_PORT", toString(bus_port))) {
        std::cerr << "[" << role << "] failed to set sim bus environment\n";
        return 1;
    }

#if defined(MIL1553_USE_VENDOR_MCH)
    const bool require_explicit_mch = true;
#else
    const bool require_explicit_mch = false;
#endif
    U16 device = 0;
    U16 module = 0;
    if (!load_mch_numbers(role, require_explicit_mch, device, module)) {
        return 1;
    }
    const int handle = Init_Module_MCH(device, module);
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

    if (!load_rt_sample<DataT>(handle, role, 0.0, sample)) {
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

    const U64 period_us = static_cast<U64>(1000000.0 / rate_hz);
    U64 next_us = now_us();
    while (true) {
        next_us += period_us;
        const U64 current = now_us();
        if (next_us > current) {
            sleep_ms(static_cast<unsigned long>((next_us - current) / 1000U));
        }
        if (!load_rt_sample<DataT>(handle, role, monotonic_seconds(), sample)) {
            break;
        }
    }

    Stop_Card_MCH(handle);
    Release_Module_MCH(handle);
    return 0;
}

} // namespace app
} // namespace mil1553
