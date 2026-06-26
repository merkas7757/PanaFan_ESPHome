#pragma once
// Minimal stub of esphome::remote_transmitter. panafan.h includes it; the component only
// uses the remote_base::RemoteTransmittable wiring (the concrete transmitter is created in
// codegen, not needed for host tests), so this header just needs to exist and compile.
#include "esphome/components/remote_base/remote_base.h"

namespace esphome {
namespace remote_transmitter {
// Empty; the stub exists only to satisfy the include.
}
}  // namespace esphome