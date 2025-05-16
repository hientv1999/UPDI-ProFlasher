#include "storage.hpp"


bool Storage::folderExists(const char* folderName, const bool fw_on_sd) {
    char path[MAX_FIRMWARE_NAME+2];
    snprintf(path, sizeof(path), "/%s", folderName);
    if (!fw_on_sd){
        return LittleFS.exists(path);
    } else {
        return SD.exists(path);
    }
    
}

void Storage::createFolder(const char* folderName, const bool fw_on_sd) {
    char path[MAX_FIRMWARE_NAME+2];
    snprintf(path, sizeof(path), "/%s", folderName);
    if (!fw_on_sd){
        if (LittleFS.mkdir(path)) {
            LOGF("Folder '%s' created successfully\n", folderName);
        } else {
            LOGF("Failed to create folder '%s'\n", folderName);
        }
    } else {
        if (SD.mkdir(path)) {
            LOGF("Folder '%s' created successfully\n", folderName);
        } else {
            LOGF("Failed to create folder '%s'\n", folderName);
        }
    }
    
}

bool Storage::fileExistsAndNonEmpty(const char* filePath, const bool fw_on_sd) {
    if (!fw_on_sd){
        // Check if the file exists in LittleFS
        if (!LittleFS.exists(filePath)) {
            return false;
        }
        File file = LittleFS.open(filePath, "r");
        if (file) {
            size_t fileSize = file.size();
            file.close();
            return fileSize > 0; // Check if the file is non-empty
        }
    } else {
        // Check if the file exists in LittleFS
        if (!SD.exists(filePath)) {
            return false;
        }
        // Check if the file exists in SD card
        File file = SD.open(filePath, FILE_READ);
        if (file) {
            size_t fileSize = file.size();
            file.close();
            return fileSize > 0; // Check if the file is non-empty
        }
    }    
    return true;
}

bool Storage::initSDcard(){
    if (!SD.begin(CS, spi)) {
        LOGLN("Card Mount Failed");
        return false;
    }
    uint8_t cardType = SD.cardType();
    if (cardType == CARD_NONE) {
        LOGLN("No SD card attached");
        return false;
    }
    LOG("SD Card: ");
    switch (cardType) {
        case CARD_MMC: 
            strcpy(sdcard_type, "MMC");
            LOGLN(sdcard_type);
            break;

        case CARD_SD:
            strcpy(sdcard_type, "SDSC");
            LOGLN(sdcard_type);
            break;

        case CARD_SDHC:
            strcpy(sdcard_type, "SDHC");
            LOGLN(sdcard_type);
            break;
        case CARD_UNKNOWN:
            strcpy(sdcard_type, "UNKNOWN");
            LOGLN(sdcard_type);
            break;
    }
    totalSpaceSD = SD.cardSize();
    usedSpaceSD = SD.usedBytes();
    LOGF("SD Card usage: %.2f %%  (%.2f / %.2f KB)\n", (usedSpaceSD)*100.0/(totalSpaceSD), usedSpaceSD/1024.0, totalSpaceSD/1024.0);
    // check if sd card has folder firmware. if not create it
    if (!folderExists(FIRMWARE_FOLDER, true)) {
        // Create the folder if it doesn't exist
        createFolder(FIRMWARE_FOLDER, true);
    }
    return true;
}

void Storage::deinitSDcard() {
    // Close SD file system
    strcpy(sdcard_type, "");
    totalSpaceSD = 0;
    usedSpaceSD = 0;
    SD.end();
    LOGLN("SD card deinitialized");
}

void Storage::listFirmware(char fw_list[][MAX_FIRMWARE_NAME+1], uint8_t* fw_count, bool fw_on_sd[MAX_FIRMWARE_COUNT]) {
    *fw_count = 0;

    // ===== LITTLEFS =====
    String lfsPath = "/" + String(FIRMWARE_FOLDER);
    if (!LittleFS.exists(lfsPath)) {
        LittleFS.mkdir(lfsPath);
    }

    File root = LittleFS.open(lfsPath);
    if (!root.isDirectory()) {
        LittleFS.remove(lfsPath);
        LittleFS.mkdir(lfsPath);
        root = LittleFS.open(lfsPath);
    }

    File file = root.openNextFile();
    while (file && *fw_count < MAX_FIRMWARE_COUNT) {
        const char* name = file.name();
        if (file.isDirectory()) {
            if (strcmp(name, FIRMWARE_FOLDER) != 0) {
                strncpy(fw_list[*fw_count], name, MAX_FIRMWARE_NAME);
                fw_list[*fw_count][MAX_FIRMWARE_NAME] = '\0';
                fw_on_sd[*fw_count] = false;
                (*fw_count)++;
            }
        } else {
            String filename(name);
            if (filename.endsWith(".elf")) {
                filename = filename.substring(filename.lastIndexOf("/") + 1, filename.length() - 4); // strip folder and ".elf"
                strncpy(fw_list[*fw_count], filename.c_str(), MAX_FIRMWARE_NAME);
                fw_list[*fw_count][MAX_FIRMWARE_NAME] = '\0';
                fw_on_sd[*fw_count] = false;
                (*fw_count)++;
            }
        }
        file = root.openNextFile();
    }

    // ===== SD CARD =====
    if (sdcard_ok) {
        String sdPath = "/" + String(FIRMWARE_FOLDER);
        if (SD.exists(sdPath)) {
            File sdRoot = SD.open(sdPath);
            if (sdRoot && sdRoot.isDirectory()) {
                File sdFile = sdRoot.openNextFile();
                while (sdFile && *fw_count < MAX_FIRMWARE_COUNT) {
                    const char* name = sdFile.name();
                    if (sdFile.isDirectory()) {
                        if (strcmp(name, FIRMWARE_FOLDER) != 0) {
                            strncpy(fw_list[*fw_count], name, MAX_FIRMWARE_NAME);
                            fw_list[*fw_count][MAX_FIRMWARE_NAME] = '\0';
                            fw_on_sd[*fw_count] = true;
                            (*fw_count)++;
                        }
                    } else {
                        String filename(name);
                        if (filename.endsWith(".elf")) {
                            filename = filename.substring(filename.lastIndexOf("/") + 1, filename.length() - 4); // strip folder and ".elf"
                            strncpy(fw_list[*fw_count], filename.c_str(), MAX_FIRMWARE_NAME);
                            fw_list[*fw_count][MAX_FIRMWARE_NAME] = '\0';
                            fw_on_sd[*fw_count] = true;
                            (*fw_count)++;
                        }
                    }
                    sdFile = sdRoot.openNextFile();
                }
            }
        }
    }
}


bool Storage::isFirmwareNameUnique(const char* fileName) {
    char fullPath[MAX_FIRMWARE_NAME+5];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fileName);
    if (LittleFS.exists(fullPath)) {
        LOGF("File %s already exists in LittleFS folder\n", fullPath);
        return false;
    }
    if (sdcard_ok) {
        if (SD.exists(fullPath)) {
            LOGF("File %s already exists in SD card folder\n", fullPath);
            return false;
        }
    } 
    return true;
}

void Storage::updateSelectedFirmware(const char* fileName) {
    LOGF("update selected firmware to %s\n", fileName);
    preferences.putString(SELECTED_FIRMWARE, fileName);
}

bool Storage::getSelectedFileName(char* buffer) {
    size_t len = preferences.getString(SELECTED_FIRMWARE, buffer, MAX_FIRMWARE_NAME);
    return len > 0; // True if something was retrieved
}


void Storage::updateEngineerMode(const bool engineerMode){
    LOGF("update engineer mode to %d\n", engineerMode);
    preferences.putBool(ENGINEER_MODE, engineerMode);
}

void Storage::updateHVMode(const bool HVMode){
    LOGF("update HV mode to %d\n", HVMode);
    preferences.putBool(HV_MODE, HVMode);
}

void Storage::updateLEDBrightness(const uint8_t b){
    LOGF("update LED brightness to %d\n", b);
    preferences.putChar(LED_BRIGHTNESS, b);
}

void Storage::updateScreenBrightness(const uint8_t b){
    LOGF("update Screen brightness to %d\n", b);
    preferences.putChar(SCREEN_BRIGHTNESS, b);
}

void Storage::updateSleepTimer(const uint8_t b){
    LOGF("update Sleep timer to %d\n", b);
    preferences.putChar(SLEEP_TIMER, b);
}

void Storage::updateDeviceName(const char* device_name) {
    LOGF("update device name to %s\n", device_name);
    preferences.putString(DEVICE_NAME, device_name);
}

bool Storage::deleteFirmware(const char* fileName, const bool fw_on_sd) {
    char fullPath[MAX_FIRMWARE_NAME+5];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fileName);

    File dir;
    if (fw_on_sd) {
        dir = SD.open(fullPath);
    } else {
        dir = LittleFS.open(fullPath);
    }
    if (!dir || !dir.isDirectory()) {
        LOGLN("Failed to open folder or not a directory");
        return false;
    }

    File file = dir.openNextFile();
    while (file) {
        const char* currentFileName = file.name();
        LOGF("Deleting file: %s\n", currentFileName);
        file.close();

        char filePath[MAX_FIRMWARE_NAME+30];
        snprintf(filePath, sizeof(filePath), "%s/%s", fullPath, currentFileName);
        if (fw_on_sd) {
            SD.remove(filePath);
        } else {
            LittleFS.remove(filePath);
        }
        file = dir.openNextFile();
    }

    if (!fw_on_sd){
        if (!LittleFS.rmdir(fullPath)) {
            LOGF("Failed to delete folder: %s\n", fullPath);
            return false;
        }
    } else {
        if (!SD.rmdir(fullPath)) {
            LOGF("Failed to delete folder: %s\n", fullPath);
            return false;
        }
    }
    

    return true;
}

bool Storage::isFirmwareExistAndDecoded(const char* fileName, const bool fw_on_sd) {
    char folderPath[MAX_FIRMWARE_NAME+20];
    snprintf(folderPath, sizeof(folderPath), "/firmware/%s/", fileName);

    char hexFile[MAX_FIRMWARE_NAME+30];
    char eepFile[MAX_FIRMWARE_NAME+30];
    char chipFile[MAX_FIRMWARE_NAME+30];

    snprintf(hexFile, sizeof(hexFile), "%s%s", folderPath, HEX_FILE);
    snprintf(eepFile, sizeof(eepFile), "%s%s", folderPath, EEP_FILE);
    snprintf(chipFile, sizeof(chipFile), "%s%s", folderPath, CHIP_FILE);

    if (!fileExistsAndNonEmpty(hexFile, fw_on_sd)) {
        return false;
    }

    if (!fileExistsAndNonEmpty(eepFile, fw_on_sd)) {
        return false;
    }

    if (!fileExistsAndNonEmpty(chipFile, fw_on_sd)) {
        return false;
    }

    return true;
}

bool Storage::isFirmwareExistAndNotDecoded(const char* fileName, const bool fw_on_sd) {
    char elfFile[MAX_FIRMWARE_NAME + 20];
    snprintf(elfFile, sizeof(elfFile), "/firmware/%s.elf", fileName);
    return fileExistsAndNonEmpty(elfFile, fw_on_sd);
}
void Storage::getFirmwareInfo(const char* fileName, size_t* hexSize, size_t* eepSize, char* chipName, const bool fw_on_sd) {
    *hexSize = 0;
    *eepSize = 0;
    chipName[0] = '\0';

    char path[MAX_FIRMWARE_NAME+30];

    // HEX_FILE
    snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, HEX_FILE);
    File hexFile;
    if (!fw_on_sd){
        hexFile = LittleFS.open(path, "r");
    } else {
        hexFile = SD.open(path, FILE_READ);
    }
    if (hexFile) {
        *hexSize = hexFile.size();  // code crash while executing this line. Why?
        hexFile.close();
    }

    // EEP_FILE
    snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, EEP_FILE);
    File eepFile;
    if (!fw_on_sd){
        eepFile = LittleFS.open(path, "r");
    } else {
        eepFile = SD.open(path, FILE_READ);
    }
    if (eepFile) {
        *eepSize = eepFile.size();
        eepFile.close();
    }

    // CHIP_FILE
    snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, CHIP_FILE);
    File chipFile;
    if (!fw_on_sd){
        chipFile = LittleFS.open(path, "r");
    } else {
        chipFile = SD.open(path, FILE_READ);
    }
    if (chipFile) {
        size_t len = chipFile.readBytes(chipName, MAX_CHIP_NAME-1);
        chipName[len] = '\0'; // Ensure null-termination
        chipFile.close();
    }
}

bool Storage::readFileBuffer(const char* folderName, const char* fileName, size_t offset, size_t readAmount, uint8_t* buffer, size_t* actualRead, const bool fw_on_sd) {
    // Build the file directory path
    char file_directory[MAX_FIRMWARE_NAME+30];  // Ensure the path buffer is large enough
    snprintf(file_directory, sizeof(file_directory), "/%s/%s", folderName, fileName);

    // Open the file
    File file;
    if (!fw_on_sd){
        file = LittleFS.open(file_directory, "r");
    } else {
        file = SD.open(file_directory, FILE_READ);
    }
    
    if (!file) {
        LOGF("Failed to open file %s for reading\n", file_directory);
        return false;
    }

    if (readAmount > UPDI_BUFFER_SIZE) {
        LOGLN("Read amount is too big!");
        file.close();
        return false;
    }

    size_t fileSize = file.size();

    if (offset >= fileSize) {
        LOGLN("Offset is beyond the file size!");
        file.close();
        return false;
    }

    // Adjust readAmount if it exceeds the remaining file size
    *actualRead = min(readAmount, fileSize - offset);

    if (!file.seek(offset, SeekSet)) {
        LOGLN("Failed to seek to the specified offset");
        file.close();
        return false;
    }

    // Read the specified amount of data into the buffer
    file.read(buffer, *actualRead);

    // Close the file
    file.close();
    return true;
}

void Storage::writeChunkFirmwareFile(const char* firmwareName, const char* fileName, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+30];  // Ensure it's large enough to store the path
    snprintf(folder, sizeof(folder), "/%s/%s", FIRMWARE_FOLDER, firmwareName);
    char filePath[MAX_FIRMWARE_NAME+30];
    snprintf(filePath, sizeof(filePath), "%s/%s", folder, fileName);

    // Create the directory if it doesn't exist
    if (!folderExists(folder, fw_on_sd)) {
        createFolder(folder, fw_on_sd);
    }
    // Open the file for appending 
    File file;
    if (fw_on_sd){
        file = SD.open(filePath, FILE_APPEND);  // Use FILE_APPEND for append mode
    } else {
        file = LittleFS.open(filePath, "a");  // Use "a" for append mode
    } 

    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for appending: %s\n", filePath);
        return;  // Handle error if necessary
    }

    // Write data to the file
    size_t bytesWritten = file.write(fileData, len);
    
    // Log the number of bytes written
    if (bytesWritten == len) {
        LOGF("Successfully wrote %zu bytes to file: %s\n", bytesWritten, filePath);
    } else {
        LOGF("Failed to write all data to file: %s\n", filePath);
    }

    // Close the file
    file.close();
}

void Storage::writeChunkELFFile(const char* firmwareName, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+20];  // Ensure it's large enough to store the path
    snprintf(folder, sizeof(folder), "/%s/%s.elf", FIRMWARE_FOLDER, firmwareName);

    // Open the file for writing 
    File file;
    if (!fw_on_sd){
        file = LittleFS.open(folder, "w");  // Use "w" for write mode
    } else {
        file = SD.open(folder, FILE_WRITE);
    }

    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for writing: %s\n", folder);
        return;  // Handle error if necessary
    }

    // Write data to the file
    size_t bytesWritten = file.write(fileData, len);
    
    // Log the number of bytes written
    if (bytesWritten == len) {
        LOGF("Successfully wrote %zu bytes to file: %s\n", bytesWritten, folder);
    } else {
        LOGF("Failed to write all data to file: %s\n", folder);
    }

    // Close the file
    file.close();
}

void Storage::cleanELF(const char* firmwareName, const bool fw_on_sd) {
    // Paths to the files
    char chipPath[MAX_FIRMWARE_NAME+30];
    char elfPath[MAX_FIRMWARE_NAME+30];

    snprintf(chipPath, sizeof(chipPath), "/%s/%s/%s", FIRMWARE_FOLDER, firmwareName, CHIP_FILE);
    snprintf(elfPath, sizeof(elfPath), "/%s/%s.elf", FIRMWARE_FOLDER, firmwareName);

    // Write expectedChipName to CHIP_FILE
    File chipFile;
    if (!fw_on_sd){
        chipFile = LittleFS.open(chipPath, "w");
    } else {
        chipFile = SD.open(chipPath, FILE_WRITE);
    }
    if (chipFile) {
        chipFile.print(expectedChipName); // Write chip name
        chipFile.close(); // Close the file
    } else {
        LOGLN("Failed to open chip file for writing");
    }

    // Delete ELF file if it exists
    if (!fw_on_sd){
        if (LittleFS.exists(elfPath)) {
            if (LittleFS.remove(elfPath)) {
                LOGF("Deleted %s successfully\n", elfPath);
            } else {
                LOGF("Failed to delete %s\n", elfPath);
            }
        }
    } else {
        if (SD.exists(elfPath)) {
            if (SD.remove(elfPath)) {
                LOGF("Deleted %s successfully\n", elfPath);
            } else {
                LOGF("Failed to delete %s\n", elfPath);
            }
        }
    }
}

void Storage::getUsage() {
    // Get LittleFS usage
    totalSpace = LittleFS.totalBytes();
    usedSpace = LittleFS.usedBytes();
    LOGF("%.2f %% usage (%.2f / %.2f KB)\n", (usedSpace)*100.0/(totalSpace), usedSpace/1024.0, totalSpace/1024.0);
    // Get SD card usage
    if (sdcard_ok) {
        totalSpaceSD = SD.cardSize();
        usedSpaceSD = SD.usedBytes();
        LOGF("SD Card usage: %.2f %%  (%.2f / %.2f KB)\n", (usedSpaceSD)*100.0/(totalSpaceSD), usedSpaceSD/1024.0, totalSpaceSD/1024.0);
    } else {
        totalSpaceSD = 0;
        usedSpaceSD = 0;
    }
}