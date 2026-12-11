#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

enum class HomeSource : uint8_t { NONE, ESP32, KEYPAD };

void home_all(HomeSource source = HomeSource::NONE);
void home_update();
bool home_isBusy();
bool home_checkAndClearComplete(HomeSource expectedSource = HomeSource::NONE);

}  // namespace revov