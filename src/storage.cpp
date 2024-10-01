#include "storage.hpp"

bool Storage::folderExists(String folderName){
    File dir = LittleFS.open("/" + folderName, "r"); // Try to open the folder
    bool exists = dir ? true : false; // Check if the folder exists
    dir.close(); // Close the file
    return exists;
}

void Storage::createFolder(String folderName){
    // Create the folder
    if (LittleFS.mkdir("/" + folderName)) {
        LOGF("Folder '%s' created successfully\n", folderName);
    } else {
        LOGF("Failed to create folder '%s'\n", folderName);
    }
}

bool Storage::listFilesInFolder(String folder, String fileList[], uint8_t* fileCount){
  *fileCount = 0;

  // Open the directory
  File root = LittleFS.open("/" + folder);
  if (!root || !root.isDirectory()) {
    return false;  // Return 0 if the directory can't be opened
  }

  // Iterate over the files in the folder
  File file = root.openNextFile();
  while (file && *fileCount < MAX_FILE_IN_FOLDER) {
    // Add file name to the list
    fileList[*fileCount] = String(file.name());
    (*fileCount)++;

    // Move to the next file
    file = root.openNextFile();
  }
  return true;
}

bool Storage::isFirmwareNameUnique(String fileName){
    String fullPath = "/" + String(FIRMWARE_FOLDER) + "/" + fileName;
    if (LittleFS.exists(fullPath)) {
        LOGF("File %s already exists in firmware folder\n", fullPath.c_str());
        return false; // File already exists, so it's not unique
    }
    return true;
}

void Storage::updateSelectedFirmware(String fileName){
    LOGF("update selected fileware to %s\n", fileName.c_str());
    preferences.putString(SELECTED_FIRMWARE, fileName);
}

String Storage::getSelectedFileName(){
    return preferences.getString(SELECTED_FIRMWARE, "");
}

void Storage::deleteFirmware(String fileName){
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

bool Storage::readFile(String folderName, String fileName, uint8_t* fileData, size_t* fileSize){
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
    // Get the file size
    *fileSize = file.size();
    LOGF("File %s contains %d bytes\n", folderName.c_str(), *fileSize);

    if (*fileSize > MAX_ELF_SIZE){
        LOGLN("File size is too big");
        file.close();
        return false;
    }
    // Read the file content into the array
    file.read(fileData, *fileSize);
    // Close the file
    file.close();
    return true;
}

void Storage::writeChunkFirmwareFile(String fileName, uint8_t* fileData, size_t len) {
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

void Storage::getUsage(size_t* usedBytes, size_t* totalBytes){
    *totalBytes = LittleFS.totalBytes();
    *usedBytes = LittleFS.usedBytes();
    LOGF("%.2f %% usage (%.2f / %.2f KB)\n", (*usedBytes)*100.0/(*totalBytes), *usedBytes/1024.0, *totalBytes/1024.0);
}