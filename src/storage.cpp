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
    if (!SD.begin(CS, spi, SD_SPI_FREQ)) {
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
    totalSD = SD.cardSize();
    usedSD = SD.usedBytes();
    LOGF("SD Card usage: %.2f %%  (%.2f / %.2f KB)\n", (usedSD)*100.0/(totalSD), usedSD/1024.0, totalSD/1024.0);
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
    totalSD = 0;
    usedSD = 0;
    SD.end();
    LOGLN("SD card deinitialized");
}

void Storage::listFirmware(char fw_list[][MAX_FIRMWARE_NAME + 1], uint8_t* fw_count, bool fw_on_sd[MAX_FIRMWARE_COUNT]) {
    *fw_count = 0;

    auto scanFirmwareFolder = [&](fs::FS &fs, bool is_sd) {
        String path = "/" + String(FIRMWARE_FOLDER);
        if (!fs.exists(path)) {
            fs.mkdir(path);
        }

        File root = fs.open(path);
        if (!root || !root.isDirectory()) {
            fs.remove(path);
            fs.mkdir(path);
            root = fs.open(path);
        }

        File file = root.openNextFile();
        while (file && *fw_count < MAX_FIRMWARE_COUNT) {
            const char* name = file.name();
            if (file.isDirectory()) {
                if (strcmp(name, FIRMWARE_FOLDER) != 0) {
                    strncpy(fw_list[*fw_count], name, MAX_FIRMWARE_NAME);
                    fw_list[*fw_count][MAX_FIRMWARE_NAME] = '\0';
                    fw_on_sd[*fw_count] = is_sd;
                    (*fw_count)++;
                }
            } else {
                String filename(name);
                if (filename.endsWith(".elf")) {
                    filename = filename.substring(filename.lastIndexOf("/") + 1, filename.length() - 4); // strip path and ".elf"
                    strncpy(fw_list[*fw_count], filename.c_str(), MAX_FIRMWARE_NAME);
                    fw_list[*fw_count][MAX_FIRMWARE_NAME] = '\0';
                    fw_on_sd[*fw_count] = is_sd;
                    (*fw_count)++;
                }
            }
            file = root.openNextFile();
        }
    };

    // Scan LittleFS
    scanFirmwareFolder(LittleFS, false);

    // Scan SD if available
    if (sdcard_ok) {
        scanFirmwareFolder(SD, true);
    }

    LOGF("There are %d firmware(s)\n", *fw_count);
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
    char fullPath[MAX_FIRMWARE_NAME + 5];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fileName);
    char elfPath[MAX_FIRMWARE_NAME + 20];
    snprintf(elfPath, sizeof(elfPath), "/%s/%s.elf", FIRMWARE_FOLDER, fileName);

    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    fs.remove(elfPath);
    LOGF("Deleting file %s\n", elfPath);

    File dir = fs.open(fullPath);
    if (!dir || !dir.isDirectory()) {
        LOGLN("Failed to open folder or not a directory");
        return false;
    }

    File file = dir.openNextFile();
    while (file) {
        const char* currentFileName = file.name();
        LOGF("Deleting file: %s\n", currentFileName);
        file.close();

        char filePath[MAX_FIRMWARE_NAME + 30];
        snprintf(filePath, sizeof(filePath), "%s/%s", fullPath, currentFileName);
        fs.remove(filePath);
        file = dir.openNextFile();
    }

    if (!fs.rmdir(fullPath)) {
        LOGF("Failed to delete folder: %s\n", fullPath);
        return false;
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

    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    char path[MAX_FIRMWARE_NAME + 30];

    auto getFileSize = [&](const char* filename, size_t* sizeOut) {
        snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, filename);
        File f = fs.open(path, FILE_READ);
        if (f && f.available()) {
            *sizeOut = f.size();
        }
        f.close();
    };

    getFileSize(HEX_FILE, hexSize);
    getFileSize(EEP_FILE, eepSize);

    // CHIP_FILE
    snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, CHIP_FILE);
    File chipFile = fs.open(path, FILE_READ);
    if (chipFile) {
        size_t len = chipFile.readBytes(chipName, MAX_CHIP_NAME - 1);
        chipName[len] = '\0'; // Ensure null-termination
        chipFile.close();
    }
}

bool Storage::readFileBuffer(const char* folderName, const char* fileName, size_t offset, size_t readAmount, uint8_t* buffer, size_t* actualRead, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    char filePath[MAX_FIRMWARE_NAME + 30];
    snprintf(filePath, sizeof(filePath), "/%s/%s", folderName, fileName);

    File file = fs.open(filePath, FILE_READ);
    if (!file) {
        LOGF("Failed to open file %s for reading\n", filePath);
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
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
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
    File file = fs.open(filePath, FILE_APPEND);

    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for appending: %s\n", filePath);
        return;  // Handle error if necessary
    }

    size_t totalWritten = 0;
    while (totalWritten < len) {
        size_t remain_amount = len-totalWritten;
        size_t written = file.write(fileData + totalWritten, remain_amount);
        if (written == 0) {
            break;
        }
        totalWritten += written;
    }

    // Close the file
    file.close();
}

void Storage::writeChunkELFFile(const char* firmwareName, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+20];  // Ensure it's large enough to store the path
    snprintf(folder, sizeof(folder), "/%s/%s.elf", FIRMWARE_FOLDER, firmwareName);

    // Open the file for writing 
    File file = fs.open(folder, FILE_APPEND);

    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for writing: %s\n", folder);
        return;  // Handle error if necessary
    }

    size_t totalWritten = 0;
    // Write all data (handle partial writes)
    while (totalWritten < len) {
        size_t remain_amount = len-totalWritten;
        size_t written = file.write(fileData + totalWritten, remain_amount);
        
        totalWritten += written;
        if (written == 0) {
            break;
        } else {
            LOGLN(len);
        }
    }

    // Close the file
    file.close();
}

void Storage::cleanELF(const char* firmwareName, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    char chipPath[MAX_FIRMWARE_NAME + 30];
    char elfPath[MAX_FIRMWARE_NAME + 30];

    snprintf(chipPath, sizeof(chipPath), "/%s/%s/%s", FIRMWARE_FOLDER, firmwareName, CHIP_FILE);
    snprintf(elfPath, sizeof(elfPath), "/%s/%s.elf", FIRMWARE_FOLDER, firmwareName);

    File chipFile = fs.open(chipPath, FILE_WRITE);
    if (chipFile) {
        chipFile.print(expectedChipName);
        chipFile.close();
    } else {
        LOGLN("Failed to open chip file for writing");
    }

    if (fs.exists(elfPath)) {
        if (fs.remove(elfPath)) {
            LOGF("Deleted %s successfully\n", elfPath);
        } else {
            LOGF("Failed to delete %s\n", elfPath);
        }
    }
}

void Storage::getUsage() {
    // Get LittleFS usage
    totalInternal = LittleFS.totalBytes();
    usedInternal = LittleFS.usedBytes();
    LOGF("%.2f %% usage (%.2f / %.2f KB)\n", (usedInternal)*100.0/(totalInternal), usedInternal/1024.0, totalInternal/1024.0);
    // Get SD card usage
    if (sdcard_ok) {
        totalSD = SD.cardSize();
        usedSD = SD.usedBytes();
        LOGF("SD Card usage: %.2f %%  (%.2f / %.2f KB)\n", (usedSD)*100.0/(totalSD), usedSD/1024.0, totalSD/1024.0);
    } else {
        totalSD = 0;
        usedSD = 0;
    }
}