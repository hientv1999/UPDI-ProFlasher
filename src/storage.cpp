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

SDStatus Storage::getSDcardInfo(){
    uint8_t cardType = SD.cardType();
    if (cardType == CARD_NONE) {
        LOGLN("No SD card attached");
        return SDStatus::NO_CARD;
    }
    LOG("SD Card: ");
    switch (cardType) {
        case CARD_MMC: 
            strcpy(external_card_type, "MMC");
            break;
        case CARD_SD:
            strcpy(external_card_type, "SDSC");
            break;
        case CARD_SDHC:
            strcpy(external_card_type, "SDHC");
            break;
        case CARD_UNKNOWN:
        default:
            strcpy(external_card_type, "UNKNOWN");
            break;
    }
    LOGLN(external_card_type);

    totalExternal = SD.cardSize();
    usedExternal = SD.usedBytes();
    LOGF("SD Card usage: %.2f %%  (%.2f / %.2f KB)\n",
         (usedExternal)*100.0 / (totalExternal),
         usedExternal / 1024.0,
         totalExternal / 1024.0);

    // Ensure the firmware folder exists
    if (!folderExists(FIRMWARE_FOLDER, true)) {
        createFolder(FIRMWARE_FOLDER, true);
    }
    
    return SDStatus::SUCCESS;
}

SDStatus Storage::initSDcard(bool format) {
    if (!SD.begin(CS, spi, SD_SPI_FREQ, "/sd", 5, format)) {
        LOGLN("Card Mount Failed");
        return SDStatus::MOUNT_FAIL;
    }
    return getSDcardInfo();
}


void Storage::deinitSDcard() {
    // Close SD file system
    strcpy(external_card_type, "");
    totalExternal = 0;
    usedExternal = 0;
    SD.end();
    LOGLN("SD card deinitialized");
}

void Storage::listFirmware(fw_detail fwList[MAX_FIRMWARE_COUNT], uint8_t* fw_count) {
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
                    strncpy(fwList[*fw_count].fwName, name, MAX_FIRMWARE_NAME);
                    fwList[*fw_count].fwName[MAX_FIRMWARE_NAME] = '\0';
                    fwList[*fw_count].on_ext_storage = is_sd;
                    (*fw_count)++;
                }
            } else {
                String filename(name);
                if (filename.endsWith(".elf")) {
                    filename = filename.substring(filename.lastIndexOf("/") + 1, filename.length() - 4); // strip path and ".elf"
                    strncpy(fwList[*fw_count].fwName, filename.c_str(), MAX_FIRMWARE_NAME);
                    fwList[*fw_count].fwName[MAX_FIRMWARE_NAME] = '\0';
                    fwList[*fw_count].on_ext_storage = is_sd;
                    (*fw_count)++;
                }
            }
            file = root.openNextFile();
        }
    };

    // Scan LittleFS
    scanFirmwareFolder(LittleFS, false);

    // Scan SD if available
    if (ext_card_status == SDStatus::SUCCESS) {
        scanFirmwareFolder(SD, true);
    }

    LOGF("There are %d firmware(s)\n", *fw_count);
}


bool Storage::isFirmwareNameUnique(const char* fwName) {
    char fullPath[MAX_FIRMWARE_NAME+5];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fwName);
    if (LittleFS.exists(fullPath)) {
        LOGF("File %s already exists in LittleFS folder\n", fullPath);
        return false;
    }
    if (ext_card_status == SDStatus::SUCCESS) {
        if (SD.exists(fullPath)) {
            LOGF("File %s already exists in SD card folder\n", fullPath);
            return false;
        }
    } 
    return true;
}

bool Storage::getSelectedFileName(char* buffer) {
    size_t len = preferences.getString(SELECTED_FIRMWARE, buffer, MAX_FIRMWARE_NAME);
    return len > 0; // True if something was retrieved
}

void Storage::updateBool(const char* key, const bool val){
    LOGF("Update Bool %s to %d\n", key, val);
    preferences.putBool(key, val);
}

void Storage::updateInt(const char* key, const int val) {
    LOGF("Update int %s to %d\n", key, val);
    preferences.putInt(key, val);
}

void Storage::updateChar(const char* key, const char val) {
    LOGF("Update char %s to %d\n", key, val);
    preferences.putChar(key, val);
}

void Storage::updateFloat(const char* key, const float val) {
    LOGF("Update float %s to %.2f\n", key, val);
    preferences.putFloat(key, val);
}

void Storage::updateString(const char* key, const char* val){
    LOGF("Update string %s to %s\n", key, val);
    preferences.putString(SELECTED_FIRMWARE, val);
}

bool Storage::deleteBinaryFile(const char* fwName, const char* binFile, const bool file_on_sd) {
    char deleteFile[MAX_FIRMWARE_NAME + 30];
    snprintf(deleteFile, sizeof(deleteFile), "/%s/%s/%s", FIRMWARE_FOLDER, fwName, binFile);

    fs::FS& fs = file_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    if (!fs.exists(deleteFile)) {
        LOGLN("File does not exist.");
        return false;
    }

    if (fs.remove(deleteFile)) {
        LOGLN("File deleted successfully.");
        return true;
    } else {
        LOGLN("Failed to delete file.");
        return false;
    }
}

bool Storage::deleteFirmware(const fw_detail fw) {
    char fullPath[MAX_FIRMWARE_NAME + 5];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fw.fwName);
    char elfPath[MAX_FIRMWARE_NAME + 20];
    snprintf(elfPath, sizeof(elfPath), "/%s/%s.elf", FIRMWARE_FOLDER, fw.fwName);

    fs::FS &fs = fw.on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;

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

bool Storage::isFirmwareExistAndDecoded(const fw_detail fw) {
    const char* optionalFiles[] = { HEX_FILE, EEP_FILE, USR_FILE, FUSE_FILE, LOCKBIT_FILE};
    char pathBuffer[MAX_FIRMWARE_NAME + 30];

    // Prepare base folder path
    int baseLen = snprintf(pathBuffer, sizeof(pathBuffer), "/firmware/%s/", fw.fwName);
    if (baseLen <= 0 || baseLen >= (int)sizeof(pathBuffer)) return false;

    // Check that CHIP_FILE exists and is non-empty (mandatory)
    snprintf(pathBuffer + baseLen, sizeof(pathBuffer) - baseLen, "%s", CHIP_FILE);
    if (!fileExistsAndNonEmpty(pathBuffer, fw.on_ext_storage)) return false;

    // Optional checks
    for (int i = 0; i < 5; ++i) {
        snprintf(pathBuffer + baseLen, sizeof(pathBuffer) - baseLen, "%s", optionalFiles[i]);
        if (fileExistsAndNonEmpty(pathBuffer, fw.on_ext_storage)) {
            return true;
        }
    }
    return false;  // CHIP_FILE exists but no optional files exist
}

bool Storage::isFirmwareExistAndNotDecoded(const fw_detail fw) {
    char elfFile[MAX_FIRMWARE_NAME + 20];
    snprintf(elfFile, sizeof(elfFile), "/firmware/%s.elf", fw.fwName);
    return fileExistsAndNonEmpty(elfFile, fw.on_ext_storage);
}

void Storage::getFirmwareInfo(fw_detail* fw) {
    fw->fuseSize = 0;
    fw->lockSize = 0;
    fw->hexSize = 0;
    fw->eepSize = 0;
    fw->chipName[0] = '\0';

    fs::FS &fs = fw->on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;
    char path[MAX_FIRMWARE_NAME + 30];

    auto getFileSize = [&](const char* filename, size_t* sizeOut) {
        snprintf(path, sizeof(path), "/firmware/%s/%s", fw->fwName, filename);
        File f = fs.open(path, FILE_READ);
        if (f && f.available()) {
            *sizeOut = f.size();
        }
        f.close();
    };
    getFileSize(FUSE_FILE, &(fw->fuseSize));
    getFileSize(LOCKBIT_FILE, &(fw->lockSize));
    getFileSize(HEX_FILE, &(fw->hexSize));
    getFileSize(EEP_FILE, &(fw->eepSize));

    // chip file
    snprintf(path, sizeof(path), "/firmware/%s/%s", fw->fwName, CHIP_FILE);
    File chipFile = fs.open(path, FILE_READ);
    if (chipFile) {
        size_t len = chipFile.readBytes(fw->chipName, MAX_CHIP_NAME - 1);
        fw->chipName[len] = '\0'; // Ensure null-termination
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

bool Storage::writeChunkFirmwareFile(const char* firmwareName, const char* fileName, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+30];  // Ensure it's large enough to store the path
    snprintf(folder, sizeof(folder), "/%s/%s", FIRMWARE_FOLDER, firmwareName);
    char filePath[MAX_FIRMWARE_NAME+30];
    snprintf(filePath, sizeof(filePath), "%s/%s", folder, fileName);

    // Create the directory if it doesn't exist
    if (!folderExists(folder, fw_on_sd)) createFolder(folder, fw_on_sd);
    // Open the file for appending 
    File file = fs.open(filePath, FILE_APPEND);

    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for appending: %s\n", filePath);
        return false; 
    }
    size_t totalWritten = 0;
    while (totalWritten < len) {
        size_t remain_amount = len-totalWritten;
        size_t written = file.write(fileData + totalWritten, remain_amount);
        if (written == 0) {
            LOGF("Write failed at %u/%u bytes\n", totalWritten, len);
            break;
        }
        totalWritten += written;
    }
    // Close the file
    file.close();
    return (totalWritten == len);
}

bool Storage::writeChunkELFFile(const char* firmwareName, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+20];  // Ensure it's large enough to store the path
    snprintf(folder, sizeof(folder), "/%s/%s.elf", FIRMWARE_FOLDER, firmwareName);

    // Open the file for writing 
    File file = fs.open(folder, FILE_APPEND);

    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for writing: %s\n", folder);
        return false;  // Handle error if necessary
    }
    size_t totalWritten = 0;
    // Write all data (handle partial writes)
    while (totalWritten < len) {
        size_t remain_amount = len-totalWritten;
        size_t written = file.write(fileData + totalWritten, remain_amount);
        if (written == 0) {
            LOGF("Write failed at %u/%u bytes\n", totalWritten, len);
            break;
        }
        totalWritten += written;
    }
    // Close the file
    file.close();
    return (totalWritten == len);
}

void Storage::cleanELF(const fw_detail fw) {
    fs::FS &fs = fw.on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;

    char chipPath[MAX_FIRMWARE_NAME + 30];
    char elfPath[MAX_FIRMWARE_NAME + 30];

    snprintf(chipPath, sizeof(chipPath), "/%s/%s/%s", FIRMWARE_FOLDER, fw.fwName, CHIP_FILE);
    snprintf(elfPath, sizeof(elfPath), "/%s/%s.elf", FIRMWARE_FOLDER, fw.fwName);

    File chipFile = fs.open(chipPath, FILE_WRITE);
    if (chipFile) {
        chipFile.print(fw.chipName);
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
    if (ext_card_status == SDStatus::SUCCESS) {
        totalExternal = SD.cardSize();
        usedExternal = SD.usedBytes();
        LOGF("SD Card usage: %.2f %%  (%.2f / %.2f KB)\n", (usedExternal)*100.0/(totalExternal), usedExternal/1024.0, totalExternal/1024.0);
    } else {
        totalExternal = 0;
        usedExternal = 0;
    }
}