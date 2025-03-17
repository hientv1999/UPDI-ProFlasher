#ifndef GLOBALS_H
#define GLOBALS_H

#include "config.hpp"


String firmwareName;
byte updiBuffer[UPDI_BUFFER_SIZE];
String expectedChipName;

size_t hexUsage, eepUsage;
size_t usedSpace, totalSpace;

String firmwareList[MAX_FIRMWARE_COUNT];
uint8_t firmwareCount;
uint8_t selected_firmware = 0;

uint8_t upload_perc, update_perc;
String deviceName;


QueueHandle_t screenQueue;

bool engineer_mode = false;
bool switch_fw = false;
bool wifi_mode = false;
bool usb_connected = false;
String localIP;
bool charging = false;
int8_t battery_level = 0;
bool device_ready = false;
bool device_standby = false;
bool enter_prog = false;
bool skip = false;
uint8_t led_brightness = DEFAULT_BRIGHTNESS;
uint8_t screen_brightness = DEFAULT_BRIGHTNESS;
bool HV_mode = false;
uint16_t auto_prog_timer_ms = AUTO_PROGRAM_DELAY_MS;

bool last_programming_status = true;


int32_t debounce_press_ms = 50;

TaskHandle_t programming_taskTH;
TaskHandle_t screen_taskTH;

bool long_press = false;
screen_t current_screen;

TimerHandle_t sleepTimer;
TimerHandle_t chargeStatusTimer;
TimerHandle_t battLevelTimer;
TimerHandle_t longPressTimer;
TimerHandle_t autoProgTimer;

bool screen_flipped = false;

int compareStrings(const char* expect, const char* actual) {
    // Convert both strings to lowercase
    char lowerExpect[strlen(expect) + 1];
    char lowerActual[strlen(actual) + 1];

    for (int i = 0; expect[i]; i++) {
        lowerExpect[i] = tolower(expect[i]);
    }
    lowerExpect[strlen(expect)] = '\0';

    for (int i = 0; actual[i]; i++) {
        lowerActual[i] = tolower(actual[i]);
    }
    lowerActual[strlen(actual)] = '\0';

    // Check if actual is a substring of expect
    return strstr(lowerExpect, lowerActual) != NULL;
}

String formatWithColons(uint32_t number) {
    String formattedString = String(number); // Convert number to string
    String result = "";
    int length = formattedString.length();
    int count = 0;

    // Loop through the string in reverse
    for (int i = length - 1; i >= 0; i--) {
        result = formattedString[i] + result; // Append current character to result
        count++;

        // Add a colon every 3 digits, but not at the start
        if (count % 3 == 0 && i != 0) {
            result = "," + result; // Add colon
        }
    }

    return result;
}

#endif