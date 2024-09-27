#ifndef GLOBALS_H
#define GLOBALS_H

#include "config.hpp"

char* hexFile;
char* eepFile;
char* chipName;

size_t hexDataSize, eepDataSize, chipNameSize;

enum class screenWindow
{
    WELCOME,
    READY_TO_PROGRAM,
    NO_CONNECTION,
    PROGRAM,
    FINISH_PROGRAM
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
bool enter_prog = false;
bool skip = false;

bool last_programming_status = true;
uint16_t text_cursor;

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

#endif