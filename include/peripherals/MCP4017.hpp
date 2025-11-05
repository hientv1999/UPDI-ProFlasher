#ifndef _MCP4017_H
#define _MCP4017_H

#include <Wire.h>
#include "config.hpp"

#define WIPEROHMS 75 //the aproximate amount of extra resistance/error added by the wiper
#define MCP4017ADDRESS 0x2F 

extern SemaphoreHandle_t wireSemaphore;

class MCP4017 {
    private:
        int _maxSteps;
        float _maxOhm;
    public:
        explicit MCP4017(uint8_t maxSteps, float maxOhms){
            _maxSteps = maxSteps;
            _maxOhm = maxOhms;
        }

        bool begin();
        uint8_t getStep(float Rout);
        bool setResistance(uint8_t steps);
        
 

};

#endif