#include "mil1553/data.hpp"
#include "mil1553/serial_frame.hpp"
#include "mil1553/sim_bus.hpp"
#include "mil1553/words.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

#define CHECK(condition)                                                                      \
    do {                                                                                      \
        if (!(condition)) {                                                                   \
            std::cerr << __FILE__ << ":" << __LINE__ << " CHECK failed: " #condition "\n";    \
            ++failures;                                                                       \
        }                                                                                     \
    } while (false)

bool near(float a, float b) {
    return std::fabs(a - b) < 1.0e-4F;
}

void test_command_word() {
    using namespace mil1553;

    const auto receive = CommandWord::decode(0x0823);
    CHECK(receive.rt_address == 1);
    CHECK(!receive.transmit);
    CHECK(receive.subaddress == 1);
    CHECK(receive.word_count == 3);
    CHECK(receive.encode() == 0x0823);

    const auto transmit = CommandWord::decode(0x0C23);
    CHECK(transmit.rt_address == 1);
    CHECK(transmit.transmit);
    CHECK(transmit.subaddress == 1);
    CHECK(transmit.word_count == 3);
    CHECK(transmit.encode() == 0x0C23);

    CommandWord thirty_two;
    thirty_two.rt_address = 30;
    thirty_two.transmit = true;
    thirty_two.subaddress = 31;
    thirty_two.word_count = 32;
    const Word raw = thirty_two.encode();
    CHECK((raw & 0x001FU) == 0U);
    const auto decoded = CommandWord::decode(raw);
    CHECK(decoded.rt_address == 30);
    CHECK(decoded.transmit);
    CHECK(decoded.subaddress == 31);
    CHECK(decoded.word_count == 32);

    bool threw = false;
    try {
        CommandWord invalid;
        invalid.word_count = 0;
        (void)invalid.encode();
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

void test_status_word() {
    using namespace mil1553;

    StatusWord status;
    status.rt_address = 3;
    status.message_error = true;
    status.instrumentation = true;
    status.broadcast_command_received = true;
    status.busy = true;
    status.subsystem_flag = true;
    status.dynamic_bus_control = true;
    status.terminal_flag = true;
    const Word raw = status.encode();
    CHECK(raw == 0x1E1F);
    const auto decoded = StatusWord::decode(raw);
    CHECK(decoded.rt_address == 3);
    CHECK(decoded.message_error);
    CHECK(decoded.instrumentation);
    CHECK(!decoded.service_request);
    CHECK(decoded.broadcast_command_received);
    CHECK(decoded.busy);
    CHECK(decoded.subsystem_flag);
    CHECK(decoded.dynamic_bus_control);
    CHECK(decoded.terminal_flag);
    CHECK(decoded.encode() == raw);
}

void test_parity() {
    using namespace mil1553;
    CHECK(odd_parity_bit(0x0000) == true);
    CHECK(parity_ok(0x0000, true));
    CHECK(odd_parity_bit(0x0001) == false);
    CHECK(parity_ok(0x0001, false));
    CHECK(!parity_ok(0x0001, true));
}

void test_float_pack() {
    using namespace mil1553;
    const auto one = float_to_words(1.0F);
    CHECK(one[0] == 0x3F80);
    CHECK(one[1] == 0x0000);
    CHECK(words_to_float(one) == 1.0F);

    const float value = -12.375F;
    const auto packed = float_to_words(value);
    CHECK(words_to_float(packed) == value);
}

void test_node_data() {
    using namespace mil1553;

    AdcData adc;
    adc.alpha_deg = 2.5F;
    adc.beta_deg = -1.25F;
    adc.mach = 0.82F;
    adc.true_airspeed_kts = 480.0F;
    adc.pressure_altitude_ft = 32000.0F;
    const auto adc_words = adc.to_words();
    CHECK(adc_words.size() == 10);
    const auto adc_round = AdcData::from_words(adc_words);
    CHECK(near(adc_round.alpha_deg, adc.alpha_deg));
    CHECK(near(adc_round.beta_deg, adc.beta_deg));
    CHECK(near(adc_round.mach, adc.mach));
    CHECK(near(adc_round.true_airspeed_kts, adc.true_airspeed_kts));
    CHECK(near(adc_round.pressure_altitude_ft, adc.pressure_altitude_ft));

    InsData ins;
    ins.pitch_deg = 5.0F;
    ins.roll_deg = -10.0F;
    ins.heading_deg = 270.0F;
    ins.speed_kts = 450.0F;
    ins.latitude_deg = 34.2595F;
    ins.longitude_deg = 108.9545F;
    const auto ins_words = ins.to_words();
    CHECK(ins_words.size() == 12);
    const auto ins_round = InsData::from_words(ins_words);
    CHECK(near(ins_round.pitch_deg, ins.pitch_deg));
    CHECK(near(ins_round.roll_deg, ins.roll_deg));
    CHECK(near(ins_round.heading_deg, ins.heading_deg));
    CHECK(near(ins_round.speed_kts, ins.speed_kts));
    CHECK(near(ins_round.latitude_deg, ins.latitude_deg));
    CHECK(near(ins_round.longitude_deg, ins.longitude_deg));

    McData mc;
    mc.waypoint_id = 24;
    mc.flags = 0x0001;
    mc.distance_nm = 180.0F;
    mc.bearing_deg = 45.0F;
    const auto mc_words = mc.to_words();
    CHECK(mc_words.size() == 6);
    const auto mc_round = McData::from_words(mc_words);
    CHECK(mc_round.waypoint_id == 24);
    CHECK(mc_round.flags == 1);
    CHECK(near(mc_round.distance_nm, mc.distance_nm));
    CHECK(near(mc_round.bearing_deg, mc.bearing_deg));
}

void test_crc() {
    const std::string text = "123456789";
    const auto crc = mil1553::crc16_ccitt_false(
        reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
    CHECK(crc == 0x29B1);
}

void test_serial_frame() {
    using namespace mil1553;

    SerialFrame frame;
    frame.type = 1;
    frame.sequence = 0x1234;
    frame.payload = {0x01, 0x02, 0x03, 0xAA, 0x55};
    const auto wire = encode_serial_frame(frame);
    CHECK(wire.size() == 8 + 5 + 2);

    FrameParser parser;
    auto frames = parser.feed(wire);
    CHECK(frames.size() == 1);
    if (!frames.empty()) {
        CHECK(frames[0].type == frame.type);
        CHECK(frames[0].sequence == frame.sequence);
        CHECK(frames[0].payload == frame.payload);
    }
    CHECK(parser.buffered_bytes() == 0);

    // Feed a frame one byte at a time.
    FrameParser fragmented;
    std::vector<SerialFrame> out;
    for (std::uint8_t byte : wire) {
        auto part = fragmented.feed(&byte, 1);
        out.insert(out.end(), part.begin(), part.end());
    }
    CHECK(out.size() == 1);
    if (!out.empty()) CHECK(out[0].payload == frame.payload);

    // Garbage followed by two frames.
    SerialFrame second;
    second.sequence = 7;
    second.payload = {0x10, 0x20};
    const auto second_wire = encode_serial_frame(second);
    std::vector<std::uint8_t> stream{0x00, 0x11, 0x22, 0x33};
    stream.insert(stream.end(), wire.begin(), wire.end());
    stream.insert(stream.end(), second_wire.begin(), second_wire.end());
    FrameParser concatenated;
    frames = concatenated.feed(stream);
    CHECK(frames.size() == 2);
    if (frames.size() == 2) {
        CHECK(frames[0].sequence == frame.sequence);
        CHECK(frames[1].sequence == 7);
    }

    // Corrupt the CRC of the first frame; the following frame must still be found.
    auto corrupted = wire;
    corrupted.back() ^= 0xFFU;
    corrupted.insert(corrupted.end(), second_wire.begin(), second_wire.end());
    FrameParser resync;
    frames = resync.feed(corrupted);
    CHECK(frames.size() == 1);
    if (!frames.empty()) CHECK(frames[0].sequence == 7);
}

void test_nav_payload() {
    using namespace mil1553;

    NavSnapshot snapshot;
    snapshot.sequence = 0x01020304;
    snapshot.timestamp_ms = 0x1122334455667788ULL;
    snapshot.adc.alpha_deg = 1.5F;
    snapshot.adc.beta_deg = 0.5F;
    snapshot.adc.mach = 0.8F;
    snapshot.adc.true_airspeed_kts = 450.0F;
    snapshot.adc.pressure_altitude_ft = 31000.0F;
    snapshot.ins.pitch_deg = 2.0F;
    snapshot.ins.roll_deg = -3.0F;
    snapshot.ins.heading_deg = 123.0F;
    snapshot.ins.speed_kts = 440.0F;
    snapshot.ins.latitude_deg = 34.0F;
    snapshot.ins.longitude_deg = 108.0F;
    snapshot.mc.waypoint_id = 24;
    snapshot.mc.flags = 1;
    snapshot.mc.distance_nm = 180.0F;
    snapshot.mc.bearing_deg = 45.0F;

    const auto payload = encode_nav_payload(snapshot);
    NavSnapshot decoded;
    CHECK(decode_nav_payload(payload, decoded));
    CHECK(decoded.sequence == snapshot.sequence);
    CHECK(decoded.timestamp_ms == snapshot.timestamp_ms);
    CHECK(near(decoded.adc.alpha_deg, snapshot.adc.alpha_deg));
    CHECK(near(decoded.ins.heading_deg, snapshot.ins.heading_deg));
    CHECK(decoded.mc.waypoint_id == 24);
    CHECK(near(decoded.mc.distance_nm, snapshot.mc.distance_nm));
    CHECK(!decode_nav_payload({0x00}, decoded));
}

void test_bus_payloads() {
    using namespace mil1553;
    using namespace mil1553::sim_bus;

    RegisterRequest register_request{Role::Rt, 2, "ins"};
    const auto register_payload = encode_register_payload(register_request);
    RegisterRequest decoded_register;
    CHECK(decode_register_payload(register_payload, decoded_register));
    CHECK(decoded_register.role == Role::Rt);
    CHECK(decoded_register.rt_address == 2);
    CHECK(decoded_register.name == "ins");

    RegisterAck ack{0, ""};
    const auto ack_payload = encode_register_ack_payload(ack);
    RegisterAck decoded_ack;
    CHECK(decode_register_ack_payload(ack_payload, decoded_ack));
    CHECK(decoded_ack.status == 0);

    TransferRequest request;
    request.rt_address = 2;
    request.subaddress = 1;
    request.transmit = true;
    request.word_count = 6;
    CommandWord command;
    command.rt_address = 2;
    command.transmit = true;
    command.subaddress = 1;
    command.word_count = 6;
    request.command_word = command.encode();

    const auto request_payload = encode_transfer_request_payload(request);
    TransferRequest decoded_request;
    CHECK(decode_transfer_request_payload(request_payload, decoded_request));
    CHECK(decoded_request.rt_address == 2);
    CHECK(decoded_request.transmit);
    CHECK(decoded_request.word_count == 6);
    CHECK(decoded_request.data.empty());

    TransferResponse response;
    response.status_word = StatusWord{2, false, false, false, false, false, false, false, false}.encode();
    response.data = {0x1111, 0x2222, 0x3333};
    const auto response_payload = encode_transfer_response_payload(response);
    TransferResponse decoded_response;
    CHECK(decode_transfer_response_payload(response_payload, decoded_response));
    CHECK(decoded_response.data == response.data);
    CHECK(decoded_response.status_word == response.status_word);

    const auto error_payload = encode_error_payload(7, "timeout");
    std::uint8_t code = 0;
    std::string message;
    CHECK(decode_error_payload(error_payload, code, message));
    CHECK(code == 7);
    CHECK(message == "timeout");

    const auto wire = encode_wire_message(MessageType::Ping, 42, {});
    CHECK(wire.size() == 14);
    CHECK(wire[0] == 0x31);
    CHECK(wire[1] == 0x35);
    CHECK(wire[2] == 0x35);
    CHECK(wire[3] == 0x33);
}

void test_trace_codec() {
    using namespace mil1553;
    using namespace mil1553::sim_bus;

    TraceEvent trace;
    trace.request_id = 42;
    trace.rt_address = 2;
    trace.subaddress = 1;
    trace.transmit = true;
    trace.word_count = 3;
    trace.command_word = 0x1C23;
    trace.status_word = 0x1000;
    trace.success = true;
    trace.latency_us = 1234;
    trace.data = {0xAAAA, 0xBBBB, 0xCCCC};

    const auto payload = encode_trace_event(trace);
    TraceEvent decoded;
    CHECK(decode_trace_event(payload, decoded));
    CHECK(decoded.request_id == 42);
    CHECK(decoded.rt_address == 2);
    CHECK(decoded.transmit);
    CHECK(decoded.word_count == 3);
    CHECK(decoded.status_word == 0x1000);
    CHECK(decoded.success);
    CHECK(decoded.latency_us == 1234);
    CHECK(decoded.data == trace.data);
    CHECK(decode_trace_event({0x00}, decoded) == false);

    const auto wire = encode_wire_message(MessageType::Ping, 42, {});
    CHECK(wire.size() == 14);
    CHECK(wire[0] == 0x31);
    CHECK(wire[1] == 0x35);
    CHECK(wire[2] == 0x35);
    CHECK(wire[3] == 0x33);
}

} // namespace

int main() {
    test_command_word();
    test_status_word();
    test_parity();
    test_float_pack();
    test_node_data();
    test_crc();
    test_serial_frame();
    test_nav_payload();
    test_bus_payloads();
    test_trace_codec();

    if (failures != 0) {
        std::cerr << failures << " test check(s) failed\n";
        return 1;
    }
    std::cout << "all mil1553 core tests passed\n";
    return 0;
}
