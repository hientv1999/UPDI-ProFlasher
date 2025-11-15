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

bool Storage::createFolder(const char* folderName, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    return fs.mkdir(folderName);
}

bool Storage::fileExistsAndNonEmpty(const char* filePath, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    // Check if the file exists in LittleFS
    if (!fs.exists(filePath)) {
        return false;
    }
    // Check if the file exists
    File file = fs.open(filePath, FILE_READ);
    if (file) {
        size_t fileSize = file.size();
        file.close();
        return fileSize > 0; // Check if the file is non-empty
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

size_t Storage::getFileSize(const char* filePath, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    File file = fs.open(filePath, FILE_READ);
    if (!file) {
        LOGF("Failed to open file %s for reading\n", filePath);
        return 0;
    }

    size_t fileSize = file.size();
    file.close();
    return fileSize;
}

void Storage::listFirmware(fw_detail fwList[MAX_FIRMWARE_COUNT], uint8_t* fw_count) {
    *fw_count = 0;
    auto isAlreadyListed = [&](const char* name) -> bool {
        for (uint8_t i = 0; i < *fw_count; ++i) {
            if (strncmp(fwList[i].fwName, name, MAX_FIRMWARE_NAME) == 0) {
                return true;
            }
        }
        return false;
    };

    auto scanFirmwareFolder = [&](fs::FS &fs, bool is_sd) {
        char path[sizeof(FIRMWARE_FOLDER) + 2];
        snprintf(path, sizeof(path), "/%s", FIRMWARE_FOLDER);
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
                    const char* folderName = strrchr(name, '/');
                    folderName = folderName ? folderName + 1 : name;

                    if (!is_sd || !isAlreadyListed(folderName)) {
                        strncpy(fwList[*fw_count].fwName, folderName, MAX_FIRMWARE_NAME);
                        fwList[*fw_count].fwName[MAX_FIRMWARE_NAME] = '\0';
                        fwList[*fw_count].on_ext_storage = is_sd;
                        (*fw_count)++;
                    }
                }
            } else {
                String filename(name);
                fwList[*fw_count].type = fileType::UNKNOWN_FORMAT;
                if (filename.endsWith(".elf")) {
                    fwList[*fw_count].type = fileType::ELF_FORMAT;
                } else if (filename.endsWith(".out")) {
                    fwList[*fw_count].type = fileType::OUT_FORMAT;
                } else if (filename.endsWith(".hex")) {
                    fwList[*fw_count].type = fileType::HEX_FORMAT;
                }
                if (fwList[*fw_count].type != fileType::UNKNOWN_FORMAT) {
                    filename = filename.substring(filename.lastIndexOf("/") + 1, filename.length() - 4); // strip path
                    if (!is_sd || !isAlreadyListed(filename.c_str())) {
                        strncpy(fwList[*fw_count].fwName, filename.c_str(), MAX_FIRMWARE_NAME);
                        fwList[*fw_count].fwName[MAX_FIRMWARE_NAME] = '\0';
                        fwList[*fw_count].on_ext_storage = is_sd;
                        (*fw_count)++;
                    }
                }
            }
            file = root.openNextFile();
        }
    };
    // First: scan LittleFS without checking duplicates
    scanFirmwareFolder(LittleFS, false);
    // Then: scan SD, skipping duplicates already added from LittleFS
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

bool Storage::deleteFirmware(const fw_detail* fw) {
    char fullPath[MAX_FIRMWARE_NAME + 20];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fw->fwName);
    fs::FS &fs = fw->on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;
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
        char filePath[MAX_FIRMWARE_NAME + 40];
        snprintf(filePath, sizeof(filePath), "%s/%s", fullPath, currentFileName);
        fs.remove(filePath);
        file = dir.openNextFile();
    }
    LOGF("Deleting folder: %s\n", fullPath);
    if (!fs.rmdir(fullPath)) {
        LOGF("Failed to delete folder: %s\n", fullPath);
        return false;
    }
    return true;
}

bool Storage::isFirmwareExistAndDecoded(const fw_detail fw) {

    char path[MAX_FIRMWARE_NAME + 40];
    snprintf(path, sizeof(path), "/%s/%s/%s", FIRMWARE_FOLDER, fw.fwName, CHIP_FILE);
    if (!fileExistsAndNonEmpty(path, fw.on_ext_storage)) return false;
    
    snprintf(path, sizeof(path), "/%s/%s/%s", FIRMWARE_FOLDER, fw.fwName, TABLE_FILE);
    if (!fileExistsAndNonEmpty(path, fw.on_ext_storage)) return false;

    // Read TABLE_FILE, all file of each line must have associated file exist and non-empty
    uint8_t readBuffer[MAX_CHIP_NAME + 10];
    uint32_t readAmount = 0;
    uint32_t offset = 0;

    while (readLineBuffer(path, offset, readBuffer, MAX_CHIP_NAME + 10, &readAmount, fw.on_ext_storage)){   // 8 bytes for address + 4 bytes for extension  + 1 byte for name at minimum
        if (readAmount < 13) return false;
        readBuffer[readAmount] = '\0'; 
        // only read from byte 8th to the end of line
        char dataFilePath[MAX_FIRMWARE_NAME + 40];  // 2 bytes for index, 4 bytes for extension, 4 bytes max for name
        snprintf(dataFilePath, sizeof(dataFilePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw.fwName, (char*)&readBuffer[8]);
        if (!fileExistsAndNonEmpty(dataFilePath, fw.on_ext_storage)) {
            LOGF("Required file %s does not exist or is empty\n", dataFilePath);
            return false;
        }
        offset += readAmount + 1;
    }
    return true;
}

bool Storage::isFirmwareExistAndNotDecoded(const fw_detail fw) {
    char unprocessFile[MAX_FIRMWARE_NAME + 20];
    if (fw.type == fileType::ELF_FORMAT) {
        snprintf(unprocessFile, sizeof(unprocessFile), "/%s/%s.elf", FIRMWARE_FOLDER, fw.fwName);
    } else if (fw.type == fileType::OUT_FORMAT) {
        snprintf(unprocessFile, sizeof(unprocessFile), "/%s/%s.out", FIRMWARE_FOLDER, fw.fwName);
    } else if (fw.type == fileType::HEX_FORMAT) {
        snprintf(unprocessFile, sizeof(unprocessFile), "/%s/%s.hex", FIRMWARE_FOLDER, fw.fwName);
    } else {
        return false;
    } 
    return fileExistsAndNonEmpty(unprocessFile, fw.on_ext_storage);
}

bool Storage::getSectionAddress(const char* type, const fw_detail fw, uint32_t* address_buf, const uint8_t max_len, uint8_t* section_count){
    *section_count = 0;
    char path[MAX_FIRMWARE_NAME + 40];
    snprintf(path, sizeof(path), "/%s/%s/%s", FIRMWARE_FOLDER, fw.fwName, TABLE_FILE);
    if (!fileExistsAndNonEmpty(path, fw.on_ext_storage)) return false;

    // Read TABLE_FILE, all file of each line must have associated file exist and non-empty
    uint8_t readBuffer[MAX_CHIP_NAME + 10];
    uint32_t readAmount = 0;
    uint32_t offset = 0;

    

    while (readLineBuffer(path, offset, readBuffer, sizeof(readBuffer), &readAmount, fw.on_ext_storage)){   // 8 bytes for address + 4 bytes for extension  + 1 byte for name at minimum
        if (readAmount < 13) break;
        readBuffer[readAmount] = '\0'; 
        char* fileName = (char*)&readBuffer[8];
        // check if type matches the pprefix of fileName
        
        if (strncmp(fileName, type, strlen(type)) == 0) {
            // retrieve the index
            char decipher_format[12];
            snprintf(decipher_format, sizeof(decipher_format), "%s%%02X.bin", type);
            uint8_t idx = 0;
            sscanf(fileName, decipher_format, &idx);
            address_buf[idx] = (hexCharToNibble(readBuffer[0]) << 28) | (hexCharToNibble(readBuffer[1]) << 24) |
                              (hexCharToNibble(readBuffer[2]) << 20) | (hexCharToNibble(readBuffer[3]) << 16) |
                              (hexCharToNibble(readBuffer[4]) << 12) | (hexCharToNibble(readBuffer[5]) << 8)  |
                              (hexCharToNibble(readBuffer[6]) << 4)  | (hexCharToNibble(readBuffer[7]) << 0);
            (*section_count)++;
        }
        offset += readAmount + 1;
    }
    return true;
}

void Storage::getFirmwareInfo(fw_detail* fw) {
    fw->fuseSize = 0;
    fw->lockSize = 0;
    fw->hexSize = 0;
    fw->eepSize = 0;
    fw->chipName[0] = '\0';

    fs::FS &fs = fw->on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;

    // table file
    char path[MAX_FIRMWARE_NAME + 40];
    snprintf(path, sizeof(path), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, CHIP_FILE);
    // read to fw->chipName
    File chipFile = fs.open(path, FILE_READ);
    if (!chipFile) return;
    size_t fileSize = chipFile.size();
    chipFile.read((uint8_t*)fw->chipName, min(fileSize, (size_t)MAX_CHIP_NAME - 1));
    fw->chipName[min(fileSize, (size_t)MAX_CHIP_NAME - 1)] = '\0'; // Null-terminate
    chipFile.close();
        
    // read other data files
    snprintf(path, sizeof(path), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, TABLE_FILE);
    uint32_t offset = 0;
    uint32_t readAmount = 0;
    char readBuffer[MAX_CHIP_NAME + 10];   
    while(readLineBuffer(path, offset, (uint8_t*)readBuffer, sizeof(readBuffer), &readAmount, fw->on_ext_storage)){    // 8 bytes for address + 4 bytes for extension  + 1 byte for name at minimum
        
        if (readAmount < 13) break;
        readBuffer[readAmount] = '\0'; 
        // only read from byte 8th to the end of line
        char dataFilePath[MAX_FIRMWARE_NAME + 40];  // 2 bytes for index, 4 bytes for extension, 4 bytes max for name
        char* fileName = (char*)&readBuffer[8];
        snprintf(dataFilePath, sizeof(dataFilePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, fileName);
        size_t fileSize = getFileSize(dataFilePath, fw->on_ext_storage);
        if (strncmp(fileName, HEX_FILE, strlen(HEX_FILE) - sizeof(".bin")) == 0) {
            fw->hexSize += fileSize;
        } else if (strncmp(fileName, EEP_FILE, strlen(EEP_FILE) - sizeof(".bin")) == 0) {
            fw->eepSize += fileSize;
        } else if (strncmp(fileName, FUSE_FILE, strlen(FUSE_FILE) - sizeof(".bin")) == 0) {
            fw->fuseSize += fileSize;
        } else if (strncmp(fileName, LOCKBIT_FILE, strlen(LOCKBIT_FILE) - sizeof(".bin")) == 0) {
            fw->lockSize += fileSize;
        }
        offset += readAmount + 1;
    }
}

bool Storage::updateChipName(fw_detail* fw) {
    fs::FS &fs = fw->on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;
    char path[MAX_FIRMWARE_NAME + 40];
    snprintf(path, sizeof(path), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, CHIP_FILE);

    File chipFile = fs.open(path, FILE_WRITE);
    if (!chipFile) {
        LOGF("Failed to open chip file %s for writing\n", path);
        return false;
    }

    size_t written = chipFile.write((const uint8_t*)fw->chipName, strlen(fw->chipName));
    chipFile.close();

    if (written != strlen(fw->chipName)) {
        LOGF("Failed to write complete chip name to %s\n", path);
        return false;
    }
    return true;
}

bool Storage::readFileBuffer(const char* filePath, size_t offset, size_t readAmount, uint8_t* buffer, size_t* actualRead, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    File file = fs.open(filePath, FILE_READ);
    if (!file) {
        LOGF("Failed to open file %s for reading\n", filePath);
        return false;
    }

    if (readAmount > MAX_BUFFER_SIZE_SUPPORT) {
        LOGLN("Read amount is too big!");
        file.close();
        return false;
    }

    size_t fileSize = file.size();
    if (offset >= fileSize) {
        // LOGLN("Offset is beyond the file size!");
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

bool Storage::readLineBuffer(const char* filePath, size_t offset, uint8_t* buffer, size_t bufferLen, size_t* actualRead, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    *actualRead = 0;
    File file = fs.open(filePath, FILE_READ);
    if (!file) {
        LOGF("Failed to open file %s for reading\n", filePath);
        return false;
    }

    size_t fileSize = file.size();
    if (offset >= fileSize) {
        // LOGLN("Offset is beyond the file size!");
        file.close();
        return false;
    }

    if (!file.seek(offset, SeekSet)) {
        LOGLN("Failed to seek to the specified offset");
        file.close();
        return false;
    }

    size_t bytesRead = 0;
    while (file.available() && bytesRead < bufferLen) { // Leave space for null terminator
        char c = file.read();
        if (c == '\n') {
            break; // Stop reading at newline
        }
        buffer[bytesRead++] = c;
    }
    *actualRead = bytesRead;

    // Close the file
    file.close();
    return bytesRead > 0;
}


bool Storage::writeChunkFirmwareFile(const char* filePath, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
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

bool Storage::writeChunkRawFile(const char* filePath, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    // Open the file for writing 
    File file = fs.open(filePath, FILE_APPEND);

    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for writing: %s\n", filePath);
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

void Storage::cleanRawFile(const char* filePath, bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    if (fs.exists(filePath)) {
        if (fs.remove(filePath)) {
            LOGF("Deleted %s successfully\n", filePath);
        } else {
            LOGF("Failed to delete %s\n", filePath);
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