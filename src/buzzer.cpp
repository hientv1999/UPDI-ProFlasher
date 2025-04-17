#include <esp32-hal-ledc.h>

#include "buzzer.hpp"

void Buzzer::floatToNote(float value, note_t &note, uint8_t &octave, float &note_ratio){
    // integer part denotes note and octave
    uint8_t integer_part = uint8_t (value);
    if (integer_part < 3){
        octave = 0;
    } else {
        octave = (integer_part - 3) / 12 + 1;
    }
    switch (integer_part % 12){
        case 0:
            note = NOTE_A;
        break;

        case 1:
            note = NOTE_Bb;
        break;

        case 2:
            note = NOTE_B;
        break;

        case 3:
            note = NOTE_C;
        break;

        case 4:
            note = NOTE_Cs;
        break;

        case 5:
            note = NOTE_D;
        break;

        case 6:
            note = NOTE_Eb;
        break;

        case 7:
            note = NOTE_E;
        break;

        case 8:
            note = NOTE_F;
        break;

        case 9:
            note = NOTE_Fs;
        break;

        case 10:
            note = NOTE_G;
        break;

        case 11:
            note = NOTE_Gs;
        break;
    }
    // decimal part denote note ratio
    float decimal_part = (value-integer_part);
    if (decimal_part == 0){
        note_ratio = 1;
    } else {
        note_ratio = decimal_part;
    }
}

TickType_t Buzzer::play(const float note_float, const uint8_t buzzer_volume){
    note_t note;
    uint8_t octave;
    float note_ratio;
    if (note_float >= 0){
        floatToNote(note_float, note, octave, note_ratio);
        ledcAttachPin(BUZZER, 0);
        ledcWriteNote_customized(0, note, octave, (1 << buzzer_volume) - 1);
        return configTICK_RATE_HZ*60*note_ratio;
    } else {
        if (note_float == -1){
            return configTICK_RATE_HZ*60;
        } else {
            return configTICK_RATE_HZ*(-1-note_float)*60;
        }
    }
}

void Buzzer::stop(){
    ledcDetachPin(BUZZER);
}


/* ADD this function to esp32-hal-ledc library*/
// void ledcWriteNote_customized(uint8_t chan, note_t note, uint8_t octave, uint8_t volume){
//     const uint16_t noteFrequencyBase[12] = {
//     //   C        C#       D        Eb       E        F       F#        G       G#        A       Bb        B
//         4186,    4435,    4699,    4978,    5274,    5588,    5920,    6272,    6645,    7040,    7459,    7902
//     };
//     double noteFreq =  (double)noteFrequencyBase[note] / (double)(1 << (8-octave));
//     _ledcSetupTimerFreq(chan, noteFreq, 10);
//     ledcWrite(chan, volume*10.23);
// }

/* OR THIS */
// void ledcWriteNote_customized(uint8_t chan, note_t note, uint8_t octave, uint8_t volume){
//     const uint16_t noteFrequencyBase[12] = {
//     //   C        C#       D        Eb       E        F       F#        G       G#        A       Bb        B
//         4186,    4435,    4699,    4978,    5274,    5588,    5920,    6272,    6645,    7040,    7459,    7902
//     };
//     double noteFreq =  (double)noteFrequencyBase[note] / (double)(1 << (8-octave));
//     double res_freq = ledcChangeFrequency(chan, noteFreq, 10);
//     ledcWrite(chan, volume*10.23);
// }
