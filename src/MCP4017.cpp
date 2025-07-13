#include "MCP4017.hpp"
#include "config.hpp"

bool MCP4017::begin() {
    Wire.beginTransmission(MCP4017ADDRESS);
    return (Wire.endTransmission() == 0);
}

bool MCP4017::setResistance(double Rout){
    if (Rout < WIPEROHMS) Rout = WIPEROHMS; // prevent negative resistance
	uint8_t steps = (int)((_maxSteps * (Rout - WIPEROHMS)) / _maxOhm);
	Wire.beginTransmission(MCP4017ADDRESS);
	Wire.write(steps);
	return (Wire.endTransmission() == 0);
}


