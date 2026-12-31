#include "mil1553/sim_bus.hpp"
#include "mil1553/words.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace {

using mil1553::CommandWord;
using mil1553::StatusWord;
using mil1553::Word;
using mil1553::sim_bus::BusClient;
using mil1553::sim_bus::Role;
using mil1553::sim_bus::TransferRequest;
using mil1553::sim_bus::TransferResponse;

void usage(const char* program) {
    std::cout << "Usage:\n"
              << "  " << program << " --role rt --rt ADDRESS [--host H] [--port P] [--name N]\n"
              << "  " << program << " --role bc [--host H] [--port P] [--count N]\n"
              << "Defaults: host=127.0.0.1 port=55553 count=5\n";
}

bool parse_u16(const char* text, std::uint16_t& value) {
    char* end = nullptr;
    const long parsed = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || parsed < 0 || parsed > 65535) {
        return false;
    }
    value = static_cast<std::uint16_t>(parsed);
    return true;
}

int run_rt(std::uint8_t address, const std::string& host, std::uint16_t port,
           const std::string& name) {
    BusClient client;
    std::string error;
    if (!client.connect_register(host, port, Role::Rt, address, name, &error)) {
        std::cerr << "RT registration failed: " << error << "\n";
        return 1;
    }

    std::atomic<std::uint16_t> sequence{0};
    std::cout << "RT" << static_cast<int>(address) << " registered on " << host << ":" << port
              << std::endl;

    const auto handler = [address, &sequence](const TransferRequest& request) {
        TransferResponse response;
        StatusWord status;
        status.rt_address = address;
        response.status_word = status.encode();

        if (request.transmit) {
            const auto seq = sequence.fetch_add(1);
            response.data.reserve(request.word_count);
            for (std::uint8_t i = 0; i < request.word_count; ++i) {
                response.data.push_back(static_cast<Word>(
                    (static_cast<Word>(address) << 12) | (static_cast<Word>(seq) << 4) | i));
            }
            std::cout << "RT" << static_cast<int>(address) << " tx seq=" << seq
                      << " sa=" << static_cast<int>(request.subaddress)
                      << " wc=" << static_cast<int>(request.word_count) << std::endl;
        } else {
            std::cout << "RT" << static_cast<int>(address) << " rx sa="
                      << static_cast<int>(request.subaddress)
                      << " wc=" << static_cast<int>(request.data.size()) << std::endl;
        }
        return response;
    };

    std::atomic<bool> stop{false};
    if (!client.serve_rt(handler, &stop, &error)) {
        std::cerr << "RT" << static_cast<int>(address) << " ended: " << error << "\n";
        return 1;
    }
    return 0;
}

int run_bc(const std::string& host, std::uint16_t port, int count) {
    BusClient client;
    std::string error;
    if (!client.connect_register(host, port, Role::Bc, 0, "bc-demo", &error)) {
        std::cerr << "BC registration failed: " << error << "\n";
        return 1;
    }

    std::cout << "BC registered on " << host << ":" << port << ", iterations=" << count
              << std::endl;

    const std::uint8_t addresses[] = {1, 2, 3};
    const std::uint8_t word_counts[] = {10, 12, 6};
    for (int iteration = 0; iteration < count; ++iteration) {
        for (std::size_t i = 0; i < 3; ++i) {
            TransferRequest request;
            request.rt_address = addresses[i];
            request.subaddress = 1;
            request.transmit = true;
            request.word_count = word_counts[i];
            CommandWord command;
            command.rt_address = request.rt_address;
            command.transmit = true;
            command.subaddress = request.subaddress;
            command.word_count = request.word_count;
            request.command_word = command.encode();

            TransferResponse response;
            if (!client.transfer(request, response, &error)) {
                std::cerr << "BC transfer RT" << static_cast<int>(request.rt_address)
                          << " failed: " << error << "\n";
                return 1;
            }
            std::cout << "BC rx RT" << static_cast<int>(request.rt_address)
                      << " words=" << response.data.size()
                      << " status=" << mil1553::hex_word(response.status_word);
            if (!response.data.empty()) {
                std::cout << " data0=" << mil1553::hex_word(response.data[0]);
            }
            std::cout << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    std::string role;
    std::string host = "127.0.0.1";
    std::uint16_t port = 55553;
    std::uint16_t rt_address = 0;
    std::string name = "node-demo";
    int count = 5;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            usage(argv[0]);
            return 0;
        }
        if (arg == "--role" && i + 1 < argc) {
            role = argv[++i];
        } else if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            if (!parse_u16(argv[++i], port)) {
                std::cerr << "invalid port\n";
                return 2;
            }
        } else if (arg == "--rt" && i + 1 < argc) {
            if (!parse_u16(argv[++i], rt_address) || rt_address > 30) {
                std::cerr << "invalid RT address\n";
                return 2;
            }
        } else if (arg == "--name" && i + 1 < argc) {
            name = argv[++i];
        } else if (arg == "--count" && i + 1 < argc) {
            count = std::atoi(argv[++i]);
            if (count < 1) {
                std::cerr << "invalid count\n";
                return 2;
            }
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            usage(argv[0]);
            return 2;
        }
    }

    if (role == "rt") {
        if (rt_address == 0) {
            std::cerr << "--rt is required for RT role\n";
            return 2;
        }
        return run_rt(static_cast<std::uint8_t>(rt_address), host, port, name);
    }
    if (role == "bc") {
        return run_bc(host, port, count);
    }

    std::cerr << "--role must be bc or rt\n";
    usage(argv[0]);
    return 2;
}
