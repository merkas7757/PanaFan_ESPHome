#pragma once
#include <cstdint>

namespace esphome {

// Host-test stub of millis(). Advances by a fixed step each call so update_state()'s
// interval gate (`now - last_run_ >= interval_ms_`) passes on every invocation. Tests that
// need finer control can set g_millis directly before calling.
extern uint32_t g_millis;
inline uint32_t millis() { return g_millis; }
inline uint32_t micros() { return g_millis * 1000; }

}  // namespace esphome