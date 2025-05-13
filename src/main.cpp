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

void setLED(CRGB color){
  leds[0] = color;
  FastLED[0].showLeds(led_brightness);
}

void sleepTimerCallback(TimerHandle_t xTimer){
  ADD_SCREEN(screenWindow::SLEEP);
  LOGLN("Sleep now");
}

void batteryLevelCallback(TimerHandle_t xTimer){
  LOGLN("check batt");
  int adcTotal = 0;
  for (int i = 0; i < 10; i++) {
      adcTotal += analogRead(BATT_ADC);
      vTaskDelay(10);  // Small delay for stable readings
  }
  float voltage = adcTotal / 10.0 * 3.3 / 4095 * 15.1 / 10;
  const float* levels = charging ? battLevelsCharging : battLevels;
  int levelsCount = sizeof(battLevels) / sizeof(battLevels[0]);
  for (int i = 0; i < levelsCount; i++) {
    if (voltage < levels[i]) {
      if (charging){
        if ((i * 100) / levelsCount > battery_level){
          battery_level = (i * 100) / levelsCount;  // Map level to percentage
        }
      } else {
        if ((i * 100) / levelsCount < battery_level){
          battery_level = (i * 100) / levelsCount;  // Map level to percentage
        }
      }
      return;
    }
  }
  if (charging){
    battery_level = 90;
  } else {
    battery_level = 100;  // Fully charged
  }
}

void chargeStatusCallback(TimerHandle_t xTimer){
  LOGLN("check charge status");
  charging = (digitalRead(BATT_FULL) == LOW);
  batteryLevelCallback(NULL);
  if (device_standby){
    if (!charging || battery_level <= 0){
      if (sleepTimer != NULL) xTimerStart(sleepTimer, 0);
    } else {
      if (sleepTimer != NULL) xTimerStop(sleepTimer, 0);
    }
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
  setLED(CRGB::White);
  Serial2.setPins(RX_UDPI, TX_UPDI);
  Adafruit_AVRProg *avrprog = new Adafruit_AVRProg(storage, selected_fw_name);
  avrprog->setUPDI(&Serial2, 921600, UPDI_EN);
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
      if (avrprog->g_updi.initialized && !avrprog->g_updi.unlocked) {
        LOGLN("OK but the chip is locked!");
        avrprog->UPDIunlock();
        LOGLN("Unlocked chip");
      } else if ((signature != 0) && signature != 0xFFFF) {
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
    if (!avrprog->writeImage(hexUsage)) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(5);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(6);
    // verify hex
    LOG(" - Verifying hex...");
    if (!avrprog->verifyImage(hexUsage)){
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(6);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(7);
    // Write EEPROM
    LOG(" - Writing eeprom to chip...");
    
    if (!avrprog->writeEEPROM(eepUsage)) {
      LOGLN("Failed!");
      ADD_FINISH_SCREEN(7);
      break;
    }
    LOGLN("OK!");
    ADD_PROGRAM_SCREEN(8);
    // Verify EEPROM
    LOG(" - Verifying eeprom...");
    if (!avrprog->verifyEEPROM(eepUsage)) {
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
  OFF_UPDI();
  vTaskDelete(NULL);
}

void screen_task(void *arg){
  LOGLN("start screen task");
  Screen *screen = new Screen();
  screen->setContrast(screen_brightness);
  TickType_t xLastWakeTime = xTaskGetTickCount();
  uint8_t frame = 0;
  uint8_t frame_usb = 0;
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
        xTaskNotify(buzzer_taskTH, static_cast<uint32_t>(audioSFX::STARTUP), eSetValueWithOverwrite);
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
        while (frame <= 150 && !skip && !wifi_mode){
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
        xTaskNotify(buzzer_taskTH, static_cast<uint32_t>(audioSFX::PLUG), eSetValueWithOverwrite);
        bool next_screen_pending = get_next_screen();
        while (frame_usb > 0 && !(next_screen_pending && (current_screen.screen == screenWindow::USB_UNPLUG))){
          if (!next_screen_pending){
            next_screen_pending = get_next_screen();
          }
          screen->displayPlugInUSB(frame_usb);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        if (frame_usb == 0 && device_standby){
          ADD_SCREEN(screenWindow::CHARGING);
          get_next_screen();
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
        xTaskNotify(buzzer_taskTH, static_cast<uint32_t>(audioSFX::UNPLUG), eSetValueWithOverwrite);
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

      case screenWindow::PROCESSING_FILES:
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
        xTaskNotify(storage_taskTH, 0, eSetValueWithOverwrite);
      break;

      case screenWindow::READY_TO_PROGRAM:
        setLED(CRGB::Black);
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
        setLED(CRGB::Turquoise);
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
        if (last_programming_status){
          setLED(CRGB::Green);
          xTaskNotify(buzzer_taskTH, static_cast<uint32_t>(audioSFX::SUCCESS), eSetValueWithOverwrite);
        } else {
          setLED(CRGB::Red);
          xTaskNotify(buzzer_taskTH, static_cast<uint32_t>(audioSFX::FAIL), eSetValueWithOverwrite);
        }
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
        setLED(CRGB::Black);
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

void buzzer_task(void *arg){
  LOGLN("start buzzer task");
  Buzzer *buzzer = new Buzzer();
  uint32_t buzzer_notify_value;
  float startupSFX[] = {48.25, 52.25, 55.5};
  float successSFX[] = {48.5, 55.5};
  float failSFX[] = {49.5, 49.5};
  float unplugSFX[] = {48.5, 55.5};
  float plugSFX[] = {55.5, 48.5};
  uint8_t note;
  TickType_t  note_duration;
  uint8_t tempo = 60;
  uint8_t melody_len;
  float *melody;
  bool renewMelody = true;
  xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &buzzer_notify_value, portMAX_DELAY);
  for (;;){
    if (renewMelody){
      renewMelody = false;
      note = 0;
      switch (static_cast<audioSFX>(buzzer_notify_value)){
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

        case audioSFX::UNPLUG:
          melody = unplugSFX;
          melody_len = sizeof(unplugSFX)/sizeof(float);
        break;

        case audioSFX::PLUG:
          melody = plugSFX;
          melody_len = sizeof(plugSFX)/sizeof(float);
        break;
      }
    }
    note_duration = buzzer->play(melody[note], buzzer_volume);
    note++;
    if (xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &buzzer_notify_value, note_duration/tempo*0.95) == pdTRUE){
      // audio switch before finish
      renewMelody = true;
    }
    buzzer->stop();
    if (!renewMelody){
      if (xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &buzzer_notify_value, note_duration/tempo*0.05) == pdTRUE){
        // audio switch before finish
        renewMelody = true;
      }
      if (note == melody_len){
        xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &buzzer_notify_value, portMAX_DELAY);
      }
    }
  }
  vTaskDelete(NULL);
}

void storage_task(void *arg){
  ADD_SCREEN(screenWindow::PROCESSING_FILES);
  // read saved firmware files
  ELF_parser *elf = new ELF_parser(storage);
  storage->listFirmware(firmwareList, &firmwareCount);
  LOGF("There are %d firmware(s)", firmwareCount);
  // decode any firmware if they are not, remove any corrupted firmware
  for (int i=0; i<firmwareCount; i++){
    if (storage->isFirmwareExistAndNotDecoded(firmwareList[i])){
      LOGF("\nFirmware %s is not decoded\n", firmwareList[i]);
      elf->loadFile(FIRMWARE_FOLDER, firmwareList[i]);
      elf->parseELF();
      storage->cleanELF(firmwareList[i]);
    } else {
      if (!storage->isFirmwareExistAndDecoded(firmwareList[i])){
        LOGF("Firmware %s data corrupted\n", firmwareList[i]);
        storage->deleteFirmware(firmwareList[i]);
        LOGF("Deleted firmware %s\n", firmwareList[i]);
      }
    }
  }
  storage->listFirmware(firmwareList, &firmwareCount);
  // load selected firmware data
  if (firmwareCount > 0){
    if (storage->getSelectedFileName(selected_fw_name)){
      // no firmware hasn't been selected. Choose 1st of the list for now
      selected_fw_id = 0;
      strcpy(selected_fw_name, firmwareList[0]);
      storage->updateSelectedFirmware(selected_fw_name);
    } else {
      for (int i=0; i<firmwareCount; i++){
        if (strcmp(selected_fw_name, firmwareList[i]) == 0){
          selected_fw_id = i;
        }
      }
    }
    if (storage->isFirmwareExistAndDecoded(selected_fw_name)){
      LOG("\nOpening file ");
      LOGLN(selected_fw_name);  
      storage->getFirmwareInfo(selected_fw_name, &hexUsage, &eepUsage, expectedChipName);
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
    setLED(CRGB::Yellow);
    // WiFi mode
    ADD_SCREEN(screenWindow::WIFI_UNCONNECTED);
  } else {
    // programmer mode
    LOGLN("ready to program");
    if (HV_mode) digitalWrite(EN_5V, HIGH);      // HV mode
    ADD_SCREEN(screenWindow::READY_TO_PROGRAM);
    uint32_t storage_notify_value;
    for (;;){
      xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &storage_notify_value, portMAX_DELAY);
      storage->updateSelectedFirmware(selected_fw_name);
      storage->getFirmwareInfo(selected_fw_name, &hexUsage, &eepUsage, expectedChipName);
    }
  }
  // for(;;){
  //   vTaskDelay(pdMS_TO_TICKS(50));
  // }
  vTaskDelete(NULL);
}

void autoProgTimerCallback(TimerHandle_t xTimer){
  if(current_screen.screen != screenWindow::WELCOME){
    if (digitalRead(PROG_AUTO) == LOW && !wifi_mode && !enter_prog){
      // start programming
      enter_prog = true;
      xTaskCreate(programming_task, "programming_task", 4096, NULL, 1, &programming_taskTH);
    } 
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
      screenWindow holder = current_screen.screen;
      ADD_SCREEN(screenWindow::USB_PLUG);
      ADD_SCREEN(holder);
    } else {
      ADD_SCREEN(screenWindow::USB_PLUG);
    }
    if (sleepTimer != NULL) xTimerStop(sleepTimer, 0);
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
        screenWindow holder = current_screen.screen;
        ADD_SCREEN(screenWindow::USB_UNPLUG);
        ADD_SCREEN(holder);
      } else {
        ADD_SCREEN(screenWindow::USB_UNPLUG);
      }
      if (sleepTimer != NULL) xTimerStart(sleepTimer, 0);
    }
  }
  
}

void chargeStatusCb(void *button_handle, void *usr_data){
  xTimerStart(chargeStatusTimer, 0);
}

void sdcardPlugcb(void *button_handle, void *usr_data){
  if (!sdcard_plug){
    sdcard_plug = true;
    LOGLN("sdcard plug");
    // xTaskCreate(programming_task, "programming_task", 4096, NULL, 1, &programming_taskTH);
  }
}

void sdcardUnplugcb(void *button_handle, void *usr_data){
  LOGLN("sdcard unplug");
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
        screenWindow holder = current_screen.screen;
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
  storage = new Storage();
  LOGLN(deviceName);
  sleepTimer = NULL;
  if (sleep_timer > 0){
    sleepTimer = xTimerCreate("Sleep Timer", pdMS_TO_TICKS(60000*sleep_timer), pdFALSE, (void *) 0, sleepTimerCallback);  
  }
  battLevelTimer = xTimerCreate("Batt Timer", pdMS_TO_TICKS(CHECK_BATT_PERIOD_MS), pdTRUE, (void *) 0, batteryLevelCallback);
  chargeStatusTimer = xTimerCreate("Charge Timer", pdMS_TO_TICKS(CHARGE_STATUS_TIMER_PERIOD_MS), pdFALSE, (void *) 0, chargeStatusCallback);  
  longPressTimer = xTimerCreate("Btn Timer", pdMS_TO_TICKS(LONG_PRESS_TIMER_MS), pdFALSE, (void *) 0, longPressCallback);  
  autoProgTimer = xTimerCreate("Auto Prog Timer", pdMS_TO_TICKS(auto_prog_timer_ms), pdFALSE, (void *) 0, autoProgTimerCallback);
  xTimerStart(battLevelTimer, 0);

  screenQueue = xQueueCreate(10, sizeof(screen_t));

  FastLED.addLeds<WS2812B, LED_DATA, GRB>(leds, 1).setCorrection(UncorrectedColor);
  FastLED.setBrightness(led_brightness);
  FastLED.clear();
  FastLED.show();
   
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
  sdcard_plug = (digitalRead(CARD_DETECT) == LOW);
  // get first batt level
  int adcTotal = 0;
  for (int i = 0; i < 10; i++) {
      adcTotal += analogRead(BATT_ADC);
      vTaskDelay(10);  // Small delay for stable readings
  }
  float voltage = adcTotal / 10.0 * 3.3 / 4095 * 15.1 / 10;
  const float* levels = charging ? battLevelsCharging : battLevels;
  int levelsCount = sizeof(battLevels) / sizeof(battLevels[0]);
  if (voltage >= levels[levelsCount-1]){
    if (charging){
      battery_level = 90;
    } else {
      battery_level = 100;  // Fully charged
    }
  } else {
    for (int i = 0; i < levelsCount; i++) {
      if (voltage < levels[i]) {
        battery_level = (i * 100) / levelsCount;  // Map level to percentage
        break;
      }
    }
  }
  if (wakeup_reason == ESP_SLEEP_WAKEUP_EXT1){
    device_standby = true;
    if (usb_connected){
      ADD_SCREEN(screenWindow::USB_PLUG);
    } else {
      ADD_SCREEN(screenWindow::USB_UNPLUG);
    }
    if (!charging || battery_level <= 0){
      if (sleepTimer != NULL) xTimerStart(sleepTimer, 0);
    } else {
      if (sleepTimer != NULL) xTimerStop(sleepTimer, 0);
    }
  } else if (wakeup_reason == ESP_SLEEP_WAKEUP_UNDEFINED){
    ADD_SCREEN(screenWindow::WELCOME);  // only welcome if we reset
    if (sleepTimer != NULL) xTimerStart(sleepTimer, 0);
  } else {
    if (sleepTimer != NULL) xTimerStart(sleepTimer, 0);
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
  
  xTaskCreate(buzzer_task, "buzzer_task", 4096, NULL, 2, &buzzer_taskTH);
  xTaskCreate(screen_task, "screen_task", 4096, NULL, 2, &screen_taskTH);
  while (device_standby) vTaskDelay(pdMS_TO_TICKS(50));   // wait until device standby is over
  xTaskCreate(storage_task, "storage_task", 65536, NULL, 2, &storage_taskTH);
  wifi_mode = false;
  skip = false;
  vTaskDelete(NULL);
}

void loop(){};

// Device will sleeps after 5 mins of no use
//    _Press program button to wake up device
//    -Short press to program manually or clip on board to start programming automatically
//    _Reset + press program button during loading screen to enter WiFi mode
//    _Exit WiFi mode manually by long press program button or auto exit after 5 minutes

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
