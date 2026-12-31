#include "mil1553/app_support.hpp"
#include "mil1553/data.hpp"
#include "mil1553/sim_bus.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

using mil1553::AdcData;
using mil1553::InsData;
using mil1553::McData;
using mil1553::Word;
using mil1553::sim_bus::BusClient;
using mil1553::sim_bus::MessageType;
using mil1553::sim_bus::NodeStatus;
using mil1553::sim_bus::Role;
using mil1553::sim_bus::TraceEvent;
using mil1553::sim_bus::WireMessage;

using Clock = std::chrono::steady_clock;

std::string data_preview(const std::vector<Word>& data) {
    std::string out;
    const std::size_t count = std::min<std::size_t>(data.size(), 3);
    for (std::size_t i = 0; i < count; ++i) {
        if (i != 0) out += " ";
        out += mil1553::hex_word(data[i]);
    }
    if (data.size() > count) out += " ...";
    return out;
}

template <typename T, std::size_t N>
std::optional<T> decode_trace_data(const TraceEvent& event,
                                   T (*from_words)(const std::array<Word, N>&)) {
    if (event.data.size() != N) return std::nullopt;
    std::array<Word, N> words{};
    for (std::size_t i = 0; i < N; ++i) words[i] = event.data[i];
    return from_words(words);
}

struct Dashboard {
    std::deque<TraceEvent> events;
    std::uint64_t total = 0;
    std::uint64_t success = 0;
    std::uint64_t failed = 0;
    Clock::time_point last_bus{};

    std::optional<AdcData> adc;
    std::optional<InsData> ins;
    std::optional<McData> mc;
    Clock::time_point adc_seen{};
    Clock::time_point ins_seen{};
    Clock::time_point mc_seen{};

    std::string bc_status;
    std::string mfd_status;
    Clock::time_point bc_seen{};
    Clock::time_point mfd_seen{};
};

std::string age_text(Clock::time_point now, Clock::time_point then, bool present) {
    if (!present) return "no data";
    const auto seconds = std::chrono::duration<double>(now - then).count();
    if (seconds > 999.0) return "stale";
    std::ostringstream os;
    os << std::fixed << std::setprecision(1) << seconds << "s";
    return os.str();
}

void render(const Dashboard& state, bool plain) {
    if (plain) return;
    const auto now = Clock::now();
    std::cout << "\x1b[2J\x1b[H";
    std::cout << "================= 1553B SYSTEM DASHBOARD =================\n";
    std::cout << "BUS  transfers=" << state.total << "  ok=" << state.success
              << "  fail=" << state.failed
              << "  last=" << age_text(now, state.last_bus, state.total > 0) << "\n";
    std::cout << "NODES\n";
    std::cout << "  ADC RT1 [" << age_text(now, state.adc_seen, state.adc.has_value()) << "] ";
    if (state.adc) std::cout << mil1553::to_string(*state.adc);
    else std::cout << "--";
    std::cout << "\n";

    std::cout << "  INS RT2 [" << age_text(now, state.ins_seen, state.ins.has_value()) << "] ";
    if (state.ins) std::cout << mil1553::to_string(*state.ins);
    else std::cout << "--";
    std::cout << "\n";

    std::cout << "  MC  RT3 [" << age_text(now, state.mc_seen, state.mc.has_value()) << "] ";
    if (state.mc) std::cout << mil1553::to_string(*state.mc);
    else std::cout << "--";
    std::cout << "\n";

    std::cout << "  BC  [" << age_text(now, state.bc_seen, !state.bc_status.empty()) << "] "
              << (state.bc_status.empty() ? "--" : state.bc_status) << "\n";
    std::cout << "  MFD [" << age_text(now, state.mfd_seen, !state.mfd_status.empty()) << "] "
              << (state.mfd_status.empty() ? "--" : state.mfd_status) << "\n";
    std::cout << "LAST 1553 TRANSFERS (newest at bottom)\n";

    const std::size_t show = std::min<std::size_t>(state.events.size(), 10);
    const std::size_t start = state.events.size() - show;
    for (std::size_t i = start; i < state.events.size(); ++i) {
        const auto& e = state.events[i];
        std::cout << "  #" << e.request_id << " RT" << static_cast<int>(e.rt_address)
                  << " SA" << static_cast<int>(e.subaddress)
                  << " " << (e.transmit ? "RT->BC" : "BC->RT")
                  << " wc=" << static_cast<int>(e.word_count)
                  << " st=" << mil1553::hex_word(e.status_word)
                  << " rtt=" << e.latency_us << "us "
                  << (e.success ? "OK" : "FAIL");
        if (e.success) {
            if (!e.data.empty()) std::cout << " data=" << data_preview(e.data);
        } else if (!e.error.empty()) {
            std::cout << " err=" << e.error;
        }
        std::cout << "\n";
    }
    std::cout << "==========================================================\n" << std::flush;
}

} // namespace

int main(int argc, char** argv) {
    std::string host = "127.0.0.1";
    std::uint16_t port = 55553;
    bool plain = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "System dashboard: --host H --port P [--plain]\n";
            return 0;
        }
        if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            if (!mil1553::app::parse_u16(argv[++i], port)) {
                std::cerr << "invalid port\n";
                return 2;
            }
        } else if (arg == "--plain") {
            plain = true;
        } else {
            std::cerr << "unknown option: " << arg << "\n";
            return 2;
        }
    }

    BusClient client;
    std::string error;
    if (!client.connect_register(host, port, Role::Monitor, 0, "dashboard", &error)) {
        std::cerr << "[DASHBOARD] registration failed: " << error << "\n";
        return 1;
    }
    std::cout << "[DASHBOARD] connected to sim_bus " << host << ":" << port << std::endl;

    Dashboard state;
    auto last_render = Clock::now() - std::chrono::seconds(1);

    while (true) {
        WireMessage message;
        if (!client.read_message(message, &error)) {
            std::cerr << "[DASHBOARD] read ended: " << error << "\n";
            return 1;
        }

        if (message.type == MessageType::Trace) {
            TraceEvent event;
            if (!mil1553::sim_bus::decode_trace_event(message.payload, event)) {
                continue;
            }
            ++state.total;
            if (event.success) {
                ++state.success;
            } else {
                ++state.failed;
            }
            state.last_bus = Clock::now();
            state.events.push_back(event);
            while (state.events.size() > 20) state.events.pop_front();

            if (event.success && event.transmit) {
                if (event.rt_address == 1) {
                    if (auto adc = decode_trace_data<AdcData, AdcData::kWordCount>(
                            event, &AdcData::from_words)) {
                        state.adc = adc;
                        state.adc_seen = Clock::now();
                    }
                } else if (event.rt_address == 2) {
                    if (auto ins = decode_trace_data<InsData, InsData::kWordCount>(
                            event, &InsData::from_words)) {
                        state.ins = ins;
                        state.ins_seen = Clock::now();
                    }
                } else if (event.rt_address == 3) {
                    if (auto mc = decode_trace_data<McData, McData::kWordCount>(
                            event, &McData::from_words)) {
                        state.mc = mc;
                        state.mc_seen = Clock::now();
                    }
                }
            }

            if (plain) {
                std::cout << "xfer=" << event.request_id << " RT"
                          << static_cast<int>(event.rt_address) << " SA"
                          << static_cast<int>(event.subaddress) << " "
                          << (event.transmit ? "RT->BC" : "BC->RT")
                          << " wc=" << static_cast<int>(event.word_count)
                          << " rtt=" << event.latency_us << "us "
                          << (event.success ? "OK" : "FAIL") << std::endl;
            }
        } else if (message.type == MessageType::NodeStatus) {
            NodeStatus status;
            if (!mil1553::sim_bus::decode_node_status(message.payload, status)) {
                continue;
            }
            if (status.source == "BC") {
                state.bc_status = status.text;
                state.bc_seen = Clock::now();
            } else if (status.source == "MFD") {
                state.mfd_status = status.text;
                state.mfd_seen = Clock::now();
            }
            if (plain) {
                std::cout << "[NODE] " << status.source << " " << status.text << std::endl;
            }
        }

        if (!plain) {
            const auto now = Clock::now();
            if (now - last_render >= std::chrono::milliseconds(100)) {
                render(state, plain);
                last_render = now;
            }
        }
    }
    return 0;
}
