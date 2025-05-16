#ifndef GLOBALS_H
#define GLOBALS_H

#include "config.hpp"
SPIClass spi = SPIClass(VSPI);

char selected_fw_name[MAX_FIRMWARE_NAME+1] = "";
byte updiBuffer[UPDI_BUFFER_SIZE];
char expectedChipName[MAX_CHIP_NAME+1] = "";

size_t hexUsage, eepUsage;
size_t usedSpace, totalSpace;
uint64_t usedSpaceSD, totalSpaceSD;
char sdcard_type[10] = "";
bool cur_fw_on_sd = false;

char firmwareList[MAX_FIRMWARE_COUNT][MAX_FIRMWARE_NAME+1];
bool firmwareOnSD[MAX_FIRMWARE_COUNT];
uint8_t firmwareCount;
uint8_t selected_fw_id = 0;

uint8_t upload_perc, update_perc;
char deviceName[MAX_DEVICE_NAME_LEN+1] = "";


QueueHandle_t screenQueue;

bool engineer_mode = false;
bool switch_fw = false;
bool wifi_mode = false;
bool usb_connected = false;
char localIP[MAX_IP_LEN+1];
bool charging = false;
int8_t battery_level = 0;
float batt_voltage = 0.0;
bool device_ready = false;
bool device_standby = false;
bool enter_prog = false;
bool skip = false;
bool sdcard_plug = false;
bool sdcard_ok = false;
uint8_t led_brightness = DEFAULT_BRIGHTNESS;
uint8_t screen_brightness = DEFAULT_BRIGHTNESS;
uint8_t sleep_timer = DEFAULT_SLEEP_TIMER;
bool HV_mode = false;
uint16_t auto_prog_timer_ms = AUTO_PROGRAM_DELAY_MS;
uint8_t audio_volume = DEFAULT_BUZZER_VOLUME;  // 10 levels

bool last_programming_status = true;


int32_t debounce_press_ms = 50;
bool ignore_prog = false;
bool ignore_progAuto = false;
bool ignore_usbUnplug = false;

TaskHandle_t programming_taskTH;
TaskHandle_t screen_taskTH;
TaskHandle_t audio_taskTH;
TaskHandle_t battery_taskTH;
TaskHandle_t storage_taskTH;

bool long_press = false;
screen_t current_screen;
screenWindow newest_screen;

TimerHandle_t sleepTimer;
TimerHandle_t chargeStatusTimer;
TimerHandle_t battLevelTimer;
TimerHandle_t longPressTimer;
TimerHandle_t autoProgTimer;

bool screen_flipped = false;
bool accel_connection = false;


#endif