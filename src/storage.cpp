#include "storage.hpp"

bool Storage::folderExists(const String folderName){
    File dir = LittleFS.open("/" + folderName, "r"); // Try to open the folder
    bool exists = dir ? true : false; // Check if the folder exists
    dir.close(); // Close the file
    return exists;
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
    File file = LittleFS.open(filePath, "r");
    if (!file || file.size() == 0) {
        // File does not exist or is empty
        file.close();
        return false;
    }
    file.close();
    return true;
}

bool Storage::listFirmware() {
    firmwareCount = 0;

    // Open the directory
    File root = LittleFS.open(FIRMWARE_FOLDER);
    if (!root || !root.isDirectory()) {
        return false;  // Return false if the directory can't be opened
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
    String fullPath = "/" + String(FIRMWARE_FOLDER) + "/" + fileName;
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

void Storage::deleteFirmware(const String fileName){
    String fullPath = "/" + String(FIRMWARE_FOLDER) + "/" + fileName;

    // Check if the file exists before trying to delete it
    if (LittleFS.exists(fullPath)) {
        // Attempt to delete the file
        if (LittleFS.remove(fullPath)) {
            LOGF("%s is deleted\n",fullPath.c_str());
        } else {
            LOGF("Failed to delete file %s\n", fullPath.c_str());
        }
    } else {
        LOGF("File %s not found\n", fullPath.c_str());
    }
}

bool Storage::isFirmwareExist(const String fileName) {
    String folderPath = "/firmware/" + fileName + "/";

    // Define the file paths for "hex.txt", "eep.txt", and "chip.txt"
    String hexFile = folderPath + "hex.txt";
    String eepFile = folderPath + "eep.txt";
    String chipFile = folderPath + "chip.txt";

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

void Storage::readFirmware(const String fileName, byte* hexData, byte* eepData, size_t &hexUsage, size_t &eepUsage, String &chipName) {
    // Initialize usage and chip name
    hexUsage = 0;
    eepUsage = 0;
    chipName = "";

    // Paths to hex.txt, eep.txt, and chip.txt
    String hexPath = "/firmware/" + fileName + "/hex.txt";
    String eepPath = "/firmware/" + fileName + "/eep.txt";
    String chipPath = "/firmware/" + fileName + "/chip.txt";

    // Temporary buffer for reading in chunks
    uint8_t bufferData[MAX_DATA_BUFFER_SIZE];

    // Read hex.txt content in chunks
    File hexFile = LittleFS.open(hexPath, "r");
    if (hexFile) {
        size_t hexOffset = 0;
        while (hexFile.available()) {
            // Read up to buffer size, but possibly fewer bytes at the end
            size_t bytesRead = hexFile.readBytes((char*)bufferData, sizeof(bufferData));

            // Convert each pair of hex characters into a byte
            size_t pairs = bytesRead / 2;  // Each pair of characters represents 1 byte
            for (size_t i = 0; i < pairs; i++) {
                String byteString = String((char)bufferData[i * 2]) + (char)bufferData[i * 2 + 1];
                hexData[hexOffset++] = (byte)strtol(byteString.c_str(), nullptr, 16);
            }
            
            hexUsage += pairs;  // Update hex usage in terms of bytes
        }
        hexFile.close();
    }

    // Read eep.txt content in chunks
    File eepFile = LittleFS.open(eepPath, "r");
    if (eepFile) {
        size_t eepOffset = 0;
        while (eepFile.available()) {
            // Read up to buffer size, but possibly fewer bytes at the end
            size_t bytesRead = eepFile.readBytes((char*)bufferData, sizeof(bufferData));

            // Convert each pair of hex characters into a byte
            size_t pairs = bytesRead / 2;  // Each pair of characters represents 1 byte
            for (size_t i = 0; i < pairs; i++) {
                String byteString = String((char)bufferData[i * 2]) + (char)bufferData[i * 2 + 1];
                eepData[eepOffset++] = (byte)strtol(byteString.c_str(), nullptr, 16);
            }

            eepUsage += pairs;  // Update eep usage in terms of bytes
        }
        eepFile.close();
    }

    // Read chip.txt content
    File chipFile = LittleFS.open(chipPath, "r");
    if (chipFile) {
        chipName = chipFile.readString();  // Read chip.txt content into chipName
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
    String fullPath = "/" + String(FIRMWARE_FOLDER) + "/" + fileName;
    // Open the file for appending
    File file = LittleFS.open(fullPath, "a"); // Use "a" for append mode
    // Check if the file is opened successfully
    if (!file) {
        LOGF("Failed to open file for appending: %s\n", fullPath.c_str());
        return; // Handle error if necessary
    }
    // Write data to the file
    size_t bytesWritten = file.write(fileData, len);
    // Close the file
    file.close();
}

void Storage::getUsage(size_t &usedBytes, size_t &totalBytes){
    totalBytes = LittleFS.totalBytes();
    usedBytes = LittleFS.usedBytes();
    LOGF("%.2f %% usage (%.2f / %.2f KB)\n", (usedBytes)*100.0/(totalBytes), usedBytes/1024.0, totalBytes/1024.0);
}