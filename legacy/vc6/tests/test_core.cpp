#include "mil1553/app_support.hpp"
#include "mil1553/compat.hpp"
#include "mil1553/data.hpp"
#include "mil1553/serial_frame.hpp"
#include "mil1553/serial_port.hpp"
#include "mil1553/sim_bus.hpp"
#include "mil1553/words.hpp"

#include <cmath>
#include <iostream>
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

bool close_to(float a, float b) {
    return fabs(a - b) < 1.0e-4F;
}

void test_command_word() {
    using namespace mil1553;

    const CommandWord receive = CommandWord::decode(0x0823);
    CHECK(receive.rt_address == 1);
    CHECK(!receive.transmit);
    CHECK(receive.subaddress == 1);
    CHECK(receive.word_count == 3);
    CHECK(receive.encode() == 0x0823);

    const CommandWord transmit = CommandWord::decode(0x0C23);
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
    const CommandWord decoded = CommandWord::decode(raw);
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
    const StatusWord decoded = StatusWord::decode(raw);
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
    const Array<Word, 2> one = float_to_words(1.0F);
    CHECK(one[0] == 0x3F80);
    CHECK(one[1] == 0x0000);
    CHECK(words_to_float(one) == 1.0F);

    const float value = -12.375F;
    const Array<Word, 2> packed = float_to_words(value);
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
    const Array<Word, AdcData::kWordCount> adc_words = adc.to_words();
    CHECK(adc_words.size() == 10);
    const AdcData adc_round = AdcData::from_words(adc_words);
    CHECK(close_to(adc_round.alpha_deg, adc.alpha_deg));
    CHECK(close_to(adc_round.beta_deg, adc.beta_deg));
    CHECK(close_to(adc_round.mach, adc.mach));
    CHECK(close_to(adc_round.true_airspeed_kts, adc.true_airspeed_kts));
    CHECK(close_to(adc_round.pressure_altitude_ft, adc.pressure_altitude_ft));

    InsData ins;
    ins.pitch_deg = 5.0F;
    ins.roll_deg = -10.0F;
    ins.heading_deg = 270.0F;
    ins.speed_kts = 450.0F;
    ins.latitude_deg = 34.2595F;
    ins.longitude_deg = 108.9545F;
    const Array<Word, InsData::kWordCount> ins_words = ins.to_words();
    CHECK(ins_words.size() == 12);
    const InsData ins_round = InsData::from_words(ins_words);
    CHECK(close_to(ins_round.pitch_deg, ins.pitch_deg));
    CHECK(close_to(ins_round.roll_deg, ins.roll_deg));
    CHECK(close_to(ins_round.heading_deg, ins.heading_deg));
    CHECK(close_to(ins_round.speed_kts, ins.speed_kts));
    CHECK(close_to(ins_round.latitude_deg, ins.latitude_deg));
    CHECK(close_to(ins_round.longitude_deg, ins.longitude_deg));

    McData mc;
    mc.waypoint_id = 24;
    mc.flags = 0x0001;
    mc.distance_nm = 180.0F;
    mc.bearing_deg = 45.0F;
    const Array<Word, McData::kWordCount> mc_words = mc.to_words();
    CHECK(mc_words.size() == 6);
    const McData mc_round = McData::from_words(mc_words);
    CHECK(mc_round.waypoint_id == 24);
    CHECK(mc_round.flags == 1);
    CHECK(close_to(mc_round.distance_nm, mc.distance_nm));
    CHECK(close_to(mc_round.bearing_deg, mc.bearing_deg));
}

void test_mch_number_validation() {
    using mil1553::U16;
    using mil1553::app::parse_device_number;
    using mil1553::app::parse_module_number;

    U16 value = 0;
    CHECK(parse_device_number("0", value) && value == 0);
    CHECK(parse_device_number("12", value) && value == 12);
    CHECK(parse_device_number("65534", value) && value == 65534);
    CHECK(parse_module_number("0", value) && value == 0);
    CHECK(parse_module_number("2", value) && value == 2);
    CHECK(parse_module_number("3", value) && value == 3);
    CHECK(!parse_device_number(0, value));
    CHECK(!parse_module_number(0, value));

    const char* bad_device[] = {"", " ", " 1", "1 ", "-1", "+1", "65535", "65536",
                                "12x", "1.0", "0x10", "1,0"};
    for (size_t i = 0; i < sizeof(bad_device) / sizeof(bad_device[0]); ++i) {
        CHECK(!parse_device_number(bad_device[i], value));
    }
    const char* bad_module[] = {"", " ", " 1", "1 ", "-1", "+1", "4", "10",
                                "65535", "1x", "1.0", "0x1"};
    for (size_t j = 0; j < sizeof(bad_module) / sizeof(bad_module[0]); ++j) {
        CHECK(!parse_module_number(bad_module[j], value));
    }
}

void test_crc() {
    const std::string text = "123456789";
    const mil1553::U16 crc = mil1553::crc16_ccitt_false(
        reinterpret_cast<const mil1553::U8*>(text.data()), text.size());
    CHECK(crc == 0x29B1);
}

void test_serial_frame() {
    using namespace mil1553;

    SerialFrame frame;
    frame.type = 1;
    frame.sequence = 0x1234;
    frame.payload.push_back(0x01);
    frame.payload.push_back(0x02);
    frame.payload.push_back(0x03);
    frame.payload.push_back(0xAA);
    frame.payload.push_back(0x55);
    const std::vector<U8> wire = encode_serial_frame(frame);
    CHECK(wire.size() == 8 + 5 + 2);

    FrameParser parser;
    std::vector<SerialFrame> frames = parser.feed(wire);
    CHECK(frames.size() == 1);
    if (!frames.empty()) {
        CHECK(frames[0].type == frame.type);
        CHECK(frames[0].sequence == frame.sequence);
        CHECK(frames[0].payload == frame.payload);
    }
    CHECK(parser.buffered_bytes() == 0);

    FrameParser fragmented;
    std::vector<SerialFrame> out;
    for (size_t i = 0; i < wire.size(); ++i) {
        const U8 byte = wire[i];
        std::vector<SerialFrame> part = fragmented.feed(&byte, 1);
        out.insert(out.end(), part.begin(), part.end());
    }
    CHECK(out.size() == 1);
    if (!out.empty()) CHECK(out[0].payload == frame.payload);

    SerialFrame second;
    second.sequence = 7;
    second.payload.push_back(0x10);
    second.payload.push_back(0x20);
    const std::vector<U8> second_wire = encode_serial_frame(second);
    std::vector<U8> stream;
    stream.push_back(0x00);
    stream.push_back(0x11);
    stream.push_back(0x22);
    stream.push_back(0x33);
    stream.insert(stream.end(), wire.begin(), wire.end());
    stream.insert(stream.end(), second_wire.begin(), second_wire.end());
    FrameParser concatenated;
    frames = concatenated.feed(stream);
    CHECK(frames.size() == 2);
    if (frames.size() == 2) {
        CHECK(frames[0].sequence == frame.sequence);
        CHECK(frames[1].sequence == 7);
    }

    std::vector<U8> corrupted = wire;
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
    snapshot.timestamp_ms = (static_cast<U64>(0x11223344U) << 32) | 0x55667788U;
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

    const std::vector<U8> payload = encode_nav_payload(snapshot);
    NavSnapshot decoded;
    CHECK(decode_nav_payload(payload, decoded));
    CHECK(decoded.sequence == snapshot.sequence);
    CHECK(decoded.timestamp_ms == snapshot.timestamp_ms);
    CHECK(close_to(decoded.adc.alpha_deg, snapshot.adc.alpha_deg));
    CHECK(close_to(decoded.ins.heading_deg, snapshot.ins.heading_deg));
    CHECK(decoded.mc.waypoint_id == 24);
    CHECK(close_to(decoded.mc.distance_nm, snapshot.mc.distance_nm));
    std::vector<U8> bad;
    bad.push_back(0);
    CHECK(!decode_nav_payload(bad, decoded));
}

void test_bus_payloads() {
    using namespace mil1553;
    using namespace mil1553::sim_bus;

    RegisterRequest register_request;
    register_request.role = kRoleRt;
    register_request.rt_address = 2;
    register_request.name = "ins";
    const std::vector<U8> register_payload = encode_register_payload(register_request);
    RegisterRequest decoded_register;
    CHECK(decode_register_payload(register_payload, decoded_register));
    CHECK(decoded_register.role == kRoleRt);
    CHECK(decoded_register.rt_address == 2);
    CHECK(decoded_register.name == "ins");

    RegisterAck ack;
    ack.status = 0;
    const std::vector<U8> ack_payload = encode_register_ack_payload(ack);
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

    const std::vector<U8> request_payload = encode_transfer_request_payload(request);
    TransferRequest decoded_request;
    CHECK(decode_transfer_request_payload(request_payload, decoded_request));
    CHECK(decoded_request.rt_address == 2);
    CHECK(decoded_request.transmit);
    CHECK(decoded_request.word_count == 6);
    CHECK(decoded_request.data.empty());

    TransferResponse response;
    StatusWord status;
    status.rt_address = 2;
    response.status_word = status.encode();
    response.data.push_back(0x1111);
    response.data.push_back(0x2222);
    response.data.push_back(0x3333);
    const std::vector<U8> response_payload = encode_transfer_response_payload(response);
    TransferResponse decoded_response;
    CHECK(decode_transfer_response_payload(response_payload, decoded_response));
    CHECK(decoded_response.data == response.data);
    CHECK(decoded_response.status_word == response.status_word);

    const std::vector<U8> error_payload = encode_error_payload(7, "timeout");
    U8 code = 0;
    std::string message;
    CHECK(decode_error_payload(error_payload, code, message));
    CHECK(code == 7);
    CHECK(message == "timeout");

    const std::vector<U8> wire = encode_wire_message(kMessagePing, 42, std::vector<U8>());
    CHECK(wire.size() == 14);
    CHECK(wire[0] == 0x31);
    CHECK(wire[1] == 0x35);
    CHECK(wire[2] == 0x35);
    CHECK(wire[3] == 0x33);
}

bool read_for_test(mil1553::SerialPort* port, std::string& out, size_t wanted,
                   unsigned long timeout_ms) {
    char buffer[32];
    out = "";
    const mil1553::U64 start = mil1553::now_us();
    while (out.size() < wanted && mil1553::now_us() - start <
                                     static_cast<mil1553::U64>(timeout_ms) * 1000U) {
        size_t received = 0;
        std::string error;
        if (!port->read_some(buffer, sizeof(buffer), received, &error)) return false;
        if (received != 0) out.append(buffer, received);
    }
    return out.size() >= wanted;
}

void test_tcp_serial_bounded_and_reconnect() {
    using namespace mil1553;
    std::string error;
    TcpSerialPort* server = TcpSerialPort::listen("127.0.0.1", 0, &error);
    CHECK(server != 0);
    if (server == 0) return;
    const U16 port = server->local_port(&error);
    CHECK(port != 0);

    TcpSerialPort* client = TcpSerialPort::connect("127.0.0.1", port, &error);
    CHECK(client != 0);
    if (client == 0) {
        delete server;
        return;
    }

    char buffer[32];
    size_t received = 0;
    U64 start = now_us();
    bool ok = client->read_some(buffer, sizeof(buffer), received, &error);
    CHECK(ok);
    CHECK(received == 0);
    CHECK(now_us() - start < 1000000U);

    start = now_us();
    ok = server->read_some(buffer, sizeof(buffer), received, &error);
    CHECK(ok);
    CHECK(received == 0);
    CHECK(now_us() - start < 1000000U);

    const char first[] = "hello";
    CHECK(client->write_all(first, 5, &error));
    std::string got;
    CHECK(read_for_test(server, got, 5, 2000));
    CHECK(got == "hello");

    delete client;
    TcpSerialPort* restarted = 0;
    start = now_us();
    while (now_us() - start < 2000000U) {
        restarted = TcpSerialPort::connect("127.0.0.1", port, &error);
        if (restarted != 0) break;
        sleep_ms(10);
    }
    CHECK(restarted != 0);
    if (restarted != 0) {
        const char second[] = "again";
        CHECK(restarted->write_all(second, 5, &error));
        CHECK(read_for_test(server, got, 5, 3000));
        CHECK(got == "again");
        delete restarted;
    }
    delete server;
}

} // namespace

int main() {
    test_command_word();
    test_status_word();
    test_parity();
    test_float_pack();
    test_node_data();
    test_mch_number_validation();
    test_crc();
    test_serial_frame();
    test_nav_payload();
    test_bus_payloads();
    test_tcp_serial_bounded_and_reconnect();

    if (failures != 0) {
        std::cerr << failures << " test check(s) failed\n";
        return 1;
    }
    std::cout << "all mil1553 core tests passed\n";
    return 0;
}
