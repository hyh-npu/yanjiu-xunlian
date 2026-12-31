#include "mil1553/app_support.hpp"
#include "mil1553/data.hpp"
#include "mil1553/serial_frame.hpp"
#include "mil1553/serial_port.hpp"
#include "mil1553/sim_bus.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

void print_tui(const mil1553::NavSnapshot& snapshot, unsigned invalid) {
    std::cout << "\x1b[2J\x1b[H";
    std::cout << "================  NAVIGATION MFD  ================\n";
    std::cout << "seq=" << snapshot.sequence << "  t=" << snapshot.timestamp_ms << " ms\n";
    std::cout << "---------------------------------------------------\n";
    if (invalid & 2) {
        std::cout << "INS INVALID - heading and position unavailable\n";
    } else {
        std::cout << "HDG " << snapshot.ins.heading_deg << "  PITCH " << snapshot.ins.pitch_deg
                  << "  ROLL " << snapshot.ins.roll_deg << "\n";
        std::cout << "SPD " << snapshot.ins.speed_kts << " kt  POS " << snapshot.ins.latitude_deg
                  << ", " << snapshot.ins.longitude_deg << "\n";
    }
    std::cout << "---------------------------------------------------\n";
    std::cout << "ADC  " << ((invalid & 1) ? "ADC INVALID" : mil1553::to_string(snapshot.adc)) << "\n";
    std::cout << "INS  " << ((invalid & 2) ? "INS INVALID" : mil1553::to_string(snapshot.ins)) << "\n";
    std::cout << "MC   " << ((invalid & 4) ? "MC INVALID" : mil1553::to_string(snapshot.mc)) << "\n";
    std::cout << "==================================================\n" << std::flush;
}

void print_plain(const mil1553::NavSnapshot& snapshot, unsigned invalid) {
    std::cout << "[MFD] seq=" << snapshot.sequence << " " << ((invalid & 1) ? "ADC INVALID" : mil1553::to_string(snapshot.adc))
              << " | " << ((invalid & 2) ? "INS INVALID" : mil1553::to_string(snapshot.ins)) << " | "
              << ((invalid & 4) ? "MC INVALID" : mil1553::to_string(snapshot.mc)) << std::endl;
}

} // namespace

int main(int argc, char** argv) {
    std::string serial_bind = "127.0.0.1";
    std::uint16_t serial_port = 55554;
    std::string bus_host = "127.0.0.1";
    std::uint16_t bus_port = 55553;
    bool plain = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "MFD node: --serial-bind H --serial-port P --bus-host H --bus-port P [--plain]\n";
            return 0;
        }
        if (arg == "--serial-bind" && i + 1 < argc) {
            serial_bind = argv[++i];
        } else if (arg == "--bus-host" && i + 1 < argc) {
            bus_host = argv[++i];
        } else if (arg == "--bus-port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], bus_port)) {
                std::cerr << "invalid bus port\n";
                return 2;
            }
        } else if (arg == "--serial-port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], serial_port)) {
                std::cerr << "invalid serial port\n";
                return 2;
            }
        } else if (arg == "--plain") {
            plain = true;
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            return 2;
        }
    }

    std::cout << "[MFD] listening for BC serial on TCP " << serial_port << std::endl;
    std::string error;
    auto serial = mil1553::TcpSerialPort::listen_and_accept(serial_bind, serial_port, &error);
    if (!serial) {
        std::cerr << "[MFD] serial listen failed: " << error << "\n";
        return 1;
    }
    std::cout << "[MFD] BC serial connected" << std::endl;

    mil1553::sim_bus::BusClient status_client;
    bool status_connected = false;
    {
        std::string status_error;
        status_connected = status_client.connect_register(
            bus_host, bus_port, mil1553::sim_bus::Role::Node, 0, "MFD", &status_error);
        if (!status_connected) {
            std::cerr << "[MFD] telemetry connection failed: " << status_error << "\n";
        }
    }

    mil1553::FrameParser parser;
    std::vector<std::uint8_t> buffer(4096);
    std::optional<mil1553::NavSnapshot> latest;

    while (true) {
        std::size_t received = 0;
        if (!serial->read_some(buffer.data(), buffer.size(), received, &error)) {
            std::cerr << "[MFD] serial read ended: " << error << "\n";
            break;
        }
        const auto frames = parser.feed(buffer.data(), received);
        for (const auto& frame : frames) {
            unsigned invalid = 0;
            std::vector<std::uint8_t> payload(frame.payload);
            if (frame.type == static_cast<std::uint8_t>(mil1553::FrameType::NavigationDegraded)) {
                if (payload.empty() || !payload.back() || payload.back() > 7) continue;
                invalid = payload.back();
                payload.pop_back();
            } else if (frame.type != static_cast<std::uint8_t>(mil1553::FrameType::Navigation)) {
                continue;
            }
            mil1553::NavSnapshot snapshot;
            if (!mil1553::decode_nav_payload(payload, snapshot)) {
                std::cerr << "[MFD] invalid navigation payload\n";
                continue;
            }
            latest = snapshot;
            if (status_connected) {
                mil1553::sim_bus::NodeStatus status;
                status.source = "MFD";
                status.timestamp_ms = snapshot.timestamp_ms;
                status.text = "RX seq=" + std::to_string(snapshot.sequence);
                std::string status_error;
                if (!status_client.send_status(status, &status_error)) {
                    status_connected = false;
                }
            }
            if (plain) {
                print_plain(snapshot, invalid);
            } else {
                print_tui(snapshot, invalid);
            }
        }
    }
    return 1;
}
