#ifndef CONFIG_H
#define CONFIG_H

#define AVR_POWER 4
#define LED_PIN   27
#define BUTTON    33

#define RX_UDPI   21
#define TX_UPDI   22

#define ON_MCU()  digitalWrite(AVR_POWER, HIGH)
#define OFF_MCU() digitalWrite(AVR_POWER, LOW)
#define POWER_CYCLE()  do { \
  OFF_MCU(); \
  delay(100); \
  ON_MCU(); \
} while(0)

#endif