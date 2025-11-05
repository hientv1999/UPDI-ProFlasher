// UPDI programming
#include <Arduino.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include <HardwareSerial.h>
#include <FastLED.h>
#include "Button.h"

#include "peripherals/SparkFun_LIS2DH12.h"
#include "peripherals/MCP4017.hpp"
#include "peripherals/screen.hpp"
#include "peripherals/buzzer.hpp"

#include "prog_protocols/UPDI.hpp"
#include "prog_protocols/ISP.hpp"
#include "prog_protocols/NRF_SWD.hpp"
#include "prog_protocols/elf_parser.hpp"

#include "config.hpp"
#include "languages.hpp"
#include "globals.h"
#include "storage.hpp"
#include "server.hpp"

CRGB leds[1];
SPARKFUN_LIS2DH12 accel;
MCP4017 pot(128, 50000);
Storage* storage;

float readVolt(uint8_t pin){
  uint16_t adcReading = 0;
  for (uint8_t i = 0; i < 10; i++) {
      adcReading += analogRead(pin);
  }

  return ADC_CALIBRATE(float(adcReading)/10/4096*3.3);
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
      if (!enter_settings){
        enter_settings = true;
        ADD_SCREEN(screenWindow::SETTINGS);
      } else {
        settings_screen = static_cast<settingsWindow>(static_cast<uint8_t>(settings_screen) + 1);
        if (settings_screen == settingsWindow::ENUM_MAX){
          xTaskNotify(storage_taskTH, static_cast<uint8_t>(storageAction::SAVE_SETTINGS), eSetValueWithoutOverwrite);
          enter_settings = false;
          settings_screen = settingsWindow::FIRMWARE;
        }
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
  enter_prog = true;
  last_programming_status = false;
  if (allow_access_storage){
    bool power_good = false;
    // bool power_good = true;   // temporary fix for broken hardware
    float meas_prog_volt = VOUT(readVolt(VOUT_FB));
    if (meas_prog_volt < prog_volt*0.9){ // tolerance +/-10%
      LOGLN("use onboard supply");
      short_detected = false;
      ENABLE_VOUT();
      uint8_t adjust_counter = 0;
      float volt_error = 0;
      uint8_t last_steps;
      while ((pot_connection = pot.setResistance(pot_steps)) && adjust_counter <= 50){
        vTaskDelay(pdMS_TO_TICKS(1));
        meas_prog_volt = VOUT(readVolt(VOUT_FB));
        if (meas_prog_volt < SHORT_VOLT_DETECT){
          // this is definitely a short happening
          short_detected = true;
          LOGLN("Shorted detected, disable supply");
          break;
        }
        LOGF("Vout read as %.3fV\n", meas_prog_volt);
        if (meas_prog_volt - prog_volt > 0.0f){
          pot_steps++ ;  // higher resistor decrease voltage
        } else {
          pot_steps-- ; // lower resistor increase voltage
          LOGLN(pot_steps);
        }
        if ((meas_prog_volt - prog_volt)*volt_error < 0.0f){
          if (abs((meas_prog_volt - prog_volt)) > abs(volt_error)){
            // this means we went pass the best point
            pot_steps = last_steps;
            if ((pot_connection = pot.setResistance(pot_steps))){
              vTaskDelay(pdMS_TO_TICKS(1));
              meas_prog_volt = VOUT(readVolt(VOUT_FB));
            }
          }
          LOGF("Final Vout read as %.3fV\n", meas_prog_volt);
          power_good = true;
          break;
        }
        volt_error = meas_prog_volt - prog_volt;
        last_steps = pot_steps;
        adjust_counter++;
      }
    } else {
      LOGF("Vout already at %.3fV\n", meas_prog_volt);
      power_good = true;
    }
    if (power_good){
      xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::PROGRAMMING), eSetValueWithOverwrite);
      switch (static_cast<protocolType>(prog_protocol)){
        case protocolType::UPDI:
        {
          UPDI updi(&Serial2, prog_clk_100KHz, storage);
          ADD_SCREEN(screenWindow::PROGRAM);
          if (prog_mode){
            prog_text_idx = static_cast<uint8_t>(updi.program(&firmwareList[selected_fw_id]));
            last_programming_status = (prog_text_idx == static_cast<uint8_t>(UPDI_error::SUCCESS));
          } else {
            prog_text_idx = static_cast<uint8_t>(updi.dump(&dump_fw));
            last_programming_status = (prog_text_idx == static_cast<uint8_t>(UPDI_error::SUCCESS));
            if (last_programming_status){
              xTaskNotify(storage_taskTH, static_cast<uint32_t>(storageAction::RELOAD_FW), eSetValueWithoutOverwrite);
            } else {
              xTaskNotify(storage_taskTH, static_cast<uint32_t>(storageAction::DELETE_DUMP), eSetValueWithoutOverwrite);
            }
          }
        }
        break;

        case protocolType::ISP:
        {
          ISP isp(&spi2, prog_clk_100KHz, storage);
          ADD_SCREEN(screenWindow::PROGRAM);
          if (prog_mode){
            prog_text_idx = static_cast<uint8_t>(isp.program(&firmwareList[selected_fw_id]));
            last_programming_status = (prog_text_idx == static_cast<uint8_t>(ISP_error::SUCCESS));
          } else {
            prog_text_idx = static_cast<uint8_t>(isp.dump(&dump_fw));
            last_programming_status = (prog_text_idx == static_cast<uint8_t>(ISP_error::SUCCESS));
            if (last_programming_status){
              xTaskNotify(storage_taskTH, static_cast<uint32_t>(storageAction::RELOAD_FW), eSetValueWithoutOverwrite);
            } else {
              xTaskNotify(storage_taskTH, static_cast<uint32_t>(storageAction::DELETE_DUMP), eSetValueWithoutOverwrite);
            }
          }
        }
        break;

        case protocolType::NRF_SWD:
        {
          NRF_SWD nrf_swd(prog_clk_100KHz, storage);
          ADD_SCREEN(screenWindow::PROGRAM);
          if (prog_mode){
            prog_text_idx = static_cast<uint8_t>(nrf_swd.program(&firmwareList[selected_fw_id]));
            last_programming_status = (prog_text_idx == static_cast<uint8_t>(NRF_SWD_error::SUCCESS));
          } else {
            prog_text_idx = static_cast<uint8_t>(nrf_swd.dump(&dump_fw));
            last_programming_status = (prog_text_idx == static_cast<uint8_t>(NRF_SWD_error::SUCCESS));
            if (last_programming_status){
              xTaskNotify(storage_taskTH, static_cast<uint32_t>(storageAction::RELOAD_FW), eSetValueWithoutOverwrite);
            } else {
              xTaskNotify(storage_taskTH, static_cast<uint32_t>(storageAction::DELETE_DUMP), eSetValueWithoutOverwrite);
            }
          }
        }
      }
      
    }
    DISABLE_VOUT();
  }
  ADD_SCREEN(screenWindow::FINISH_PROGRAM);
  if (last_programming_status){
    xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::SUCCESS), eSetValueWithOverwrite);
    xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::SUCCESS), eSetValueWithOverwrite);
  } else {
    xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::FAILED), eSetValueWithOverwrite);
    xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::FAIL), eSetValueWithOverwrite);
  }
  enter_prog = false;
  vTaskDelete(NULL);
}

void update_batt(){
  batt_voltage = 0.1 * VBAT(readVolt(BATT_ADC)) + (1-0.1)*batt_voltage;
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
    skip = false;
    switch (current_screen){   
      case screenWindow::WELCOME:
        screen->setOrientation(screen_flipped);
        screen->refresh();
        long_frame = SCREEN_WIDTH/2;
        xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::STARTUP), eSetValueWithOverwrite);
        while (long_frame > 0){
          screen->displayPointToLine(long_frame);
          screen->refresh();
          long_frame -= 4;
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        while (long_frame <= SCREEN_HEIGHT/2+4){
          screen->clearDisplay();
          screen->printScrollVerticalTextInRestrictedArea(deviceName, 0, SCREEN_WIDTH, 0, SCREEN_HEIGHT, cursor1);
          screen->displayLineToRect(long_frame);
          screen->refresh();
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

      case screenWindow::ALERT:
        xLastWakeTime = xTaskGetTickCount();
        cursor1 = 0;
        while (xTaskGetTickCount() - xLastWakeTime <= pdMS_TO_TICKS(3000) && !skip){
          screen->displayAlert(alert_text[static_cast<uint8_t>(alert)], cursor1);
          vTaskDelay(pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::USB_PLUG:
      {
        if (frame_usb == 0){
          frame_usb = 128;
        } 
        xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::USB_PLUG), eSetValueWithOverwrite);
        bool next_screen_pending = get_next_screen();
        while (frame_usb > 0 && !(next_screen_pending && (current_screen == screenWindow::USB_UNPLUG))){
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
          screen->drawChargingStandby(show_next_bar);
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
        while (frame_usb < 128 && !(next_screen_pending && (current_screen == screenWindow::USB_PLUG))){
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
        while (frame_sd < 64 && !(next_screen_pending && (current_screen == screenWindow::SD_UNPLUG))){
          if (!next_screen_pending){
            next_screen_pending = get_next_screen();
          }
          screen->displayPlugInSD(frame_sd);
          switch (ext_card_status){
            case SDStatus::SUCCESS:
              screen->printScrollHorizontalTextInRestrictedArea(external_card_type, 64, SCREEN_WIDTH, 16, cursor1);
              screen->printScrollHorizontalTextInRestrictedArea((String(totalExternal/1024.0/1024.0/1024.0, 2)+"GB").c_str(), 64, SCREEN_WIDTH, 32, cursor2);
              if (totalExternal > 0){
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
        while (frame_sd > 0 && !(next_screen_pending && (current_screen == screenWindow::SD_PLUG))){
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
        screen->refresh();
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
          screen->displayBusy(frame);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::PROCESSING_ELF:
        while(!get_next_screen()){
          screen->displayProcessingELF(frame);
          // firmware
          screen->printScrollHorizontalTextInRestrictedArea(selected_fw_name, 0, SCREEN_WIDTH, CHAR_HEIGHT/2, cursor1);
          // progress bar
          screen->drawProgressBar(16, SCREEN_HEIGHT-8, SCREEN_WIDTH-32, 8, process_perc);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::SETTINGS:
      {
        settingsWindow prev_screen = settingsWindow::ENUM_MAX;
        while (!get_next_screen()){
          if (prev_screen != settings_screen){
            prev_screen = settings_screen;
            cursor1 = 0;
            cursor2 = 0;
            cursor3 = 0;
            frame = 0;
            screen->clearDisplay();
          }
          screen->printScrollHorizontalTextInRestrictedArea(settings_text[static_cast<uint8_t>(settings_screen)], 0, SCREEN_WIDTH, CHAR_HEIGHT/2, cursor1);
          switch (settings_screen){
            case settingsWindow::FIRMWARE:
                screen->printScrollHorizontalTextInRestrictedArea(selected_fw_name , 0, SCREEN_WIDTH, 16+(CHAR_HEIGHT)/2, cursor2);
                screen->printScrollHorizontalTextInRestrictedArea((String(selected_fw_id+1) + "/" + String(firmwareCount)).c_str() , 0, SCREEN_WIDTH, 32+(CHAR_HEIGHT)/2, cursor3);  
                screen->drawStorage(firmwareList[selected_fw_id].on_ext_storage, SCREEN_WIDTH/2-8, SCREEN_HEIGHT-CHAR_HEIGHT);
                break;

            case settingsWindow::MODE:
                screen->displayProgrammingAnimation(frame, prog_mode);
                screen->printScrollHorizontalTextInRestrictedArea(prog_mode_text[prog_mode], 0, SCREEN_WIDTH, 48+(CHAR_HEIGHT)/2, cursor2);
                break;

            case settingsWindow::PROTOCOL:
                if (screen_flipped){
                  screen->printScrollHorizontalTextInRestrictedArea(prog_protocol_text[prog_protocol], SCREEN_WIDTH/2, SCREEN_WIDTH, 48+(CHAR_HEIGHT)/2, cursor2);
                } else {
                  screen->printScrollHorizontalTextInRestrictedArea(prog_protocol_text[prog_protocol], 0, SCREEN_WIDTH/2, 48+(CHAR_HEIGHT)/2, cursor2);
                }
                screen->drawPinLayout(static_cast<protocolType>(prog_protocol));
                break;
            
            case settingsWindow::CLOCK:
                if (prog_clk_100KHz >= 10){
                  screen->printScrollHorizontalTextInRestrictedArea((String(prog_clk_100KHz/10.0, 1) + "MHz").c_str(), 0, SCREEN_WIDTH, 48+(CHAR_HEIGHT)/2, cursor2);
                } else {
                  screen->printScrollHorizontalTextInRestrictedArea((String(prog_clk_100KHz*100) + "KHz").c_str(), 0, SCREEN_WIDTH, 48+(CHAR_HEIGHT)/2, cursor2);
                }
                screen->drawSlider(prog_clk_100KHz, prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].minFreq_100KHz, prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].maxFreq_100KHz);
                break;

            case settingsWindow::VOLTAGE:
                screen->drawLightning();
                screen->drawSlider(prog_volt, MIN_PROG_VOLTAGE, MAX_PROG_VOLTAGE);
                if (prog_volt_idx < sizeof(presetVolt)/sizeof(presetVolt[0])){
                  screen->printScrollHorizontalTextInRestrictedArea((String(prog_volt, 2) + "V").c_str(), 0, SCREEN_WIDTH, 48+(CHAR_HEIGHT)/2, cursor2);
                } else {
                  screen->printScrollHorizontalTextInRestrictedArea((String(prog_volt, 2) + "V (custom)").c_str(), 0, SCREEN_WIDTH, 48+(CHAR_HEIGHT)/2, cursor2);
                }
                
                break;
          }
          screen->drawSettingsFrame(static_cast<uint8_t>(settings_screen), static_cast<uint8_t>(settingsWindow::ENUM_MAX));
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      }
      break;

      case screenWindow::HOME_SCREEN:
        xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::READY), eSetValueWithOverwrite);
        cursor1 = 0;
        cursor2 = 0;
        cursor3 = 0;
        while(!get_next_screen()){
          screen->drawStatusBar();
          if (engineer_mode){
            if (prog_mode){
              screen->printScrollHorizontalTextInRestrictedArea(selected_fw_name , 0, SCREEN_WIDTH, 16+(CHAR_HEIGHT)/2, cursor1);
              screen->printScrollHorizontalTextInRestrictedArea(firmwareList[selected_fw_id].chipName , 0, SCREEN_WIDTH, 32+(CHAR_HEIGHT)/2, cursor2);
              screen->drawStorage(firmwareList[selected_fw_id].on_ext_storage, SCREEN_WIDTH/2-8, SCREEN_HEIGHT-CHAR_HEIGHT);
            } else {
              screen->printScrollHorizontalTextInRestrictedArea(dump_fw.fwName , 0, SCREEN_WIDTH, 16+(CHAR_HEIGHT)/2, cursor1);
              screen->printScrollHorizontalTextInRestrictedArea(prog_protocol_text[prog_protocol] , 0, SCREEN_WIDTH, 32+(CHAR_HEIGHT)/2, cursor2);
              screen->drawStorage(dump_fw.on_ext_storage, SCREEN_WIDTH/2-8, SCREEN_HEIGHT-CHAR_HEIGHT);
            }
          } else {
            if (prog_mode){
              screen->printScrollVerticalTextInRestrictedArea(selected_fw_name , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            }
              screen->printScrollVerticalTextInRestrictedArea(dump_fw.fwName , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
          }
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::DETECTING_AUTO:
        xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::DETECTING), eSetValueWithOverwrite);
        while(!get_next_screen()){
          screen->drawStatusBar();
          screen->printScrollVerticalTextInRestrictedArea("Detecting board..." , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::PROGRAM:
        frame = 0;
          while(!get_next_screen()){
            screen->drawStatusBar();
            screen->displayProgrammingAnimation(frame, prog_mode);
            if (prog_mode){
              screen->printScrollHorizontalTextInRestrictedArea(selected_fw_name, 0, SCREEN_WIDTH, SCREEN_HEIGHT-CHAR_HEIGHT/2, cursor1);
            } else {
              screen->printScrollHorizontalTextInRestrictedArea(dump_fw.fwName, 0, SCREEN_WIDTH, SCREEN_HEIGHT-CHAR_HEIGHT/2, cursor1);
            }
            screen->drawProgressBar(32, 40, SCREEN_WIDTH-64, 8, prog_perc);
            screen->refresh();
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
          }
      break;

      case screenWindow::FINISH_PROGRAM:
        // wait until next screen
        while(!get_next_screen()){
          screen->drawStatusBar();
          if (pot_connection){
            screen->printScrollVerticalTextInRestrictedArea(error_updi_text[prog_text_idx] , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
          } else {
            if (short_detected){
              screen->printScrollVerticalTextInRestrictedArea("Short detected" , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            } else {
              screen->printScrollVerticalTextInRestrictedArea("Power Supply Failed" , 0, SCREEN_WIDTH, 16, SCREEN_HEIGHT, cursor1);
            }
          }          
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        
      break;

      case screenWindow::WIFI_UNCONNECTED:
        while(!get_next_screen()){
          screen->drawStatusBar();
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
          screen->drawStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea("A device is connecting", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        while(!check_next_screen()){
          screen->drawStatusBar();
          screen->displayLoading(frame);
          screen->printScrollHorizontalTextInRestrictedArea(localIP, 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        get_next_screen();
      break;

      case screenWindow::BROWSER_ACCESSED:
        while(!get_next_screen()){
          screen->drawStatusBar();
          screen->displayWiFi(frame);
          screen->drawCheckmark(40, 52);
          screen->printScrollHorizontalTextInRestrictedArea("Continue on the website", 48, SCREEN_WIDTH, 16+(SCREEN_HEIGHT-16)/2, cursor1);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::UPLOADING_FILE:
        while(!get_next_screen()){
          screen->drawStatusBar();
          screen->displayUpload(frame);
          screen->printScrollHorizontalTextInRestrictedArea((String(upload_perc) + "%").c_str(), SCREEN_WIDTH/2, SCREEN_WIDTH, 16+CHAR_HEIGHT, cursor1);
          screen->drawProgressBar(SCREEN_WIDTH/2, SCREEN_HEIGHT/2+CHAR_HEIGHT, SCREEN_WIDTH/2, 8, upload_perc);
          screen->refresh();
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
      break;

      case screenWindow::UPDATE_SUCCESS:
        screen->drawStatusBar();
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
          screen->refresh();
          frame -= 4;
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        while (frame < SCREEN_WIDTH/2){
          screen->printScrollHorizontalTextInRestrictedArea("Goodbye", 0, SCREEN_WIDTH, SCREEN_HEIGHT/2, cursor1);
          screen->displayPointToLine(frame);
          screen->refresh();
          frame += 4;
          vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SCREEN_REFRESH_INTERVAL_MS));
        }
        screen->clearDisplay();
        screen->turnOffScreen();
        xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::OFF), eSetValueWithOverwrite);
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
    // check temp
    if (accel_connection){
      xSemaphoreTake(wireSemaphore, portMAX_DELAY);
      device_temperature = accel.getTemperature() + TEMPERATURE_OFFSET;
      xSemaphoreGive(wireSemaphore);
      LOGF("Temperature: %.2fC\n", device_temperature);
      if (device_temperature >= MAX_OPERATING_TEMPERATURE){
        alert = alertType::CRITICAL_TEMPERATURE;
        ADD_SCREEN(screenWindow::ALERT);
        sleepTimerCallback(NULL);
      } else if (device_temperature >= MAX_PROGRAMMABLE_TEMPERATURE){
        alert = alertType::WARNING_TEMPERATURE;
        screenWindow holder = newest_screen;
        ADD_SCREEN(screenWindow::ALERT);
        ADD_SCREEN(holder);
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

void prepareFirmwares(ELF_parser *elf, fw_detail* firmwareList){
  // read saved firmware files
  storage->listFirmware(firmwareList, &firmwareCount);
  bool change_detected = false;
  // decode any firmware if they are not, remove any corrupted firmware
  for (uint8_t i=0; i<firmwareCount; i++){
    if (firmwareList[i].on_ext_storage && ext_card_status != SDStatus::SUCCESS) continue; // sd card is removed while reading data, can terminate now
    if (storage->isFirmwareExistAndNotDecoded(firmwareList[i])){
      LOGF("\nFirmware %s is not decoded\n", firmwareList[i].fwName);
      strcpy(selected_fw_name, firmwareList[i].fwName);
      ADD_SCREEN(screenWindow::PROCESSING_ELF);
      storage->deleteFirmware(&firmwareList[i]);  // delete in case folder already existed
      if (!elf->extract(&firmwareList[i], process_perc)){
        LOGLN("ELF file data is broken");
        storage->deleteFirmware(&firmwareList[i]);
      }
      storage->cleanELF(firmwareList[i]);
      strcpy(selected_fw_name, firmwareList[selected_fw_id].fwName);   
      change_detected = true;
    } else {
      if (!storage->isFirmwareExistAndDecoded(firmwareList[i])){
        LOGF("Firmware %s data corrupted\n", firmwareList[i].fwName);
        storage->deleteFirmware(&firmwareList[i]);
        LOGF("Deleted firmware %s\n", firmwareList[i].fwName);
        change_detected = true;
      }
    }
  }
  if (change_detected)  storage->listFirmware(firmwareList, &firmwareCount);
  for (uint8_t i=0; i<firmwareCount; i++){
    storage->getFirmwareInfo(&firmwareList[i]);
  }
}

void getSelectedFirmware(){
  bool fw_valid = false;
  if (storage->getSelectedFileName(selected_fw_name)){
    for (int i=0; i<firmwareCount; i++){
      if (strcmp(selected_fw_name, firmwareList[i].fwName) == 0){
        selected_fw_id = i;
        fw_valid = true;
        break;
      }
    }
  }
  if (!fw_valid){
    // no firmware hasn't been selected. Choose 1st of the list for now
    selected_fw_id = 0;
    strcpy(selected_fw_name, firmwareList[0].fwName);
    storage->updateString(SELECTED_FIRMWARE, selected_fw_name);
  }
}

void storage_task(void *arg){
  LOGLN("start storage task");
  ADD_SCREEN(screenWindow::BUSY);
  ELF_parser *elf = new ELF_parser(storage);
  prepareFirmwares(elf, firmwareList);
  // prepare dump firmware
  memset(&dump_fw, 0, sizeof(dump_fw));
  for (uint8_t index = 0; index < MAX_FIRMWARE_COUNT; index++) {
      snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index);
      if (storage->isFirmwareNameUnique(dump_fw.fwName)){
        if (firmwareCount == MAX_FIRMWARE_COUNT) snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index-1);    // we reach the limit, so have to overwrite the last file
        break;
      }
  }
  dump_fw.on_ext_storage = (ext_card_status == SDStatus::SUCCESS && totalExternal - usedExternal > totalInternal - usedInternal);
  // load selected firmware data
  if (firmwareCount > 0){
    getSelectedFirmware();
    if (storage->isFirmwareExistAndDecoded(firmwareList[selected_fw_id])){
      prog_fw_exist = true;
    }
  }

  if (!prog_fw_exist && !prog_mode){
    wifi_mode = true;
  }
  
  while (current_screen == screenWindow::WELCOME){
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
    LOGLN("ready to go");
    ADD_SCREEN(screenWindow::HOME_SCREEN);
  }
  uint32_t storage_notify_value;
  for (;;){
    allow_access_storage = true;
    xTaskNotifyWait(ULONG_MAX, ULONG_MAX, &storage_notify_value, portMAX_DELAY);
    allow_access_storage = false;
    screenWindow current_screen_holder = newest_screen;
    ADD_SCREEN(screenWindow::BUSY);
    switch (static_cast<storageAction>(storage_notify_value)){
      case storageAction::INIT_SD:      
        ext_card_status =  storage->initSDcard(false);
        prepareFirmwares(elf, firmwareList);
        // prepare dump firmware
        memset(&dump_fw, 0, sizeof(dump_fw));
        for (uint8_t index = 0; index < MAX_FIRMWARE_COUNT; index++) {
            snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index);
            if (storage->isFirmwareNameUnique(dump_fw.fwName)){
              if (firmwareCount == MAX_FIRMWARE_COUNT) snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index-1);    // we reach the limit, so have to overwrite the last file
              break;
            }
        }
        dump_fw.on_ext_storage = (ext_card_status == SDStatus::SUCCESS && totalExternal - usedExternal > totalInternal - usedInternal);
        ADD_SCREEN(current_screen_holder);
      break;

      case storageAction::DEINIT_SD:
        storage->deinitSDcard();
        storage->listFirmware(firmwareList, &firmwareCount);
        if (prog_mode && firmwareCount == 0 && !wifi_mode){
          ESP.restart();  // restart to WiFi mode if there is no more firmware and in working mode
        }
        getSelectedFirmware();
        ADD_SCREEN(current_screen_holder);
      break;

      case storageAction::FORMAT_SD:
        storage->deinitSDcard();
        ext_card_status =  storage->initSDcard(true);
        storage->listFirmware(firmwareList, &firmwareCount);
        getSelectedFirmware();
        ADD_SCREEN(current_screen_holder);
      break;

      case storageAction::SAVE_SETTINGS:
        storage->updateString(SELECTED_FIRMWARE, selected_fw_name);
        storage->updateChar(PROG_MODE, prog_mode);
        storage->updateChar(PROG_PROTOCOL, prog_protocol);
        storage->updateChar(PROG_CLK, prog_clk_100KHz);
        storage->updateChar(PROG_VOLT_SELECT, prog_volt_idx);
        if (prog_volt_idx < sizeof(presetVolt)/sizeof(presetVolt[0])){
          prog_volt = presetVolt[prog_volt_idx];
        } else {
          prog_volt = cusVolt;
        }
        pot_steps = pot.getStep(R_POT(prog_volt));
        if (!prog_mode){
          // prepare dump firmware
          memset(&dump_fw, 0, sizeof(dump_fw));
          for (uint8_t index = 0; index < MAX_FIRMWARE_COUNT; index++) {
              snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index);
              if (storage->isFirmwareNameUnique(dump_fw.fwName)){
                if (firmwareCount == MAX_FIRMWARE_COUNT) snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index-1);    // we reach the limit, so have to overwrite the last file
                break;
              }
          }
          dump_fw.on_ext_storage = (ext_card_status == SDStatus::SUCCESS && totalExternal - usedExternal > totalInternal - usedInternal);
        }
        ADD_SCREEN(screenWindow::HOME_SCREEN);
      break;

      case storageAction::RELOAD_FW:
        // reload firmware list
        prepareFirmwares(elf, firmwareList);
        // prepare dump firmware
        memset(&dump_fw, 0, sizeof(dump_fw));
        for (uint8_t index = 0; index < MAX_FIRMWARE_COUNT; index++) {
            snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index);
            if (storage->isFirmwareNameUnique(dump_fw.fwName)){
              if (firmwareCount == MAX_FIRMWARE_COUNT) snprintf(dump_fw.fwName, sizeof(dump_fw.fwName), "%s%d", DUMP_FIRMWARE, index-1);    // we reach the limit, so have to overwrite the last file
              break;
            }
        }
        dump_fw.on_ext_storage = (ext_card_status == SDStatus::SUCCESS && totalExternal - usedExternal > totalInternal - usedInternal);
        ADD_SCREEN(current_screen_holder);
      break;

      case storageAction::DELETE_DUMP:
        storage->deleteFirmware(&dump_fw);
        // ADD_SCREEN(current_screen_holder);
      break;

      default:
        break;
    }
    
  }
  vTaskDelete(NULL);
}

void autoProgTimerCallback(TimerHandle_t xTimer){
  if(current_screen != screenWindow::WELCOME){
    if (digitalRead(PROG_AUTO) == LOW && !wifi_mode && !enter_prog){
      // start programming
      xTaskCreate(programming_task, "programming_task", 4096, NULL, 2, &programming_taskTH);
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
        if(current_screen != screenWindow::WELCOME){
          if (enter_settings){
            switch (settings_screen){
              case settingsWindow::FIRMWARE:
                selected_fw_id = (selected_fw_id + 1) % firmwareCount;
                strcpy(selected_fw_name, firmwareList[selected_fw_id].fwName);
              break;

              case settingsWindow::MODE:
                prog_mode = !prog_mode;
              break;

              case settingsWindow::PROTOCOL:
                prog_protocol = (prog_protocol + 1) % static_cast<uint8_t>(protocolType::ENUM_MAX);
                // guard the clock
                if (prog_clk_100KHz > prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].maxFreq_100KHz){
                  prog_clk_100KHz = prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].maxFreq_100KHz;
                }
              break;

              case settingsWindow::CLOCK:
                prog_clk_100KHz++;
                if (prog_clk_100KHz > prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].maxFreq_100KHz){
                  prog_clk_100KHz = prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].minFreq_100KHz;
                }
              break;

              case settingsWindow::VOLTAGE:
                prog_volt_idx = (prog_volt_idx + 1) % (sizeof(presetVolt)/sizeof(presetVolt[0])+1);
                if (prog_volt_idx < sizeof(presetVolt)/sizeof(presetVolt[0])){
                  prog_volt = presetVolt[prog_volt_idx];
                } else {
                  prog_volt = cusVolt;
                }
                pot_steps = pot.getStep(R_POT(prog_volt));
              break;
            }            
          } else {
            if (!enter_prog){
              if (current_screen == screenWindow::FINISH_PROGRAM){
                ADD_SCREEN(screenWindow::HOME_SCREEN);
              } else {
                // start programming
                xTaskCreate(programming_task, "programming_task", 4096, NULL, 2, &programming_taskTH);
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
    ADD_SCREEN(screenWindow::HOME_SCREEN);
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
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xTaskNotifyFromISR(battery_taskTH, 1, eSetValueWithOverwrite, &xHigherPriorityTaskWoken);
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
  if (ignore_sdcardPlug){
    ignore_sdcardPlug = false;
  } else {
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
}

void sdcardUnplugcb(void *button_handle, void *usr_data){
  if (ext_card_plug){
    ext_card_plug = false;
    ext_card_status = SDStatus::NO_CARD;
    LOGLN("sdcard unplug");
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
    xSemaphoreTakeFromISR(wireSemaphore, NULL);
    int16_t rawY = accel.getRawY();
    xSemaphoreGiveFromISR(wireSemaphore, NULL);
    // LOGLN(rawY);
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
      if (current_screen != screenWindow::UPDATE_ORIENTATION && current_screen != screenWindow::UPDATE_BRIGHTNESS){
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
  pinMode(VOUT_DISABLE, OUTPUT);
  pinMode(EN_PERI, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(BATT_FULL, INPUT);
  pinMode(BATT_ADC, INPUT);
  pinMode(PROG_BTN, INPUT_PULLUP);
  pinMode(PROG_AUTO, INPUT_PULLUP);
  pinMode(CARD_DETECT, INPUT_PULLUP);
  pinMode(ACC_INT, INPUT);
  digitalWrite(EN_PERI, HIGH);    // enable peripherals
  vTaskDelay(pdMS_TO_TICKS(100));
  DISABLE_VOUT(); // disable VOUT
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
  longPressTimer = xTimerCreate("Btn Timer", pdMS_TO_TICKS(LONG_PRESS_TIMER_MS), pdTRUE, (void *) 0, longPressCallback);  
  autoProgTimer = xTimerCreate("Auto Prog Timer", pdMS_TO_TICKS(auto_prog_delay_ms), pdFALSE, (void *) 0, autoProgTimerCallback);
  battLevelTimer = xTimerCreate("Batt Timer", pdMS_TO_TICKS(CHECK_BATT_PERIOD_MS), pdTRUE, (void *) 0, battTimerCallback);
  xTimerStart(battLevelTimer, 0);
  screenQueue = xQueueCreate(10, sizeof(screenWindow));
  wireSemaphore = xSemaphoreCreateBinary();
  xSemaphoreGive(wireSemaphore);
  Wire.begin(SDA_SCREEN, SCL_SCREEN, 100000ul);
  Wire.setTimeOut(10);
  LOGLN("--------------");
  // start gyro
  accel_connection = accel.begin(ACCEL_DEFAULT_ADR, Wire);
  if (accel_connection){
    accel.setDataRate(LIS2DH12_POWER_DOWN);
    accel.setInt1(false);         // enable interrupt on high X/Y
    accel.setIntPolarity(HIGH);   // active high interrupt on IA1/IA2
    accel.setInt1IA1(true);       // enable interrupt on IA1
    accel.setInt1Threshold(31);   // when gravity exceeds ~0.5g
    accel.setInt1Duration(9);
    accel.getInt1();              // clear interrupt flag 
    accel.setInt1Latch(false);
    accel.setDataRate(LIS2DH12_ODR_1kHz620_LP);
    accel.setInt1(true);
    if (accel.getY() > -100){
      screen_flipped = false;
    } else {
      screen_flipped = true;
    }
    accel.setDataRate(LIS2DH12_ODR_25Hz);
    device_temperature = accel.getTemperature() + TEMPERATURE_OFFSET;
    LOGLN("Accelerator initialized");
  } else {
    LOGLN("Accelerator failed to init");
  }
  // start potentiometer
  pot_connection = pot.begin();
  if (pot_connection){
    LOGLN("Potentiometer initialized");
  } else {
    LOGLN("Potentiometer failed to init");
  }
  esp_sleep_wakeup_cause_t  wakeup_reason = esp_sleep_get_wakeup_cause();
  device_standby = false;
  usb_connected = (digitalRead(USB_DETECT) == HIGH);
  charging = (digitalRead(BATT_FULL) == LOW);
  if (!charging){
    battery_level = 100;
  }
  batt_voltage = VBAT(readVolt(BATT_ADC));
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
    if (ext_card_plug){
      ADD_SCREEN(screenWindow::SD_PLUG);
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
  usb_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_signal_ms);
  usb_detect->attachPressDownEventCb(&usbUnplugCb, NULL);
  usb_detect->attachPressUpEventCb(&usbPlugCb, NULL);

  Button* charge_detect = new Button(static_cast<gpio_num_t>(BATT_FULL), false);
  charge_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_signal_ms);
  charge_detect->attachPressDownEventCb(&chargeStatusCb, NULL);

  Button* sdcard_detect = new Button(static_cast<gpio_num_t>(CARD_DETECT), false);
  if (digitalRead(CARD_DETECT) == LOW) ignore_sdcardPlug = true;
  sdcard_detect->setParam(BUTTON_SHORT_PRESS_TIME_MS, &debounce_signal_ms);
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
  wifi_mode = false;
  skip = false;
  xTaskCreate(storage_task, "storage_task", 4096, NULL, 2, &storage_taskTH);
  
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
//          _Red: Programming failed

// Max SD card speed: 1.3MB/s write, 1.5MB/s read