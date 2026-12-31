#include "mil1553/sim_bus.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void usage(const char* program) {
    std::cout << "Usage: " << program << " [--bind ADDRESS] [--port PORT]\n"
              << "  --bind ADDRESS   listen address (default 127.0.0.1)\n"
              << "  --port PORT      TCP port (default 55553)\n";
}

} // namespace

int main(int argc, char** argv) {
    std::string bind_address = "127.0.0.1";
    std::uint16_t port = 55553;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            usage(argv[0]);
            return 0;
        }
        if (arg == "--bind" && i + 1 < argc) {
            bind_address = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            const int parsed = std::atoi(argv[++i]);
            if (parsed <= 0 || parsed > 65535) {
                std::cerr << "invalid port\n";
                return 2;
            }
            port = static_cast<std::uint16_t>(parsed);
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            usage(argv[0]);
            return 2;
        }
    }

    mil1553::sim_bus::BusServer server;
    std::string error;
    if (!server.start(bind_address, port, &error)) {
        std::cerr << "failed to start sim_bus: " << error << "\n";
        return 1;
    }
    std::cout << "sim_bus listening on " << bind_address << ":" << server.port() << std::endl;
    server.serve_forever();
    return 0;
}
