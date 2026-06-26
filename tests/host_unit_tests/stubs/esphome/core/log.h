#pragma once
// Minimal log macros for host unit tests. The real ESPHome macros route to a logger; here
// they expand to nothing so the component compiles and its logging calls are inert.
#include <cstdio>

#define ESP_LOGV(tag, fmt, ...) ((void) 0)
#define ESP_LOGD(tag, fmt, ...) ((void) 0)
#define ESP_LOGI(tag, fmt, ...) ((void) 0)
#define ESP_LOGW(tag, fmt, ...) ((void) 0)
#define ESP_LOGE(tag, fmt, ...) ((void) 0)
#define ESP_LOGCONFIG(tag, fmt, ...) ((void) 0)
#define ESP_LOGVV(tag, fmt, ...) ((void) 0)

#define LOG_FAN(tag, name, this_) ((void) 0)
#define LOG_TEXT_SENSOR(prefix, name, this_) ((void) 0)
#define LOG_BUTTON(prefix, name, this_) ((void) 0)