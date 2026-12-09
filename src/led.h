#pragma once
#include <Arduino.h>

enum LedState { LED_YELLOW, LED_GREEN, LED_ALERT };

void led_begin();
void led_set_state(LedState s);
void led_tick(); // call in loop
void led_blink_blocked();
