// UPDI programming

#include <HardwareSerial.h>
#include "Adafruit_AVRProg.h"
#include "leds.hpp"
#include "config.hpp"

Adafruit_AVRProg avrprog = Adafruit_AVRProg();
LED *led;
extern const image_t *images[];
bool button_pressed = true;
TickType_t last_blink = 0;
bool led_state = false;
bool last_programming_status = true;

bool programming(){
  const image_t *targetimage = images[1];
  LOGLN("------------------------------");
  LOG("Firmware ");
  LOGLN(targetimage->image_name);
  // check UPDI connection
  
  LOG(" - Checking UPDI connection...");
  uint32_t stamp = millis();
  if (!avrprog.startUPDI()){
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");

  // check device Signature
  uint16_t signature = 0;
  while (1) {
    LOG(" - Reading signature...");
    signature = avrprog.readSignature();
    if (avrprog.g_updi.initialized && !avrprog.g_updi.unlocked) {
      LOGLN("OK but the chip is locked!");
      avrprog.UPDIunlock();
      LOGLN("Unlocked chip");
    } else if ((signature != 0) && signature != 0xFFFF) {
      LOGLN("OK");
      LOG("\t");
      DeviceIdentification* device = avrprog.updi_chip_lookup(signature, (char*)targetimage->image_chipname);
      LOGLN(device->longname);
      break;
    } else {
      LOGLN("Failed!");
      return false;
    }
    delay(10);
  }

  // Signature checking with image
  LOG(" - Checking signature...");
  if (targetimage->image_chipsig != signature) {
    LOG("Failed!");
    
    LOG(" from chip vs ");
    LOGHEX(targetimage->image_chipsig);
    LOGLN(" from image");
    return false;
  }
  LOGLN("OK!");

  // check fuse
  LOG(" - Reading fuses...");
  uint8_t fuses[10];
  if (! avrprog.readFuses(fuses, 10)) {
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");
  LOG("\t");
  for (uint8_t i=0; i<10; i++) {
    LOGHEX(fuses[i]);
    if (i < 9){
       LOG(", ");
    } else {
       LOG("\n");
    }
  }

  // chip erase
  LOG(" - Erasing chip...");
  if (! avrprog.eraseChip()) {
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");

  // write hex
  LOG(" - Writing hex to chip...");
  if (!avrprog.writeImage(targetimage->image_hexcode,
                          pgm_read_byte(&targetimage->image_pagesize)*64,  // we'll 'bufferwrite' n pages at a time
                          pgm_read_word(&targetimage->chipsize))) {
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");

  // verify hex
  LOG(" - Verifying hex...");
  if (!avrprog.verifyImage(targetimage->image_hexcode)){
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");

  // Write EEPROM
  LOG(" - Writing eeprom to chip...");
  if (!avrprog.writeEEPROM(targetimage->eeprom_code,
                          pgm_read_byte(&targetimage->eeprom_pagesize),  // we'll 'bufferwrite' n pages at a time
                          pgm_read_word(&targetimage->eeprom_size))) {
    LOGLN("Failed!");
  }
  LOGLN("OK!");

  // Verify EEPROM
  LOG(" - Verifying eeprom...");
  if (!avrprog.verifyEEPROM(targetimage->eeprom_code)) {
    LOGLN("Failed!");
  }
  LOGLN("OK!");
  
  LOG("\nTook (ms): "); 
  LOGLN(millis()-stamp);
  POWER_CYCLE();
  while(1);
  return true;
}

void setup() {
  Serial.begin(115200);
  LOGLN("\nUPDI ProFlasher");
  pinMode(AVR_POWER, OUTPUT);
  pinMode(BUTTON, INPUT);
  led = new LED();
  
  Serial2.setPins(RX_UDPI, TX_UPDI);
  avrprog.setUPDI(&Serial2, 921600, AVR_POWER);
}

void loop() {
  if (button_pressed){
    // button_pressed = false;
    last_programming_status = programming();
  } else { 
    // blink LED 
    if (xTaskGetTickCount() - last_blink >= configTICK_RATE_HZ){
      last_blink = xTaskGetTickCount();
      led_state ^= 1;
    }
    if (led_state){
      if (last_programming_status){
        led->setColor(CRGB::Green);
      } else {
        led->setColor(CRGB::Red);
      }
    } else {
      led->setColor(CRGB::Black);
    }
  }
}

// Purple: WiFi mode
// Red: Programming failed:
//      no connection 
//      mismatch chip
//      verified hex or eeprom failed
// Blue: Start programming