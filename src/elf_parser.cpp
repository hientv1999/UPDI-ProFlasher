#include "elf_parser.hpp"

Storage* ELF_parser::storage;
char ELF_parser::currentFolderName[10];
char ELF_parser::currentFirmwareName[MAX_FIRMWARE_NAME+1];
char ELF_parser::currentElfFileName[MAX_ELF_FILE_NAME];
bool ELF_parser::current_fw_on_sd;

bool ELF_parser::extractChipNameAndWriteToFile(const char* targetSectionName, char* value, const ElfHeader* header){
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
            if (!storage->readFileBuffer(currentFolderName, currentElfFileName, section.sh_offset, section.sh_size, reinterpret_cast<uint8_t*>(updiBuffer), &bufferSize, current_fw_on_sd)) return false;
            size_t len = 0;
            for (size_t j = 1; j < bufferSize - 1; ++j) {
                unsigned char byte = updiBuffer[j];
                if (byte != 0 && (updiBuffer[j - 1] != 0 || updiBuffer[j + 1] != 0)) {
                    if (len < MAX_SECTION_NAME - 1) {
                        value[len++] = static_cast<char>(byte);
                    } else {
                        break; // prevent overflow
                    }
                }
            }
            value[len] = '\0'; // null terminate
            if (!storage->writeChunkFirmwareFile(currentFirmwareName, CHIP_FILE, reinterpret_cast<uint8_t*>(value), len, current_fw_on_sd)) return false;
        }
    }
    return true;
}


bool ELF_parser::extractSectionAndWriteToFile(const char* targetSection, const char* fileType, size_t* totalSize, const ElfHeader* header){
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
                if (!storage->writeChunkFirmwareFile(currentFirmwareName, fileType, updiBuffer, bufferSize, current_fw_on_sd)) return false;
            }
            return true;  // Section found and processed
        }
    }
    return false;  // Section not found is not an error
}


bool ELF_parser::generateProgrammingFiles(fw_detail* fw, const ElfHeader* header, uint8_t &perc) {
    fw->hexSize = 0;
    fw->eepSize = 0;
    fw->usrSize = 0;
    fw->fuseSize = 0;
    fw->lockSize = 0;

    // Generate .hex file from multiple sections
    const char* hexSections[] = { ".text", ".rodata", ".data" };
    for (const char* sectionName : hexSections) extractSectionAndWriteToFile(sectionName, HEX_FILE, &fw->hexSize, header);
    if (fw->hexSize > 0) {
        LOGF("Generated hex file with size: %zu B\n", fw->hexSize);
    }
    perc = 70;

    // Try generating .eep file
    if (extractSectionAndWriteToFile(".eeprom", EEP_FILE, &fw->eepSize, header)) {
        LOGF("Generated eep file with size: %zu B\n", fw->eepSize);
    } 
    perc = 90;

    // Try generating .userrow file
    if (extractSectionAndWriteToFile(".userrow", USR_FILE, &fw->usrSize, header)) {
        LOGF("Generated userrow file with size: %zu B\n", fw->usrSize);
    } 
    perc = 95;

    // Try generating .fuse file
    if (extractSectionAndWriteToFile(".fuse", FUSE_FILE, &fw->fuseSize, header)) {
        LOGF("Generated fuse file with size: %zu B\n", fw->fuseSize);
    }
    perc = 99;

    // Try generating .lock file
    if (extractSectionAndWriteToFile(".lock", LOCKBIT_FILE, &fw->lockSize, header)) {
        LOGF("Generated lock file with size: %zu B\n", fw->lockSize);
    }
    perc = 100;

    return fw->hexSize || fw->eepSize || fw->usrSize || fw->fuseSize || fw->lockSize;  // false if no file is generated
}

bool ELF_parser::extract(fw_detail* fw, uint8_t &perc){
    LOGLN("loading file ...");
    perc = 0;
    // Copy folder
    strcpy(currentFolderName, FIRMWARE_FOLDER);
    // Copy firmware name
    strlcpy(currentFirmwareName, fw->fwName, sizeof(currentFirmwareName));
    snprintf(currentElfFileName, sizeof(currentElfFileName), "%s.elf", currentFirmwareName);
    current_fw_on_sd = fw->on_ext_storage;
    ElfHeader header;
    size_t bufferSize = 0;
    if (!storage->readFileBuffer(currentFolderName, currentElfFileName, 0, sizeof(ElfHeader), reinterpret_cast<uint8_t*>(&header), &bufferSize, current_fw_on_sd)) return false;
    perc = 5;
    // Get chip name
    if (!extractChipNameAndWriteToFile(".note.gnu.avr.deviceinfo", fw->chipName, &header)) return false;
    perc = 10;
    // Generate hex and eep files
    return generateProgrammingFiles(fw, &header, perc);
}