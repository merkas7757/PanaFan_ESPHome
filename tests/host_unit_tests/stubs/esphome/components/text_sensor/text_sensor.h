#pragma once
#include <cstdint>
#include <string>
#include "esphome/core/component.h"

namespace esphome {
namespace text_sensor {

class TextSensor : public Component {
 public:
  void publish_state(const std::string &s) { state_ = s; published_++; }
  const std::string &state() const { return state_; }
  int published_count() const { return published_; }
 protected:
  std::string state_{};
  int published_{0};
};

}  // namespace text_sensor
}  // namespace esphome