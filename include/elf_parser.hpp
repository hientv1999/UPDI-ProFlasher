#ifndef ELF_PARSER_H
#define ELF_PARSER_H

#include "config.hpp"
#include "storage.hpp"

extern uint8_t bufferData[MAX_DATA_BUFFER_SIZE];
extern size_t bufferSize;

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
        String getSectionBodyUTF8(const uint8_t* data, const ElfHeader* header, const String& targetSectionName);
        void appendIntelHex(char* targetData, size_t& targetDataSize, const uint8_t* data, const SectionHeader& section, uint32_t& startAddress);
        bool generateHexAndEepFiles(const String folderName, const String fileName, const ElfHeader* header, char* hexData, size_t &hexDataSize, char* eepData, size_t &eepDataSize, size_t &hexUsage, size_t &eepUsage);
        void getHexEepUsage(const String folderName, const String fileName, const ElfHeader* header, size_t &hexUsage, size_t &eepUsage);
        static Storage* storage;
    public:
        explicit ELF_parser(Storage* storagePtr){
            ELF_parser::storage = storagePtr;
        };
        bool parseELF(const String folderName, const String fileName,  char* chipName, size_t &chipNameSize, char* hexData, size_t &hexDataSize, char* eepData, size_t &eepDataSize, size_t &hexUsage, size_t &eepUsage);
        bool getInfo(const String folderName, const String fileName, char* chipName, size_t &chipNameSize, size_t &hexUsage, size_t &eepUsage);
};

#endif