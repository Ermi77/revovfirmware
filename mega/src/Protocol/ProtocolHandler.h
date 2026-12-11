#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

void ph_init();
void ph_update();
bool ph_isOrderActive();
void ph_checkHomingComplete();  // Check if homing completed and send READY

}  // namespace revov