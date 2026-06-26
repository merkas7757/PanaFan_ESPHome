#pragma once
// Host-test stub of esphome::fan. Provides the exact API surface the ba8206 component
// references (Fan fields, FanCall getters, FanTraits, restore_state_, preset-mode helpers).
// It is NOT a faithful reimplementation — only enough to compile ba8206.cpp and drive
// update_state()/control() from tests.
#include <cstdint>
#include <optional>
#include <string>
#include <initializer_list>
#include <vector>

namespace esphome {
namespace fan {

class Fan;

// Minimal traits: the component constructs FanTraits(true,true,false,3) and stores it.
class FanTraits {
 public:
  FanTraits() = default;
  FanTraits(bool oscillation, bool speed, bool direction, int speed_count)
      : oscillation_(oscillation), speed_(speed), direction_(direction), speed_count_(speed_count) {}
  bool supports_oscillation() const { return oscillation_; }
  bool supports_speed() const { return speed_; }
  bool supports_direction() const { return direction_; }
  int get_supported_speed_count() const { return speed_count_; }
  void set_supported_speed_count(int n) { speed_count_ = n; }
  // preset-mode wiring helpers (real FanTraits stores a vector; stub stores it too)
  std::vector<const char *> supported_preset_modes_{};
 private:
  bool oscillation_{false};
  bool speed_{false};
  bool direction_{false};
  int speed_count_{0};
};

// Restore state returned by Fan::restore_state_(). apply() writes the saved snapshot back
// onto the Fan; tests use a default-constructed (empty) restore.
struct FanRestoreState {
  bool state{false};
  int speed{0};
  bool oscillating{false};
  void apply(Fan &fan);
};

class FanCall {
 public:
  FanCall() = default;
  FanCall &set_state(bool v) { state_ = v; return *this; }
  FanCall &set_speed(int v) { speed_ = v; return *this; }
  FanCall &set_oscillating(bool v) { oscillating_ = v; return *this; }
  FanCall &set_preset_mode(const std::string &v) { preset_mode_ = v; return *this; }
  FanCall &set_preset_mode(const char *v) { preset_mode_ = v ? std::string(v) : std::string(); return *this; }

  std::optional<bool> get_state() const { return state_; }
  std::optional<int> get_speed() const { return speed_; }
  std::optional<bool> get_oscillating() const { return oscillating_; }
  bool has_preset_mode() const { return preset_mode_.has_value(); }
  // Real FanCall::get_preset_mode() returns const char* (pointer into traits). Stub returns
  // a pointer into a stable std::string so .c_str()/compare behave. Tests that don't drive
  // preset mode never call this.
  const char *get_preset_mode() const {
    static std::string empty;
    empty = preset_mode_.value_or("");
    return empty.c_str();
  }

  void perform() {}
 private:
  std::optional<bool> state_{};
  std::optional<int> speed_{};
  std::optional<bool> oscillating_{};
  std::optional<std::string> preset_mode_{};
};

class Fan {
 public:
  Fan() = default;
  virtual ~Fan() = default;

  bool state{false};
  int speed{0};
  bool oscillating{false};

  virtual FanTraits get_traits() { return traits_; }
  virtual void publish_state() { published_++; }
  int published_count() const { return published_; }

  // The real fan::Fan::control() is virtual; the ba8206 component overrides it.
  virtual void control(const FanCall &call) { (void) call; }

  FanCall make_call() { return FanCall(); }

  // Preset-mode helpers used by the component.
  void set_supported_preset_modes(std::initializer_list<const char *> modes) {
    supported_preset_modes_.assign(modes.begin(), modes.end());
  }
  // Real Fan stores preset_mode as a const char* into the traits table; stub stores a string.
  bool set_preset_mode_(const char *name) { preset_mode_ = name ? std::string(name) : std::string(); return true; }
  bool set_preset_mode_(const std::string &name) { preset_mode_ = name; return true; }
  // StringRef-like accessor: return a pointer into a stable buffer.
  struct StringRef {
    StringRef() = default;
    explicit StringRef(const std::string &s) : buf_(s) {}
    const char *c_str() const { return buf_.c_str(); }
    std::string buf_;
  };
  StringRef get_preset_mode() const { return StringRef(preset_mode_); }

  std::optional<FanRestoreState> restore_state_() { return std::nullopt; }

  void wire_preset_modes_(FanTraits &traits) { (void) traits; }

 protected:
  FanTraits traits_;
  std::vector<const char *> supported_preset_modes_{};
  std::string preset_mode_{};
  int published_{0};
};

inline void FanRestoreState::apply(Fan &fan) { fan.state = state; fan.speed = speed; fan.oscillating = oscillating; }

// StringRef comparisons (the real esphome::StringRef provides these; the component compares
// const char* against get_preset_mode()'s StringRef by content).
inline bool operator==(const Fan::StringRef &a, const char *b) { return a.buf_ == (b ? std::string(b) : std::string()); }
inline bool operator==(const char *a, const Fan::StringRef &b) { return b == a; }
inline bool operator!=(const Fan::StringRef &a, const char *b) { return !(a == b); }
inline bool operator!=(const char *a, const Fan::StringRef &b) { return !(b == a); }
inline bool operator==(const Fan::StringRef &a, const std::string &b) { return a.buf_ == b; }
inline bool operator!=(const Fan::StringRef &a, const std::string &b) { return !(a == b); }

}  // namespace fan
}  // namespace esphome