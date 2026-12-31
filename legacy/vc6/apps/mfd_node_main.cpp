#include "mil1553/display.hpp"
#include "mil1553/app_support.hpp"
#include "mil1553/data.hpp"
#include "mil1553/serial_frame.hpp"
#include "mil1553/serial_port.hpp"
#include "mil1553/win32_serial_port.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

using mil1553::U16;
using mil1553::U32;
using mil1553::U8;

void print_snapshot(const mil1553::NavSnapshot& snapshot, unsigned invalid) {
    std::cout << "[MFD] seq=" << snapshot.sequence << " "
              << ((invalid & 1) ? "ADC INVALID" : mil1553::to_string(snapshot.adc)) << " | "
              << ((invalid & 2) ? "INS INVALID" : mil1553::to_string(snapshot.ins)) << " | "
              << ((invalid & 4) ? "MC INVALID" : mil1553::to_string(snapshot.mc)) << std::endl;
}

} // namespace

int main(int argc, char** argv) {
    std::string serial_mode = "tcp";
    std::string serial_bind = "127.0.0.1";
    U16 serial_port = 55554;
    std::string com_port;
    unsigned long baud = 115200;
    bool plain = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "MFD node: --serial-mode tcp|com --serial-bind H --serial-port P "
                         "--com-port COMx --baud N [--plain]\n";
            return 0;
        }
        if (arg == "--serial-mode" && i + 1 < argc) {
            serial_mode = argv[++i];
        } else if (arg == "--serial-bind" && i + 1 < argc) {
            serial_bind = argv[++i];
        } else if (arg == "--serial-port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], serial_port)) {
                std::cerr << "invalid serial port\n";
                return 2;
            }
        } else if (arg == "--com-port" && i + 1 < argc) {
            com_port = argv[++i];
        } else if (arg == "--baud" && i + 1 < argc) {
            baud = static_cast<unsigned long>(strtoul(argv[++i], 0, 10));
        } else if (arg == "--plain") {
            plain = true;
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

    mil1553::SerialPort* serial = 0;
    std::string error;
    if (serial_mode == "com") {
        serial = mil1553::Win32SerialPort::open(com_port, baud, &error);
        if (serial == 0) {
            std::cerr << "[MFD] COM open failed: " << error << "\n";
            return 1;
        }
        std::cout << "[MFD] opened COM port " << com_port << std::endl;
    } else {
        serial = mil1553::TcpSerialPort::listen(serial_bind, serial_port, &error);
        if (serial == 0) {
            std::cerr << "[MFD] serial listen failed: " << error << "\n";
            return 1;
        }
        std::cout << "[MFD] listening for BC serial on TCP " << serial_port << std::endl;
    }

    (void)plain;
    mil1553::FrameParser parser;
    std::vector<U8> buffer(4096);
    const unsigned long kLinkTimeoutMs = 500UL;
    unsigned long last_valid_ms = mil1553::now_ms();
    bool link_up = true;
    unsigned long stream = serial->stream_id();
    bool have_frame_sequence = false;
    bool have_nav_sequence = false;
    U16 last_frame_sequence = 0;
    U32 last_nav_sequence = 0;

    while (true) {
        size_t received = 0;
        if (!serial->read_some(&buffer[0], buffer.size(), received, &error)) {
            std::cerr << "[MFD] serial read ended: " << error << "\n";
            break;
        }
        if (stream != serial->stream_id()) {
            stream = serial->stream_id();
            parser.clear();
            have_frame_sequence = have_nav_sequence = false;
        }
        const std::vector<mil1553::SerialFrame> frames = parser.feed(&buffer[0], received);
        for (size_t i = 0; i < frames.size(); ++i) {
            const mil1553::SerialFrame& frame = frames[i];
            unsigned invalid = 0;
            std::vector<U8> payload(frame.payload);
            if (frame.type == static_cast<U8>(mil1553::kFrameNavigationDegraded)) {
                if (payload.empty() || !payload.back() || payload.back() > 7) continue;
                invalid = payload.back();
                payload.pop_back();
            } else if (frame.type != static_cast<U8>(mil1553::kFrameNavigation)) {
                continue;
            }
            mil1553::NavSnapshot snapshot;
            if (!mil1553::decode_nav_payload(payload, snapshot)) {
                std::cerr << "[MFD] invalid navigation payload\n";
                continue;
            }
            const bool duplicate =
                (have_frame_sequence && frame.sequence == last_frame_sequence) ||
                (have_nav_sequence && snapshot.sequence == last_nav_sequence);
            if (duplicate) continue;
            {
                have_frame_sequence = true;
                have_nav_sequence = true;
                last_frame_sequence = frame.sequence;
                last_nav_sequence = snapshot.sequence;
                last_valid_ms = mil1553::now_ms();
                if (!link_up) {
                    std::cout << "[MFD] LINK RESTORED" << std::endl;
                    link_up = true;
                }
            }

#ifdef _WIN32
            static mil1553::Panel display("MFD");
            display.write(snapshot, invalid);
#endif
            print_snapshot(snapshot, invalid);
        }
        const unsigned long now_ms = mil1553::now_ms();
        if (link_up && now_ms - last_valid_ms >= kLinkTimeoutMs) {
            std::cout << "[MFD] LINK LOST" << std::endl;
            link_up = false;
        }
    }

    delete serial;
    return 1;
}
