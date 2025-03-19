#ifndef STORAGE_H
#define STORAGE_H

#include "config.hpp"
#include "LittleFS.h"
#include <Preferences.h>



extern char firmwareList[MAX_FIRMWARE_COUNT][MAX_FIRMWARE_NAME];
extern uint8_t firmwareCount;
extern byte updiBuffer[UPDI_BUFFER_SIZE];
extern String expectedChipName;
extern size_t hexUsage;
extern size_t eepUsage;
extern bool engineer_mode;
extern bool HV_mode;
extern uint8_t led_brightness;
extern uint8_t screen_brightness;
extern uint8_t sleep_timer;
extern String deviceName;

class Storage {
    private:
        bool folderExists(String folderName);
        void createFolder(String folderName);
        bool fileExistsAndNonEmpty(const String filePath);
        Preferences preferences;
    public:
        explicit Storage(){
            // Mount LittleFS
            if (!LittleFS.begin(true)) {
                LOGLN("An Error has occurred while mounting LittleFS");
                return;
            }
            // Check if the folder exists
            if (!folderExists(FIRMWARE_FOLDER)) {
                // Create the folder if it doesn't exist
                createFolder(FIRMWARE_FOLDER);
            }

            // show storage usage
            LOGF("Storage usage: %.2f %%  (%.2f / %.2f KB)\n", (LittleFS.usedBytes())*100.0/LittleFS.totalBytes(), LittleFS.usedBytes()/1024.0, LittleFS.totalBytes()/1024.0);
        
            preferences.begin(DEVICE_NAME, false);

            engineer_mode = preferences.getBool(ENGINEER_MODE, false);
            HV_mode = preferences.getBool(HV_MODE, false);
            led_brightness = preferences.getChar(LED_BRIGHTNESS, DEFAULT_BRIGHTNESS);
            screen_brightness = preferences.getChar(SCREEN_BRIGHTNESS, DEFAULT_BRIGHTNESS);
            sleep_timer = preferences.getChar(SLEEP_TIMER, DEFAULT_SLEEP_TIMER);
            deviceName = preferences.getString(DEVICE_NAME, DEVICE_NAME_DEFAULT);
            LOGLN("Loaded settings");
            LOGF("Engineer Mode: %d\n", engineer_mode);
            LOGF("HV Mode: %d\n", HV_mode);
            LOGF("LED brightness : %d %%\n", led_brightness);
            LOGF("Screen brightness: %d %%\n", screen_brightness);
            LOGF("Sleep timer: %d minute(s)\n", sleep_timer);
        };

        void updateSelectedFirmware(const String fileName);
        String getSelectedFileName();
        void updateEngineerMode(const bool engineerMode);
        void updateHVMode(const bool HVMode);
        void updateLEDBrightness(const uint8_t b);
        void updateScreenBrightness(const uint8_t b);
        void updateSleepTimer(const uint8_t b);
        void updateDeviceName(const String device_name);

        bool listFirmware();
        bool isFirmwareNameUnique(const String fileName);
        bool deleteFirmware(const String fileName);
        bool isFirmwareExistAndDecoded(const String fileName);
        bool isFirmwareExistAndNotDecoded(const String fileName);
        void getFirmwareInfo(const String fileName, size_t &hexSize, size_t &eepSize, String &chipName);
        bool readFileBuffer(const String folderName, const String fileName, const size_t offset, const size_t readAmount, uint8_t* buffer, size_t &actualRead);
        void writeChunkFirmwareFile(const String firmwareName, const String fileName, uint8_t* fileData, size_t len);
        void cleanELF(const String firmwareName);
        void getUsage(size_t &usedBytes, size_t &totalBytes);
        
};

#endif