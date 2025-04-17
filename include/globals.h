#ifndef GLOBALS_H
#define GLOBALS_H

#include "config.hpp"


String firmwareName;
byte updiBuffer[UPDI_BUFFER_SIZE];
String expectedChipName;

size_t hexUsage, eepUsage;
size_t usedSpace, totalSpace;

char firmwareList[MAX_FIRMWARE_COUNT][MAX_FIRMWARE_NAME];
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
uint8_t sleep_timer = DEFAULT_SLEEP_TIMER;
bool HV_mode = false;
uint16_t auto_prog_timer_ms = AUTO_PROGRAM_DELAY_MS;
uint8_t buzzer_volume = DEFAULT_BUZZER_VOLUME;  // 10 levels

bool last_programming_status = true;


int32_t debounce_press_ms = 50;
bool ignore_prog = false;
bool ignore_progAuto = false;
bool ignore_usbUnplug = false;

TaskHandle_t programming_taskTH;
TaskHandle_t screen_taskTH;
TaskHandle_t buzzer_taskTH;

bool long_press = false;
screen_t current_screen;

TimerHandle_t sleepTimer;
TimerHandle_t chargeStatusTimer;
TimerHandle_t battLevelTimer;
TimerHandle_t longPressTimer;
TimerHandle_t autoProgTimer;

bool screen_flipped = false;
bool accel_connection = false;


#endif