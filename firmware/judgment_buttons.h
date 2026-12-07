#pragma once

#include "buzzer_inputs.h"

namespace judgment_buttons {
void begin();
buzzer_inputs::Command poll();
}
