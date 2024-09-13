// UPDI programming

#include <HardwareSerial.h>
#include "Adafruit_AVRProg.h"
#include "leds.hpp"
#include "config.hpp"

Adafruit_AVRProg avrprog = Adafruit_AVRProg();
LED *led;

extern const image_t *images[];

void setup() {
  Serial.begin(115200);
  Serial.println("\nJLG Programmer");
  pinMode(AVR_POWER, OUTPUT);
  pinMode(BUTTON, INPUT);
  led = new LED();
  
  Serial2.setPins(RX_UDPI, TX_UPDI);
  avrprog.setUPDI(&Serial2, 115200, AVR_POWER);
  uint32_t stamp = millis();
  led->setColor(CRGB::Green);
}

void loop() {
  // check UPDI connection
  uint32_t stamp = millis();
  led->setColor(CRGB::Purple);
  if (!avrprog.targetPower(true)){
    led->setColor(CRGB::Red);
    Serial.println("Failed to connect to target");
    return;
  }
  Serial.println("UPDI Powered & Responded!");
  // check device Signature
  uint16_t signature = 0;
  while (1) {
    Serial.print("\nReading signature: ");
    signature = avrprog.readSignature();
    Serial.println(signature, HEX);
    if (avrprog.g_updi.initialized && !avrprog.g_updi.unlocked) {
      Serial.println("OK so the chip is locked!");
      avrprog.UPDIunlock();
    } else if ((signature != 0) && signature != 0xFFFF) {
      break;
    } else {
      Serial.println("No target attached?");
      return;
    }
    delay(500);
  }

  // // image check for chip matching
  const image_t *targetimage = images[0];
  if (targetimage->image_chipsig != signature) {
    led->setColor(CRGB::Red);
    Serial.println("Signature doesn't match image");
    return;
  }
  Serial.println("Found matching chip/image");
  led->setColor(CRGB::YellowGreen);

  //check fuse
  Serial.print(F("\nReading fuses: "));
  uint8_t fuses[10];
  if (! avrprog.readFuses(fuses, 10)) {
    Serial.println("Couldn't read fuses");
  }
  for (uint8_t i=0; i<10; i++) {
    Serial.print("0x"); Serial.print(fuses[i], HEX); Serial.print(", ");
  }

  Serial.println(" - Erasing chip...");
  if (! avrprog.eraseChip()) {
    Serial.println("Failed to erase flash");
    return;
  }
  Serial.println("chip is erased!");

  // // write HEX
  // if (!avrprog.writeImage(targetimage->image_hexcode,
  //                         pgm_read_byte(&targetimage->image_pagesize)*64,  // we'll 'bufferwrite' n pages at a time
  //                         pgm_read_word(&targetimage->chipsize))) {
  //   Serial.println("Failed to write flash");
  //   return;
  // }
  // Serial.println(F("Write flash OK!"));
  // // if (avrprog.verifyImage(targetimage->image_hexcode)){
  // //   Serial.println("Verified flash");
  // // }

  // Write EEPROM
  if (!avrprog.writeEEPROM(targetimage->eeprom_code,
                          16,  // we'll 'bufferwrite' n pages at a time
                          pgm_read_word(&targetimage->eeprom_size))) {
    Serial.println("Failed to write eeprom");
    while(1);
  }
  Serial.println(F("Write eeprom OK!"));

  
  
  Serial.print("Took (ms): "); 
  Serial.println(millis()-stamp);
  led->setColor(CRGB::Green);
  POWER_CYCLE();
  while(1);

}

// Purple: Start session
// Red: failed due to:
//      no connection 
//      mismatch chip
// Yellow Green: Start programming