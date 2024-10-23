#ifndef STORAGE_H
#define STORAGE_H

#include "config.hpp"
#include "LittleFS.h"
#include <Preferences.h>

#define SELECTED_FIRMWARE  "selFir"
#define DEBUG_MODE         "debug"
#define HV_MODE            "HV"
#define DEVICE_NAME        "name"
#define FIRMWARE_FOLDER    "/firmware"

extern String firmwareList[MAX_FIRMWARE_COUNT];
extern uint8_t firmwareCount;
extern byte hexData[MAX_HEX_SIZE];
extern byte eepData[MAX_EEP_SIZE];
extern String expectedChipName;
extern size_t hexUsage;
extern size_t eepUsage;
extern bool debug_mode;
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
            
        };

        void updateSelectedFirmware(const String fileName);
        String getSelectedFileName();
        bool getDebugMode();
        void updateDebugMode(const bool debugMode);
        bool getHVMode();
        void updateHVMode(const bool HVMode);
        String getDeviceName();
        void updateDeviceName(const String device_name);

        bool listFirmware();
        bool isFirmwareNameUnique(const String fileName);
        bool deleteFirmware(const String fileName);
        bool isFirmwareExistAndDecoded(const String fileName);
        bool isFirmwareExistAndNotDecoded(const String fileName);
        void getFirmwareInfo(const String fileName, size_t &hexSize, size_t &eepSize, String &chipName);
        void readFirmware(const String fileName);
        bool readFileBuffer(const String folderName, const String fileName, const size_t offset, const size_t readAmount, uint8_t* buffer, size_t &actualRead);
        void writeChunkFirmwareFile(const String fileName, uint8_t* fileData, size_t len);
        void writeProgrammingFile(const String fileName);
        void getUsage(size_t &usedBytes, size_t &totalBytes);
        
};

#endif