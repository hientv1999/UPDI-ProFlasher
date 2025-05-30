#ifndef ELF_PARSER_H
#define ELF_PARSER_H

#include "config.hpp"
#include "storage.hpp"

extern byte updiBuffer[UPDI_BUFFER_SIZE];
extern size_t hexUsage;
extern size_t eepUsage;
extern char expectedChipName[MAX_CHIP_NAME+1];

struct ElfHeader {
    unsigned char e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};

struct SectionHeader {
    uint32_t sh_name;
    uint32_t sh_type;
    uint32_t sh_flags;
    uint32_t sh_addr;
    uint32_t sh_offset;
    uint32_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint32_t sh_addralign;
    uint32_t sh_entsize;
};

class ELF_parser{
    private:
        static char currentFolderName[10];
        static char currentFirmwareName[MAX_FIRMWARE_NAME+1];
        static char currentElfFileName[MAX_ELF_FILE_NAME];
        static bool current_fw_on_sd;
        bool getSectionBodyUTF8(char* value, const ElfHeader* header, const char* targetSectionName);
        void appendIntelHex(char* targetData, size_t& targetDataSize, const uint8_t* data, const SectionHeader& section, uint32_t& startAddress);
        bool generateHexAndEepFiles(const ElfHeader* header);
        static Storage* storage;
    public:
        explicit ELF_parser(Storage* storagePtr){
            ELF_parser::storage = storagePtr;
        };
        void loadFile(const char* folder, const char* file, const bool fw_on_sd);
        bool parseELF();
};

#endif