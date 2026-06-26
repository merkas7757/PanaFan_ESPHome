#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <utility>
#include "esphome/core/helpers.h"  // millis()

namespace esphome {

// Minimal Component stub. set_timeout records the callback instead of scheduling it on a
// loop, so tests can inspect/trigger them. call_setup/call_loop invoke the overrides.
class Component {
 public:
  Component() = default;
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}
  virtual void call_setup() { this->setup(); }
  virtual void call_loop() { this->loop(); }
  uint32_t get_component_state() const { return 0; }
  void set_component_state(uint32_t) {}

  // Record timeouts keyed by name (ESPHome's real set_timeout cancels a same-named pending
  // timeout before adding the new one; this stub mirrors that so process_command()'s
  // "button_on"/"button_off" reuse behaves the same).
  struct PendingTimeout {
    std::string name;
    uint32_t delay;
    std::function<void()> fn;
  };
  std::vector<PendingTimeout> timeouts_;

  void set_timeout(const std::string &name, uint32_t delay, std::function<void()> fn) {
    for (auto &t : timeouts_) {
      if (t.name == name) { t.delay = delay; t.fn = std::move(fn); return; }
    }
    timeouts_.push_back({name, delay, std::move(fn)});
  }
  void cancel_timeout(const std::string &name) {
    timeouts_.erase(std::remove_if(timeouts_.begin(), timeouts_.end(),
                                   [&](const PendingTimeout &t) { return t.name == name; }),
                   timeouts_.end());
  }
  // Fire the named pending timeout once and remove it (tests call this to step the pump).
  bool fire_timeout(const std::string &name) {
    for (auto it = timeouts_.begin(); it != timeouts_.end(); ++it) {
      if (it->name == name) {
        auto fn = std::move(it->fn);
        timeouts_.erase(it);
        fn();
        return true;
      }
    }
    return false;
  }
};

}  // namespace esphome