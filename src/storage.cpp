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

size_t Storage::getFileSize(const char* folderName, const char* fileName, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    char filePath[MAX_FIRMWARE_NAME + 40];
    snprintf(filePath, sizeof(filePath), "/%s/%s", folderName, fileName);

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
    const char* optionalFiles[] = {EEP_FILE, USR_FILE, LOCKBIT_FILE};
    char pathBuffer[MAX_FIRMWARE_NAME + 40];

    // Prepare base folder path
    int baseLen = snprintf(pathBuffer, sizeof(pathBuffer), "/%s/%s/", FIRMWARE_FOLDER, fw.fwName);
    if (baseLen <= 0 || baseLen >= (int)sizeof(pathBuffer)) return false;

    // Check that CHIP_FILE exists and is non-empty (mandatory)
    snprintf(pathBuffer + baseLen, sizeof(pathBuffer) - baseLen, "%s", CHIP_FILE);
    if (!fileExistsAndNonEmpty(pathBuffer, fw.on_ext_storage)) return false;

    // Optional checks
    for (int i = 0; i < 3; ++i) {
        snprintf(pathBuffer + baseLen, sizeof(pathBuffer) - baseLen, "%s", optionalFiles[i]);
        if (fileExistsAndNonEmpty(pathBuffer, fw.on_ext_storage)) {
            return true;
        }
    }

    // check if this is multi-section hex
    uint32_t addresses[MAX_SECTION_HEX_COUNT];
    uint8_t hex_section_count = 0;
    getSectionAddress("hex%08X.bin", fw, addresses, MAX_SECTION_HEX_COUNT, &hex_section_count);
    uint8_t fuse_section_count = 0;
    getSectionAddress("fuse%08X.bin", fw, addresses, MAX_SECTION_HEX_COUNT, &fuse_section_count);
    if (hex_section_count > 0 || fuse_section_count > 0) {
        return true;
    }
    return false;  // CHIP_FILE exists but no other files exist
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

bool Storage::getSectionAddress(const char* decipher_format, const fw_detail fw, uint32_t* address_buf, const uint8_t max_len, uint8_t* section_count){
    *section_count = 0;
    String folder = String(FIRMWARE_FOLDER) + "/" + fw.fwName;
    fs::FS &fs = fw.on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;
    // read through the folder, see if any file has format hex{address}.bin, if yes, concatenate that address to the buffer, increase section_count by 1
    File dir = fs.open("/" + folder);
    if (!dir || !dir.isDirectory()) {
        LOGLN("Failed to open folder or not a directory");
        return false;
    }
    File file = dir.openNextFile();
    while (file) {
        const char* filename = file.name();
        // Check if filename matches the pattern and extract address
        uint32_t address;
        if (sscanf(filename, decipher_format, &address) == 1) {
            if (*section_count < max_len) {
                address_buf[*section_count] = address;
                (*section_count)++;
            } else {
                LOGLN("Address buffer full");
                file.close();
                return false;
            }
        }
        file.close();
        file = dir.openNextFile();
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
    char path[MAX_FIRMWARE_NAME + 40];

    uint32_t addresses[MAX_SECTION_HEX_COUNT];
    uint8_t section_count = 0;
    if (getSectionAddress("hex%08X.bin",*fw, addresses, MAX_SECTION_HEX_COUNT, &section_count)) {
        for (uint8_t i = 0; i < section_count; i++) {
            snprintf(path, sizeof(path), "%s/hex%08X.bin", fw->fwName, addresses[i]);
            fw->hexSize += getFileSize(FIRMWARE_FOLDER, path, fw->on_ext_storage);
        }
    }
    fw->eepSize = getFileSize(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + EEP_FILE).c_str(), fw->on_ext_storage);
    if (getSectionAddress("fuse%08X.bin",*fw, addresses, MAX_SECTION_HEX_COUNT, &section_count)) {
        for (uint8_t i = 0; i < section_count; i++) {
            snprintf(path, sizeof(path), "%s/fuse%08X.bin", fw->fwName, addresses[i]);
            fw->fuseSize += getFileSize(FIRMWARE_FOLDER, path, fw->on_ext_storage);
        }
    }
    fw->lockSize = getFileSize(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + LOCKBIT_FILE).c_str(), fw->on_ext_storage);
    // chip file
    snprintf(path, sizeof(path), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, CHIP_FILE);
    File chipFile = fs.open(path, FILE_READ);
    if (chipFile) {
        size_t len = chipFile.readBytes(fw->chipName, MAX_CHIP_NAME - 1);
        fw->chipName[len] = '\0'; // Ensure null-termination
        chipFile.close();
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

bool Storage::readFileBuffer(const char* folderName, const char* fileName, size_t offset, size_t readAmount, uint8_t* buffer, size_t* actualRead, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    char filePath[MAX_FIRMWARE_NAME + 40];
    snprintf(filePath, sizeof(filePath), "/%s/%s", folderName, fileName);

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

bool Storage::readLineBuffer(const char* folderName, const char* fileName, size_t offset, uint8_t* buffer, size_t bufferLen, size_t* actualRead, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;

    char filePath[MAX_FIRMWARE_NAME + 40];
    snprintf(filePath, sizeof(filePath), "/%s/%s", folderName, fileName);

    File file = fs.open(filePath, FILE_READ);
    if (!file) {
        LOGF("Failed to open file %s for reading\n", filePath);
        return false;
    }

    size_t fileSize = file.size();
    if (offset >= fileSize) {
        LOGLN("Offset is beyond the file size!");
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
        buffer[bytesRead++] = c;
    }
    *actualRead = bytesRead;

    // Close the file
    file.close();
    return bytesRead > 0;
}


bool Storage::writeChunkFirmwareFile(const char* firmwareName, const char* fileName, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+20];  // Ensure it's large enough to store the path
    snprintf(folder, sizeof(folder), "/%s/%s", FIRMWARE_FOLDER, firmwareName);
    char filePath[MAX_FIRMWARE_NAME+40];
    snprintf(filePath, sizeof(filePath), "%s/%s", folder, fileName);
    // Create the directory if it doesn't exist
    if (!folderExists(folder, fw_on_sd)) if (!createFolder(folder, fw_on_sd)) return false;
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

bool Storage::writeChunkRawFile(const fw_detail fw, uint8_t* fileData, size_t len, const bool fw_on_sd) {
    fs::FS &fs = fw_on_sd ? (fs::FS&)SD : (fs::FS&)LittleFS;
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+30];  // Ensure it's large enough to store the path
    if (fw.type == fileType::ELF_FORMAT) {
        snprintf(folder, sizeof(folder), "/%s/%s.elf", FIRMWARE_FOLDER, fw.fwName);
    } else if (fw.type == fileType::OUT_FORMAT) {
        snprintf(folder, sizeof(folder), "/%s/%s.out", FIRMWARE_FOLDER, fw.fwName);
    } else if (fw.type == fileType::HEX_FORMAT) {
        snprintf(folder, sizeof(folder), "/%s/%s.hex", FIRMWARE_FOLDER, fw.fwName);
    } else {
        return false;
    }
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

void Storage::cleanRawFile(const fw_detail fw) {
    fs::FS &fs = fw.on_ext_storage ? (fs::FS&)SD : (fs::FS&)LittleFS;
    char rawFile[MAX_FIRMWARE_NAME + 40];
    if (fw.type == fileType::ELF_FORMAT) {
        snprintf(rawFile, sizeof(rawFile), "/%s/%s.elf", FIRMWARE_FOLDER, fw.fwName);
    } else if (fw.type == fileType::OUT_FORMAT) {
        snprintf(rawFile, sizeof(rawFile), "/%s/%s.out", FIRMWARE_FOLDER, fw.fwName);
    } else if (fw.type == fileType::HEX_FORMAT) {
        snprintf(rawFile, sizeof(rawFile), "/%s/%s.hex", FIRMWARE_FOLDER, fw.fwName);
    } else {
        return;
    }
    if (fs.exists(rawFile)) {
        if (fs.remove(rawFile)) {
            LOGF("Deleted %s successfully\n", rawFile);
        } else {
            LOGF("Failed to delete %s\n", rawFile);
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