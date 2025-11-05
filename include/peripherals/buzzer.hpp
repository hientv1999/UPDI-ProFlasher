#ifndef BUZZER_HPP_
#define BUZZER_HPP_
#include <Arduino.h>
#include "config.hpp"

class Buzzer{
    private:
        void floatToNote(float value, note_t &note, uint8_t &octave, float &note_ratio);
        void ledcWriteNote_customized(uint8_t chan, note_t note, uint8_t octave, uint8_t volume);
        const static uint8_t tempo = 60;
    public:
        explicit Buzzer(){
            ledcSetup(0, 20000, 10);
        };
        TickType_t play(const float note_float, const uint8_t buzzer_volume);
        void stop();
};
#endif