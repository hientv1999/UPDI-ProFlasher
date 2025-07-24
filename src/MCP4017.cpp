#include "MCP4017.hpp"
#include "config.hpp"

bool MCP4017::begin() {
    Wire.beginTransmission(MCP4017ADDRESS);
    return (Wire.endTransmission() == 0);
}

uint8_t MCP4017::getStep(float Rout) {
	if (Rout < WIPEROHMS) Rout = WIPEROHMS; // prevent negative resistance
	if (Rout > _maxOhm) Rout = _maxOhm; // prevent over resistance
	return (int)((_maxSteps * (Rout - WIPEROHMS)) / _maxOhm);
}

bool MCP4017::setResistance(uint8_t steps){
	xSemaphoreTake(wireSemaphore, portMAX_DELAY);
	Wire.beginTransmission(MCP4017ADDRESS);
	Wire.write(steps);
	bool result = (Wire.endTransmission() == 0);
	xSemaphoreGive(wireSemaphore);
	return result;
}


