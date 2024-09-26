#ifndef CONFIG_H
#define CONFIG_H

#define AVR_POWER         4
#define LED_PIN           27
#define PROG_BTN          0
#define USB_DETECT        15


#define RX_UDPI           21
#define TX_UPDI           22

#define SCL_SCREEN        19 
#define SDA_SCREEN        18

#define SCREEN_REFRESH_INTERVAL_MS      25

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