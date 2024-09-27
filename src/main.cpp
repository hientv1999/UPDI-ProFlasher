// UPDI programming

#include <HardwareSerial.h>
#include "Adafruit_AVRProg.h"
#include "Button.h"
#include "leds.hpp"
#include "screen.hpp"
#include "config.hpp"
#include "languages.hpp"
#include "globals.h"
#include "elf_parser.hpp"
#include "storage.hpp"
// #include "FS.h"
// #include <LITTLEFS.h>

LED *led;

extern const image_t *images[];
const image_t *targetimage = images[0];

void programming_task(void *arg){
  LOGLN("start programming task");
  Serial2.setPins(RX_UDPI, TX_UPDI);
  Adafruit_AVRProg *avrprog = new Adafruit_AVRProg();
  avrprog->setUPDI(&Serial2, 921600, AVR_POWER);
  last_programming_status = false;
  while(!last_programming_status){
    LOGLN("------------------------------");
    LOG("Firmware ");
    LOGLN(targetimage->image_name);
    // check UPDI connection
    ADD_PROGRAM_SCREEN(0);
    LOG(" - Checking UPDI connection...");
    uint32_t stamp = millis();
    if (!avrprog->startUPDI()){
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(0);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(1);
    // check device Signature
    uint16_t signature = 0;
    for(;;) {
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
        ADD_FINISH_SCREEN(1);
        break;
      }
      delay(10);
    }
    ADD_PROGRAM_SCREEN(2);
    // Signature checking with image
    LOG(" - Checking signature...");
    if (targetimage->image_chipsig != signature) {
      LOG("Failed!");
      
      LOG(" from chip vs ");
      LOGHEX(targetimage->image_chipsig);
      LOGLN(" from image");
      ADD_FINISH_SCREEN(2);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(3);
    // check fuse
    LOG(" - Reading fuses...");
    uint8_t fuses[10];
    if (! avrprog->readFuses(fuses, 10)) {
      ADD_FINISH_SCREEN(3);
      LOGLN("Failed!");
      break;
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
    ADD_PROGRAM_SCREEN(4);
    // chip erase
    LOG(" - Erasing chip...");
    if (! avrprog->eraseChip()) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(4);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(5);
    // write hex
    LOG(" - Writing hex to chip...");
    if (!avrprog->writeImage(targetimage->image_hexcode,
                            pgm_read_byte(&targetimage->image_pagesize)*64,  // we'll 'bufferwrite' n pages at a time
                            pgm_read_word(&targetimage->chipsize))) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(5);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(6);
    // verify hex
    LOG(" - Verifying hex...");
    if (!avrprog->verifyImage(targetimage->image_hexcode)){
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(6);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(7);
    // Write EEPROM
    LOG(" - Writing eeprom to chip...");
    if (!avrprog->writeEEPROM(targetimage->eeprom_code,
                            pgm_read_byte(&targetimage->eeprom_pagesize),  // we'll 'bufferwrite' n pages at a time
                            pgm_read_word(&targetimage->eeprom_size))) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(7);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(8);
    // Verify EEPROM
    LOG(" - Verifying eeprom...");
    if (!avrprog->verifyEEPROM(targetimage->eeprom_code)) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(8);
      break;
    }
    LOGLN("OK!");
    
    LOG("\nTook (ms): "); 
    LOGLN(millis()-stamp);
    POWER_CYCLE();
    last_programming_status = true;
    ADD_FINISH_SCREEN(9);
  }
  enter_prog = false;
  if (!button_state){
    ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
  }
  // ADD CODE change to main screen
  vTaskDelete(NULL);
}

void screen_task(void *arg){
  LOGLN("start screen task");
  Screen *screen = new Screen();
  TickType_t xLastWakeTime = xTaskGetTickCount();
  uint8_t frame = 0;
  for (;;){
    switch (current_screen.screen){
      case screenWindow::WELCOME:
        skip = false;
        screen->printScrollVerticalTextInRestrictedArea("Sure Grip Controls Inc.'s Proprietary Programmer", 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
        screen->refresh();
        while ((xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(3000)) && !skip){
          vTaskDelay(pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        // wait until next screen
        while(!get_next_screen()){
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::READY_TO_PROGRAM:
        while(!get_next_screen()){
          screen->printScrollVerticalTextInRestrictedArea(targetimage->image_name , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;


      case screenWindow::PROGRAM:
        if (debug_mode){
          while(!get_next_screen()){
            screen->printScrollVerticalTextInRestrictedArea(progress_description[current_screen.programming_stage] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
        } else {
          while(!get_next_screen()){
            screen->displayProgressBar(current_screen.programming_stage, frame);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          
        }
        
      break;

      case screenWindow::FINISH_PROGRAM:
        skip = false;
        xLastWakeTime = xTaskGetTickCount();
        if (!debug_mode){
          // normal mode
          screen->clearDisplay();
          screen->displayFinishProgramIcon(last_programming_status);
          while ((xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(3000)) && !skip){
            screen->printScrollVerticalTextInRestrictedArea(status_short[current_screen.programming_stage] , 64, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
            screen->refresh();
            vTaskDelay(pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          // wait until next screen
          while(!get_next_screen()){
            screen->printScrollVerticalTextInRestrictedArea(status_short[current_screen.programming_stage] , 64, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
        } else {
          // debug mode
          while ((xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(3000)) && !skip){
            screen->printScrollVerticalTextInRestrictedArea(status_full[current_screen.programming_stage] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
            screen->refresh();
            vTaskDelay(pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          // wait until next screen
          while(!get_next_screen()){
            screen->printScrollVerticalTextInRestrictedArea(status_full[current_screen.programming_stage] , 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, text_cursor);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
        }
        
      break;
    }
  }
  vTaskDelete(NULL);
}

void progBtnCb(void *button_handle, void *usr_data){
  LOGLN("button press");
  skip = true;
  button_state = true;
  if (!wifi_mode && current_screen.screen != screenWindow::WELCOME && !enter_prog){
    // start programming
    enter_prog = true;
    xTaskCreate(programming_task, "programming_task", 4096, NULL, 1, &programming_taskTH);
  }
}

void endprogBtnCb(void *button_handle, void *usr_data){
  LOGLN("button release");
  button_state = false;
  if (!wifi_mode){
    if (!enter_prog){
      ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
      // ADD CODE change to main screen
    }
  }
}


void usbPlugCb(void *button_handle, void *usr_data){
  LOGLN("usb plug");
  usb_connected = true;
}

void usbUnplugCb(void *button_handle, void *usr_data){
  LOGLN("usb unplug");
  usb_connected = false;
}


void setup() {
  Serial.begin(115200);
  LOGLN("--------------");
  LOGLN("JLG Programmer");
  
  screenQueue = xQueueCreate(10, sizeof(screen_t));

  pinMode(AVR_POWER, OUTPUT);
  pinMode(USB_DETECT, INPUT_PULLUP);
  digitalWrite(AVR_POWER, HIGH);
  led = new LED();
  if (digitalRead(PROG_BTN) == LOW){
    button_state = true;
  }
  Button* prog_btn = new Button(static_cast<gpio_num_t>(PROG_BTN), false);
  prog_btn->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
  prog_btn->attachPressDownEventCb(&progBtnCb, NULL);
  prog_btn->attachPressUpEventCb(&endprogBtnCb, NULL);

  Button* usb_detect = new Button(static_cast<gpio_num_t>(USB_DETECT), false);
  usb_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
  usb_detect->attachPressDownEventCb(&usbPlugCb, NULL);
  usb_detect->attachPressUpEventCb(&usbUnplugCb, NULL);

  skip = false;
  xTaskCreate(screen_task, "screen_task", 4096, NULL, 1, &screen_taskTH);

  // data preparation
  uint8_t* elfFile = (uint8_t*)malloc(MAX_ELF_SIZE * sizeof(uint8_t));
  hexFile = (char*)malloc(MAX_HEX_SIZE * sizeof(char));
  eepFile = (char*)malloc(MAX_EEP_SIZE * sizeof(char));
  chipName = (char*)malloc(MAX_CHIP_NAME * sizeof(char));
  // read saved firmware files
  String fileList[MAX_FILE_IN_FOLDER];
  uint8_t fileCount;
  Storage* storage = new Storage();
  if (storage->listFilesInFolder("firmware", fileList, &fileCount)){
    if (fileCount > 0){
      ELF_parser *elf = new ELF_parser();
      // Parse the ELF file into .hex and .eep files
      int i=0;
      LOG("\nOpening file ");
      LOGLN(fileList[i]);
      size_t elfDataSize, hexUsage, eepUsage;
      if (storage->readFile("firmware", fileList[i], elfFile, &elfDataSize)){
        elf->parseELF(elfFile, elfDataSize, chipName, &chipNameSize, 
                      hexFile, &hexDataSize, eepFile, &eepDataSize, &hexUsage, &eepUsage);
      }
      free(elfFile);
      // free(hexFile);
      // free(eepFile);
      // free(chipName);
    } else {
      LOGLN("No firmware found");
    }
  } else {
    LOGLN("Unexpected error when opening firmware folder");
  }

  // size_t usedBytes, totalBytes;
  // float usedPercentage;
  // storage->getUsage(&usedBytes, &totalBytes, &usedPercentage);

  // device ready
  if (!wifi_mode){
    ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
  }
  
  
}

void loop(){};

// Device will sleeps after 15 mins of no use
//    _Press button to wake up device
//    -Short press again to program manually or
//    _Clip on JLG board to start programming automatically from sleep mode
//    _Unclip will sleep the device and change LED back to flashing green
//    _Reset + hold prog button to enter WiFi mode (busy LED solid on) while not programming
//    _Exit WiFi mode on 5-sec long press or auto exit after 15 minutes

// LED patterns:
//          _Solid Blue:  WiFi mode
//          _Solid Purple: programming
//          _Flashing Green: Programming successful
//          _Flashing Red: Programming failed:
//                _no connection 
//                _cannot read fuses
//                _mismatch chip
//                _verified hex or eeprom failed
//          _Flashing White: device is ready to program
