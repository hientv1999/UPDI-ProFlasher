#ifndef GLOBALS_H
#define GLOBALS_H

#include "config.hpp"


String firmwareName;
uint8_t bufferData[MAX_DATA_BUFFER_SIZE];
byte* hexData;
byte* eepData;
String expectedChipName;

size_t bufferSize, hexUsage, eepUsage;
size_t usedSpace, totalSpace;
byte image_pagesize = 64;
uint16_t chipsize = 8192;
byte eeprom_pagesize = 128;
uint8_t eeprom_size = 32;

String firmwareList[MAX_FIRMWARE_COUNT];
uint8_t firmwareCount;
uint8_t selected_firmware = 0;


enum class screenWindow
{
    WELCOME,
    READY_TO_PROGRAM,
    NO_CONNECTION,
    PROGRAM,
    FINISH_PROGRAM,
    WIFI_UNCONNECTED,
    WIFI_CONNECTED,
    BROWSER_ACCESSED
};

typedef struct {
        screenWindow screen;
        char message[255];
        uint8_t programming_stage;
} screen_t;

QueueHandle_t screenQueue;

bool debug_mode = false;
bool wifi_mode = false;
bool usb_connected = false;
String localIP;
bool charging = false;
int8_t battery_level = 0;
bool device_ready = false;
bool enter_prog = false;
bool skip = false;

bool last_programming_status = true;


int32_t debounce_press_ms = 50;

TaskHandle_t programming_taskTH;
TaskHandle_t screen_taskTH;

bool button_state = false;
screen_t current_screen;


#define ADD_SCREEN(window) do { \
    screen_t event = {(window), "", 0};\
    xQueueSend(screenQueue, &event, portMAX_DELAY);\
} while (0)

#define ADD_PROGRAM_SCREEN(stage) do { \
    screen_t event = {screenWindow::PROGRAM, "", (stage)};\
    xQueueSend(screenQueue, &event, portMAX_DELAY);\
} while (0)

#define ADD_FINISH_SCREEN(status) do { \
    screen_t event = {screenWindow::FINISH_PROGRAM, "", (status)};\
    xQueueSend(screenQueue, &event, portMAX_DELAY);\
} while (0)

#define get_next_screen() (xQueueReceive(screenQueue, &current_screen, 0) == pdTRUE)
#define check_next_screen() (xQueuePeek(screenQueue, &current_screen, 0) == pdTRUE)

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

#endif