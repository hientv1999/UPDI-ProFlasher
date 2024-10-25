#include "storage.hpp"

bool Storage::folderExists(const String folderName){
    return LittleFS.exists("/" + folderName);
}

void Storage::createFolder(const String folderName){
    // Create the folder
    if (LittleFS.mkdir("/" + folderName)) {
        LOGF("Folder '%s' created successfully\n", folderName);
    } else {
        LOGF("Failed to create folder '%s'\n", folderName);
    }
}

bool Storage::fileExistsAndNonEmpty(const String filePath) {
    return LittleFS.exists(filePath);
}

bool Storage::listFirmware() {
    firmwareCount = 0;

    // Open the directory
    if (!LittleFS.exists(FIRMWARE_FOLDER)) {
        // create folder
        LittleFS.mkdir(FIRMWARE_FOLDER);
    }
    File root = LittleFS.open(FIRMWARE_FOLDER);
    if (!root.isDirectory()) {
        // make it a folder
        LittleFS.remove(FIRMWARE_FOLDER);
        LittleFS.mkdir(FIRMWARE_FOLDER);
    }

    // Iterate over the entries in the folder
    File file = root.openNextFile();
    while (file && firmwareCount < MAX_FIRMWARE_COUNT) {
        // Check if the entry is a directory
        if (file.isDirectory() && strcmp(FIRMWARE_FOLDER, file.name()) != 0) {
            // Add folder name to the list
            firmwareList[firmwareCount] = String(file.name());
            (firmwareCount)++;
        }

        // Move to the next file/folder
        file = root.openNextFile();
    }
    return true;
}

bool Storage::isFirmwareNameUnique(const String fileName){
    String fullPath = String(FIRMWARE_FOLDER) + "/" + fileName;
    if (LittleFS.exists(fullPath)) {
        LOGF("File %s already exists in firmware folder\n", fullPath.c_str());
        return false; // File already exists, so it's not unique
    }
    return true;
}

void Storage::updateSelectedFirmware(const String fileName){
    LOGF("update selected fileware to %s\n", fileName.c_str());
    preferences.putString(SELECTED_FIRMWARE, fileName);
}

String Storage::getSelectedFileName(){
    return preferences.getString(SELECTED_FIRMWARE, "");
}

bool Storage::getDebugMode(){
    return preferences.getBool(DEBUG_MODE, false);
}

void Storage::updateDebugMode(const bool debugMode){
    LOGF("update debug mode to %d\n", debugMode);
    preferences.putBool(DEBUG_MODE, debugMode);
}

bool Storage::getHVMode(){
    return preferences.getBool(HV_MODE, false);
}

void Storage::updateHVMode(const bool HVMode){
    LOGF("update HV mode to %d\n", HVMode);
    preferences.putBool(HV_MODE, HVMode);
}

String Storage::getDeviceName(){
    return preferences.getString(DEVICE_NAME, DEVICE_NAME_DEFAULT);
}

void Storage::updateDeviceName(const String device_name){
    LOGF("update device name to %s\n", device_name.c_str());
    preferences.putString(DEVICE_NAME, device_name);
}

bool Storage::deleteFirmware(const String fileName){
    String fullPath = String(FIRMWARE_FOLDER) + "/" + fileName;

    File dir = LittleFS.open(fullPath);
    if (!dir || !dir.isDirectory()) {
        LOGLN("Failed to open folder or not a directory");
        return false;  // If the folder is invalid, return false
    }

    // Iterate through all the files in the folder
    File file = dir.openNextFile();
    while (file) {
        String current_fileName = file.name();
        LOGF("Deleting file: %s\n", current_fileName);
        file.close();
        LittleFS.remove(fullPath + "/" + current_fileName);  // Manually delete each file

        // Move to the next file in the folder
        file = dir.openNextFile();
    }
    if (!LittleFS.rmdir(fullPath)) {
        LOGF("Failed to delete folder: %s\n", fullPath.c_str());
        return false;  // If folder deletion fails, return false
    }
    // Return success once all files are deleted
    return true;
}

bool Storage::isFirmwareExistAndDecoded(const String fileName) {
    String folderPath = "/firmware/" + fileName + "/";

    // Define the file paths for HEX_FILE, EEP_FILE, and CHIP_FILE
    String hexFile = folderPath + HEX_FILE;
    String eepFile = folderPath + EEP_FILE;
    String chipFile = folderPath + CHIP_FILE;
    
    // Check if HEX_FILE exists and is non-empty
    if (!fileExistsAndNonEmpty(hexFile)) {
        return false;
    }

    // Check if EEP_FILE exists and is non-empty
    if (!fileExistsAndNonEmpty(eepFile)) {
        return false;
    }

    // Check if CHIP_FILE exists and is non-empty
    if (!fileExistsAndNonEmpty(chipFile)) {
        return false;
    }

    // All files exist and are non-empty
    return true;
}

bool Storage::isFirmwareExistAndNotDecoded(const String fileName){
    String folderPath = "/firmware/" + fileName + "/";

    String elfFile = folderPath + ELF_FILE;
    
    return fileExistsAndNonEmpty(elfFile);
    
}

void Storage::getFirmwareInfo(const String fileName, size_t &hexSize, size_t &eepSize, String &chipName) {
    hexSize = 0;
    eepSize = 0;
    chipName = "";

    // File paths for HEX_FILE, EEP_FILE, and CHIP_FILE inside the provided folder
    String hexPath = "/firmware/" + fileName + "/" + HEX_FILE;
    String eepPath = "/firmware/" + fileName + "/" + EEP_FILE;
    String chipPath = "/firmware/" + fileName + "/" + CHIP_FILE;

    // Open HEX_FILE and get its size
    File hexFile = LittleFS.open(hexPath, "r");
    if (hexFile) {
        hexSize = hexFile.size();  // Get the size of HEX_FILE
        hexFile.close();           // Close the file after reading
    }

    // Open EEP_FILE and get its size
    File eepFile = LittleFS.open(eepPath, "r");
    if (eepFile) {
        eepSize = eepFile.size();  // Get the size of EEP_FILE
        eepFile.close();           // Close the file after reading
    }

    // Open CHIP_FILE and read its content
    File chipFile = LittleFS.open(chipPath, "r");
    if (chipFile) {
        chipName = chipFile.readString();  // Read the entire content into chipName
        chipFile.close();                  // Close the file after reading
    }
}

void Storage::readFirmware(const String fileName) {
    // Initialize usage and chip name
    hexUsage = 0;
    eepUsage = 0;
    expectedChipName = "";

    // Paths to HEX_FILE, EEP_FILE, and CHIP_FILE
    String hexPath = "/firmware/" + fileName + "/" + HEX_FILE;
    String eepPath = "/firmware/" + fileName + "/" + EEP_FILE;
    String chipPath = "/firmware/" + fileName + "/" + CHIP_FILE;

    File hex_file = LittleFS.open(hexPath, "r");
    if (hex_file) {
        hexUsage = hex_file.readBytes((char*)hexData, MAX_HEX_SIZE);  
        hex_file.close();
    }

    // Read  content in chunks
    File eep_file = LittleFS.open(eepPath, "r");
    if (eep_file) {
        eepUsage = eep_file.readBytes((char*)eepData, MAX_EEP_SIZE);
        eep_file.close();
    }

    // Read CHIP_FILE content
    File chipFile = LittleFS.open(chipPath, "r");
    if (chipFile) {
        expectedChipName = chipFile.readString();  // Read CHIP_FILE content into chipName
        chipFile.close();
    }
}



bool Storage::readFileBuffer(const String folderName, const String fileName, const size_t offset, const size_t readAmount, uint8_t* buffer, size_t &actualRead){
    // build the file directory
    String file_directory = "/";
    if (folderName != NULL) {
        file_directory += folderName;
        file_directory += "/";
    }
    file_directory += fileName;
    // Open the file
    File file = LittleFS.open(file_directory, "r");
    if (!file) {
        LOGF("Failed to open file %s for reading\n", folderName.c_str());
        return false;
    }

    if (readAmount > MAX_HEX_SIZE){
        LOGLN("Read amount is too big!");
        file.close();
        return false;
    }

    size_t fileSize = file.size();

    if (offset >= fileSize){
        LOGLN("Offset is beyond the file size!");
        file.close();
        return false;
    }

    // Adjust readAmount if it exceeds the remaining file size
    actualRead = min(readAmount, fileSize - offset);

    if (!file.seek(offset, SeekSet)) {
        LOGLN("Failed to seek to the specified offset");
        file.close();
        return false;
    }

    // Read the specified amount of data into the array
    file.read(buffer, actualRead);
    
    // Close the file
    file.close();
    return true;
}

void Storage::writeChunkFirmwareFile(const String firmwareName, const String fileName, uint8_t* fileData, size_t len) {
    
    String folder = String(FIRMWARE_FOLDER) + "/" + firmwareName;
    if (!folderExists(folder)){
        LittleFS.mkdir(folder);
    }
    // Open the file for appending
    File file = LittleFS.open(folder + "/" + fileName, "a"); // Use "a" for append mode
    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for appending: %s/%s\n", folder.c_str(), fileName.c_str());
        return; // Handle error if necessary
    }
    // Write data to the file
    size_t bytesWritten = file.write(fileData, len);
    // Close the file
    file.close();
}



void Storage::writeProgrammingFile(const String fileName){
    // Paths to the files
    String hexPath = "/firmware/" + fileName + "/" + HEX_FILE;
    String eepPath = "/firmware/" + fileName + "/" + EEP_FILE;
    String chipPath = "/firmware/" + fileName + "/" + CHIP_FILE;
    String elfPath = "/firmware/" + fileName + "/" + ELF_FILE;

    // Create the directory if it doesn't exist
    if (!LittleFS.exists("/firmware/" + fileName)) {
        LittleFS.mkdir("/firmware/" + fileName);
    }

    // Write hexFile to HEX_FILE
    File hex_file = LittleFS.open(hexPath, "w");
    if (hex_file) {
        hex_file.write(hexData, hexUsage); // Write the entire byte array
        hex_file.close();
    } else {
        LOGLN("Failed to open hex file for writing");
    }

    // Write hexFile to EEP_FILE
    File eep_file = LittleFS.open(eepPath, "w");
    if (eep_file) {
        eep_file.write(eepData, eepUsage); // Write the entire byte array
        eep_file.close();
    } else {
        LOGLN("Failed to open hex file for writing");
    }

    // Write expectedChipName to CHIP_FILE
    File chipFile = LittleFS.open(chipPath, "w");
    if (chipFile) {
        chipFile.print(expectedChipName); // Write chip name
        chipFile.close(); // Close the file
    } else {
        LOGLN("Failed to open chip file for writing");
    }

    // Delete ell file if it exists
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