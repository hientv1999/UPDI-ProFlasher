#include "elf_parser.hpp"

Storage* ELF_parser::storage;
char ELF_parser::currentFolderName[10];
char ELF_parser::currentFirmwareName[MAX_FIRMWARE_NAME+1];
char ELF_parser::currentElfFileName[MAX_ELF_FILE_NAME];
bool ELF_parser::current_fw_on_sd;

bool ELF_parser::getSectionBodyUTF8(char* value, const ElfHeader* header, const char* targetSectionName){
    if (!value || !targetSectionName) return false;
    value[0] = '\0'; // Start with empty string
    size_t bufferSize = 0;
    // Read Section Header Table
    for (size_t i = 0; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();
        SectionHeader section;
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), &bufferSize, current_fw_on_sd)) return false;
        // Retrieve the section name from the string table
        SectionHeader strtab;
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), &bufferSize, current_fw_on_sd)) return false;

        char sectionName[MAX_SECTION_NAME+1]; 
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(sectionName), &bufferSize, current_fw_on_sd)) return false;
        
        if (strcmp(targetSectionName, sectionName) == 0) {
            char data[MAX_CHIP_NAME+1];
            size_t dataSize = (section.sh_size < MAX_CHIP_NAME) ? section.sh_size : MAX_CHIP_NAME;

            if (!storage->readFileBuffer(currentFolderName, currentElfFileName, section.sh_offset, dataSize, reinterpret_cast<uint8_t*>(data), &bufferSize, current_fw_on_sd)) return false;

            size_t len = 0;
            for (size_t j = 1; j < bufferSize - 1; ++j) {
                unsigned char byte = data[j];
                if (byte != 0 && (data[j - 1] != 0 || data[j + 1] != 0)) {
                    if (len < MAX_SECTION_NAME - 1) {
                        value[len++] = static_cast<char>(byte);
                    } else {
                        break; // prevent overflow
                    }
                }
            }
            value[len] = '\0'; // null terminate
        }
    }
    return true;
}

void ELF_parser::appendIntelHex(char* targetData, size_t& targetDataSize, const uint8_t* data, const SectionHeader& section, uint32_t& startAddress){
    // Generate Intel HEX for the provided section and append it to targetData
    uint32_t size = section.sh_size;

    for (uint32_t i = 0; i < size; i += 16) {
        uint32_t chunkSize = (size - i < 16) ? (size - i) : 16;

        // Calculate checksum
        uint8_t checksum = 0;
        checksum += chunkSize;
        checksum += (startAddress >> 8) & 0xFF;  // high byte of address
        checksum += startAddress & 0xFF;         // low byte of address
        checksum += 0x00;                         // type 00 for data

        // Data line header
        // if (targetDataSize + 12 >= sizeof(hexFile)) return; // Prevent overflow
        targetData[targetDataSize++] = ':'; // Start of the line
        sprintf(targetData + targetDataSize, "%02X", chunkSize);  // Hex size
        targetDataSize += 2; 
        sprintf(targetData + targetDataSize, "%04X", startAddress);  // Address
        targetDataSize += 4; 
        sprintf(targetData + targetDataSize, "%02X", 0);   // Data type 00
        targetDataSize += 2; 

        for (uint32_t j = 0; j < chunkSize; ++j) {
            sprintf(targetData + targetDataSize, "%02X", data[i + j]);  // Data bytes
            targetDataSize += 2; 
            checksum += data[i + j]; // Update checksum
        }

        // Append checksum
        checksum = (~checksum + 1) & 0xFF; // 2's complement
        sprintf(targetData + targetDataSize, "%02X", checksum);  // Checksum
        targetDataSize += 2; 
        targetData[targetDataSize++] = '\n';

        startAddress += chunkSize; // Update the start address for the next line
    }
}

bool ELF_parser::generateHexAndEepFiles(const ElfHeader* header){
    uint32_t startAddressHex = 0x00000000; // Starting address for .hex
    uint32_t startAddressEep = 0x00000000; // Starting address for .eep

    // Reset global data sizes
    hexUsage = 0;
    eepUsage = 0;
    size_t bufferSize = 0;
    // Array for .hex sections
    const char* hexSections[3] = { ".text", ".rodata", ".data" };

    // First pass: Generate hex data for .text, .rodata, and .data sections
    for (const char* sectionName : hexSections) {
        for (size_t i = 0; i < header->e_shnum; ++i) {
            esp_task_wdt_reset();
            SectionHeader section;
            if (!storage->readFileBuffer(currentFolderName, currentElfFileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), &bufferSize, current_fw_on_sd)) return false;

            // Retrieve the section name from the string table
            SectionHeader strtab;
            if (!storage->readFileBuffer(currentFolderName, currentElfFileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), &bufferSize, current_fw_on_sd)) return false;
            
            char currentSectionName[MAX_SECTION_NAME];
            if (!storage->readFileBuffer(currentFolderName, currentElfFileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(currentSectionName), &bufferSize, current_fw_on_sd)) return false;
        
            if (strcmp(currentSectionName, sectionName) == 0) {
                // Read the section data from the file
                uint32_t read_amount = section.sh_size;
                uint32_t read_idx = section.sh_offset;
                while (read_amount > 0){
                    esp_task_wdt_reset();
                    uint32_t read_chunk = min(static_cast<uint32_t>(UPDI_BUFFER_SIZE), read_amount);
                    if (!storage->readFileBuffer(currentFolderName, currentElfFileName, read_idx, read_chunk, reinterpret_cast<uint8_t*>(updiBuffer), &bufferSize, current_fw_on_sd)) return false;
                    read_amount -= read_chunk;
                    read_idx += read_chunk;
                    hexUsage += read_chunk;
                    // write the chunk immediately to storage
                    storage->writeChunkFirmwareFile(currentFirmwareName, HEX_FILE, updiBuffer, bufferSize, current_fw_on_sd);
                }
                break; // Move to the next section name after finding a match
            }
            
        }
    }

    LOG("Generated .hex file with size: ");
    LOG(hexUsage);
    LOGLN(" bytes");
    
    // Second pass: Generate eep data for .eeprom section
    for (size_t i = 0; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();
        SectionHeader section;
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), &bufferSize, current_fw_on_sd)) return false;

        // Read the string table section header dynamically
        SectionHeader strtab;
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), &bufferSize, current_fw_on_sd)) return false;

        // Read the section name from the string table dynamically
        char currentSectionName[MAX_SECTION_NAME]; // Adjust this buffer size if needed
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(currentSectionName), &bufferSize, current_fw_on_sd)) return false;
        
        if (strcmp(currentSectionName, ".eeprom") == 0) {
            // Read the section data from the file
            uint32_t read_amount = section.sh_size;
            uint32_t read_idx = section.sh_offset;
            while (read_amount > 0){
                esp_task_wdt_reset();
                uint32_t read_chunk = min(static_cast<uint32_t>(UPDI_BUFFER_SIZE), read_amount);
                if (!storage->readFileBuffer(currentFolderName, currentElfFileName, read_idx, read_chunk, reinterpret_cast<uint8_t*>(updiBuffer), &bufferSize, current_fw_on_sd)) return false;
                read_amount -= read_chunk;
                read_idx += read_chunk;
                eepUsage += read_chunk;
                // write the chunk immediately to storage
                storage->writeChunkFirmwareFile(currentFirmwareName, EEP_FILE, updiBuffer, bufferSize, current_fw_on_sd);
            }
            break; // Move to the next section name after finding a match
        }
    }
        

    LOG("Generated .eep file with size: ");
    LOG(eepUsage);
    LOGLN(" bytes");

    return true;
}

void ELF_parser::loadFile(const char* folder, const char* file, const bool fw_on_sd){
    LOGLN("loading file ...");
    // Copy folder
    strcpy(currentFolderName, folder);
    // Copy firmware name
    strncpy(currentFirmwareName, file, MAX_FIRMWARE_NAME - 1);
    currentFirmwareName[MAX_FIRMWARE_NAME - 1] = '\0';
    snprintf(currentElfFileName, MAX_ELF_FILE_NAME, "%s.elf", file);
    currentElfFileName[MAX_ELF_FILE_NAME - 1] = '\0';
    current_fw_on_sd = fw_on_sd;
}

bool ELF_parser::parseELF(){
    ElfHeader header;
    size_t bufferSize = 0;
    if (!storage->readFileBuffer(currentFolderName, currentElfFileName, 0, sizeof(ElfHeader), reinterpret_cast<uint8_t*>(&header), &bufferSize, current_fw_on_sd)) return false;
    // Check if chip matches expected
    if (!getSectionBodyUTF8(expectedChipName, &header, ".note.gnu.avr.deviceinfo")) return false;
    // Generate hex and eep files
    return generateHexAndEepFiles(&header);
}