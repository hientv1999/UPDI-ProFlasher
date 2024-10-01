#include "elf_parser.hpp"

String ELF_parser::getSectionBodyUTF8(const uint8_t* data, size_t dataSize, const ElfHeader* header, const String& targetSectionName){
    String result;
    // Read Section Header Table
    for (size_t i = 0; i < header->e_shnum; ++i) {
        SectionHeader section;
        std::memcpy(&section, data + header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader));

        // Retrieve the section name from the string table
        SectionHeader strtab;
        std::memcpy(&strtab, data + header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader));
        const char* sectionName = reinterpret_cast<const char*>(data + strtab.sh_offset + section.sh_name);

        if (targetSectionName == sectionName) {
            // Collect UTF-8 strings while ignoring single non-zero hex values
            for (size_t j = 1; j < section.sh_size - 1; ++j) {
                unsigned char byte = data[section.sh_offset + j];
                
                if (byte != 0 && 
                    (data[section.sh_offset + j - 1] != 0 || data[section.sh_offset + j + 1] != 0)) {
                    result += static_cast<char>(byte);
                }
            }
            return result;
        }
    }
    return ""; // Section not found
}

void ELF_parser::appendIntelHex(char* targetData, size_t& targetDataSize, const uint8_t* data, size_t dataSize, const SectionHeader& section, uint32_t& startAddress){
    // Generate Intel HEX for the provided section and append it to targetData
    uint32_t offset = section.sh_offset;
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
            sprintf(targetData + targetDataSize, "%02X", data[offset + i + j]);  // Data bytes
            targetDataSize += 2; 
            checksum += data[offset + i + j]; // Update checksum
        }

        // Append checksum
        checksum = (~checksum + 1) & 0xFF; // 2's complement
        sprintf(targetData + targetDataSize, "%02X", checksum);  // Checksum
        targetDataSize += 2; 
        targetData[targetDataSize++] = '\n';

        startAddress += chunkSize; // Update the start address for the next line
    }
}

void ELF_parser::generateHexAndEepFiles(const uint8_t* data, size_t dataSize, const ElfHeader* header, char* hexData, size_t *hexDataSize, char* eepData, size_t *eepDataSize, size_t *hexUsage, size_t *eepUsage){
    uint32_t startAddressHex = 0x0000; // Starting address for .hex
    uint32_t startAddressEep = 0x0000; // Starting address for .eep

    // Reset global data sizes
    (*hexDataSize) = 0; // Initialize hex data size
    (*eepDataSize) = 0; // Initialize eep data size
    (*hexUsage) = 0;
    (*eepUsage) = 0;
    // Array for .hex sections
    const char* hexSections[3] = { ".text", ".rodata", ".data" };

    // First pass: Generate hex data for .text, .rodata, and .data sections
    for (const char* sectionName : hexSections) {
        for (size_t i = 0; i < header->e_shnum; ++i) {
            SectionHeader section;
            std::memcpy(&section, data + header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader));

            // Retrieve the section name from the string table
            SectionHeader strtab;
            std::memcpy(&strtab, data + header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader));
            const char* currentSectionName = reinterpret_cast<const char*>(data + strtab.sh_offset + section.sh_name);
            if (strcmp(currentSectionName, sectionName) == 0) {
                *hexUsage += section.sh_size;
                // Call the modified function to populate hexData directly
                appendIntelHex(hexData, (*hexDataSize), data, dataSize, section, startAddressHex);
                break; // Move to the next section name after finding a match
            }
        }
    }

    // Second pass: Generate eep data for .eeprom section
    for (size_t i = 0; i < header->e_shnum; ++i) {
        SectionHeader section;
        std::memcpy(&section, data + header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader));

        // Retrieve the section name from the string table
        SectionHeader strtab;
        std::memcpy(&strtab, data + header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader));
        const char* currentSectionName = reinterpret_cast<const char*>(data + strtab.sh_offset + section.sh_name);

        if (strcmp(currentSectionName, ".eeprom") == 0) {
          *eepUsage = section.sh_size;
            // Call the modified function to populate eepData directly
            appendIntelHex(eepData, (*eepDataSize), data, dataSize, section, startAddressEep);
            break; // Found .eeprom section, no need to search further
        }
    }

    // Generate termination line for the Intel HEX format
    const char termination[] = ":00000001FF\n"; // Termination line for hex and eep files
    for (const char& c : termination) {
        hexData[(*hexDataSize)++] = c;
        eepData[(*eepDataSize)++] = c;
    }
    (*hexDataSize)--;
    (*eepDataSize)--;
    
    // Print the generated hex and eep data
    LOG("Generated .hex file with size: ");
    LOG(*hexUsage);
    LOGLN(" bytes");

    LOG("Generated .eep file with size: ");
    LOG(*eepUsage);
    LOGLN(" bytes");
}

void ELF_parser::getHexEepUsage(const uint8_t* data, size_t dataSize, const ElfHeader* header, size_t *hexUsage, size_t *eepUsage){
    (*hexUsage) = 0;
    (*eepUsage) = 0;
    // Array for .hex sections
    const char* hexSections[3] = { ".text", ".rodata", ".data" };

    // First pass: Generate hex data for .text, .rodata, and .data sections
    for (const char* sectionName : hexSections) {
        for (size_t i = 0; i < header->e_shnum; ++i) {
            SectionHeader section;
            std::memcpy(&section, data + header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader));

            // Retrieve the section name from the string table
            SectionHeader strtab;
            std::memcpy(&strtab, data + header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader));
            const char* currentSectionName = reinterpret_cast<const char*>(data + strtab.sh_offset + section.sh_name);
            if (strcmp(currentSectionName, sectionName) == 0) {
                *hexUsage += section.sh_size;
                break; // Move to the next section name after finding a match
            }
        }
    }

    // Second pass: Generate eep data for .eeprom section
    for (size_t i = 0; i < header->e_shnum; ++i) {
        SectionHeader section;
        std::memcpy(&section, data + header->e_shoff + i * sizeof(SectionHeader), sizeof(SectionHeader));

        // Retrieve the section name from the string table
        SectionHeader strtab;
        std::memcpy(&strtab, data + header->e_shoff + header->e_shstrndx * sizeof(SectionHeader), sizeof(SectionHeader));
        const char* currentSectionName = reinterpret_cast<const char*>(data + strtab.sh_offset + section.sh_name);

        if (strcmp(currentSectionName, ".eeprom") == 0) {
          *eepUsage = section.sh_size;
            break; // Found .eeprom section, no need to search further
        }
    }
    // Print the hex and eep data
    LOG(".hex file size: ");
    LOG(*hexUsage);
    LOGLN(" bytes");

    LOG(".eep file size: ");
    LOG(*eepUsage);
    LOGLN(" bytes");

}

bool ELF_parser::parseELF(const uint8_t* data, const size_t dataSize, char* chipName, size_t *chipNameSize, char* hexData, size_t *hexDataSize, char* eepData, size_t *eepDataSize, size_t *hexUsage, size_t *eepUsage){
    ElfHeader header;
    std::memcpy(&header, data, sizeof(ElfHeader));
    // Check if chip matches expected
    String decodedChipName = getSectionBodyUTF8(data, dataSize, &header, ".note.gnu.avr.deviceinfo");
    strcpy(chipName, decodedChipName.c_str());
    *chipNameSize = decodedChipName.length();

    // Generate hex and eep files
    generateHexAndEepFiles(data, dataSize, &header, hexData, hexDataSize, eepData, eepDataSize, hexUsage, eepUsage);
    return true;
}

bool ELF_parser::getInfo(const uint8_t* data, const size_t dataSize, String &chipName, size_t *hexUsage, size_t *eepUsage){
    ElfHeader header;
    std::memcpy(&header, data, sizeof(ElfHeader));
    // Check if chip matches expected
    chipName = getSectionBodyUTF8(data, dataSize, &header, ".note.gnu.avr.deviceinfo");

    getHexEepUsage(data, dataSize, &header, hexUsage, eepUsage);
    return true;
}