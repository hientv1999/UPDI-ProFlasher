// UPDI programming

#include <HardwareSerial.h>
#include "Adafruit_AVRProg.h"
#include "leds.hpp"
#include "screen.hpp"
#include "config.hpp"
#include "languages.hpp"

Adafruit_AVRProg *avrprog;
LED *led;
Screen *screen;
extern const image_t *images[];
bool button_pressed = false;
uint32_t last_pressed = 0;
bool enter_prog = false;

TickType_t last_blink = 0;
bool led_state = false;
bool last_programming_status = true;
uint16_t text_cursor;
const image_t *targetimage = images[1];
char** error_code = error_full;
char** progress_description = progress_full;

bool programming(){
  LOGLN("------------------------------");
  LOG("Firmware ");
  LOGLN(targetimage->image_name);
  // check UPDI connection
  screen->printScrollVerticalTextInRestrictedArea(progress_description[0], 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  LOG(" - Checking UPDI connection...");
  uint32_t stamp = millis();
  if (!avrprog->startUPDI()){
    LOGLN("Failed!");
    screen->printScrollVerticalTextInRestrictedArea(error_code[0] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea(progress_description[1] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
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
      screen->printScrollVerticalTextInRestrictedArea(error_code[1] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
      return false;
    }
    delay(10);
  }
  screen->printScrollVerticalTextInRestrictedArea(progress_description[2] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // Signature checking with image
  LOG(" - Checking signature...");
  if (targetimage->image_chipsig != signature) {
    LOG("Failed!");
    
    LOG(" from chip vs ");
    LOGHEX(targetimage->image_chipsig);
    LOGLN(" from image");
    screen->printScrollVerticalTextInRestrictedArea(error_code[2] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea(progress_description[3] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // check fuse
  LOG(" - Reading fuses...");
  uint8_t fuses[10];
  if (! avrprog->readFuses(fuses, 10)) {
    screen->printScrollVerticalTextInRestrictedArea(error_code[3] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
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
  screen->printScrollVerticalTextInRestrictedArea(progress_description[4] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // chip erase
  LOG(" - Erasing chip...");
  if (! avrprog->eraseChip()) {
    LOGLN("Failed!");
    screen->printScrollVerticalTextInRestrictedArea(error_code[4] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea(progress_description[5] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // write hex
  LOG(" - Writing hex to chip...");
  if (!avrprog->writeImage(targetimage->image_hexcode,
                          pgm_read_byte(&targetimage->image_pagesize)*64,  // we'll 'bufferwrite' n pages at a time
                          pgm_read_word(&targetimage->chipsize))) {
    LOGLN("Failed!");
    screen->printScrollVerticalTextInRestrictedArea(error_code[5] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea(progress_description[6] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // verify hex
  LOG(" - Verifying hex...");
  if (!avrprog->verifyImage(targetimage->image_hexcode)){
    LOGLN("Failed!");
    screen->printScrollVerticalTextInRestrictedArea(error_code[6] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea(progress_description[7] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // Write EEPROM
  LOG(" - Writing eeprom to chip...");
  if (!avrprog->writeEEPROM(targetimage->eeprom_code,
                          pgm_read_byte(&targetimage->eeprom_pagesize),  // we'll 'bufferwrite' n pages at a time
                          pgm_read_word(&targetimage->eeprom_size))) {
    LOGLN("Failed!");
    screen->printScrollVerticalTextInRestrictedArea(error_code[7] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    return false;
  }
  LOGLN("OK!");
  screen->printScrollVerticalTextInRestrictedArea(progress_description[8], 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  // Verify EEPROM
  LOG(" - Verifying eeprom...");
  if (!avrprog->verifyEEPROM(targetimage->eeprom_code)) {
    LOGLN("Failed!");
    screen->printScrollVerticalTextInRestrictedArea(error_code[8] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
    return false;
  }
  LOGLN("OK!");
  
  LOG("\nTook (ms): "); 
  LOGLN(millis()-stamp);
  POWER_CYCLE();
  screen->printScrollVerticalTextInRestrictedArea(progress_description[9], 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  return true;
}

void setup() {
  Serial.begin(115200);
  LOGLN("\nJLG Programmer");
  pinMode(AVR_POWER, OUTPUT);
  pinMode(BUTTON, INPUT);
  digitalWrite(AVR_POWER, HIGH);
  led = new LED();
  screen = new Screen();
  avrprog = new Adafruit_AVRProg();
  Serial2.setPins(RX_UDPI, TX_UPDI);
  avrprog->setUPDI(&Serial2, 921600, AVR_POWER);
  screen->printScrollVerticalTextInRestrictedArea("Sure Grip Controls Inc.'s Proprietary Programmer", 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
  delay(2000);
}

void loop() {
  if (button_pressed){
    if (millis() - last_pressed > 100){
      enter_prog = true;
    }
  } else {
    last_pressed = millis();
  }
  button_pressed = (digitalRead(BUTTON) == LOW);
  if (enter_prog){
    last_programming_status = programming();
    enter_prog = false;
    button_pressed = false;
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