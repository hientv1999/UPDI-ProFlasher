// UPDI programming

#include <HardwareSerial.h>
#include "Adafruit_AVRProg.h"
#include "leds.hpp"
#include "screen.hpp"
#include "config.hpp"

Adafruit_AVRProg *avrprog;
LED *led;
Screen *screen;
extern const image_t *images[];
bool button_pressed = true;
TickType_t last_blink = 0;
bool led_state = false;
bool last_programming_status = true;
uint16_t text_cursor;
const image_t *targetimage = images[1];

bool programming(){
  LOGLN("------------------------------");
  LOG("Firmware ");
  LOGLN(targetimage->image_name);
  // check UPDI connection
  LOG(" - Checking UPDI connection...");
  uint32_t stamp = millis();
  if (!avrprog->startUPDI()){
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea("Programming... 0%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // check device Signature
  uint16_t signature = 0;
  while (1) {
    LOG(" - Reading signature...");
    signature = avrprog->readSignature();
    if (avrprog->g_updi.initialized && !avrprog->g_updi.unlocked) {
      LOGLN("OK but the chip is locked!");
      avrprog->UPDIunlock();
      LOGLN("Unlocked chip");
    } else if ((signature != 0) && signature != 0xFFFF) {
      LOGLN("OK");
      LOG("\t");
      DeviceIdentification* device = avrprog->updi_chip_lookup(signature, (char*)targetimage->image_chipname);
      LOGLN(device->longname);
      break;
    } else {
      LOGLN("Failed!");
      return false;
    }
    delay(10);
  }
  screen->printScrollVerticalTextInRestrictedArea("Programming... 5%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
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
  screen->printScrollVerticalTextInRestrictedArea("Programming... 10%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // check fuse
  LOG(" - Reading fuses...");
  uint8_t fuses[10];
  if (! avrprog->readFuses(fuses, 10)) {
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
  screen->printScrollVerticalTextInRestrictedArea("Programming... 15%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // chip erase
  LOG(" - Erasing chip...");
  if (! avrprog->eraseChip()) {
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea("Programming... 20%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // write hex
  LOG(" - Writing hex to chip...");
  if (!avrprog->writeImage(targetimage->image_hexcode,
                          pgm_read_byte(&targetimage->image_pagesize)*64,  // we'll 'bufferwrite' n pages at a time
                          pgm_read_word(&targetimage->chipsize))) {
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea("Programming... 50%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // verify hex
  LOG(" - Verifying hex...");
  if (!avrprog->verifyImage(targetimage->image_hexcode)){
    LOGLN("Failed!");
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea("Programming... 80%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // Write EEPROM
  LOG(" - Writing eeprom to chip...");
  if (!avrprog->writeEEPROM(targetimage->eeprom_code,
                          pgm_read_byte(&targetimage->eeprom_pagesize),  // we'll 'bufferwrite' n pages at a time
                          pgm_read_word(&targetimage->eeprom_size))) {
    LOGLN("Failed!");
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea("Programming... 90%" , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // Verify EEPROM
  LOG(" - Verifying eeprom...");
  if (!avrprog->verifyEEPROM(targetimage->eeprom_code)) {
    LOGLN("Failed!");
  }
  LOGLN("OK!");
  
  LOG("\nTook (ms): "); 
  LOGLN(millis()-stamp);
  POWER_CYCLE();
  return true;
}

void setup() {
  Serial.begin(115200);
  LOGLN("\nUPDI ProFlasher");
  pinMode(AVR_POWER, OUTPUT);
  pinMode(BUTTON, INPUT);
  led = new LED();
  screen = new Screen();
  avrprog = new Adafruit_AVRProg();
  Serial2.setPins(RX_UDPI, TX_UPDI);
  avrprog->setUPDI(&Serial2, 921600, AVR_POWER);
  screen->printScrollVerticalTextInRestrictedArea("JLG Programmer", 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  delay(1000);
}

void loop() {
  button_pressed = (digitalRead(BUTTON) == LOW);
  if (button_pressed){
    // button_pressed = false;
    last_programming_status = programming();
    if (last_programming_status){
      screen->printScrollVerticalTextInRestrictedArea("Programming Successful", 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    } else {
      screen->printScrollVerticalTextInRestrictedArea("Programming Failed", 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    }
    delay(2000);
  } else { 
    screen->printScrollVerticalTextInRestrictedArea(targetimage->image_name , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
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