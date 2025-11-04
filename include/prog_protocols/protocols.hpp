#ifndef PROTOCOLS_HPP
#define PROTOCOLS_HPP

#include "config.hpp"

/*! Detailed info about chip */
typedef struct {
  uint16_t signature; ///< all signatures begin with 0x1E and then 2 bytes
  char name[MAX_CHIP_NAME];  ///< long name
  uint8_t config;     ///< config byte
} Device_Info;

/*! Device configuration struct */
typedef struct {
  uint32_t flash_start;     ///< Flash mem offset start (e.g. 0x8000)
  uint32_t flash_size;      ///< Flash size in bytes
  uint16_t flash_pagesize;   ///< Page size in bytes
  uint32_t eeprom_size;     ///< EEPROM size in bytes
  uint32_t eeprom_pagesize; ///< EEPROM page in bytes
} Device_Config;

typedef struct {
    uint16_t id;
    const char *name;
} jedec_vendor_t;

extern const jedec_vendor_t jedec_vendors[];

const char* get_jedec_vendor_name(uint16_t jedec_id);
bool chipNameMatches(const char *canonicalName, const char *fullName);


#endif // PROTOCOLS_HPP