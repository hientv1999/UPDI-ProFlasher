#include "storage.hpp"

bool Storage::folderExists(const char* folderName) {
    char path[MAX_FIRMWARE_NAME+2];
    snprintf(path, sizeof(path), "/%s", folderName);
    return LittleFS.exists(path);
}

void Storage::createFolder(const char* folderName) {
    char path[MAX_FIRMWARE_NAME+2];
    snprintf(path, sizeof(path), "/%s", folderName);

    if (LittleFS.mkdir(path)) {
        LOGF("Folder '%s' created successfully\n", folderName);
    } else {
        LOGF("Failed to create folder '%s'\n", folderName);
    }
}

bool Storage::fileExistsAndNonEmpty(const char* filePath) {
    return LittleFS.exists(filePath);
}

void Storage::listFirmware(char fw_list[][MAX_FIRMWARE_NAME+1], uint8_t* fw_count) {
    *fw_count = 0;
    // Open the directory
    if (!LittleFS.exists("/" + String(FIRMWARE_FOLDER))) {
        // create folder
        LittleFS.mkdir("/" + String(FIRMWARE_FOLDER));
    }
    File root = LittleFS.open("/" + String(FIRMWARE_FOLDER));
    if (!root.isDirectory()) {
        // make it a folder
        LittleFS.remove("/" + String(FIRMWARE_FOLDER));
        LittleFS.mkdir("/" + String(FIRMWARE_FOLDER));
    }

    // Iterate over the entries in the folder
    File file = root.openNextFile();
    while (file && *fw_count < MAX_FIRMWARE_COUNT) {
        // Check if the entry is a directory
        if (file.isDirectory() && strcmp(FIRMWARE_FOLDER, file.name()) != 0) {
            // Add folder name to the list
            strcpy(fw_list[*fw_count], file.name());
            (*fw_count)++;
        }

        // Move to the next file/folder
        file = root.openNextFile();
    }
}

bool Storage::isFirmwareNameUnique(const char* fileName) {
    char fullPath[MAX_FIRMWARE_NAME+5];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fileName);
    if (LittleFS.exists(fullPath)) {
        LOGF("File %s already exists in firmware folder\n", fullPath);
        return false;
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

bool Storage::deleteFirmware(const char* fileName) {
    char fullPath[MAX_FIRMWARE_NAME+5];
    snprintf(fullPath, sizeof(fullPath), "/%s/%s", FIRMWARE_FOLDER, fileName);

    File dir = LittleFS.open(fullPath);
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
        LittleFS.remove(filePath);

        file = dir.openNextFile();
    }

    if (!LittleFS.rmdir(fullPath)) {
        LOGF("Failed to delete folder: %s\n", fullPath);
        return false;
    }

    return true;
}

bool Storage::isFirmwareExistAndDecoded(const char* fileName) {
    char folderPath[MAX_FIRMWARE_NAME+20];
    snprintf(folderPath, sizeof(folderPath), "/firmware/%s/", fileName);

    char hexFile[MAX_FIRMWARE_NAME+30];
    char eepFile[MAX_FIRMWARE_NAME+30];
    char chipFile[MAX_FIRMWARE_NAME+30];

    snprintf(hexFile, sizeof(hexFile), "%s%s", folderPath, HEX_FILE);
    snprintf(eepFile, sizeof(eepFile), "%s%s", folderPath, EEP_FILE);
    snprintf(chipFile, sizeof(chipFile), "%s%s", folderPath, CHIP_FILE);

    if (!fileExistsAndNonEmpty(hexFile)) {
        return false;
    }

    if (!fileExistsAndNonEmpty(eepFile)) {
        return false;
    }

    if (!fileExistsAndNonEmpty(chipFile)) {
        return false;
    }

    return true;
}

bool Storage::isFirmwareExistAndNotDecoded(const char* fileName) {
    char folderPath[MAX_FIRMWARE_NAME+20];
    snprintf(folderPath, sizeof(folderPath), "/firmware/%s/", fileName);
    char elfFile[MAX_FIRMWARE_NAME+30];
    snprintf(elfFile, sizeof(elfFile), "%s%s", folderPath, ELF_FILE);
    return fileExistsAndNonEmpty(elfFile);
}
void Storage::getFirmwareInfo(const char* fileName, size_t* hexSize, size_t* eepSize, char* chipName) {
    *hexSize = 0;
    *eepSize = 0;
    chipName[0] = '\0';

    char path[MAX_FIRMWARE_NAME+30];

    // HEX_FILE
    snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, HEX_FILE);
    File hexFile = LittleFS.open(path, "r");
    if (hexFile) {
        *hexSize = hexFile.size();  // code crash while executing this line. Why?
        hexFile.close();
    }

    // EEP_FILE
    snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, EEP_FILE);
    File eepFile = LittleFS.open(path, "r");
    if (eepFile) {
        *eepSize = eepFile.size();
        eepFile.close();
    }

    // CHIP_FILE
    snprintf(path, sizeof(path), "/firmware/%s/%s", fileName, CHIP_FILE);
    File chipFile = LittleFS.open(path, "r");
    if (chipFile) {
        size_t len = chipFile.readBytes(chipName, MAX_CHIP_NAME-1);
        chipName[len] = '\0'; // Ensure null-termination
        chipFile.close();
    }
}

bool Storage::readFileBuffer(const char* folderName, const char* fileName, size_t offset, size_t readAmount, uint8_t* buffer, size_t* actualRead) {
    // Build the file directory path
    char file_directory[MAX_FIRMWARE_NAME+30];  // Ensure the path buffer is large enough
    snprintf(file_directory, sizeof(file_directory), "/%s/%s", folderName, fileName);

    // Open the file
    File file = LittleFS.open(file_directory, "r");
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

void Storage::writeChunkFirmwareFile(const char* firmwareName, const char* fileName, uint8_t* fileData, size_t len) {
    // Construct the folder path
    char folder[MAX_FIRMWARE_NAME+30];  // Ensure it's large enough to store the path
    snprintf(folder, sizeof(folder), "/%s/%s", FIRMWARE_FOLDER, firmwareName);

    // Create the directory if it doesn't exist
    if (!folderExists(folder)) {
        LittleFS.mkdir(folder);
    }

    // Open the file for appending
    char filePath[MAX_FIRMWARE_NAME+30];
    snprintf(filePath, sizeof(filePath), "%s/%s", folder, fileName);
    File file = LittleFS.open(filePath, "a");  // Use "a" for append mode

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

void Storage::cleanELF(const char* firmwareName) {
    // Paths to the files
    char chipPath[MAX_FIRMWARE_NAME+30];
    char elfPath[MAX_FIRMWARE_NAME+30];

    snprintf(chipPath, sizeof(chipPath), "/%s/%s/%s", FIRMWARE_FOLDER, firmwareName, CHIP_FILE);
    snprintf(elfPath, sizeof(elfPath), "/%s/%s/%s", FIRMWARE_FOLDER, firmwareName, ELF_FILE);

    // Write expectedChipName to CHIP_FILE
    File chipFile = LittleFS.open(chipPath, "w");
    if (chipFile) {
        chipFile.print(expectedChipName); // Write chip name
        chipFile.close(); // Close the file
    } else {
        LOGLN("Failed to open chip file for writing");
    }

    // Delete ELF file if it exists
    if (LittleFS.exists(elfPath)) {
        if (LittleFS.remove(elfPath)) {
            LOGF("Deleted %s successfully\n", ELF_FILE);
        } else {
            LOGF("Failed to delete %s\n", ELF_FILE);
        }
    }
}

void Storage::getUsage(size_t &usedBytes, size_t &totalBytes){
    totalBytes = LittleFS.totalBytes();
    usedBytes = LittleFS.usedBytes();
    LOGF("%.2f %% usage (%.2f / %.2f KB)\n", (usedBytes)*100.0/(totalBytes), usedBytes/1024.0, totalBytes/1024.0);
}