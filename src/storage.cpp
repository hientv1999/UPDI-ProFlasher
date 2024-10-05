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
        if (file.isDirectory()) {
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
    return preferences.getBool(DEBUG_MODE, true);
}

String Storage::getDeviceName(){
    return preferences.getString(DEVICE_NAME, DEVICE_NAME_DEFAULT);
}

void Storage::updateDebugMode(const bool debugMode){
    LOGF("update debug mode to %d\n", debugMode);
    preferences.putBool(DEBUG_MODE, debugMode);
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

bool Storage::isFirmwareExist(const String fileName) {
    String folderPath = "/firmware/" + fileName + "/";

    // Define the file paths for "hex.txt", "eep.txt", and "chip.txt"
    String hexFile = folderPath + "hex.txt";
    String eepFile = folderPath + "eep.txt";
    String chipFile = folderPath + "chip.txt";
    String elfFile = folderPath + "elf.txt";
    
    if (fileExistsAndNonEmpty(elfFile)){
        return true;
    }
    // Check if "hex.txt" exists and is non-empty
    if (!fileExistsAndNonEmpty(hexFile)) {
        return false;
    }

    // Check if "eep.txt" exists and is non-empty
    if (!fileExistsAndNonEmpty(eepFile)) {
        return false;
    }

    // Check if "chip.txt" exists and is non-empty
    if (!fileExistsAndNonEmpty(chipFile)) {
        return false;
    }

    // All files exist and are non-empty
    return true;
}

void Storage::getFirmwareInfo(const String fileName, size_t &hexSize, size_t &eepSize, String &chipName) {
    hexSize = 0;
    eepSize = 0;
    chipName = "";

    // File paths for hex.txt, eep.txt, and chip.txt inside the provided folder
    String hexPath = "/firmware/" + fileName + "/hex.txt";
    String eepPath = "/firmware/" + fileName + "/eep.txt";
    String chipPath = "/firmware/" + fileName + "/chip.txt";

    // Open hex.txt and get its size
    File hexFile = LittleFS.open(hexPath, "r");
    if (hexFile) {
        hexSize = hexFile.size()/2;  // Get the size of hex.txt
        hexFile.close();           // Close the file after reading
    }

    // Open eep.txt and get its size
    File eepFile = LittleFS.open(eepPath, "r");
    if (eepFile) {
        eepSize = eepFile.size()/2;  // Get the size of eep.txt
        eepFile.close();           // Close the file after reading
    }

    // Open chip.txt and read its content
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

    // Paths to hex.txt, eep.txt, and chip.txt
    String hexPath = "/firmware/" + fileName + "/hex.txt";
    String eepPath = "/firmware/" + fileName + "/eep.txt";
    String chipPath = "/firmware/" + fileName + "/chip.txt";

    // Read hex.txt content in chunks
    File hex_file = LittleFS.open(hexPath, "r");
    if (hex_file) {
        size_t hexOffset = 0;
        while (hex_file.available()) {
            // Read up to buffer size, but possibly fewer bytes at the end
            size_t bytesRead = hex_file.readBytes((char*)bufferData, sizeof(bufferData));

            // Convert each pair of hex characters into a byte
            size_t pairs = bytesRead / 2;  // Each pair of characters represents 1 byte
            for (size_t i = 0; i < pairs; i++) {
                String byteString = String((char)bufferData[i * 2]) + (char)bufferData[i * 2 + 1];
                hexData[hexOffset++] = (byte)strtol(byteString.c_str(), nullptr, 16);
            }
            
            hexUsage += pairs;  // Update hex usage in terms of bytes
        }
        hex_file.close();
    }

    // Read eep.txt content in chunks
    File eep_file = LittleFS.open(eepPath, "r");
    if (eep_file) {
        size_t eepOffset = 0;
        while (eep_file.available()) {
            // Read up to buffer size, but possibly fewer bytes at the end
            size_t bytesRead = eep_file.readBytes((char*)bufferData, sizeof(bufferData));

            // Convert each pair of hex characters into a byte
            size_t pairs = bytesRead / 2;  // Each pair of characters represents 1 byte
            for (size_t i = 0; i < pairs; i++) {
                String byteString = String((char)bufferData[i * 2]) + (char)bufferData[i * 2 + 1];
                eepData[eepOffset++] = (byte)strtol(byteString.c_str(), nullptr, 16);
            }

            eepUsage += pairs;  // Update eep usage in terms of bytes
        }
        eep_file.close();
    }

    // Read chip.txt content
    File chipFile = LittleFS.open(chipPath, "r");
    if (chipFile) {
        expectedChipName = chipFile.readString();  // Read chip.txt content into chipName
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

    if (readAmount > MAX_DATA_BUFFER_SIZE){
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

void Storage::writeChunkFirmwareFile(const String fileName, uint8_t* fileData, size_t len) {
    
    String folder = String(FIRMWARE_FOLDER) + "/" + fileName;
    if (!folderExists(folder)){
        LittleFS.mkdir(folder);
    }
    // Open the file for appending
    File file = LittleFS.open(folder + "/elf.txt", "a"); // Use "a" for append mode
    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for appending: %s/elf.txt\n", folder.c_str());
        return; // Handle error if necessary
    }
    // Write data to the file
    size_t bytesWritten = file.write(fileData, len);
    // Close the file
    file.close();
}

void Storage::writeProgrammingFile(const String fileName){
    // Paths to the files
    String hexPath = "/firmware/" + fileName + "/hex.txt";
    String eepPath = "/firmware/" + fileName + "/eep.txt";
    String chipPath = "/firmware/" + fileName + "/chip.txt";
    String elfPath = "/firmware/" + fileName + "/elf.txt";

    // Create the directory if it doesn't exist
    if (!LittleFS.exists("/firmware/" + fileName)) {
        LittleFS.mkdir("/firmware/" + fileName);
    }

    // Write hexFile to hex.txt
    File hex_file = LittleFS.open(hexPath, "w");
    if (hex_file) {
        for (size_t i = 0; i < hexUsage; ++i) {
            // Convert byte to hex string
            String hexString = String(hexData[i], HEX);
            // Ensure it's two characters long
            if (hexString.length() < 2) {
                hexString = "0" + hexString; // Prepend '0' for single digit hex
            }
            hex_file.print(hexString); // Write the hex string to the file
        }
        hex_file.close(); // Close the file
    } else {
        LOGLN("Failed to open hex file for writing");
    }

    // Write hexFile to eep.txt
    File eep_file = LittleFS.open(eepPath, "w");
    if (eep_file) {
        for (size_t i = 0; i < eepUsage; ++i) {
            // Convert byte to eep string
            String eepString = String(eepData[i], HEX);
            // Ensure it's two characters long
            if (eepString.length() < 2) {
                eepString = "0" + eepString; // Prepend '0' for single digit hex
            }
            eep_file.print(eepString); // Write the hex string to the file
        }
        eep_file.close(); // Close the file
    } else {
        LOGLN("Failed to open eep file for writing");
    }

    // Write expectedChipName to chip.txt
    File chipFile = LittleFS.open(chipPath, "w");
    if (chipFile) {
        chipFile.print(expectedChipName); // Write chip name
        chipFile.close(); // Close the file
    } else {
        LOGLN("Failed to open chip file for writing");
    }

    // Delete elf.txt if it exists
    if (LittleFS.exists(elfPath)) {
        if (LittleFS.remove(elfPath)) {
            LOGLN("Deleted elf.txt successfully");
        } else {
            LOGLN("Failed to delete elf.txt");
        }
    }
}

void Storage::getUsage(size_t &usedBytes, size_t &totalBytes){
    totalBytes = LittleFS.totalBytes();
    usedBytes = LittleFS.usedBytes();
    LOGF("%.2f %% usage (%.2f / %.2f KB)\n", (usedBytes)*100.0/(totalBytes), usedBytes/1024.0, totalBytes/1024.0);
}