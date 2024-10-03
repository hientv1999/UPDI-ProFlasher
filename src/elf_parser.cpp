#include "elf_parser.hpp"

Storage* ELF_parser::storage;
String ELF_parser::folderName;
String ELF_parser::fileName;

String ELF_parser::getSectionBodyUTF8(const ElfHeader* header, const String targetSectionName){
    String result;
    // Read Section Header Table
    for (size_t i = 0; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();
        SectionHeader section;
        storage->readFileBuffer(folderName, fileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), bufferSize);
        // Retrieve the section name from the string table
        SectionHeader strtab;
        storage->readFileBuffer(folderName, fileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), bufferSize);

        char sectionName[MAX_SECTION_NAME]; // Adjust this buffer size if needed
        storage->readFileBuffer(folderName, fileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(sectionName), bufferSize);
        
        if (targetSectionName == sectionName) {
            char data[MAX_NAME_RAW];
            if (section.sh_size < MAX_NAME_RAW){
                storage->readFileBuffer(folderName, fileName, section.sh_offset, section.sh_size, reinterpret_cast<uint8_t*>(data), bufferSize);
            } else {
                storage->readFileBuffer(folderName, fileName, section.sh_offset, MAX_NAME_RAW, reinterpret_cast<uint8_t*>(data), bufferSize);
            }
            // Collect UTF-8 strings while ignoring single non-zero hex values
            for (size_t j = 1; j < bufferSize - 1; ++j) {
                unsigned char byte = data[j];
                if (byte != 0 && (data[j - 1] != 0 || data[j + 1] != 0)) {
                    result += static_cast<char>(byte);
                }
            }
            return result;
        }
    }
    return ""; // Section not found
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
        // if (targetDataSize + 12 >= sizeof(hexData)) return; // Prevent overflow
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

bool ELF_parser::generateHexAndEepFiles(const ElfHeader* header, char* hexData, size_t &hexDataSize, char* eepData, size_t &eepDataSize, size_t &hexUsage, size_t &eepUsage){
    uint32_t startAddressHex = 0x0000; // Starting address for .hex
    uint32_t startAddressEep = 0x0000; // Starting address for .eep

    // Reset global data sizes
    hexDataSize = 0; // Initialize hex data size
    eepDataSize = 0; // Initialize eep data size
    hexUsage = 0;
    eepUsage = 0;
    // Array for .hex sections
    const char* hexSections[3] = { ".text", ".rodata", ".data" };

    // First pass: Generate hex data for .text, .rodata, and .data sections
    for (const char* sectionName : hexSections) {
        for (size_t i = 0; i < header->e_shnum; ++i) {
            esp_task_wdt_reset();
            SectionHeader section;
            storage->readFileBuffer(folderName, fileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), bufferSize);

            // Retrieve the section name from the string table
            SectionHeader strtab;
            storage->readFileBuffer(folderName, fileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), bufferSize);
            
            char currentSectionName[MAX_SECTION_NAME]; // Adjust this buffer size if needed
            storage->readFileBuffer(folderName, fileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(currentSectionName), bufferSize);

            if (strcmp(currentSectionName, sectionName) == 0) {
                hexUsage += section.sh_size;
                // Read the section data from the file
                storage->readFileBuffer(folderName, fileName, section.sh_offset, section.sh_size, reinterpret_cast<uint8_t*>(hexData + hexDataSize), bufferSize);

                hexDataSize+= section.sh_size;
                break; // Move to the next section name after finding a match
            }
        }
    }
    // LOGF("%s\n", hexData);
    // for (int i=0; i<    hexDataSize; i++){
    //     LOGF("%s", hexData[i]);
    // }
    

    // Second pass: Generate eep data for .eeprom section
    for (size_t i = 0; i < header->e_shnum; ++i) {
        esp_task_wdt_reset();
        SectionHeader section;
        storage->readFileBuffer(folderName, fileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), bufferSize);

        // Read the string table section header dynamically
        SectionHeader strtab;
        storage->readFileBuffer(folderName, fileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), bufferSize);

        // Read the section name from the string table dynamically
        char currentSectionName[MAX_SECTION_NAME]; // Adjust this buffer size if needed
        storage->readFileBuffer(folderName, fileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(currentSectionName), bufferSize);

        if (strcmp(currentSectionName, ".eeprom") == 0) {
            eepUsage = section.sh_size;
            // Read the section data from the file
            storage->readFileBuffer(folderName, fileName, section.sh_offset, section.sh_size, reinterpret_cast<uint8_t*>(eepData + eepDataSize), bufferSize);

            eepDataSize+= section.sh_size;
            break; // Found .eeprom section, no need to search further
        }
    }
    
    // Print the generated hex and eep data
    LOG("Generated .hex file with size: ");
    LOG(hexUsage);
    LOGLN(" bytes");

    LOG("Generated .eep file with size: ");
    LOG(eepUsage);
    LOGLN(" bytes");

    return true;
}

void ELF_parser::getHexEepUsage(const ElfHeader* header, size_t &hexUsage, size_t &eepUsage){
    hexUsage = 0;
    eepUsage = 0;
    // Array for .hex sections
    const char* hexSections[3] = { ".text", ".rodata", ".data" };

    size_t sectionHeaderSize = sizeof(SectionHeader);
    // First pass: Generate hex data for .text, .rodata, and .data sections
    for (const char* sectionName : hexSections) {
        for (size_t i = 0; i < header->e_shnum; ++i) {
            esp_task_wdt_reset();
            SectionHeader section;
            storage->readFileBuffer(folderName, fileName, header->e_shoff + i * sectionHeaderSize, sectionHeaderSize, reinterpret_cast<uint8_t*>(&section), bufferSize);

            // Retrieve the section name from the string table
            SectionHeader strtab;
            storage->readFileBuffer(folderName, fileName, header->e_shoff + header->e_shstrndx * sectionHeaderSize, sectionHeaderSize, reinterpret_cast<uint8_t*>(&strtab), bufferSize);
            
            char currentSectionName[MAX_SECTION_NAME]; // Assuming section names are less than 32 bytes
            storage->readFileBuffer(folderName, fileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(currentSectionName), bufferSize);
            if (strcmp(currentSectionName, sectionName) == 0) {
                hexUsage += section.sh_size;
                break; // Move to the next section name after finding a match
            }
        }
    }

    // Second pass: Generate eep data for .eeprom section
    for (size_t i = 0; i < header->e_shnum; ++i) {
        // Read the section header dynamically
        esp_task_wdt_reset();
        SectionHeader section;
        storage->readFileBuffer(folderName, fileName, header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&section), bufferSize);

        // Read the string table section header dynamically
        SectionHeader strtab;
        storage->readFileBuffer(folderName, fileName, header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader), reinterpret_cast<uint8_t*>(&strtab), bufferSize);

        // Read the section name from the string table dynamically
        char currentSectionName[MAX_SECTION_NAME]; // Adjust this buffer size if needed
        storage->readFileBuffer(folderName, fileName, strtab.sh_offset + section.sh_name, MAX_SECTION_NAME, reinterpret_cast<uint8_t*>(currentSectionName), bufferSize);

        // Compare section names to find the .eeprom section
        if (strcmp(currentSectionName, ".eeprom") == 0) {
            eepUsage = section.sh_size;
            break; // Found .eeprom section, no need to search further
        }
    }
    // Print the hex and eep data
    LOG(".hex file size: ");
    LOG(hexUsage);
    LOGLN(" bytes");

    LOG(".eep file size: ");
    LOG(eepUsage);
    LOGLN(" bytes");

}

void ELF_parser::loadFile(const String folder, const String file){
    LOGF("loading file %s/%s\n", folder, file);
    folderName = folder;
    fileName = file;
}

bool ELF_parser::parseELF(char* chipName, size_t &chipNameSize, char* hexData, size_t &hexDataSize, char* eepData, size_t &eepDataSize, size_t &hexUsage, size_t &eepUsage){
    ElfHeader header;
    storage->readFileBuffer(folderName, fileName, 0, sizeof(ElfHeader), reinterpret_cast<uint8_t*>(&header), bufferSize);
    // Check if chip matches expected
    String decodedChipName = getSectionBodyUTF8(&header, ".note.gnu.avr.deviceinfo");
    strcpy(chipName, decodedChipName.c_str());
    chipNameSize = decodedChipName.length();

    // Generate hex and eep files
    return generateHexAndEepFiles(&header, hexData, hexDataSize, eepData, eepDataSize, hexUsage, eepUsage);
}

bool ELF_parser::getInfo(char* chipName, size_t &chipNameSize, size_t &hexUsage, size_t &eepUsage){
    ElfHeader header;
    storage->readFileBuffer(folderName, fileName, 0, sizeof(ElfHeader), reinterpret_cast<uint8_t*>(&header), bufferSize);
    // Check if chip matches expected
    String decodedChipName = getSectionBodyUTF8(&header, ".note.gnu.avr.deviceinfo");
    strcpy(chipName, decodedChipName.c_str());
    chipNameSize = decodedChipName.length();

    getHexEepUsage(&header, hexUsage, eepUsage);
    return true;
}