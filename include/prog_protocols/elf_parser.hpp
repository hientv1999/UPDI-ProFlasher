#ifndef ELF_PARSER_H
#define ELF_PARSER_H

#include "config.hpp"
#include "storage.hpp"

extern byte progBuffer[MAX_BUFFER_SIZE_SUPPORT];
extern fw_detail firmwareList[MAX_FIRMWARE_COUNT];
extern uint8_t firmwareCount;
extern TimerHandle_t sleepTimer;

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
        static char currentFirmwareName[MAX_FIRMWARE_NAME+1];
        static char currentRawFileName[MAX_RAW_FILE_NAME];
        static bool current_fw_on_sd;
        bool extractChipNameAndWriteToFile(const char* targetSectionName, char* value, const ElfHeader* header);
        bool extractBinAndWriteToFile(const char* targetSection, const char* fileType, size_t* totalSize, const ElfHeader* header);
        bool extractHexAndWriteToFile(size_t* totalSize, const ElfHeader* header);
        bool processELF(fw_detail* fw, uint8_t &perc);
        bool processHEX(fw_detail* fw, uint8_t &perc);
        static Storage* storage;
    public:
        explicit ELF_parser(Storage* storagePtr){
            ELF_parser::storage = storagePtr;
        };
        bool extract(fw_detail* fw, uint8_t &perc);
};

#endif