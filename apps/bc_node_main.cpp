#include "mil1553/app_support.hpp"
#include "mil1553/data.hpp"
#include "mil1553/mch_api.hpp"
#include "mil1553/serial_frame.hpp"
#include "mil1553/serial_port.hpp"
#include "mil1553/sim_bus.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

namespace {

bool read_source(int handle, usint block, usint count, usint* data) {
#ifdef MIL1553_USE_VENDOR_MCH
    const int rc = Read_BC_Datablk_MCH(handle, block, count, data);
#else
    const int rc = Read_Nav_Block_Sim(handle, block, count, data);
#endif
    if (rc >= 0) return true;
    for (usint i = 0; i < count; ++i) data[i] = 0;
    return false;
}


using mil1553::AdcData;
using mil1553::InsData;
using mil1553::McData;
using mil1553::NavSnapshot;
using mil1553::SerialFrame;
using mil1553::SerialPort;
using mil1553::TcpSerialPort;
using mil1553::Word;

std::unique_ptr<SerialPort> connect_serial(const std::string& host, std::uint16_t port,
                                          double timeout_seconds) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                              std::chrono::duration<double>(timeout_seconds));
    std::string error;
    while (std::chrono::steady_clock::now() < deadline) {
        auto port_ptr = TcpSerialPort::connect(host, port, &error);
        if (port_ptr) {
            return port_ptr;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::cerr << "[BC] serial connect failed: " << error << "\n";
    return nullptr;
}

std::array<Word, AdcData::kWordCount> adc_from_bc_block(const std::array<usint, 32>& raw) {
    std::array<Word, AdcData::kWordCount> words{};
    for (std::size_t i = 0; i < words.size(); ++i) words[i] = raw[i];
    return words;
}

std::array<Word, InsData::kWordCount> ins_from_bc_block(const std::array<usint, 32>& raw) {
    std::array<Word, InsData::kWordCount> words{};
    for (std::size_t i = 0; i < words.size(); ++i) words[i] = raw[i];
    return words;
}

std::array<Word, McData::kWordCount> mc_from_bc_block(const std::array<usint, 32>& raw) {
    std::array<Word, McData::kWordCount> words{};
    for (std::size_t i = 0; i < words.size(); ++i) words[i] = raw[i];
    return words;
}

} // namespace

int main(int argc, char** argv) {
    std::string bus_host = "127.0.0.1";
    std::uint16_t bus_port = 55553;
    std::string serial_host = "127.0.0.1";
    std::uint16_t serial_port = 55554;
    int period_ms = 100;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "BC node: --bus-host H --bus-port P --serial-host H --serial-port P "
                         "--period-ms N\n";
            return 0;
        }
        if (arg == "--bus-host" && i + 1 < argc) {
            bus_host = argv[++i];
        } else if (arg == "--bus-port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], bus_port)) {
                std::cerr << "invalid bus port\n";
                return 2;
            }
        } else if (arg == "--serial-host" && i + 1 < argc) {
            serial_host = argv[++i];
        } else if (arg == "--serial-port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], serial_port)) {
                std::cerr << "invalid serial port\n";
                return 2;
            }
        } else if (arg == "--period-ms" && i + 1 < argc) {
            period_ms = std::atoi(argv[++i]);
            if (period_ms < 10 || period_ms > 5000) {
                std::cerr << "invalid period\n";
                return 2;
            }
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            return 2;
        }
    }

    if (!mil1553::app::set_env("MIL1553_SIM_BUS_HOST", bus_host) ||
        !mil1553::app::set_env("MIL1553_SIM_BUS_PORT", std::to_string(bus_port))) {
        std::cerr << "[BC] failed to set sim bus environment\n";
        return 1;
    }

    const int handle = Init_Module_MCH(mil1553::app::device_number(),
                                       mil1553::app::module_number());
    if (handle < 0) {
        std::cerr << "[BC] Init_Module_MCH failed: " << handle << "\n";
        return 1;
    }
    if (Set_Mode_MCH(handle, BC_MODE_MCH) < 0 ||
        Set_Protocol_MCH(handle, MIL_STD_1553B) < 0) {
        std::cerr << "[BC] BC setup failed\n";
        Release_Module_MCH(handle);
        return 1;
    }

    usint adc_command = 0;
    usint ins_command = 0;
    usint mc_command = 0;
    if (Command_Word_MCH(1, TRANSMIT, 1, 10, &adc_command) < 0 ||
        Command_Word_MCH(2, TRANSMIT, 1, 12, &ins_command) < 0 ||
        Command_Word_MCH(3, TRANSMIT, 1, 6, &mc_command) < 0) {
        std::cerr << "[BC] Command_Word_MCH failed\n";
        Release_Module_MCH(handle);
        return 1;
    }

    CMDENTRY entry{};
    entry.control = static_cast<usint>(SENDMSG | CW_BUS_A);
    entry.command1 = adc_command;
    entry.datablk = 0;
    if (Set_BC_Cmd_MCH(handle, 0, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 0 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }
    entry = {};
    entry.control = static_cast<usint>(SENDMSG | CW_BUS_A);
    entry.command1 = ins_command;
    entry.datablk = 1;
    if (Set_BC_Cmd_MCH(handle, 1, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 1 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }
    entry = {};
    entry.control = static_cast<usint>(SENDMSG | CW_BUS_A);
    entry.command1 = mc_command;
    entry.datablk = 2;
    if (Set_BC_Cmd_MCH(handle, 2, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 2 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }
    entry = {};
    entry.control = GOTO_MSG;
    entry.gotocmd = 0;
    if (Set_BC_Cmd_MCH(handle, 3, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 3 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }

    auto serial = connect_serial(serial_host, serial_port, 10.0);
    if (!serial) {
        Release_Module_MCH(handle);
        return 1;
    }
    std::cout << "[BC] connected to MFD serial on " << serial_host << ":" << serial_port
              << std::endl;

    mil1553::sim_bus::BusClient status_client;
    bool status_connected = false;
    {
        std::string status_error;
        status_connected = status_client.connect_register(
            bus_host, bus_port, mil1553::sim_bus::Role::Node, 0, "BC", &status_error);
        if (!status_connected) {
            std::cerr << "[BC] telemetry connection failed: " << status_error << "\n";
        }
    }

    const int run_rc = Run_BC_MCH(handle);
    if (run_rc < 0) {
        std::cerr << "[BC] Run_BC failed: " << run_rc
                  << " (sim_bus may not be running)\n";
        Release_Module_MCH(handle);
        return 1;
    }

    // Give the command stack one polling cycle so the first MFD frame is not zeros.
    std::this_thread::sleep_for(std::chrono::milliseconds(250));

    const auto start = std::chrono::steady_clock::now();
    std::uint32_t sequence = 0;
    std::uint64_t last_log_ms = 0;
    while (true) {
        std::array<usint, 32> adc_raw{};
        std::array<usint, 32> ins_raw{};
        std::array<usint, 32> mc_raw{};
        unsigned invalid = 0;
        if (!read_source(handle, 0, 10, adc_raw.data())) invalid |= 1;
        if (!read_source(handle, 1, 12, ins_raw.data())) invalid |= 2;
        if (!read_source(handle, 2, 6, mc_raw.data())) invalid |= 4;

        NavSnapshot snapshot;
        snapshot.adc = AdcData::from_words(adc_from_bc_block(adc_raw));
        snapshot.ins = InsData::from_words(ins_from_bc_block(ins_raw));
        snapshot.mc = McData::from_words(mc_from_bc_block(mc_raw));
        snapshot.sequence = sequence++;
        snapshot.timestamp_ms = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start)
                .count());

        SerialFrame frame;
        frame.type = static_cast<std::uint8_t>(mil1553::FrameType::Navigation);
        frame.sequence = static_cast<std::uint16_t>(snapshot.sequence & 0xFFFFU);
        frame.payload = mil1553::encode_nav_payload(snapshot);
        if (invalid) {
            frame.type = static_cast<std::uint8_t>(mil1553::FrameType::NavigationDegraded);
            frame.payload.push_back(static_cast<std::uint8_t>(invalid));
        }
        const auto wire = mil1553::encode_serial_frame(frame);
        std::string error;
        if (!serial->write_all(wire.data(), wire.size(), &error)) {
            std::cerr << "[BC] serial write failed: " << error << "\n";
            break;
        }

        if (status_connected) {
            mil1553::sim_bus::NodeStatus status;
            status.source = "BC";
            status.timestamp_ms = snapshot.timestamp_ms;
            status.text = "TX seq=" + std::to_string(snapshot.sequence);
            std::string status_error;
            if (!status_client.send_status(status, &status_error)) {
                status_connected = false;
            }
        }

        const auto now_ms = snapshot.timestamp_ms;
        if (now_ms - last_log_ms >= 1000) {
            last_log_ms = now_ms;
            std::cout << "[BC] seq=" << snapshot.sequence
                      << " invalid_mask=" << invalid
                      << " " << mil1553::to_string(snapshot.mc)
                      << " | " << mil1553::to_string(snapshot.ins) << std::endl;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(period_ms));
    }

    Stop_Card_MCH(handle);
    Release_Module_MCH(handle);
    return 1;
}
