#include "prog_protocols/elf_parser.hpp"

Storage* ELF_parser::storage;
char ELF_parser::currentFolder[MAX_FIRMWARE_NAME+20];
char ELF_parser::currentRawFileName[MAX_RAW_FILE_NAME + 20];
bool ELF_parser::current_fw_on_sd;

bool ELF_parser::extractChipNameAndWriteToFile(const char* targetSectionName, char* value, const ElfHeader* header){
    if (!value || !targetSectionName) return false;
    value[0] = '\0'; // Start with empty string
    size_t bufferSize = 0;
    // Read Section Header Table
    for (size_t i = 1; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();
        SectionHeader section;
        if (!storage->readFileBuffer(currentRawFileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), &bufferSize, current_fw_on_sd)) return false;
        // Retrieve the section name from the string table
        SectionHeader strtab;
        if (!storage->readFileBuffer(currentRawFileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), &bufferSize, current_fw_on_sd)) return false;

        char sectionName[MAX_SECTION_NAME+1]; 
        if (!storage->readFileBuffer(currentRawFileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(sectionName), &bufferSize, current_fw_on_sd)) return false;
        
        if (strcmp(targetSectionName, sectionName) == 0) {
            if (!storage->readFileBuffer(currentRawFileName, section.sh_offset, section.sh_size, reinterpret_cast<uint8_t*>(progBuffer), &bufferSize, current_fw_on_sd)) return false;
            size_t len = 0;
            for (size_t j = 1; j < bufferSize - 1; ++j) {
                unsigned char byte = progBuffer[j];
                if (byte != 0 && (progBuffer[j - 1] != 0 || progBuffer[j + 1] != 0)) {
                    if (len < MAX_SECTION_NAME - 1) {
                        value[len++] = static_cast<char>(byte);
                    } else {
                        break; // prevent overflow
                    }
                }
            }
            value[len] = '\0'; // null terminate
            char chipPath[MAX_FIRMWARE_NAME + 40];
            snprintf(chipPath, sizeof(chipPath), "/%s/%s/%s", FIRMWARE_FOLDER, currentFolder, CHIP_FILE);
            if (!storage->writeChunkFirmwareFile(chipPath, reinterpret_cast<uint8_t*>(value), len, current_fw_on_sd)) return false;
        }
    }
    return true;
}


bool ELF_parser::extractBinAndWriteToFile(const char* targetSection, const char* fileType, size_t* totalSize, const ElfHeader* header){
    size_t bufferSize = 0;
    char filePath[MAX_FIRMWARE_NAME + 40];
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, currentFolder, fileType);
    for (size_t i = 1; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();

        SectionHeader section;
        if (!storage->readFileBuffer(currentRawFileName,
            header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader),
            reinterpret_cast<uint8_t*>(&section), &bufferSize, current_fw_on_sd)) return false;

        SectionHeader strtab;
        if (!storage->readFileBuffer(currentRawFileName,
            header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader),
            reinterpret_cast<uint8_t*>(&strtab), &bufferSize, current_fw_on_sd)) return false;

        char currentSectionName[MAX_SECTION_NAME];
        if (!storage->readFileBuffer(currentRawFileName,
            strtab.sh_offset + section.sh_name, MAX_SECTION_NAME,
            reinterpret_cast<uint8_t*>(currentSectionName), &bufferSize, current_fw_on_sd)) return false;

        if (strcmp(currentSectionName, targetSection) == 0) {
            uint32_t read_amount = section.sh_size;
            uint32_t read_idx = section.sh_offset;

            while (read_amount > 0) {
                esp_task_wdt_reset();
                uint32_t read_chunk = min(static_cast<uint32_t>(MAX_BUFFER_SIZE_SUPPORT), read_amount);

                if (!storage->readFileBuffer(currentRawFileName,
                    read_idx, read_chunk, reinterpret_cast<uint8_t*>(progBuffer),
                    &bufferSize, current_fw_on_sd)) return false;

                read_amount -= read_chunk;
                read_idx += read_chunk;
                *totalSize += read_chunk;
                
                if (!storage->writeChunkFirmwareFile(filePath, progBuffer, bufferSize, current_fw_on_sd)) return false;
            }
            return true;  // Section found and processed
        }
    }
    return false;  // Section not found is not an error
}

bool ELF_parser::extractHexAndWriteToFile(size_t* totalSize, const ElfHeader* header){
    size_t bufferSize = 0;
    bool section_found = false;
    char filePath[MAX_FIRMWARE_NAME + 40];
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, currentFolder, HEX_FILE);
    for (size_t i = 1; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();

        SectionHeader section;
        if (!storage->readFileBuffer(currentRawFileName,
            header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader),
            reinterpret_cast<uint8_t*>(&section), &bufferSize, current_fw_on_sd)) return false;

        SectionHeader strtab;
        if (!storage->readFileBuffer(currentRawFileName,
            header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader),
            reinterpret_cast<uint8_t*>(&strtab), &bufferSize, current_fw_on_sd)) return false;

        char currentSectionName[MAX_SECTION_NAME];
        if (!storage->readFileBuffer(currentRawFileName,
            strtab.sh_offset + section.sh_name, MAX_SECTION_NAME,
            reinterpret_cast<uint8_t*>(currentSectionName), &bufferSize, current_fw_on_sd)) return false;

        if (section.sh_size > 0 && section.sh_type & 1 && section.sh_flags & 2){
            if (strcmp(currentSectionName, ".eeprom") != 0 &&
                strcmp(currentSectionName, ".fuse") != 0 &&
                strcmp(currentSectionName, ".user_signatures") != 0 &&
                strcmp(currentSectionName, ".lock") != 0){
                section_found = true;
                // read the section data from the file
                uint32_t read_amount = section.sh_size;
                uint32_t read_idx = section.sh_offset;

                while (read_amount > 0) {
                    esp_task_wdt_reset();
                    uint32_t read_chunk = min(static_cast<uint32_t>(MAX_BUFFER_SIZE_SUPPORT), read_amount);

                    if (!storage->readFileBuffer(currentRawFileName,
                        read_idx, read_chunk, reinterpret_cast<uint8_t*>(progBuffer),
                        &bufferSize, current_fw_on_sd)) return false;

                    read_amount -= read_chunk;
                    read_idx += read_chunk;
                    *totalSize += read_chunk;
                    if (!storage->writeChunkFirmwareFile(filePath, progBuffer, bufferSize, current_fw_on_sd)) return false;
                }
            }
        }
    }
    return section_found;
}
        
bool ELF_parser::extract(fw_detail* fw, uint8_t &perc){
    perc = 0;
    // Copy firmware name
    current_fw_on_sd = fw->on_ext_storage;
    snprintf(currentFolder, sizeof(currentFolder), "%s/%s", FIRMWARE_FOLDER, fw->fwName);
    if (fw->type == fileType::ELF_FORMAT) {
        snprintf(currentRawFileName, sizeof(currentRawFileName), "%s/%s.elf", FIRMWARE_FOLDER, fw->fwName);
        return processELF(fw, perc);
    } else if (fw->type == fileType::OUT_FORMAT) {
        snprintf(currentRawFileName, sizeof(currentRawFileName), "%s/%s.out", FIRMWARE_FOLDER, fw->fwName);
        return processELF(fw, perc);
    } else if (fw->type == fileType::HEX_FORMAT) {
        snprintf(currentRawFileName, sizeof(currentRawFileName), "%s/%s.hex", FIRMWARE_FOLDER, fw->fwName);
        return processHEX(fw, perc);
    } else {
        return false;
    }
    
}

bool ELF_parser::processELF(fw_detail* fw, uint8_t &perc){
    ElfHeader header;
    size_t bufferSize = 0;
    if (!storage->readFileBuffer(currentRawFileName, 0, sizeof(ElfHeader), reinterpret_cast<uint8_t*>(&header), &bufferSize, current_fw_on_sd)) return false;
    if (header.e_ident [0] != 0x7F || header.e_ident[1] != 'E' || header.e_ident[2] != 'L' || header.e_ident[3] != 'F') {
        LOGLN("Not a valid ELF file");
        return false;
    }
    if (header.e_type != 2) {
        LOGLN("Not an executable ELF file");
        return false;
    }
    perc = 5;
    if (header.e_machine == 0x0053) {  // EM_AVR
        // Get chip name
        if (!extractChipNameAndWriteToFile(".note.gnu.avr.deviceinfo", fw->chipName, &header)) return false;
        perc = 10;
        // Try generating .hex file
        fw->hexSize = 0;
        if (extractHexAndWriteToFile(&fw->hexSize, &header)) {
            LOGF("Generated hex file with size: %zu B\n", fw->hexSize);
        }
        perc= 60;
        // Try generating .eep file
        fw->eepSize = 0;
        if (extractBinAndWriteToFile(".eeprom", EEP_FILE, &fw->eepSize, &header)) {
            LOGF("Generated eep file with size: %zu B\n", fw->eepSize);
        } 
        perc = 80;

        // Try generating .userrow file
        fw->usrSize = 0;
        if (extractBinAndWriteToFile(".userrow", USR_FILE, &fw->usrSize, &header)) {
            LOGF("Generated userrow file with size: %zu B\n", fw->usrSize);
        } 
        perc = 90;

        // Try generating .fuse file
        fw->fuseSize = 0;
        if (extractBinAndWriteToFile(".fuse", FUSE_FILE, &fw->fuseSize, &header)) {
            LOGF("Generated fuse file with size: %zu B\n", fw->fuseSize);
        }
        perc = 95;

        // Try generating .lock file
        fw->lockSize = 0;
        if (extractBinAndWriteToFile(".lock", LOCKBIT_FILE, &fw->lockSize, &header)) {
            LOGF("Generated lock file with size: %zu B\n", fw->lockSize);
        }
        perc = 100;

        return fw->hexSize || fw->eepSize || fw->usrSize || fw->fuseSize || fw->lockSize;  // false if no file is generated
    } else {
        LOGLN("Unsupported machine type in ELF file");
        return false;
    }
}

bool ELF_parser::processHEX(fw_detail* fw, uint8_t &perc){
    uint8_t* readBuffer  = progBuffer;                  // first 3/4
    uint8_t* writeBuffer  = progBuffer + (3 * MAX_BUFFER_SIZE_SUPPORT / 4);  // last 1/4

    size_t offset = 0;
    size_t readAmount = 0;
    size_t writeBuffer_idx = 0;
    fw->hexSize = 0;

    char filePath[MAX_FIRMWARE_NAME + 40];
    snprintf(filePath, sizeof(filePath), "%s/%s", FIRMWARE_FOLDER, currentRawFileName);

    size_t rawFileSize = storage->getFileSize(currentRawFileName, fw->on_ext_storage);
    if (rawFileSize == 0) {
        LOGLN("HEX file is empty");
        return false;
    }

    auto hexCharToNibble = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return 0;
    };

    // bool is_nrf5 = (strncmp(fw->chipName, "nRF5", 4) == 0);
    bool is_nrf5 = true; // temporary
    uint32_t section_start_addr = 0;
    char this_section_name[MAX_FIRMWARE_NAME + 40];
    uint32_t current_ext_addr = 0;
    uint32_t last_line_addr = 0;

    while (storage->readLineBuffer(filePath, offset, readBuffer, 3*MAX_BUFFER_SIZE_SUPPORT/4, &readAmount, fw->on_ext_storage)) {
        
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        size_t startLineIdx = 0;
        size_t endLineIdx = 0;

        while (1){
            esp_task_wdt_reset();
            // find end of line
            bool lineEndFound = false;
            for (size_t i = startLineIdx; i < readAmount; i++){
                if (readBuffer[i] == '\n'){
                    endLineIdx = i;
                    lineEndFound = true;
                    break;
                }
            }
            if (!lineEndFound){
                offset += startLineIdx;
                break; // no more complete lines, move on next buffer
            }
            size_t lineSize = endLineIdx - startLineIdx + 1;
            uint8_t* thisLine = readBuffer + startLineIdx;
            startLineIdx = endLineIdx + 1;
            if (lineSize < 11 || thisLine[0] != ':') continue;
            uint8_t byte_count = (hexCharToNibble(thisLine[1]) << 4) | hexCharToNibble(thisLine[2]);
            uint32_t addr = (hexCharToNibble(thisLine[3]) << 12) | (hexCharToNibble(thisLine[4]) << 8) |
                            (hexCharToNibble(thisLine[5]) << 4) | hexCharToNibble(thisLine[6]);
            uint8_t record_type = (hexCharToNibble(thisLine[7]) << 4) | hexCharToNibble(thisLine[8]);
            if (record_type != 0x00){
                if (record_type == 0x04) {
                    // Extended Linear Address
                    current_ext_addr = (hexCharToNibble(thisLine[9]) << 12) | (hexCharToNibble(thisLine[10]) << 8) |
                                        (hexCharToNibble(thisLine[11]) << 4) | hexCharToNibble(thisLine[12]);
                    current_ext_addr <<= 16;
                } else if (record_type == 0x01) {
                    // End Of File
                    offset += startLineIdx;
                    if (is_nrf5 && (section_start_addr >= 0x10000000)){
                        fw->fuseSize += writeBuffer_idx;
                        snprintf(this_section_name, sizeof(this_section_name), "fuse%08X.bin", section_start_addr);
                    } else {
                        fw->hexSize += writeBuffer_idx;
                        snprintf(this_section_name, sizeof(this_section_name), "hex%08X.bin", section_start_addr);
                    }
                    char sectionPath[MAX_FIRMWARE_NAME + 40];
                    snprintf(sectionPath, sizeof(sectionPath), "%s/%s", currentFolder, this_section_name);
                    if (!storage->writeChunkFirmwareFile(sectionPath, writeBuffer, writeBuffer_idx, fw->on_ext_storage)) return false;
                    break;
                }
                continue;
            }
            // check for address jump
            uint32_t this_line_addr = current_ext_addr + addr;
            if (this_line_addr > last_line_addr + 16){
                // new section
                if (is_nrf5 && (section_start_addr >= 0x10000000)){
                    fw->fuseSize += writeBuffer_idx;
                    snprintf(this_section_name, sizeof(this_section_name), "fuse%08X.bin", section_start_addr);
                } else {
                    fw->hexSize += writeBuffer_idx;
                    snprintf(this_section_name, sizeof(this_section_name), "hex%08X.bin", section_start_addr);
                }
                char sectionPath[MAX_FIRMWARE_NAME + 40];
                snprintf(sectionPath, sizeof(sectionPath), "%s/%s", currentFolder, this_section_name);
                if (!storage->writeChunkFirmwareFile(sectionPath, writeBuffer, writeBuffer_idx, fw->on_ext_storage)) return false;
                writeBuffer_idx = 0;
                section_start_addr = this_line_addr;
            }
            last_line_addr = this_line_addr;
                

            
            for (uint8_t i = 0; i < byte_count; i++) {
                uint8_t byte = (hexCharToNibble(thisLine[9 + i*2]) << 4) |hexCharToNibble(thisLine[9 + i*2 + 1]);
                writeBuffer[writeBuffer_idx++] = byte;

                if (writeBuffer_idx >= MAX_BUFFER_SIZE_SUPPORT/4) {
                    if (is_nrf5 && (section_start_addr >= 0x10000000)){
                        fw->fuseSize += writeBuffer_idx;
                        snprintf(this_section_name, sizeof(this_section_name), "fuse%08X.bin", section_start_addr);
                    } else {
                        fw->hexSize += writeBuffer_idx;
                        snprintf(this_section_name, sizeof(this_section_name), "hex%08X.bin", section_start_addr);
                    }
                    char sectionPath[MAX_FIRMWARE_NAME + 40];
                    snprintf(sectionPath, sizeof(sectionPath), "%s/%s", currentFolder, this_section_name);
                    if (!storage->writeChunkFirmwareFile(sectionPath, writeBuffer, writeBuffer_idx, fw->on_ext_storage)) return false;
                    writeBuffer_idx = 0;
                }
            }
            perc = (offset + startLineIdx) * 100 / rawFileSize;
        }        
    }
    strcpy(fw->chipName, "Unknown");
    char chipFilePath[MAX_FIRMWARE_NAME + 40];
    snprintf(chipFilePath, sizeof(chipFilePath), "%s/%s", currentFolder, CHIP_FILE);
    if (!storage->writeChunkFirmwareFile(chipFilePath, reinterpret_cast<uint8_t*>(fw->chipName), strlen(fw->chipName), fw->on_ext_storage)) return false;

    perc = 100;
    return true;
}