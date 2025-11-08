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


typedef enum {    
    NONE = 0,
    NO_RESPONSE,
    UNLOCK_FAIL,
    HALT_FAIL,
    ENTER_PROG_FAIL,
    GET_SIGNATURE_FAIL,
    MISMATCHED_SIGNATURE,
    ERASE_CHIP_FAIL,
    WRITE_HEX_FAIL,
    READ_HEX_FAIL,
    VERIFY_HEX_FAIL,
    WRITE_EEP_FAIL,
    READ_EEP_FAIL,
    VERIFY_EEP_FAIL,
    WRITE_USR_FAIL,
    READ_USR_FAIL,
    VERIFY_USR_FAIL,
    READ_FUSE_FAIL,
    WRITE_FUSE_FAIL,
    VERIFY_FUSE_FAIL,
    READ_UICR_FAIL,
    WRITE_UICR_FAIL,
    VERIFY_UICR_FAIL,
    PAGESIZE_TOO_BIG,
    CORRUPTED_FILE,
    SAVE_FAIL,
    ERR_COUNT
} Protocol_ErrorCode;

extern const char* const error_text[ERR_COUNT];

typedef struct {
    uint16_t id;
    const char *name;
} jedec_vendor_t;

extern const jedec_vendor_t jedec_vendors[];

const char* get_jedec_vendor_name(uint16_t jedec_id);
bool chipNameMatches(const char *canonicalName, const char *fullName);


#endif // PROTOCOLS_HPP