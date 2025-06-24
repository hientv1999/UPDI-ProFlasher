#ifndef GLOBALS_H
#define GLOBALS_H

#include "config.hpp"
SPIClass spi = SPIClass(VSPI);


byte updiBuffer[UPDI_BUFFER_SIZE];
fw_detail firmwareList[MAX_FIRMWARE_COUNT];
uint8_t firmwareCount;
uint8_t selected_fw_id = 0;
char selected_fw_name[MAX_FIRMWARE_NAME+1] = "";

size_t usedInternal, totalInternal;
uint64_t usedExternal, totalExternal;
char external_card_type[10] = "";

uint8_t prog_text_idx;
uint8_t process_perc, prog_perc, upload_perc;

QueueHandle_t screenQueue;

char deviceName[MAX_DEVICE_NAME_LEN+1] = "";
bool engineer_mode;
bool dump_mode;
uint8_t progVoltSelect;
float cusVolt;
uint16_t UPDI_clk;
uint8_t led_brightness;
uint8_t screen_brightness;
uint8_t sleep_timer;
uint16_t auto_prog_delay_ms;
uint8_t audio_volume;  // 100 levels

bool switch_fw = false;
bool wifi_mode = false;
bool usb_connected = false;
char localIP[MAX_IP_LEN+1];
bool charging = false;
int8_t battery_level = 0;
float batt_voltage = 0.0;
float device_temperature = 0.0;
bool device_ready = false;
bool device_standby = false;
bool enter_prog = false;
bool skip = false;
bool allow_access_storage = false;
bool ext_card_plug = false;
SDStatus ext_card_status;


bool last_programming_status = true;

int32_t debounce_press_ms = 50;
int32_t debounce_signal_ms  = 1000;
bool ignore_prog = false;
bool ignore_progAuto = false;
bool ignore_usbUnplug = false;
bool ignore_sdcardPlug = false;

TaskHandle_t programming_taskTH;
TaskHandle_t led_taskTH;
TaskHandle_t screen_taskTH;
TaskHandle_t audio_taskTH;
TaskHandle_t battery_taskTH;
TaskHandle_t storage_taskTH;

bool long_press = false;
screenWindow current_screen = screenWindow::SLEEP;
screenWindow newest_screen = screenWindow::SLEEP;
alertType alert;

TimerHandle_t sleepTimer;
TimerHandle_t chargeStatusTimer;
TimerHandle_t battLevelTimer;
TimerHandle_t longPressTimer;
TimerHandle_t autoProgTimer;

bool screen_flipped = false;
bool accel_connection = false;


#endif