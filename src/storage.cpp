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

void Storage::updateSelectedFileName(String firmwareName){
    preferences.putString(SELECTED_FIRMWARE, firmwareName);
}

String Storage::getSelectedFileName(){
    return preferences.getString(SELECTED_FIRMWARE, "");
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
        LOG(file_directory);
        LOGLN(" - Failed to open file for reading");
        return false;
    }
    // Get the file size
    *fileSize = file.size();
    LOGF("This file contains %d bytes\n", *fileSize);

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

void Storage::getUsage(size_t* usedBytes, size_t* totalBytes, float* usedPercentage){
    *totalBytes = LittleFS.totalBytes();
    *usedBytes = LittleFS.usedBytes();
    *usedPercentage = (*usedBytes)*100.0/(*totalBytes);
    LOGF("%.2f %% usage (%.2f / %.2f KB)\n", *usedPercentage, *usedBytes/1024.0, *totalBytes/1024.0);
}