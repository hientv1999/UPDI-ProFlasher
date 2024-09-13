#include "leds.hpp"

void LED::setColor(CRGB color){
    leds[0] = color;
    FastLED.show();
}


