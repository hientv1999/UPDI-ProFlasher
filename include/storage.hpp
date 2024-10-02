#ifndef STORAGE_H
#define STORAGE_H

#include "config.hpp"
#include "LittleFS.h"
#include <Preferences.h>

#define SELECTED_FIRMWARE  "selFir"
#define FIRMWARE_FOLDER    "firmware"
class Storage {
    private:
        bool folderExists(String folderName);
        void createFolder(String folderName);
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

        bool listFilesInFolder(const String folderName, String fileList[], uint8_t &fileCount);
        bool isFirmwareNameUnique(const String fileName);
        void deleteFirmware(const String fileName);
        bool readFileSize(const String folderName, const String fileName, size_t &fileSize);
        bool readFileBuffer(const String folderName, const String fileName, const size_t offset, const size_t readAmount, uint8_t* buffer, size_t &actualRead);
        void writeChunkFirmwareFile(const String fileName, uint8_t* fileData, size_t len);
        void getUsage(size_t &usedBytes, size_t &totalBytes);
        
};

#endif