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

bool ELF_parser::extractSectionAndWriteToFile(const char* targetSection, const char* fileType, size_t* totalSize, const ElfHeader* header) {
    size_t bufferSize = 0;

    for (size_t i = 0; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();

        SectionHeader section;
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName,
            header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader),
            reinterpret_cast<uint8_t*>(&section), &bufferSize, current_fw_on_sd)) return false;

        SectionHeader strtab;
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName,
            header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader),
            reinterpret_cast<uint8_t*>(&strtab), &bufferSize, current_fw_on_sd)) return false;

        char currentSectionName[MAX_SECTION_NAME];
        if (!storage->readFileBuffer(currentFolderName, currentElfFileName,
            strtab.sh_offset + section.sh_name, MAX_SECTION_NAME,
            reinterpret_cast<uint8_t*>(currentSectionName), &bufferSize, current_fw_on_sd)) return false;

        if (strcmp(currentSectionName, targetSection) == 0) {
            uint32_t read_amount = section.sh_size;
            uint32_t read_idx = section.sh_offset;

            while (read_amount > 0) {
                esp_task_wdt_reset();
                uint32_t read_chunk = min(static_cast<uint32_t>(UPDI_BUFFER_SIZE), read_amount);

                if (!storage->readFileBuffer(currentFolderName, currentElfFileName,
                    read_idx, read_chunk, reinterpret_cast<uint8_t*>(updiBuffer),
                    &bufferSize, current_fw_on_sd)) return false;

                read_amount -= read_chunk;
                read_idx += read_chunk;
                *totalSize += read_chunk;

                storage->writeChunkFirmwareFile(currentFirmwareName, fileType, updiBuffer, bufferSize, current_fw_on_sd);
            }
            return true;  // Section found and processed
        }
    }
    return false;  // Section not found is not an error
}


bool ELF_parser::generateProgrammingFiles(fw_detail* fw, const ElfHeader* header) {
    fw->fuseSize = 0;
    fw->lockSize = 0;
    fw->hexSize = 0;
    fw->eepSize = 0;

    // Generate .hex file from multiple sections
    const char* hexSections[] = { ".text", ".rodata", ".data" };
    for (const char* sectionName : hexSections) {
        if (!extractSectionAndWriteToFile(sectionName, HEX_FILE, &fw->hexSize, header)) {
            fw->hexSize = 0;
            storage->deleteBinaryFile(currentFirmwareName, HEX_FILE, current_fw_on_sd);
            break;
        }
    }
    if (fw->hexSize > 0) {
        LOGF("Generated hex file with size: %zu B\n", fw->hexSize);
    }

    // Try generating .eep file
    if (!extractSectionAndWriteToFile(".eeprom", EEP_FILE, &fw->eepSize, header)) {
        fw->eepSize = 0;
        storage->deleteBinaryFile(currentFirmwareName, EEP_FILE, current_fw_on_sd);
    } else {
        LOGF("Generated eep file with size: %zu B\n", fw->eepSize);
    }

    // Try generating .fuse file
    if (!extractSectionAndWriteToFile(".fuse", FUSE_FILE, &fw->fuseSize, header)) {
        fw->fuseSize = 0;
        storage->deleteBinaryFile(currentFirmwareName, FUSE_FILE, current_fw_on_sd);
    } else {
        LOGF("Generated fuse file with size: %zu B\n", fw->fuseSize);
    }

    // Try generating .lock file
    if (!extractSectionAndWriteToFile(".lock", LOCKBIT_FILE, &fw->lockSize, header)) {
        fw->lockSize = 0;
        storage->deleteBinaryFile(currentFirmwareName, LOCKBIT_FILE, current_fw_on_sd);
    } else {
        LOGF("Generated lock file with size: %zu B\n", fw->lockSize);
    }

    return fw->hexSize || fw->eepSize || fw->fuseSize || fw->lockSize;  // false if no file is generated
}

bool ELF_parser::parseELF(fw_detail* fw){
    LOGLN("loading file ...");
    // Copy folder
    strcpy(currentFolderName, FIRMWARE_FOLDER);
    // Copy firmware name
    strlcpy(currentFirmwareName, fw->fwName, sizeof(currentFirmwareName));
    snprintf(currentElfFileName, sizeof(currentElfFileName), "%s.elf", currentFirmwareName);
    current_fw_on_sd = fw->on_ext_storage;

    ElfHeader header;
    size_t bufferSize = 0;
    if (!storage->readFileBuffer(currentFolderName, currentElfFileName, 0, sizeof(ElfHeader), reinterpret_cast<uint8_t*>(&header), &bufferSize, current_fw_on_sd)) return false;
    // Get chip name
    if (!getSectionBodyUTF8(fw->chipName, &header, ".note.gnu.avr.deviceinfo")) return false;
    // Generate hex and eep files
    return generateProgrammingFiles(fw, &header);
}