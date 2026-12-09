#include "led.h"
#include "config.h"
#include <FastLED.h>

static CRGB leds[LED_COUNT];
static LedState currentState = LED_YELLOW;
static uint32_t alertUntil = 0;

void led_begin() {
  FastLED.addLeds<LED_TYPE, LED_PIN, LED_COLOR_ORDER>(leds, LED_COUNT);
  FastLED.setBrightness(40);
  led_set_state(LED_YELLOW);
}

void led_set_state(LedState s) {
  currentState = s;
  if (s == LED_YELLOW) {
    leds[0] = CRGB(255, 120, 0);
  } else if (s == LED_GREEN) {
    leds[0] = CRGB(0, 60, 0);
  } else {
    leds[0] = CRGB(0, 0, 0);
  }
  FastLED.show();
}

void led_blink_blocked() {
  alertUntil = millis() + 200;
}

void led_tick() {
  if (alertUntil > 0) {
    uint32_t now = millis();
    if (now < alertUntil) {
      // blink blue/red quickly
      if ((now / 50) % 2 == 0) leds[0] = CRGB(0, 0, 255);
      else leds[0] = CRGB(255, 0, 0);
    } else {
      alertUntil = 0;
      led_set_state(currentState);
    }
    FastLED.show();
  }
}
