#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <cstring>
#include "esp_task_wdt.h"

#define FW_VERSION        "1.0.1"

#define DEVICE_NAME       "UPDI-ProFlasher"
#define DEVICE_ID         "0"

#define WIFI_NAME         DEVICE_NAME "-" DEVICE_ID
#define WIFI_PASS          "SureGrip"
#define WIFI_CHANNEL      6

#define AVR_POWER         4
#define LED_PIN           27
#define PROG_BTN          0
#define USB_DETECT        15


#define RX_UDPI           21
#define TX_UPDI           22

#define SCL_SCREEN        19 
#define SDA_SCREEN        18

#define SCREEN_REFRESH_INTERVAL_MS      25

#define MAX_DATA_BUFFER_SIZE    32768
#define MAX_ELF_SIZE        100000
#define MAX_HEX_SIZE        32768
#define MAX_EEP_SIZE        1024
#define MAX_CHIP_NAME       32
#define MAX_SECTION_NAME    64
#define MAX_NAME_RAW        128
#define MAX_FILE_IN_FOLDER  20

#define MAX_CLIENT          1           /// only 1 device connect to the WiFi

#define ON_MCU()  digitalWrite(AVR_POWER, HIGH)
#define OFF_MCU() digitalWrite(AVR_POWER, LOW)
#define POWER_CYCLE()  do { \
  OFF_MCU(); \
  delay(100); \
  ON_MCU(); \
} while(0)


#define LOGLN(x) Serial.println(x)
#define LOG(x) Serial.print(x)
#define LOGLNHEX(x) { \
    Serial.print("0x"); \
    if (x < 16) Serial.print("0"); \
    Serial.println(x, HEX); \
}
#define LOGHEX(x) { \
    Serial.print("0x"); \
    if ((x) < 16) Serial.print("0"); \
    Serial.print((x), HEX); \
}
#define LOGF(fmt, ...) Serial.printf(fmt, ##__VA_ARGS__)


#endif