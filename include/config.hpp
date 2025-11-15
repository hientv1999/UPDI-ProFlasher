#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <cstring>
#include "esp_task_wdt.h"

#define FW_VERSION        "1.0.1"

#define DEVICE_NAME_DEFAULT     "UPDI Programmer"

#define WIFI_PASS               "Fun@Bailey123"
#define WIFI_CHANNEL            1
#define MAX_CLIENT              1           /// only 1 device connect to the WiFi at anytime

// for settings
#define SELECTED_FIRMWARE       "sel"
#define CHIP_NAME               "chip"
#define PROG_MODE               "ProgMode"
#define PROG_PROTOCOL           "ProgProtocol"
#define PROG_CLK                "ProgClk"
#define PROG_VOLT_SELECT        "ProgVolt"
#define CUS_VOLT                "CusVolt"

#define ENGINEER_MODE           "engr"
#define LED_BRIGHTNESS          "LEDBrgt"
#define SCREEN_BRIGHTNESS       "ScnBrgt"
#define SLEEP_TIMER             "SlpTmr"
#define AUTO_PROG_DELAY         "AutoProg"
#define AUDIO_VOLUME            "Vol"
#define DEVICE_NAME             "name"
#define FIRMWARE_FOLDER         "firmware"
#define DUMP_FIRMWARE           "dump"
#define CHIP_FILE               "chip.bin"
#define TABLE_FILE              "table.bin"
#define HEX_FILE                "hex.bin"
#define EEP_FILE                "eep.bin"
#define USR_FILE                "usr.bin"
#define FUSE_FILE               "fuse.bin"
#define LOCKBIT_FILE            "lock.bin"
#define PROG_BTN          0
#define VOUT_DISABLE      2
#define BUZZER            4
#define LED_DATA          5
#define DO                12
#define DI                13
#define SCK               14
#define CS                15
#define SHAKE_INT         16
#define ACC_INT           17
#define SDA_SCREEN        18
#define SCL_SCREEN        19
#define RX_UPDI           21
#define TX_UPDI           22
#define PROG_AUTO         23      
#define IO25              25
#define IO26              26    
#define IO27              27
#define EN_PERI           32
#define VOUT_FB           33
#define USB_DETECT        34
#define BATT_FULL         35
#define CARD_DETECT       36
#define BATT_ADC          39

#define SD_SPI_FREQ       40000000      
#define INTERFACE_PIN_COUNT 7 

#define RMT_CHANNEL_LED     RMT_CHANNEL_0

#define ADC_CALIBRATE(x) ((x)*0.9993 + 0.1297)
#define VBAT(x) ((x)*1.51) 
#define VOUT(x) ((x)*2.0)
#define R_POT(volt) (68000/((volt)/0.5-1))

#define SCREEN_REFRESH_INTERVAL_MS      25
#define CHARGE_STATUS_TIMER_PERIOD_MS   1000
#define CHECK_BATT_PERIOD_MS            60000
#define CHECK_BATT_CHARGING_PERIOD_MS   5000
#define LONG_PRESS_TIMER_MS             1000

#define MAX_PAGE_SIZE_SUPPORT      4096       
#define MAX_BUFFER_SIZE_SUPPORT    32768     // bigger may work but introduce instability to website on ESP32-WROOM
/*
  add more DRAM by c:\Users\<user>\.platformio\packages\framework-arduinoespressif32\tools\sdk\esp32\ld\memory.ld
  Then change dram0_0_seg to bigger number for len
*/ 

#define MAX_FIRMWARE_COUNT  100
#define MAX_FIRMWARE_NAME   16
#define MAX_RAW_FILE_NAME   (MAX_FIRMWARE_NAME+5)
#define MAX_CHIP_NAME       16
#define MAX_SECTION_NAME    32
#define MAX_SECTION_HEX_COUNT 16

#define MAX_DEVICE_NAME_LEN 32
#define MAX_IP_LEN          16

#define MIN_CLOCK_100KHZ    1
#define MAX_CLOCK_100KHZ    80


#define MIN_PROG_VOLTAGE    1.2
#define MAX_PROG_VOLTAGE    5.5

#define SHORT_VOLT_DETECT   0.2 // 200mV

const float battLevels[10] = {3.27, 3.68, 3.72, 3.76, 3.80, 3.84, 3.89, 3.94, 4.02, 4.10};
const float battLevelsCharging[10] = {3.80, 3.85, 3.89, 3.93, 3.98, 4.02, 4.06, 4.10, 4.15, 4.20};
const float presetVolt[3] = {1.8, 3.3, 5.0};
#define TEMPERATURE_OFFSET            15
#define MAX_PROGRAMMABLE_TEMPERATURE  50
#define MAX_OPERATING_TEMPERATURE     60

#define DEFAULT_ENGR_MODE             true
#define DEFAULT_PROG_MODE             1
#define DEFAULT_PROG_PROTOCOL         0
#define DEFAULT_PROG_VOLT_SELECT      1
#define DEFAULT_CUS_VOLT              3.3
#define DEFAULT_PROG_CLK              9
#define DEFAULT_BRIGHTNESS            50
#define DEFAULT_SLEEP_TIMER           5
#define DEFAULT_AUTO_PROG_DELAY       500
#define DEFAULT_AUDIO_VOLUME          1

#define ENABLE_VOUT()  digitalWrite(VOUT_DISABLE, LOW)
#define DISABLE_VOUT() digitalWrite(VOUT_DISABLE, HIGH)


enum class SDStatus {
    SUCCESS = 0,      // Must be first
    MOUNT_FAIL = 1,
    NO_CARD = 2,
    UNKNOWN_ERROR = 3
};

enum class screenWindow {
    WELCOME,
    ALERT,
    USB_PLUG,
    CHARGING,
    USB_UNPLUG,
    SD_PLUG,
    SD_UNPLUG,
    UPDATE_ORIENTATION,
    UPDATE_BRIGHTNESS,
    BUSY,
    PROCESSING_FILE,
    SETTINGS,
    HOME_SCREEN,
    DETECTING_AUTO,
    NO_CONNECTION,
    PROGRAM,
    FINISH_PROGRAM,
    WIFI_UNCONNECTED,
    WIFI_CONNECTED,
    BROWSER_ACCESSED,
    UPLOADING_FILE,
    UPDATE_SUCCESS,
    SLEEP
};

enum class settingsWindow {
  FIRMWARE,
  MODE,
  PROTOCOL,
  CLOCK,
  VOLTAGE,
  ENUM_MAX
};

enum class protocolType {
  UPDI,
  ISP,
  NRF_SWD,
  ENUM_MAX
};

enum class alertType {
  WARNING_TEMPERATURE,
  CRITICAL_TEMPERATURE

};

enum class audioSFX {
  TEST_VOLUME,
  STARTUP,
  SUCCESS,
  FAIL,
  USB_UNPLUG,
  USB_PLUG,
  SD_UNPLUG,
  SD_PLUG,
};

enum class storageAction {
  INIT_SD,
  DEINIT_SD,
  FORMAT_SD,
  SAVE_SETTINGS,
  RELOAD_FW,
  DELETE_DUMP,
  ENUM_MAX
};

enum class ledStatus {
  READY,      // Black
  DETECTING,  //Turquoise
  PROGRAMMING,// White
  FAILED,     // Red
  SUCCESS,    // Green
  WIFI,       // Yellow
  OFF,        // Black
};

enum class fileType {
  ELF_FORMAT,
  OUT_FORMAT,
  HEX_FORMAT,
  UNKNOWN_FORMAT
};

typedef struct {
  char fwName[MAX_FIRMWARE_NAME+1] = "";
  fileType type;
  bool on_ext_storage = false;
  size_t hexSize = 0;
  size_t eepSize = 0;
  size_t usrSize = 0;
  size_t fuseSize = 0;
  size_t lockSize = 0;
  char chipName[MAX_CHIP_NAME] = "";
} fw_detail;

typedef struct {
  const char* const* pinLabels;   // Array of pin label strings
  const uint8_t* pinSelected;     // Indexes of active pins
  uint8_t pinCount;               // Number of selected pins  
  uint8_t minFreq_100KHz;           // Minimum clock frequency in 100kHz units  
  uint8_t maxFreq_100KHz;           // Maximum clock frequency in 100kHz units
} ProtocolPinLayout ;


const ProtocolPinLayout prog_protocol_settings[] = {
  // UPDI
  {
    .pinLabels = (const char* const[]){"Trig", "VDD", "GND", "UPDI"},
    .pinSelected = (const uint8_t[]){0, 1, 2, 3},
    .pinCount = 4,
    .minFreq_100KHz = 1, 
    .maxFreq_100KHz = 9 
  },
  // ISP
  {
    .pinLabels = (const char* const[]){"RESET", "SCK", "MISO", "MOSI"},
    .pinSelected = (const uint8_t[]){3, 4, 5, 6},
    .pinCount = 4,
    .minFreq_100KHz = 1,
    .maxFreq_100KHz = 33
  },
  // NRF_SWD
  {
    .pinLabels = (const char* const[]){"VDD", "GND", "SWDIO", "SWCLK"},
    .pinSelected = (const uint8_t[]){1, 2, 4, 5},
    .pinCount = 4,
    .minFreq_100KHz = 2,
    .maxFreq_100KHz = 16
  }
};



#define ADD_SCREEN(window) do { \
  if ((window) != newest_screen) { \
    LOG("next screen: "); \
    LOGLN(static_cast<int>(window)); \
    screenWindow event = (window); \
    newest_screen = (window); \
    xQueueSend(screenQueue, &event, 0); \
  } \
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

uint8_t hexCharToNibble(char c){
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return 0;
};

#endif