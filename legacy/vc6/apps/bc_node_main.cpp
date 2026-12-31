#include "mil1553/app_support.hpp"
#include "mil1553/data.hpp"
#include "mil1553/mch_api.hpp"
#include "mil1553/display.hpp"
#include "mil1553/serial_frame.hpp"
#include "mil1553/serial_port.hpp"
#include "mil1553/win32_serial_port.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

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
using mil1553::Array;
using mil1553::InsData;
using mil1553::McData;
using mil1553::NavSnapshot;
using mil1553::SerialFrame;
using mil1553::SerialPort;
using mil1553::U16;
using mil1553::U32;
using mil1553::U64;
using mil1553::U8;
using mil1553::Word;

SerialPort* connect_serial(const std::string& mode, const std::string& host, U16 port,
                           const std::string& com_port, unsigned long baud,
                           double timeout_seconds) {
    const U64 deadline = mil1553::now_us() +
                         static_cast<U64>(timeout_seconds * 1000000.0);
    std::string error;
    while (mil1553::now_us() < deadline) {
        SerialPort* serial = 0;
        if (mode == "com") {
            serial = mil1553::Win32SerialPort::open(com_port, baud, &error);
        } else {
            serial = mil1553::TcpSerialPort::connect(host, port, &error);
        }
        if (serial != 0) {
            return serial;
        }
        mil1553::sleep_ms(100);
    }
    std::cerr << "[BC] serial connect failed: " << error << "\n";
    return 0;
}

Array<Word, AdcData::kWordCount> adc_from_bc_block(const Array<usint, 32>& raw) {
    Array<Word, AdcData::kWordCount> words;
    for (size_t i = 0; i < words.size(); ++i) words[i] = raw[i];
    return words;
}

Array<Word, InsData::kWordCount> ins_from_bc_block(const Array<usint, 32>& raw) {
    Array<Word, InsData::kWordCount> words;
    for (size_t i = 0; i < words.size(); ++i) words[i] = raw[i];
    return words;
}

Array<Word, McData::kWordCount> mc_from_bc_block(const Array<usint, 32>& raw) {
    Array<Word, McData::kWordCount> words;
    for (size_t i = 0; i < words.size(); ++i) words[i] = raw[i];
    return words;
}

} // namespace

int main(int argc, char** argv) {
    std::string bus_host = "127.0.0.1";
    U16 bus_port = 55553;
    std::string serial_mode = "tcp";
    std::string serial_host = "127.0.0.1";
    U16 serial_port = 55554;
    std::string com_port;
    unsigned long baud = 115200;
    int period_ms = 100;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "BC node: --bus-host H --bus-port P --serial-mode tcp|com "
                         "--serial-host H --serial-port P --com-port COMx --baud N "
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
        } else if (arg == "--serial-mode" && i + 1 < argc) {
            serial_mode = argv[++i];
        } else if (arg == "--serial-host" && i + 1 < argc) {
            serial_host = argv[++i];
        } else if (arg == "--serial-port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], serial_port)) {
                std::cerr << "invalid serial port\n";
                return 2;
            }
        } else if (arg == "--com-port" && i + 1 < argc) {
            com_port = argv[++i];
        } else if (arg == "--baud" && i + 1 < argc) {
            baud = static_cast<unsigned long>(strtoul(argv[++i], 0, 10));
        } else if (arg == "--period-ms" && i + 1 < argc) {
            period_ms = atoi(argv[++i]);
            if (period_ms < 10 || period_ms > 5000) {
                std::cerr << "invalid period\n";
                return 2;
            }
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            return 2;
        }
    }
    if (serial_mode != "tcp" && serial_mode != "com") {
        std::cerr << "invalid serial mode\n";
        return 2;
    }
    if (serial_mode == "com" && com_port.empty()) {
        std::cerr << "--com-port is required in com mode\n";
        return 2;
    }

    if (!mil1553::app::set_env("MIL1553_SIM_BUS_HOST", bus_host) ||
        !mil1553::app::set_env("MIL1553_SIM_BUS_PORT", mil1553::toString(bus_port))) {
        std::cerr << "[BC] failed to set sim bus environment\n";
        return 1;
    }

#if defined(MIL1553_USE_VENDOR_MCH)
    const bool require_explicit_mch = true;
#else
    const bool require_explicit_mch = false;
#endif
    U16 device = 0;
    U16 module = 0;
    if (!mil1553::app::load_mch_numbers("BC", require_explicit_mch, device, module)) {
        return 2;
    }
    const int handle = Init_Module_MCH(device, module);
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

    CMDENTRY entry;
    memset(&entry, 0, sizeof(entry));
    entry.control = static_cast<usint>(SENDMSG | CW_BUS_A);
    entry.command1 = adc_command;
    entry.datablk = 0;
    if (Set_BC_Cmd_MCH(handle, 0, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 0 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }
    memset(&entry, 0, sizeof(entry));
    entry.control = static_cast<usint>(SENDMSG | CW_BUS_A);
    entry.command1 = ins_command;
    entry.datablk = 1;
    if (Set_BC_Cmd_MCH(handle, 1, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 1 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }
    memset(&entry, 0, sizeof(entry));
    entry.control = static_cast<usint>(SENDMSG | CW_BUS_A);
    entry.command1 = mc_command;
    entry.datablk = 2;
    if (Set_BC_Cmd_MCH(handle, 2, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 2 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }
    memset(&entry, 0, sizeof(entry));
    entry.control = GOTO_MSG;
    entry.gotocmd = 0;
    if (Set_BC_Cmd_MCH(handle, 3, &entry) < 0) {
        std::cerr << "[BC] Set_BC_Cmd 3 failed\n";
        Release_Module_MCH(handle);
        return 1;
    }

    SerialPort* serial = connect_serial(serial_mode, serial_host, serial_port, com_port, baud,
                                        10.0);
    if (serial == 0) {
        Release_Module_MCH(handle);
        return 1;
    }
    std::cout << "[BC] connected to MFD serial (" << serial_mode << ")";
    if (serial_mode == "com") std::cout << " " << com_port;
    else std::cout << " " << serial_host << ":" << serial_port;
    std::cout << std::endl;

    const int run_rc = Run_BC_MCH(handle);
    if (run_rc < 0) {
        std::cerr << "[BC] Run_BC failed: " << run_rc
                  << " (sim_bus may not be running)\n";
        delete serial;
        Release_Module_MCH(handle);
        return 1;
    }

    // Give the command stack one polling cycle so the first MFD frame is not zeros.
    mil1553::sleep_ms(250);

    const U64 start_us = mil1553::now_us();
    U32 sequence = 0;
    U64 last_log_ms = 0;
    while (true) {
        Array<usint, 32> adc_raw;
        Array<usint, 32> ins_raw;
        Array<usint, 32> mc_raw;
        unsigned invalid = 0;
        if (!read_source(handle, 0, 10, adc_raw.data())) invalid |= 1;
        if (!read_source(handle, 1, 12, ins_raw.data())) invalid |= 2;
        if (!read_source(handle, 2, 6, mc_raw.data())) invalid |= 4;

        NavSnapshot snapshot;
        snapshot.adc = AdcData::from_words(adc_from_bc_block(adc_raw));
        snapshot.ins = InsData::from_words(ins_from_bc_block(ins_raw));
        snapshot.mc = McData::from_words(mc_from_bc_block(mc_raw));
        snapshot.sequence = sequence++;
        snapshot.timestamp_ms = (mil1553::now_us() - start_us) / 1000U;

        SerialFrame frame;
        frame.type = static_cast<U8>(mil1553::kFrameNavigation);
        frame.sequence = static_cast<U16>(snapshot.sequence & 0xFFFFU);
        frame.payload = mil1553::encode_nav_payload(snapshot);
        if (invalid) {
            frame.type = static_cast<U8>(mil1553::kFrameNavigationDegraded);
            frame.payload.push_back(static_cast<U8>(invalid));
        }
        const std::vector<U8> wire = mil1553::encode_serial_frame(frame);
        std::string error;
        if (!serial->write_all(&wire[0], wire.size(), &error)) {
            std::cerr << "[BC] serial write failed: " << error << "\n";
            if (serial_mode != "tcp") break;
            delete serial;
            serial = connect_serial(serial_mode, serial_host, serial_port, com_port, baud, 10.0);
            if (serial == 0) break;
            // Never replay a snapshot held while the display was disconnected.
            continue;
        }

#ifdef _WIN32
        static mil1553::Panel display("BC");
        display.write(snapshot, invalid);
#endif
        const U64 now_ms = snapshot.timestamp_ms;
        if (now_ms - last_log_ms >= 1000) {
            last_log_ms = now_ms;
            std::cout << "[BC] seq=" << snapshot.sequence
                      << " invalid_mask=" << invalid
                      << " " << mil1553::to_string(snapshot.mc)
                      << " | " << mil1553::to_string(snapshot.ins) << std::endl;
        }

        mil1553::sleep_ms(static_cast<unsigned long>(period_ms));
    }

    delete serial;
    Stop_Card_MCH(handle);
    Release_Module_MCH(handle);
    return 1;
}
