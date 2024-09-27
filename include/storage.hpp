#ifndef STORAGE_H
#define STORAGE_H

#include "config.hpp"
#include "LittleFS.h"

class Storage {
    private:
        bool folderExists(String folderName);
        void createFolder(String folderName);
    public:
        explicit Storage(){
            // Mount LittleFS
            if (!LittleFS.begin(true)) {
                LOGLN("An Error has occurred while mounting LittleFS");
                return;
            }
            // Check if the folder exists
            if (!folderExists("firmware")) {
                // Create the folder if it doesn't exist
                createFolder("firmware");
            }

            // show storage usage
            LOGF("Storage usage: %.2f %%  (%.2f / %.2f KB)\n", (LittleFS.usedBytes())*100.0/LittleFS.totalBytes(), LittleFS.usedBytes()/1024.0, LittleFS.totalBytes()/1024.0);
        };
        bool listFilesInFolder(String folder, String fileList[], uint8_t* fileCount);
        bool readFile(String folderName, String fileName, uint8_t* fileData, size_t* fileSize);
        void getUsage(size_t* usedBytes, size_t* totalBytes, float* usedPercentage);
        
};

#endif