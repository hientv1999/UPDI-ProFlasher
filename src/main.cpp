// UPDI programming
#include <Arduino.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include <HardwareSerial.h>
#include <FastLED.h>
#include "SparkFun_LIS2DH12.h"
#include "Adafruit_AVRProg.h"
#include "Button.h"
#include "screen.hpp"
#include "config.hpp"
#include "languages.hpp"
#include "globals.h"
#include "elf_parser.hpp"
#include "storage.hpp"
#include "server.hpp"
#include "buzzer.hpp"

CRGB leds[1];
SPARKFUN_LIS2DH12 accel;
Storage* storage;

String formatWithColons(uint32_t number) {
  String formattedString = String(number); // Convert number to string
  String result = "";
  int length = formattedString.length();
  int count = 0;

  // Loop through the string in reverse
  for (int i = length - 1; i >= 0; i--) {
      result = formattedString[i] + result; // Append current character to result
      count++;

      // Add a colon every 3 digits, but not at the start
      if (count % 3 == 0 && i != 0) {
          result = "," + result; // Add colon
      }
  }

  return result;
}

void sleepTimerCallback(TimerHandle_t xTimer){
  if (charging){
    device_standby = true;
    ADD_SCREEN(screenWindow::CHARGING);
  } else {
    LOGLN("Sleep now");
    ADD_SCREEN(screenWindow::SLEEP);
  }
  
}

void chargeStatusCallback(TimerHandle_t xTimer){
  if (battery_taskTH != NULL){
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xTaskNotifyFromISR(battery_taskTH, 1, eSetValueWithOverwrite, &xHigherPriorityTaskWoken);
  }
}

void longPressCallback(TimerHandle_t xTimer){
  LOGLN("Long press");
  long_press = true;
  if (wifi_mode){
    ESP.restart();
  } else {
    if (engineer_mode){
      // enable switch firmware
      switch_fw = !switch_fw;
      if (switch_fw){
        ADD_SCREEN(screenWindow::SWITCH_FIRMWARE);
      } else {
        ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
      }
    }
  }
}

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
  ON_UPDI();
  xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::PROGRAMMING), eSetValueWithOverwrite);
  Serial2.setPins(RX_UDPI, TX_UPDI);
  Adafruit_AVRProg *avrprog = new Adafruit_AVRProg(storage, selected_fw_name);
  avrprog->setUPDI(&Serial2, 900000, UPDI_EN);
  last_programming_status = false;
  while(!last_programming_status){
    LOGLN("------------------------------");
    LOG("Firmware ");
    LOGLN(selected_fw_name);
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
    bool device_good = false;
    for(;;) {
      LOG(" - Reading signature...");
      signature = avrprog->readSignature();
      // if (avrprog->g_updi.initialized && !avrprog->g_updi.unlocked) {
      //   avrprog->UPDIunlock();
      //   LOGLN("Unlocked chip");
      // }
      if ((signature != 0) && signature != 0xFFFF) {
        LOGLN("OK");
        LOG("\t");
        device = avrprog->updi_chip_lookup(signature, NULL);
        LOGLN(device->longname);
        device_good = true;
        break;
      } else {
        LOGLN("Failed!");
        ADD_FINISH_SCREEN(1);
        break;
      }
      delay(10);
    }
    if (!device_good) break;
    ADD_PROGRAM_SCREEN(2);
    // Signature checking with image
    LOG(" - Checking signature...");
    if (strcmp(expectedChipName, device->longname) == 0) {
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
    if (!avrprog->writeImage(hexUsage, cur_fw_on_external)) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(5);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(6);
    // verify hex
    LOG(" - Verifying hex...");
    if (!avrprog->verifyImage(hexUsage, cur_fw_on_external)){
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(6);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(7);
    // Write EEPROM
    LOG(" - Writing eeprom to chip...");
    
    if (!avrprog->writeEEPROM(eepUsage, cur_fw_on_external)) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(7);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(8);
    // Verify EEPROM
    LOG(" - Verifying eeprom...");
    if (!avrprog->verifyEEPROM(eepUsage, cur_fw_on_external)) {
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
  if (last_programming_status){
    xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::SUCCESS), eSetValueWithOverwrite);
    xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::SUCCESS), eSetValueWithOverwrite);
  } else {
    xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::FAILED), eSetValueWithOverwrite);
    xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::FAIL), eSetValueWithOverwrite);
  }
  // OFF_UPDI();
  vTaskDelete(NULL);
}

void update_batt(){
  int adcReading = 0;
  for (int i = 0; i < 10; i++) {
      adcReading += analogRead(BATT_ADC);
  }
  batt_voltage = 0.1 * (adcReading / 10.0 * 3.3 / 4095 * 15.1 / 10) + (1-0.1)*batt_voltage;
  
  const float* levels = charging ? battLevelsCharging : battLevels;
  int levelsCount = sizeof(battLevels) / sizeof(battLevels[0]);
  for (int i = 0; i < levelsCount; i++) {
    if (batt_voltage < levels[i]) {
      if (charging){
        if ((i * 100) / levelsCount > battery_level){
          battery_level = (i * 100) / levelsCount;  // Map level to percentage
        }
      } else {
        if ((i * 100) / levelsCount < battery_level){
          battery_level = (i * 100) / levelsCount;  // Map level to percentage
        }
      }
      LOGF("Voltage: %.2fV, Level: %d%%\n", batt_voltage, battery_level);
      return;
    }
  }
  if (charging){
    battery_level = 90;
  } else {
    battery_level = 100;  // Fully charged
  }
  LOGF("Voltage: %.2fV, Level: %d%%\n", batt_voltage, battery_level);
}


void screen_task(void *arg){
  LOGLN("start screen task");
  Screen *screen = new Screen();
  screen->setContrast(screen_brightness);
  TickType_t xLastWakeTime = xTaskGetTickCount();
  uint8_t frame = 0;
  uint8_t frame_usb = 0;
  uint8_t frame_sd = 0;
  uint16_t long_frame = 0;
  uint16_t cursor1, cursor2,cursor3, cursor4;
  get_next_screen();
  for (;;){
    screen->clearDisplay();  
    switch (current_screen.screen){   
      case screenWindow::WELCOME:
        skip = false;
        screen->setOrientation(screen_flipped);
        long_frame = SCREEN_WIDTH/2;
        xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::STARTUP), eSetValueWithOverwrite);
        while (long_frame > 0){
          screen->displayPointToLine(long_frame);
          long_frame -= 4;
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        while (long_frame <= SCREEN_HEIGHT/2+4){
          screen->clearDisplay();
          screen->printScrollVerticalTextInRestrictedArea(deviceName, 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, cursor1);
          screen->displayLineToRect(long_frame);
          long_frame += 4;
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        frame = 0;
        while (frame <= 50 && !skip && !wifi_mode){
          frame ++;
          screen->printScrollVerticalTextInRestrictedArea(deviceName, 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        // wait until next screen
        while(!get_next_screen()){
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::USB_PLUG:
      {
        if (frame_usb == 0){
          frame_usb = 128;
        } 
        xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::USB_PLUG), eSetValueWithOverwrite);
        bool next_screen_pending = get_next_screen();
        while (frame_usb > 0 && !(next_screen_pending && (current_screen.screen == screenWindow::USB_UNPLUG))){
          if (!next_screen_pending){
            next_screen_pending = get_next_screen();
          }
          screen->displayPlugInUSB(frame_usb);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      }
      break;

      case screenWindow::CHARGING:
      {
        bool show_next_bar = false;
        TickType_t last_toggle = xTaskGetTickCount();
        while (!get_next_screen()){
          screen->displayChargingStandby(show_next_bar);
          screen->refresh();
          if (xTaskGetTickCount() - last_toggle >= configTICK_RATE_HZ){
            show_next_bar = !show_next_bar;
            last_toggle = xTaskGetTickCount();
          }
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      }
      break;

      case screenWindow::USB_UNPLUG:
      {
        if (frame_usb >= 128){
          frame_usb = 0;
        }
        xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::USB_UNPLUG), eSetValueWithOverwrite);
        bool next_screen_pending = get_next_screen();
        while (frame_usb < 128 && !(next_screen_pending && (current_screen.screen == screenWindow::USB_PLUG))){
          if (!next_screen_pending){
            next_screen_pending = get_next_screen();
          }
          screen->displayUnPlugUSB(frame_usb);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        if (frame_usb >= 128 && device_standby){
          ADD_SCREEN(screenWindow::SLEEP);
          get_next_screen();
        }
      }
      break;

      case screenWindow::SD_PLUG:
      { 
        xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::SD_PLUG), eSetValueWithOverwrite);
        if (frame_sd >= 64){
          frame_sd = 0;
        }
        bool next_screen_pending = get_next_screen();
        while (frame_sd < 64 && !(next_screen_pending && (current_screen.screen == screenWindow::SD_UNPLUG))){
          if (!next_screen_pending){
            next_screen_pending = get_next_screen();
          }
          screen->displayPlugInSD(frame_sd);
          switch (ext_card_status){
            case SDStatus::SUCCESS:
              if (totalExternal > 0){
                screen->printScrollHorizontalTextInRestrictedArea(external_card_type, 64, SCREEN_WIDTH, 16, cursor1);
                screen->printScrollHorizontalTextInRestrictedArea((String(totalExternal/1024.0/1024.0/1024.0, 2)+"GB").c_str(), 64, SCREEN_WIDTH, 32, cursor2);
                screen->printScrollHorizontalTextInRestrictedArea((String(usedExternal*100/totalExternal, 2)+"%").c_str(), 64, SCREEN_WIDTH, 48, cursor3);  
              } 
            break;

            case SDStatus::MOUNT_FAIL:
              screen->printScrollVerticalTextInRestrictedArea("Invalid format", 64, SCREEN_WIDTH, 0, SCREEN_HEIGHT, cursor1);
            break;

            case SDStatus::NO_CARD:
              screen->printScrollVerticalTextInRestrictedArea("Invalid type", 64, SCREEN_WIDTH, 0, SCREEN_HEIGHT, cursor1);
            break;
          }
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      }
      break;

      case screenWindow::SD_UNPLUG:
      {
        xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::SD_UNPLUG), eSetValueWithOverwrite);
        if (frame_sd == 0){
          frame_sd = 64;
        }
        bool next_screen_pending = get_next_screen();
        while (frame_sd > 0 && !(next_screen_pending && (current_screen.screen == screenWindow::SD_PLUG))){
          if (!next_screen_pending){
            next_screen_pending = get_next_screen();
          }
          screen->displayUnPlugSD(frame_sd);
          screen->printScrollVerticalTextInRestrictedArea("No Ext Storage", 64, SCREEN_WIDTH, 0, SCREEN_HEIGHT, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      }
      break;

      case screenWindow::UPDATE_ORIENTATION:
        screen->setOrientation(screen_flipped);
        while(!get_next_screen()){
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::UPDATE_BRIGHTNESS:
        screen->setContrast(screen_brightness);
        while(!get_next_screen()){
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::BUSY:
        frame = 0;
        while(!get_next_screen()){
          screen->displayProcessingFile(frame);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::SWITCH_FIRMWARE:
        while (!get_next_screen()){
          screen->showStatusBar();
          screen->printScrollHorizontalTextInRestrictedArea(selected_fw_name , 0, SCREEN_WIDTH, 24+(CHAR_HEIGHT)/2, cursor1);
          screen->printScrollHorizontalTextInRestrictedArea((String(selected_fw_id+1) + "/" + String(firmwareCount)).c_str() , 0, SCREEN_WIDTH, 40+(CHAR_HEIGHT)/2, cursor1);  
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        xTaskNotify(storage_taskTH, static_cast<uint8_t>(storageAction::LOAD_FW), eSetValueWithoutOverwrite);
      break;

      case screenWindow::READY_TO_PROGRAM:
        xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::READY), eSetValueWithOverwrite);
        cursor1 = 0;
        cursor2 = 0;
        cursor3 = 0;
        while(!get_next_screen()){
          screen->showStatusBar();
          if (engineer_mode){
            screen->printScrollHorizontalTextInRestrictedArea(selected_fw_name , 0, SCREEN_WIDTH, 16+(CHAR_HEIGHT)/2, cursor1);
            screen->printScrollHorizontalTextInRestrictedArea(expectedChipName , 0, SCREEN_WIDTH, 32+(CHAR_HEIGHT)/2, cursor2);
            screen->printScrollHorizontalTextInRestrictedArea((".hex: " + formatWithColons(hexUsage) + " bytes | .epp: " + formatWithColons(eepUsage) + " bytes").c_str() , 0, SCREEN_WIDTH, 48+(CHAR_HEIGHT)/2, cursor3);
          } else {
            screen->printScrollVerticalTextInRestrictedArea(selected_fw_name , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
          }
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::DETECTING_AUTO:
        xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::DETECTING), eSetValueWithOverwrite);
        while(!get_next_screen()){
          screen->showStatusBar();
          screen->printScrollVerticalTextInRestrictedArea("Detecting board..." , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::PROGRAM:
        if (engineer_mode){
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
        if (engineer_mode){
          // wait until next screen
          while(!get_next_screen()){
            screen->showStatusBar();
            screen->printScrollVerticalTextInRestrictedArea(status_full[current_screen.programming_stage] , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
          
        } else {
          screen->displayFinishProgramIcon(last_programming_status);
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
          screen->printScrollHorizontalTextInRestrictedArea(deviceName, 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/4, cursor1);
          screen->printScrollHorizontalTextInRestrictedArea(WIFI_PASS, 48, SCREEN_WIDTH, 16+3*(SCREEN_HEIGHT-16)/4, cursor2);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::WIFI_CONNECTED:
        cursor1 = 1;
        while(!check_next_screen() && cursor1 != 0){
          screen->showStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea("A device is connecting", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        cursor1 = 1;
        while(!check_next_screen() && cursor1 != 0){
          screen->showStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea("Still loading", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        while(!check_next_screen()){
          screen->showStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea(localIP, 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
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

      case screenWindow::UPLOADING_FIRMWARE:
        while(!get_next_screen()){
          screen->showStatusBar();
          screen->displayUpload(frame);
          if (upload_perc < 100){
            screen->printScrollHorizontalTextInRestrictedArea((String(upload_perc) + "%").c_str(), 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          } else {
            screen->printScrollHorizontalTextInRestrictedArea("Reading...", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          }
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::UPDATING_DEVICE_FW:
        while(!get_next_screen()){
          screen->showStatusBar();
          screen->displayUpdate(frame);
          screen->printScrollHorizontalTextInRestrictedArea((String(update_perc) + "%").c_str(), 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::UPDATE_SUCCESS:
        screen->showStatusBar();
        for (int i=3; i> 0; i--){
          screen->printScrollVerticalTextInRestrictedArea(("Device restart in " + String(i)).c_str(), 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
          screen->refresh();
          vTaskDelay(configTICK_RATE_HZ);
        }
        ESP.restart();
      break;
      
      case screenWindow::SLEEP:
        screen->clearDisplay();
        screen->refresh();
        cursor1 = 0;
        xLastWakeTime = xTaskGetTickCount();
        while (xTaskGetTickCount() - xLastWakeTime <= configTICK_RATE_HZ){
          screen->printScrollHorizontalTextInRestrictedArea("Goodbye", 0, SCREEN_WIDTH, SCREEN_HEIGHT/2, cursor1);
          screen->refresh();
          vTaskDelay(pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        uint16_t frame = SCREEN_HEIGHT/2 - (SCREEN_HEIGHT/2)%4;
        while (frame > 0){
          screen->printScrollHorizontalTextInRestrictedArea("Goodbye", 0, SCREEN_WIDTH, SCREEN_HEIGHT/2, cursor1);
          screen->displayLineToRect(frame);
          frame -= 4;
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        while (frame < SCREEN_WIDTH/2){
          screen->printScrollHorizontalTextInRestrictedArea("Goodbye", 0, SCREEN_WIDTH, SCREEN_HEIGHT/2, cursor1);
          screen->displayPointToLine(frame);
          frame += 4;
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        screen->clearDisplay();
        screen->turnOffScreen();
        xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::OFF), eSetValueWithOverwrite);
        if (accel_connection) accel.setDataRate(LIS2DH12_POWER_DOWN);
        digitalWrite(EN_5V, LOW);
        digitalWrite(EN_PERI, LOW);
        esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(PROG_BTN), LOW);
        if (usb_connected){
          esp_sleep_enable_ext1_wakeup((1ULL << USB_DETECT), ESP_EXT1_WAKEUP_ALL_LOW);
        } else {
          esp_sleep_enable_ext1_wakeup((1ULL << USB_DETECT), ESP_EXT1_WAKEUP_ANY_HIGH);
        }
        esp_deep_sleep_start();
      break;
    }
  }
  vTaskDelete(NULL);
}

void battery_task(void *arg){
  LOGLN("start battery task"); 
  uint32_t batt_notify_value = 0;
  for (;;){
    if (batt_notify_value == 0){
      LOGLN("check batt");
      if (usb_connected){
        charging = (digitalRead(BATT_FULL) == LOW);
      }
      update_batt();
      if (!charging && battery_level <= 0){
        sleepTimerCallback(NULL);
      }
    } else {
      LOGLN("check charge status");
      charging = (digitalRead(BATT_FULL) == LOW);
      update_batt();
      if (device_standby){
        if (!charging){
          sleepTimerCallback(NULL);
        }
      }
    }
    xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &batt_notify_value, portMAX_DELAY);
  }
}

void led_task(void *arg){
  LOGLN("start led task");
  FastLED.addLeds<WS2812B, LED_DATA, GRB>(leds, 1).setCorrection(UncorrectedColor);
  FastLED.setBrightness(led_brightness);
  FastLED.clear();
  FastLED.show();
  uint32_t led_notify_value;
  CRGB color;
  for (;;){
    xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &led_notify_value, portMAX_DELAY);
    switch (static_cast<ledStatus>(led_notify_value)) {
      case ledStatus::READY:
        color = CRGB::Black;
        break;

      case ledStatus::DETECTING:
        color = CRGB::Turquoise;
        break;

      case ledStatus::PROGRAMMING:
        color = CRGB::White;
        break;

      case ledStatus::FAILED:
        color = CRGB::Red;
        break;

      case ledStatus::SUCCESS:
        color = CRGB::Green;
        break;

      case ledStatus::WIFI:
        color = CRGB::Yellow;
        break;

      case ledStatus::OFF:
        color = CRGB::Black;
        break;
    }
    leds[0] = color;
    FastLED[0].showLeds(led_brightness);
  }
}

void audio_task(void *arg){
  LOGLN("start audio task");
  Buzzer *audio = new Buzzer();
  uint32_t audio_notify_value;
  float testAudioSFX[] = {42.5};
  float startupSFX[] = {39.125, 43.125, 46.125, 50.125, 53.25, 51.5};
  float successSFX[] = {46.125, 50.125, 53.125, 55.125, 58.25, 55.25};
  float failSFX[] = {51.125, 48.125, 45.125, 41.125, 39.25, 36.25};
  float usb_plugSFX[] = {41.125, 44.125, 48.25};
  float usb_unplugSFX[] = {51.125, 46.125, 41.25};
  float sd_plugSFX[] = {39.125, 43.125, 46.125, 49.25, 46.125};
  float sd_unplugSFX[] = {49.25, 46.125, 43.125, 39.125};
  uint8_t note;
  TickType_t  note_duration;
  uint8_t tempo = 60;
  uint8_t melody_len;
  float *melody;
  bool renewMelody = true;
  xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &audio_notify_value, portMAX_DELAY);
  for (;;){  
    if (renewMelody){
      renewMelody = false;
      note = 0;
      switch (static_cast<audioSFX>(audio_notify_value)){
        case audioSFX::TEST_VOLUME:
          melody = testAudioSFX;
          melody_len = sizeof(testAudioSFX)/sizeof(float);
        break;
        
        case audioSFX::STARTUP:
          melody = startupSFX;
          melody_len = sizeof(startupSFX)/sizeof(float);
        break;

        case audioSFX::SUCCESS:
          melody = successSFX;
          melody_len = sizeof(successSFX)/sizeof(float);
        break;

        case audioSFX::FAIL:
          melody = failSFX;
          melody_len = sizeof(failSFX)/sizeof(float);
        break;

        case audioSFX::USB_UNPLUG:
          melody = usb_unplugSFX;
          melody_len = sizeof(usb_unplugSFX)/sizeof(float);
        break;

        case audioSFX::USB_PLUG:
          melody = usb_plugSFX;
          melody_len = sizeof(usb_plugSFX)/sizeof(float);
        break;

        case audioSFX::SD_UNPLUG:
          melody = sd_unplugSFX;
          melody_len = sizeof(sd_unplugSFX)/sizeof(float);
        break;

        case audioSFX::SD_PLUG:
          melody = sd_plugSFX;
          melody_len = sizeof(sd_plugSFX)/sizeof(float);  
        break;
      }
    }
    note_duration = audio->play(melody[note], audio_volume);
    note++;
    if (xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &audio_notify_value, note_duration/tempo*0.95) == pdTRUE){
      // audio switch before finish
      renewMelody = true;
    }
    audio->stop();
    if (!renewMelody){
      if (xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &audio_notify_value, note_duration/tempo*0.05) == pdTRUE){
        // audio switch before finish
        renewMelody = true;
      } else {
        if (note == melody_len){
          xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &audio_notify_value, portMAX_DELAY);
          renewMelody = true;
        }
      }
    }
  }
  vTaskDelete(NULL);
}

void prepareFirmwares(ELF_parser *elf){
  // read saved firmware files
  storage->listFirmware(firmwareList, &firmwareCount, isFwOnExternal);
  // decode any firmware if they are not, remove any corrupted firmware
  for (int i=0; i<firmwareCount; i++){
    if (isFwOnExternal[i] && ext_card_status != SDStatus::SUCCESS) break; // sd card is removed while reading data, can terminate now
    if (storage->isFirmwareExistAndNotDecoded(firmwareList[i], isFwOnExternal[i])){
      if (isFwOnExternal[i] && ext_card_status != SDStatus::SUCCESS) break; // sd card is removed while reading data, can terminate now
      LOGF("\nFirmware %s is not decoded\n", firmwareList[i]);
      elf->loadFile(FIRMWARE_FOLDER, firmwareList[i], isFwOnExternal[i]);
      if (!elf->parseELF()){
        if (isFwOnExternal[i] && ext_card_status != SDStatus::SUCCESS) break; // sd card is removed while reading data, can terminate now
        LOGLN("ELF file data is broken");
        storage->deleteFirmware(firmwareList[i],  isFwOnExternal[i]);
      } else {
        if (isFwOnExternal[i] && ext_card_status != SDStatus::SUCCESS) break; // sd card is removed while reading data, can terminate now
        storage->cleanELF(firmwareList[i], isFwOnExternal[i]);
      }      
    } else {
      if (isFwOnExternal[i] && ext_card_status != SDStatus::SUCCESS) break; // sd card is removed while reading data, can terminate now
      if (!storage->isFirmwareExistAndDecoded(firmwareList[i], isFwOnExternal[i])){
        if (isFwOnExternal[i] && ext_card_status != SDStatus::SUCCESS) break; // sd card is removed while reading data, can terminate now
        LOGF("Firmware %s data corrupted\n", firmwareList[i]);
        storage->deleteFirmware(firmwareList[i], isFwOnExternal[i]);
        LOGF("Deleted firmware %s\n", firmwareList[i]);
      }
    }
  }
  storage->listFirmware(firmwareList, &firmwareCount, isFwOnExternal);
}

void getSelectedFirmware(){
  bool fw_valid = false;
  if (storage->getSelectedFileName(selected_fw_name)){
    for (int i=0; i<firmwareCount; i++){
      if (strcmp(selected_fw_name, firmwareList[i]) == 0){
        selected_fw_id = i;
        fw_valid = true;
        break;
      }
    }
  }
  if (!fw_valid){
    // no firmware hasn't been selected. Choose 1st of the list for now
    selected_fw_id = 0;
    strcpy(selected_fw_name, firmwareList[0]);
    storage->updateString(SELECTED_FIRMWARE, selected_fw_name);
  }
}
void storage_task(void *arg){
  LOGLN("start storage task");
  if (ext_card_plug){
    ADD_SCREEN(screenWindow::SD_PLUG);
  }
  ADD_SCREEN(screenWindow::BUSY);
  ELF_parser *elf = new ELF_parser(storage);
  prepareFirmwares(elf);
  // load selected firmware data
  if (firmwareCount > 0){
    getSelectedFirmware();
    if (storage->isFirmwareExistAndDecoded(selected_fw_name, isFwOnExternal[selected_fw_id])){
      LOG("\nOpening file ");
      LOGLN(selected_fw_name);  
      storage->getFirmwareInfo(selected_fw_name, &hexUsage, &eepUsage, expectedChipName, isFwOnExternal[selected_fw_id]);
      LOGF("This firmware is for %s\n", expectedChipName);
      LOGF("Hex size: %d\n", hexUsage);
      LOGF("Eep size: %d\n\n", eepUsage);
      device_ready = true;
    }
  }

  if (!device_ready){
    wifi_mode = true;
  }
  while (current_screen.screen == screenWindow::WELCOME && !skip){
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  // device ready
  if (wifi_mode){
    LOGLN("Initializing website");
    Website* website = new Website(storage, elf);
    website->start(serverEvent, sleepTimerCallback);
    xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::WIFI), eSetValueWithOverwrite);
    // WiFi mode
    ADD_SCREEN(screenWindow::WIFI_UNCONNECTED);
  } else {
    // programmer mode
    LOGLN("ready to program");
    if (HV_mode) digitalWrite(EN_5V, HIGH);      // HV mode
    ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
  }
  uint32_t storage_notify_value;
  for (;;){
    xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &storage_notify_value, portMAX_DELAY);
    screenWindow current_screen_holder = newest_screen;
    switch (static_cast<storageAction>(storage_notify_value)){
      case storageAction::LOAD_FW:
        storage->updateString(SELECTED_FIRMWARE, selected_fw_name);
        cur_fw_on_external = isFwOnExternal[selected_fw_id];
        storage->getFirmwareInfo(selected_fw_name, &hexUsage, &eepUsage, expectedChipName, cur_fw_on_external);
      break;

      case storageAction::INIT_SD:       
        ADD_SCREEN(screenWindow::BUSY);
        ext_card_status =  storage->initSDcard(false);
        prepareFirmwares(elf);
        ADD_SCREEN(current_screen_holder);
      break;

      case storageAction::DEINIT_SD:
        ADD_SCREEN(screenWindow::BUSY);
        storage->deinitSDcard();
        storage->listFirmware(firmwareList, &firmwareCount, isFwOnExternal);
        getSelectedFirmware();
        ADD_SCREEN(current_screen_holder);
      break;

      case storageAction::FORMAT_SD:
        ADD_SCREEN(screenWindow::BUSY);
        storage->deinitSDcard();
        ext_card_status =  storage->initSDcard(true);
        storage->listFirmware(firmwareList, &firmwareCount, isFwOnExternal);
        getSelectedFirmware();
        ADD_SCREEN(current_screen_holder);
      break;
    }
  }
  vTaskDelete(NULL);
}

void autoProgTimerCallback(TimerHandle_t xTimer){
  if(current_screen.screen != screenWindow::WELCOME){
    if (digitalRead(PROG_AUTO) == LOW && !wifi_mode && !enter_prog){
      // start programming
      enter_prog = true;
      xTaskCreate(programming_task, "programming_task", 3072, NULL, 1, &programming_taskTH);
    } 
  }
}

void battTimerCallback(TimerHandle_t xTimer){
  if (battery_taskTH != NULL){
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xTaskNotifyFromISR(battery_taskTH, 0, eSetValueWithOverwrite, &xHigherPriorityTaskWoken);
  }
}

void progBtnCb(void *button_handle, void *usr_data){
  if (ignore_prog){
    ignore_prog = false;
  } else {
    LOGLN("button press");
    if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
    long_press = false;
    xTimerStart(longPressTimer, 0);
  }  
}

void endProgCb(void *button_handle, void *usr_data){
  LOGLN("button release");
  xTimerStop(longPressTimer, 0);
  if (!long_press){
    LOGLN("short press");
    if (!wifi_mode) {
      if (device_standby){
        device_standby = false;
      } else {
        skip = true;
        if(current_screen.screen != screenWindow::WELCOME){
          if (switch_fw){
            LOGLN("next firmware");
            selected_fw_id = (selected_fw_id + 1) % firmwareCount;
            strcpy(selected_fw_name, firmwareList[selected_fw_id]);
          } else {
            if (!enter_prog){
              if (current_screen.screen == screenWindow::FINISH_PROGRAM){
                ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
              } else {
                // start programming
                enter_prog = true;
                xTaskCreate(programming_task, "programming_task", 4096, NULL, 1, &programming_taskTH);
              }
            } 
          }
        } else {
          if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED){
            // enter wifi mode
            LOGLN("trigger wifi");
            wifi_mode = true;
          }
        }
      }
    }
    
  }
  
}

void progAutoCb(void *button_handle, void *usr_data){
  if (ignore_progAuto){
    ignore_progAuto = false;
  } else {
    LOGLN("detect board");
    if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
    if (!enter_prog){
      skip = true;
      ADD_SCREEN(screenWindow::DETECTING_AUTO);
      xTimerStart(autoProgTimer, 0);
    }
  }
}

void endProgAutoCb(void *button_handle, void *usr_data){
  LOGLN("remove board");
  skip = true;
  if (!enter_prog){
    xTimerStop(autoProgTimer, 0);
    ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
  }
}
void usbPlugCb(void *button_handle, void *usr_data){
  if (!usb_connected){
    LOGLN("usb plug");
    usb_connected = true;
    if (!device_standby){
      screenWindow holder = newest_screen;
      ADD_SCREEN(screenWindow::USB_PLUG);
      ADD_SCREEN(holder);
    } else {
      ADD_SCREEN(screenWindow::USB_PLUG);
    }
    if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
  }
}

void usbUnplugCb(void *button_handle, void *usr_data){
  if (ignore_usbUnplug){
    ignore_usbUnplug = false;
  } else {
    if (usb_connected){
      LOGLN("usb unplug");
      usb_connected = false;
      if (!device_standby){
        screenWindow holder = newest_screen;
        ADD_SCREEN(screenWindow::USB_UNPLUG);
        ADD_SCREEN(holder);
        if (battery_level <= 0){
          sleepTimerCallback(NULL);
        }
      } else {
        ADD_SCREEN(screenWindow::USB_UNPLUG);
      }
      if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
    }
  }
  
}

void chargeStatusCb(void *button_handle, void *usr_data){
  xTimerStart(chargeStatusTimer, 0);
}

void sdcardPlugcb(void *button_handle, void *usr_data){
  if (!ext_card_plug){
    ext_card_plug = true;
    LOGLN("sdcard plug");
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xTaskNotifyFromISR(storage_taskTH, static_cast<uint32_t>(storageAction::INIT_SD), eSetValueWithoutOverwrite, &xHigherPriorityTaskWoken);
    if (!device_standby){
      screenWindow holder = newest_screen;
      ADD_SCREEN(screenWindow::SD_PLUG);
      ADD_SCREEN(holder);
    } else {
      ADD_SCREEN(screenWindow::SD_PLUG);
    }
    if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
  }
}

void sdcardUnplugcb(void *button_handle, void *usr_data){
  if (ext_card_plug){
    ext_card_plug = false;
    ext_card_status = SDStatus::NO_CARD;
    LOGLN("sdcard unplug");
    ext_card_status = SDStatus::NO_CARD;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xTaskNotifyFromISR(storage_taskTH, static_cast<uint32_t>(storageAction::DEINIT_SD),  eSetValueWithoutOverwrite, &xHigherPriorityTaskWoken);
    if (!device_standby){
      screenWindow holder = newest_screen;
      ADD_SCREEN(screenWindow::SD_UNPLUG);
      ADD_SCREEN(holder);
    } else {
      ADD_SCREEN(screenWindow::SD_UNPLUG);
    }
    if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
  }
}

void tiltCb(void *button_handle, void *usr_data){
  if (accel_connection){
    LOGLN("tilt detect");
    int16_t rawY = accel.getRawY();
    LOGLN(rawY);
    bool trigger_flip = false;
    if (rawY > 6000){
      if (screen_flipped){
        screen_flipped = false;
        trigger_flip = true;
        
      }
    } else if (rawY < -6000){
      if (!screen_flipped){
        screen_flipped = true;
        trigger_flip = true;
      }
    }
    if (trigger_flip){
      // update screen orientation
      if (current_screen.screen != screenWindow::UPDATE_ORIENTATION && current_screen.screen != screenWindow::UPDATE_BRIGHTNESS){
        screenWindow holder = newest_screen;
        ADD_SCREEN(screenWindow::UPDATE_ORIENTATION);
        ADD_SCREEN(holder);
      }
    }
  }
  
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  Serial.begin(115200);
  pinMode(UPDI_EN, OUTPUT);
  pinMode(EN_PERI, OUTPUT);
  pinMode(EN_5V, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(BATT_FULL, INPUT);
  pinMode(BATT_ADC, INPUT);
  pinMode(PROG_BTN, INPUT_PULLUP);
  pinMode(PROG_AUTO, INPUT_PULLUP);
  pinMode(CARD_DETECT, INPUT_PULLUP);
  pinMode(ACC_INT, INPUT);
  digitalWrite(EN_PERI, HIGH);    // enable peripherals
  digitalWrite(EN_5V, LOW);       // start at low voltage
  OFF_UPDI();
  LOGLN("--------------");
  ext_card_plug = (digitalRead(CARD_DETECT) == LOW);
  ext_card_status = SDStatus::NO_CARD;
  storage = new Storage();
  LOGLN(deviceName);
  sleepTimer = NULL;
  if (sleep_timer > 0){
    sleepTimer = xTimerCreate("Sleep Timer", pdMS_TO_TICKS(60000*sleep_timer), pdFALSE, (void *) 0, sleepTimerCallback);  
  }
  chargeStatusTimer = xTimerCreate("Charge Timer", pdMS_TO_TICKS(CHARGE_STATUS_TIMER_PERIOD_MS), pdFALSE, (void *) 0, chargeStatusCallback);  
  longPressTimer = xTimerCreate("Btn Timer", pdMS_TO_TICKS(LONG_PRESS_TIMER_MS), pdFALSE, (void *) 0, longPressCallback);  
  autoProgTimer = xTimerCreate("Auto Prog Timer", pdMS_TO_TICKS(auto_prog_delay_ms), pdFALSE, (void *) 0, autoProgTimerCallback);
  battLevelTimer = xTimerCreate("Batt Timer", pdMS_TO_TICKS(CHECK_BATT_PERIOD_MS), pdTRUE, (void *) 0, battTimerCallback);
  xTimerStart(battLevelTimer, 0);
  screenQueue = xQueueCreate(10, sizeof(screen_t));
   
  Wire.begin(SDA_SCREEN, SCL_SCREEN, 400000ul);
  // start gyro
  accel_connection = accel.begin();
  if (accel_connection){
    accel.setDataRate(LIS2DH12_POWER_DOWN);
    accel.setInt1(false);         // enable interrupt on high X/Y
    accel.setIntPolarity(HIGH);   // active high interrupt on IA1/IA2
    accel.setInt1IA1(true);       // enable interrupt on IA1
    accel.setInt1Threshold(40);   // about 45 degree tilt
    accel.setInt1Duration(9);
    accel.getInt1();              // clear interrupt flag 
    accel.setInt1Latch(false);
    accel.setDataRate(LIS2DH12_ODR_400Hz);
    accel.setInt1(true);
    delay(10);
    int16_t rawY = accel.getRawY();
    if (rawY > -3000){
      screen_flipped = false;
    } else {
      screen_flipped = true;
    }
    accel.setDataRate(LIS2DH12_ODR_25Hz);
    LOGLN("Accelerator initialized");
  } else {
    LOGLN("Accelerator failed to init");
  }
  
  esp_sleep_wakeup_cause_t  wakeup_reason = esp_sleep_get_wakeup_cause();
  device_standby = false;
  usb_connected = (digitalRead(USB_DETECT) == HIGH);
  charging = (digitalRead(BATT_FULL) == LOW);
  if (!charging){
    battery_level = 100;
  }
  int adcReading = 0;
  for (int i = 0; i < 10; i++) {
      adcReading += analogRead(BATT_ADC);
  }
  batt_voltage = adcReading / 10.0 * 3.3 / 4095 * 15.1 / 10;
  update_batt();// get first batt level
  if (!charging && battery_level <= 0){
    sleepTimerCallback(NULL);
  } else {
    if (sleepTimer != NULL) xTimerStart(sleepTimer, 0);
  }
  if (wakeup_reason == ESP_SLEEP_WAKEUP_EXT1){
    device_standby = true;
    if (usb_connected){
      ADD_SCREEN(screenWindow::USB_PLUG);
      ADD_SCREEN(screenWindow::CHARGING);
    } else {
      ADD_SCREEN(screenWindow::USB_UNPLUG);
    }
  } else if (wakeup_reason == ESP_SLEEP_WAKEUP_UNDEFINED){
    ADD_SCREEN(screenWindow::WELCOME);  // only welcome if we reset
  }
  Button* prog_btn = new Button(static_cast<gpio_num_t>(PROG_BTN), false);
  if (digitalRead(PROG_BTN) == LOW) ignore_prog = true;
  prog_btn->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
  prog_btn->attachPressDownEventCb(&progBtnCb, NULL);
  prog_btn->attachPressUpEventCb(&endProgCb, NULL);

  Button* prog_auto = new Button(static_cast<gpio_num_t>(PROG_AUTO), false);
  if (digitalRead(PROG_AUTO) == LOW) ignore_progAuto = true;
  prog_auto->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
  prog_auto->attachPressDownEventCb(&progAutoCb, NULL);
  prog_auto->attachPressUpEventCb(&endProgAutoCb, NULL);

  Button* usb_detect = new Button(static_cast<gpio_num_t>(USB_DETECT), false);
  if (digitalRead(USB_DETECT) == LOW) ignore_usbUnplug = true;
  usb_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
  usb_detect->attachPressDownEventCb(&usbUnplugCb, NULL);
  usb_detect->attachPressUpEventCb(&usbPlugCb, NULL);

  Button* charge_detect = new Button(static_cast<gpio_num_t>(BATT_FULL), false);
  charge_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
  charge_detect->attachPressDownEventCb(&chargeStatusCb, NULL);
  charge_detect->attachPressUpEventCb(&chargeStatusCb, NULL);

  Button* sdcard_detect = new Button(static_cast<gpio_num_t>(CARD_DETECT), false);
  sdcard_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
  sdcard_detect->attachPressDownEventCb(&sdcardPlugcb, NULL);
  sdcard_detect->attachPressUpEventCb(&sdcardUnplugcb, NULL);

  if (accel_connection){
    Button* tilt_detect = new Button(static_cast<gpio_num_t>(ACC_INT), false);
    tilt_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_press_ms);
    tilt_detect->attachPressUpEventCb(&tiltCb, NULL);
  }
  xTaskCreate(led_task, "led_task", 2048, NULL, 2, &led_taskTH);
  xTaskCreate(audio_task, "audio_task", 2304, NULL, 2, &audio_taskTH);
  xTaskCreate(screen_task, "screen_task", 2304, NULL, 2, &screen_taskTH);
  xTaskCreate(battery_task, "battery_task", 2304, NULL, 2, &battery_taskTH);

  while (device_standby) vTaskDelay(pdMS_TO_TICKS(50));   // wait until device standby is over
  xTaskCreate(storage_task, "storage_task", 3328, NULL, 2, &storage_taskTH);
  wifi_mode = false;
  skip = false;
  vTaskDelete(NULL);
}

void loop(){};

// Device will sleeps after inactivity for an amount of time (adjustable)
//    _Press program button to wake up device
//    -Short press to program manually or clip on board to start programming automatically
//    _Reset + press program button during loading screen to enter WiFi mode
//    _Exit WiFi mode manually by long press program button or auto exit after inactivity for an amount of time

// LED patterns:
//          _Yellow: WiFi mode
//          _Turquoise: Detecting board to program
//          _White: programming
//          _Green: Programming successful
//          _Red: Programming failed:
//                _no connection 
//                _cannot read fuses
//                _mismatch chip
//                _verified hex or eeprom failed
