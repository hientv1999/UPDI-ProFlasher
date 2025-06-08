#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <cstring>
#include "esp_task_wdt.h"

#define FW_VERSION        "1.0.1"

#define DEVICE_NAME_DEFAULT     "UPDI-ProFlasher"

#define WIFI_PASS               "Fun@Bailey123"
#define WIFI_CHANNEL            1
#define MAX_CLIENT              1           /// only 1 device connect to the WiFi at anytime

#define SELECTED_FIRMWARE       "sel"
#define ENGINEER_MODE           "engr"
#define HV_MODE                 "HV"
#define LED_BRIGHTNESS          "LEDBrgt"
#define SCREEN_BRIGHTNESS       "ScnBrgt"
#define SLEEP_TIMER             "SlpTmr"
#define AUTO_PROG_DELAY         "AutoProg"
#define AUDIO_VOLUME            "Vol"
#define DEVICE_NAME             "name"
#define FIRMWARE_FOLDER         "firmware"
#define FUSE_FILE               "fuse.bin"
#define LOCKBIT_FILE            "lock.bin"
#define HEX_FILE                "hex.bin"
#define EEP_FILE                "eep.bin"
#define CHIP_FILE               "chip.bin"

#define PROG_BTN          0
#define UPDI_EN           2
#define EN_5V             4
#define CS                5
#define SHAE_INT          12
#define PROG_AUTO         13
#define BATT_FULL         14
#define LED_DATA          15
#define BUZZER            16
#define ACC_INT           17
#define SCK               18
#define DO                19
#define RX_UDPI           21
#define TX_UPDI           22
#define DI                23      
#define SDA_SCREEN        25
#define USB_DETECT        27
#define EN_PERI           32
#define SCL_SCREEN        33
#define BATT_ADC          36
#define CARD_DETECT       39

#define SD_SPI_FREQ       40000000       

#define SCREEN_REFRESH_INTERVAL_MS      25
#define CHARGE_STATUS_TIMER_PERIOD_MS   3000
#define CHECK_BATT_PERIOD_MS            60000
#define CHECK_BATT_CHARGING_PERIOD_MS   5000
#define LONG_PRESS_TIMER_MS             1000

#define UPDI_BUFFER_SIZE    32768     // bigger may work but introduce instability to website on ESP32-WROOM
/*
  add more DRAM by c:\Users\<user>\.platformio\packages\framework-arduinoespressif32\tools\sdk\esp32\ld\memory.ld
  Then change dram0_0_seg to bigger number for len
*/ 

#define MAX_FIRMWARE_COUNT  100
#define MAX_FIRMWARE_NAME   32
#define MAX_ELF_FILE_NAME   (MAX_FIRMWARE_NAME+5)
#define MAX_CHIP_NAME       128
#define MAX_SECTION_NAME    64

#define MAX_DEVICE_NAME_LEN 32
#define MAX_IP_LEN          16


const float battLevels[10] = {3.27, 3.68, 3.72, 3.76, 3.80, 3.84, 3.89, 3.94, 4.02, 4.10};
const float battLevelsCharging[10] = {3.80, 3.85, 3.89, 3.93, 3.98, 4.02, 4.06, 4.10, 4.15, 4.20};

#define DEFAULT_ENGR_MODE             false
#define DEFAULT_HV_MODE               false
#define DEFAULT_BRIGHTNESS            50
#define DEFAULT_SLEEP_TIMER           5
#define DEFAULT_AUTO_PROG_DELAY       500
#define DEFAULT_AUDIO_VOLUME          1

#define ON_UPDI()  digitalWrite(UPDI_EN, HIGH)
#define OFF_UPDI() digitalWrite(UPDI_EN, LOW)
#define POWER_CYCLE()  do { \
  OFF_UPDI(); \
  delay(100); \
  ON_UPDI(); \
} while(0)


enum class SDStatus
{
    SUCCESS = 0,      // Must be first
    MOUNT_FAIL = 1,
    NO_CARD = 2,
    UNKNOWN_ERROR = 3
};

enum class screenWindow
{
    WELCOME,
    USB_PLUG,
    CHARGING,
    USB_UNPLUG,
    SD_PLUG,
    SD_UNPLUG,
    UPDATE_ORIENTATION,
    UPDATE_BRIGHTNESS,
    BUSY,
    SWITCH_FIRMWARE,
    READY_TO_PROGRAM,
    DETECTING_AUTO,
    NO_CONNECTION,
    PROGRAM,
    FINISH_PROGRAM,
    WIFI_UNCONNECTED,
    WIFI_CONNECTED,
    BROWSER_ACCESSED,
    UPLOADING_FIRMWARE,
    UPDATING_DEVICE_FW,
    UPDATE_SUCCESS,
    SLEEP
};

enum class audioSFX
{
  TEST_VOLUME,
  STARTUP,
  SUCCESS,
  FAIL,
  USB_UNPLUG,
  USB_PLUG,
  SD_UNPLUG,
  SD_PLUG,
};

enum class storageAction
{
  LOAD_FW,
  INIT_SD,
  DEINIT_SD,
  FORMAT_SD
};

enum class ledStatus
{
  READY,      // Black
  DETECTING,  //Turquoise
  PROGRAMMING,// White
  FAILED,     // Red
  SUCCESS,    // Green
  WIFI,       // Yellow
  OFF,        // Black
};

typedef struct {
  char fwName[MAX_FIRMWARE_NAME+1] = "";
  bool on_ext_storage = false;
  size_t fuseSize = 0;
  size_t lockSize = 0;
  size_t hexSize = 0;
  size_t eepSize = 0;
  char chipName[MAX_CHIP_NAME+1] = "";
} fw_detail;

typedef struct {
        screenWindow screen;
        uint8_t programming_stage;
} screen_t;

#define ADD_SCREEN(window) do { \
    LOG("next screen: "); \
    LOGLN(static_cast<int>(window)); \
    screen_t event = {(window), 0};\
    newest_screen = (window);\
    xQueueSend(screenQueue, &event, portMAX_DELAY);\
} while (0)

#define ADD_PROGRAM_SCREEN(stage) do { \
    screen_t event = {screenWindow::PROGRAM, (stage)};\
    newest_screen = screenWindow::PROGRAM;\
    xQueueSend(screenQueue, &event, portMAX_DELAY);\
} while (0)

#define ADD_FINISH_SCREEN(status) do { \
    screen_t event = {screenWindow::FINISH_PROGRAM, (status)};\
    newest_screen = screenWindow::FINISH_PROGRAM;\
    xQueueSend(screenQueue, &event, portMAX_DELAY);\
} while (0)

#define get_next_screen() (xQueueReceive(screenQueue, &current_screen, 0) == pdTRUE)
#define check_next_screen() (xQueuePeek(screenQueue, &current_screen, 0) == pdTRUE)

// Toggle this to enable/disable logging
#define DEBUG_LOG

#ifdef DEBUG_LOG
  #define LOGLN(x) Serial.println(x)
  #define LOG(x) Serial.print(x)
  #define LOGLNHEX(x) { \
      Serial.print("0x"); \
      if (x < 16) Serial.print("0"); \
      Serial.println(x, HEX); \
  }
  #define LOGHEX(x) { \
      if (x < 16) Serial.print("0"); \
      Serial.print((x), HEX); \
  }
  #define LOGF(fmt, ...) Serial.printf(fmt, ##__VA_ARGS__)
#else
  #define LOGLN(x)    // Disable logging
  #define LOG(x)      // Disable logging
  #define LOGLNHEX(x) // Disable logging
  #define LOGHEX(x)   // Disable logging
  #define LOGF(fmt, ...)  // Disable logging
#endif



#endif