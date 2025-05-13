#ifndef STORAGE_H
#define STORAGE_H

#include "config.hpp"
#include "LittleFS.h"
#include <Preferences.h>


extern byte updiBuffer[UPDI_BUFFER_SIZE];
extern char expectedChipName[MAX_CHIP_NAME+1];
extern size_t hexUsage;
extern size_t eepUsage;
extern bool engineer_mode;
extern bool HV_mode;
extern uint8_t led_brightness;
extern uint8_t screen_brightness;
extern uint8_t sleep_timer;
extern char deviceName[MAX_DEVICE_NAME_LEN+1];

class Storage {
    private:
        bool folderExists(const char* folderName);
        void createFolder(const char* folderName);
        bool fileExistsAndNonEmpty(const char* filePath);
        Preferences preferences;
    public:
        explicit Storage(){
            vTaskDelay(10);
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
            if (preferences.getString(DEVICE_NAME, deviceName, MAX_DEVICE_NAME_LEN) == 0) {
                // If the length is 0, the device name wasn't found or there was an error.
                // You can use the default value
                strcpy(deviceName, DEVICE_NAME_DEFAULT);
            }
            LOGLN("Loaded settings");
            LOGF("Engineer Mode: %d\n", engineer_mode);
            LOGF("HV Mode: %d\n", HV_mode);
            LOGF("LED brightness : %d %%\n", led_brightness);
            LOGF("Screen brightness: %d %%\n", screen_brightness);
            LOGF("Sleep timer: %d minute(s)\n", sleep_timer);
        };

        void updateSelectedFirmware(const char* fileName);
        bool getSelectedFileName(char* buffer);
        void updateEngineerMode(const bool engineerMode);
        void updateHVMode(const bool HVMode);
        void updateLEDBrightness(const uint8_t b);
        void updateScreenBrightness(const uint8_t b);
        void updateSleepTimer(const uint8_t b);
        void updateDeviceName(const char* device_name);

        void listFirmware(char fw_list[][MAX_FIRMWARE_NAME+1], uint8_t* fw_count);
        bool isFirmwareNameUnique(const char* fileName);
        bool deleteFirmware(const char* fileName);
        bool isFirmwareExistAndDecoded(const char* fileName);
        bool isFirmwareExistAndNotDecoded(const char* fileName);
        void getFirmwareInfo(const char* fileName, size_t* hexSize, size_t* eepSize, char* chipName);
        bool readFileBuffer(const char* folderName, const char* fileName, size_t offset, size_t readAmount, uint8_t* buffer, size_t* actualRead);
        void writeChunkFirmwareFile(const char* firmwareName, const char* fileName, uint8_t* fileData, size_t len);
        void cleanELF(const char* firmwareName);
        void getUsage(size_t &usedBytes, size_t &totalBytes);
        
};

#endif