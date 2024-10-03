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
#include "server.hpp"
// #include "FS.h"
// #include <LITTLEFS.h>

LED *led;

void serverEvent(ServerEvent event){
  switch (event){
    case ServerEvent::CONNECTED:
      LOGLN("Someone is connected to WiFi");
      ADD_SCREEN(screenWindow::WIFI_CONNECTED);
    break;

    case ServerEvent::DISCONNECTED:
      LOGLN("Someone is disconnected from WiFi");
      ADD_SCREEN(screenWindow::WIFI_UNCONNECTED);
    break;

    case ServerEvent::ACCESSED:
      LOGLN("Someone is accessing website");
      ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
    break;
  }
}

void programming_task(void *arg){
  LOGLN("start programming task");
  Serial2.setPins(RX_UDPI, TX_UPDI);
  Adafruit_AVRProg *avrprog = new Adafruit_AVRProg();
  avrprog->setUPDI(&Serial2, 921600, AVR_POWER);
  last_programming_status = false;
  while(!last_programming_status){
    LOGLN("------------------------------");
    LOG("Firmware ");
    LOGLN(firmwareName);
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
    DeviceIdentification* device;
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
        device = avrprog->updi_chip_lookup(signature, NULL);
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
    if (compareStrings(device->longname, expectedChipName)) {
      LOG("Failed!");
      LOGF("This chip is %s. The firmware is for %s", device->longname, expectedChipName);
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
    if (!avrprog->writeImage((const byte*)hexFile,
                            pgm_read_byte(&image_pagesize)*64,  // we'll 'bufferwrite' n pages at a time
                            pgm_read_word(&chipsize))) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(5);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(6);
    // verify hex
    LOG(" - Verifying hex...");
    if (!avrprog->verifyImage((const byte*)hexFile)){
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(6);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(7);
    // Write EEPROM
    LOG(" - Writing eeprom to chip...");
    if (!avrprog->writeEEPROM((const byte*)eepFile,
                            pgm_read_byte(&eeprom_pagesize),  // we'll 'bufferwrite' n pages at a time
                            pgm_read_word(&eeprom_size))) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(7);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(8);
    // Verify EEPROM
    LOG(" - Verifying eeprom...");
    if (!avrprog->verifyEEPROM((const byte*)eepFile)) {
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
  uint16_t cursor1, cursor2,cursor3, cursor4;
  for (;;){
    // LOGF("Free heap memory: %d bytes\n", ESP.getFreeHeap());
    // LOGF("Max heap block: %d bytes\n", ESP.getMaxAllocHeap());
    screen->clearDisplay();
    switch (current_screen.screen){
      case screenWindow::WELCOME:
        skip = false;
        screen->printScrollVerticalTextInRestrictedArea("Sure Grip Controls Inc.'s Proprietary Programmer", 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, cursor1);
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
        {
        int dotIndex = String(firmwareName).lastIndexOf('.');
        String shortenFirmwareName = (dotIndex > 0) ? String(firmwareName).substring(0, dotIndex) : firmwareName;
        if (!debug_mode){
          while(!get_next_screen()){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(shortenFirmwareName.c_str() , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
        } else {
          while(!get_next_screen()){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(firmwareName.c_str() , 0, SCREEN_WIDTH, 16, 32, cursor1);
            screen->printScrollVerticalTextInRestrictedArea(expectedChipName , 0, SCREEN_WIDTH, 32, 48, cursor2);
            screen->printScrollVerticalTextInRestrictedArea((".hex: " + String(hexDataSize) + "B | .epp: " + String(eepDataSize) + "B").c_str() , 0, SCREEN_WIDTH, 48, 64, cursor3);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
        }
        }
      break;


      case screenWindow::PROGRAM:
        if (debug_mode){
          while(!get_next_screen()){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(progress_description[current_screen.programming_stage] , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
        } else {
          while(!get_next_screen()){
            screen->showStatusBar();
            screen->displayLoading(frame);
            screen->printScrollVerticalTextInRestrictedArea((String(current_screen.programming_stage*10+10) + "%").c_str(), 48, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          
        }
        
      break;

      case screenWindow::FINISH_PROGRAM:
        skip = false;
        xLastWakeTime = xTaskGetTickCount();
        if (debug_mode){
          while ((xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(3000)) && !skip){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(status_full[current_screen.programming_stage] , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelay(pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          // wait until next screen
          while(!get_next_screen()){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(status_full[current_screen.programming_stage] , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          
        } else {
          screen->displayFinishProgramIcon(last_programming_status);
          while ((xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(3000)) && !skip){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(status_short[current_screen.programming_stage] , 48, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelay(pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          // wait until next screen
          while(!get_next_screen()){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(status_short[current_screen.programming_stage] , 48, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
        }
      break;

      case screenWindow::WIFI_UNCONNECTED:
        while(!get_next_screen()){
          screen->showStatusBar();
          screen->displayWiFi(frame);
          screen->printScrollHorizontalTextInRestrictedArea(WIFI_NAME, 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/4, cursor1);
          screen->printScrollHorizontalTextInRestrictedArea(WIFI_PASS, 48, SCREEN_WIDTH, 16+3*(SCREEN_HEIGHT-16)/4, cursor2);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::WIFI_CONNECTED:
        xLastWakeTime = xTaskGetTickCount();
        while(!check_next_screen() && (xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(5000))){
          screen->showStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea("A device is connecting", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        xLastWakeTime = xTaskGetTickCount();
        while(!check_next_screen() && (xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(5000))){
          screen->showStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea("Still loading", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        while(!check_next_screen()){
          screen->showStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea(localIP.c_str(), 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        get_next_screen();
      break;

      case screenWindow::BROWSER_ACCESSED:
        while(!get_next_screen()){
          screen->showStatusBar();
          screen->displayAccessed(frame);
          screen->printScrollHorizontalTextInRestrictedArea("Continue on the website", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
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
  LOGLN(DEVICE_NAME);
  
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

  // read saved firmware files
  String fileList[MAX_FILE_IN_FOLDER];
  uint8_t fileCount;
  Storage* storage = new Storage();
  ELF_parser *elf = new ELF_parser(storage);
  if (storage->listFilesInFolder(FIRMWARE_FOLDER, fileList, fileCount)){
    if (fileCount > 0){
      firmwareName = storage->getSelectedFileName();
      if (firmwareName == ""){
        // no firmware hasn't been selected. Choose 1st of the list for now
        firmwareName = fileList[0];
        storage->updateSelectedFirmware(firmwareName);
      }
      LOG("\nOpening file ");
      LOGLN(firmwareName);      
      // data preparation
      hexFile = (char*)malloc(MAX_HEX_SIZE * sizeof(char));
      eepFile = (char*)malloc(MAX_EEP_SIZE * sizeof(char));
      expectedChipName = (char*)malloc(MAX_CHIP_NAME * sizeof(char));
      size_t fileSize, hexUsage, eepUsage;
      if (!storage->readFileSize("firmware", firmwareName, fileSize)){
        // some how selected firmware disappear. Choose another firmware for now
        LOGF("Selected firmware %s doesn't exist", firmwareName.c_str());
        firmwareName = fileList[0];
        storage->updateSelectedFirmware(firmwareName);
        LOGF("Select a different firmware %s", firmwareName.c_str());
      } else {
        if (fileSize == 0){
          // empty data file, need to be removed and select a different file here
          LOGF("Selected firmware %s is empty", firmwareName.c_str());
          storage->deleteFirmware(firmwareName);
          firmwareName = fileList[0];
          storage->updateSelectedFirmware(firmwareName);
          LOGF("Select a different firmware %s", firmwareName.c_str());
        }
      }
      elf->loadFile("firmware", firmwareName);
      elf->parseELF(expectedChipName, chipNameSize, hexFile, hexDataSize, eepFile, eepDataSize, hexUsage, eepUsage);
      LOGF("This firmware is for %s\n\n", expectedChipName);
      device_ready = true;
    } else {
      LOGLN("No firmware found");
    }
  } else {
    LOGLN("Unexpected error when opening firmware folder");
  }

  // device ready
  if (!device_ready && !wifi_mode){
    wifi_mode = true;
  }
  if (!wifi_mode){
    // programmer mode
    ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
  } else {
    // clean up RAM
    free(hexFile);
    free(eepFile);
    free(expectedChipName);

    Website* website = new Website(storage, elf);
    website->start(serverEvent);
    // WiFi mode
    ADD_SCREEN(screenWindow::WIFI_UNCONNECTED);

  }
  vTaskDelete(NULL);
}

void loop(){};

// Device will sleeps after 15 mins of no use
//    _Press button to wake up device
//    -Short press again to program manually or
//    _Clip on JLG board to start programming automatically from sleep mode
//    _Unclip will sleep the device and change LED back to flashing green
//    _Reset + hold prog button to enter WiFi mode (busy LED solid on) while not programming
//    _Exit WiFi mode via website or 5-sec long press or auto exit after 15 minutes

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
