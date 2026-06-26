#pragma once
#include "esphome/core/component.h"

namespace esphome {
namespace button {

class Button : public Component {
 public:
  virtual void press_action() = 0;
};

}  // namespace button
}  // namespace esphome