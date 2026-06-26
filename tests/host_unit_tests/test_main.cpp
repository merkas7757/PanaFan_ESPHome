// Host unit tests for the panafan component. Compiles the (reviewed) component
// (panafan.cpp) against minimal ESPHome stubs and exercises:
//   - transmit_command() -> decode_data() round-trip for every IR command (validates the
//     rewritten decoder mirrors the encoder exactly; this is the receiver path that was
//     previously a no-op swallowing every signal).
//   - on_receive(): a recognized frame mirrors the command into the queue (ONOFF always,
//     others only while on); an unrecognized frame returns false and enqueues nothing.
//   - decode_data() rejection of malformed frames.
//   - update_state(): the PCF8575 LED -> fan-state decode (speed/oscillation/timer) via a
//     stubbed I2C returning canned LED bytes.
// No ESP device, no network, no PlatformIO.
#include "panafan.h"
#include "test_framework.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace esphome::panafan;
using esphome::remote_base::RemoteReceiveData;
using esphome::remote_base::RemoteTransmitterBase;
using esphome::remote_base::RawTimings;
using esphome::remote_base::TOLERANCE_MODE_PERCENTAGE;

namespace esphome {
uint32_t g_millis = 0;
}

// Test-only subclass re-exposing the protected methods.
struct TestFan : public PanaFan {
  using PanaFan::update_state;
  using PanaFan::decode_data;
  using PanaFan::transmit_command;
  using PanaFan::on_receive;
};

// ---------------------------------------------------------------------------
// TEST 1 — IR round-trip: encode each command, decode it back, recover IR_COMMANDS[cmd]
// ---------------------------------------------------------------------------
static void test_ir_roundtrip_all_commands() {
  g_current_case = "ir_roundtrip_all";
  TestFan fan;
  RemoteTransmitterBase tx;
  fan.set_transmitter(&tx);
  for (uint8_t cmd = 0; cmd < IR_COMMANDS.size(); cmd++) {
    fan.transmit_command(cmd);
    const RawTimings &raw = tx.temp_.get_data();
    RemoteReceiveData data(raw, 55, TOLERANCE_MODE_PERCENTAGE);
    std::vector<uint8_t> bytes;
    CHECK_TRUE(fan.decode_data(data, bytes));
    CHECK_EQ(bytes.size(), (size_t) 3);
    CHECK_EQ(bytes, IR_COMMANDS[cmd]);
    tx.temp_ = {};  // reset between commands
  }
}

// Helper: transmit a command, hand a COPY of the raw to on_receive (so clearing tx.temp_
// afterward doesn't invalidate the input), then report whether the pump re-transmitted a
// frame and, if so, which command it was. The pump drains command_queue immediately, so we
// verify the effect via the re-transmitted frame rather than the (now empty) queue.
static uint8_t on_receive_effect(TestFan &fan, RemoteTransmitterBase &tx, uint8_t cmd) {
  fan.transmit_command(cmd);                       // tx.temp_ <- frame for `cmd`
  RawTimings raw(tx.temp_.get_data());             // copy (on_receive will mutate tx.temp_)
  tx.temp_ = {};                                   // clear so a re-transmit is detectable
  RemoteReceiveData data(raw, 55, TOLERANCE_MODE_PERCENTAGE);
  bool recognized = fan.on_receive(data);
  if (!recognized) return 0xFF;                     // not recognized
  if (tx.temp_.get_data().empty()) return 0xFE;    // recognized but not pumped (ignored)
  // Pumped: decode the re-transmitted frame back to a command id.
  RemoteReceiveData out(tx.temp_.get_data(), 55, TOLERANCE_MODE_PERCENTAGE);
  std::vector<uint8_t> bytes;
  if (!fan.decode_data(out, bytes)) return 0xFD;
  for (uint8_t c = 0; c < IR_COMMANDS.size(); c++) {
    if (bytes == IR_COMMANDS[c]) return c;
  }
  return 0xFD;
}

// ---------------------------------------------------------------------------
// TEST 2 — on_receive(): recognized ON/OFF frame is pumped even while off
// ---------------------------------------------------------------------------
static void test_on_receive_onoff_while_off() {
  g_current_case = "on_receive_onoff_off";
  TestFan fan;
  RemoteTransmitterBase tx;
  fan.set_transmitter(&tx);
  fan.state = false;
  CHECK_EQ(on_receive_effect(fan, tx, PANAFAN_CMD_ONOFF), (int) PANAFAN_CMD_ONOFF);
}

// ---------------------------------------------------------------------------
// TEST 3 — on_receive(): a non-ONOFF command is mirrored only while on
// ---------------------------------------------------------------------------
static void test_on_receive_speed_while_on() {
  g_current_case = "on_receive_speed_on";
  TestFan fan;
  RemoteTransmitterBase tx;
  fan.set_transmitter(&tx);
  fan.state = true;
  CHECK_EQ(on_receive_effect(fan, tx, PANAFAN_CMD_SPEED), (int) PANAFAN_CMD_SPEED);
}

// ---------------------------------------------------------------------------
// TEST 4 — on_receive(): SPEED while off is recognized (consumed) but NOT pumped
// ---------------------------------------------------------------------------
static void test_on_receive_speed_while_off() {
  g_current_case = "on_receive_speed_off";
  TestFan fan;
  RemoteTransmitterBase tx;
  fan.set_transmitter(&tx);
  fan.state = false;
  // 0xFE == recognized but not pumped
  CHECK_EQ(on_receive_effect(fan, tx, PANAFAN_CMD_SPEED), 0xFE);
  CHECK_TRUE(fan.command_queue.empty());
  CHECK_FALSE(fan.processing);
}

// ---------------------------------------------------------------------------
// TEST 5 — on_receive(): a bogus frame is rejected (returns false, nothing enqueued)
//   Previously on_receive() returned true unconditionally, swallowing every IR signal
//   (including unrelated protocols) without acting on it.
// ---------------------------------------------------------------------------
static void test_on_receive_bogus_rejected() {
  g_current_case = "on_receive_bogus";
  TestFan fan;
  RemoteTransmitterBase tx;
  fan.set_transmitter(&tx);
  fan.state = true;
  // A frame that decodes to bytes that match no IR_COMMANDS entry.
  RawTimings raw;
  raw.push_back(PANAFAN_HEADER_MARK); raw.push_back(-PANAFAN_HEADER_SPACE);
  // 3 bytes of 0xFF (LSB-first) -> {0xFF,0xFF,0xFF}, matches no command
  for (int b = 0; b < 3; b++) {
    for (int bit = 0; bit < 8; bit++) {
      raw.push_back(PANAFAN_BIT_MARK); raw.push_back(-PANAFAN_ONE_SPACE);
    }
  }
  raw.push_back(PANAFAN_BIT_MARK); raw.push_back(-PANAFAN_FRAME_END);
  RemoteReceiveData data(raw, 55, TOLERANCE_MODE_PERCENTAGE);
  CHECK_FALSE(fan.on_receive(data));
  CHECK_TRUE(fan.command_queue.empty());
}

// ---------------------------------------------------------------------------
// TEST 6 — decode_data() rejects malformed frames
// ---------------------------------------------------------------------------
static void test_decode_rejects_bad() {
  g_current_case = "decode_rejects_bad";
  TestFan fan;
  std::vector<uint8_t> bytes;
  // wrong header
  RawTimings bad;
  bad.push_back(1000); bad.push_back(-1000);
  for (int i = 0; i < 24; i++) { bad.push_back(PANAFAN_BIT_MARK); bad.push_back(-PANAFAN_ZERO_SPACE); }
  RemoteReceiveData d1(bad, 55, TOLERANCE_MODE_PERCENTAGE);
  CHECK_FALSE(fan.decode_data(d1, bytes));
  // truncated mid-byte
  RawTimings short_raw;
  short_raw.push_back(PANAFAN_HEADER_MARK); short_raw.push_back(-PANAFAN_HEADER_SPACE);
  short_raw.push_back(PANAFAN_BIT_MARK); short_raw.push_back(-PANAFAN_ONE_SPACE);  // 1 bit only
  RemoteReceiveData d2(short_raw, 55, TOLERANCE_MODE_PERCENTAGE);
  CHECK_FALSE(fan.decode_data(d2, bytes));
}

// ---------------------------------------------------------------------------
// TEST 7 — update_state LED decode: single HIGH-speed LED
// ---------------------------------------------------------------------------
static void test_decode_high_only() {
  g_current_case = "decode_high_only";
  TestFan fan;
  PanaFanTimer timer;
  fan.set_fan_timer(&timer);
  fan.set_interval_ms(1);
  esphome::g_millis = 0;
  fan.setup();  // initializes fan_state_ to *_INVALID, as on a real boot
  // data[0] bit2=0 -> HIGH; all other LED bits 1; data[1] bit7=1 -> no swing.
  fan.set_next_read(0xFB, 0xFF);
  esphome::g_millis += 10;
  fan.update_state();
  CHECK_TRUE(fan.state);
  CHECK_EQ(fan.speed, 3);  // HIGH
  CHECK_FALSE(fan.oscillating);
  CHECK_EQ(timer.state(), std::string("---"));  // timer OFF
}

// ---------------------------------------------------------------------------
// TEST 8 — update_state LED decode: MEDIUM + oscillation + timer 1H
// ---------------------------------------------------------------------------
static void test_decode_combined() {
  g_current_case = "decode_combined";
  TestFan fan;
  PanaFanTimer timer;
  fan.set_fan_timer(&timer);
  fan.set_interval_ms(1);
  esphome::g_millis = 0;
  fan.setup();
  // data[0]=0x77: bit3=0 -> MEDIUM, bit7=0 -> timer 1H, others off
  // data[1]=0x7F: bit7=0 -> swing detected (via AC voltage sensor)
  fan.set_next_read(0x77, 0x7F);
  esphome::g_millis += 10;
  fan.update_state();
  CHECK_TRUE(fan.state);
  CHECK_EQ(fan.speed, 2);  // MEDIUM
  CHECK_TRUE(fan.oscillating);
  CHECK_EQ(timer.state(), std::string("1.0h"));  // PANAFAN_TIMER_1H -> index 1
}

// ---------------------------------------------------------------------------
// runner
// ---------------------------------------------------------------------------
int main() {
  test_ir_roundtrip_all_commands();
  test_on_receive_onoff_while_off();
  test_on_receive_speed_while_on();
  test_on_receive_speed_while_off();
  test_on_receive_bogus_rejected();
  test_decode_rejects_bad();
  test_decode_high_only();
  test_decode_combined();
  return report_results();
}