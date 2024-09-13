#ifndef LEDS_H
#define LEDS_H

#include <FastLED.h>
#include "config.hpp"

#define NUM_LEDS   1

class LED {
    private:
        CRGB leds[NUM_LEDS];
    public:
        explicit LED(){
            FastLED.addLeds<WS2812B,LED_PIN,GRB>(leds,NUM_LEDS).setCorrection(TypicalSMD5050);
            FastLED.setMaxPowerInMilliWatts(500);
            FastLED.setBrightness(100);
            FastLED.clear();
            FastLED.show();
        }

        void setColor(CRGB color);
};

#endif