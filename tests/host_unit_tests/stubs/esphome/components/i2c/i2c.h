#pragma once
// Host-test stub of esphome::i2c. I2CDevice::read_bytes_raw returns the next queued buffer
// (tests push canned LED-scan bytes); write() records the output. address_ is public so
// dump_config-style logging compiles.
#include <cstdint>
#include <vector>
#include <deque>
#include <array>

namespace esphome {
namespace i2c {

enum ErrorCode {
  ERROR_OK = 0,
  ERROR_INVALID_ARGUMENT,
  ERROR_NOT_CONNECTED,
  ERROR_NOT_FOUND,
  ERROR_I2C_NOT_INITIALIZED,
  ERROR_TIMEOUT,
  ERROR_UNKNOWN,
};

class I2CDevice {
 public:
  I2CDevice() = default;
  uint8_t address_{0x00};

  // Queue a canned 2-byte read result (tests call this before update_state()).
  void set_next_read(uint8_t b0, uint8_t b1) {
    read_queue_.push_back({b0, b1});
  }
  // Component calls read_bytes_raw(data, 2); returns true if a queued read was available.
  bool read_bytes_raw(uint8_t *data, uint8_t len) {
    if (read_queue_.empty()) return false;
    auto &b = read_queue_.front();
    if (len >= 1) data[0] = b[0];
    if (len >= 2) data[1] = b[1];
    read_queue_.pop_front();
    return true;
  }
  ErrorCode write(const uint8_t *data, uint8_t len) {
    last_write_.assign(data, data + len);
    return ERROR_OK;
  }

  std::vector<uint8_t> last_write_;
 protected:
  std::deque<std::array<uint8_t, 2>> read_queue_;
};

}  // namespace i2c
}  // namespace esphome