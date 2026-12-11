#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

void pr_init();
uint8_t pr_direction();
uint8_t pr_data();
void pr_pulseReady();
bool pr_readyReceived();
void pr_update();
void pr_noteCommandReceived();
bool pr_watchdogTriggered();

}  // namespace revov
