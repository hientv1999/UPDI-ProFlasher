#ifndef UPDI_H
#define UPDI_H

#include "config.hpp"
#include "storage.hpp"

enum class UPDI_prog_error{
    NO_RESPONSE,
    UNLOCK_FAIL,
    ENTER_PROG_FAIL,
    SIGNATURE_FAIL,
    MISMATCHED_SIGNATURE,
    ERASE_FAIL,
    WRITE_HEX_FAIL,
    VERIFY_HEX_FAIL,
    WRITE_EEP_FAIL,
    VERIFY_EEP_FAIL,
    WRITE_USR_FAIL,
    VERIFY_USR_FAIL,
    READ_FUSE_FAIL,
    WRITE_FUSE_FAIL,
    VERIFY_FUSE_FAIL,
    PAGESIZE_TOO_BIG,
    CORRUPTED_FILE,
    SUCCESS,
};

enum class UPDI_dump_error{
  NO_RESPONSE,
    UNLOCK_FAIL,
    ENTER_PROG_FAIL,
    DUMP_SIGNATURE_FAIL,
    WRITE_CHIP_FAIL,
    DUMP_HEX_FAIL,
    WRITE_HEX_FAIL,
    DUMP_EEP_FAIL,
    WRITE_EEP_FAIL,
    DUMP_USR_FAIL,
    WRITE_USR_FAIL,
    DUMP_FUSE_FAIL,
    WRITE_FUSE_FAIL,
    SUCCESS
};

enum class UPDI_task {
    GET_SIGNATURE,
    CHIP_ERASE,
    READ_HEX,
    WRITE_HEX,
    READ_EEP,
    WRITE_EEP,
    READ_FUSES,
    WRITE_FUSES,
};

extern uint8_t prog_text_idx;
extern uint8_t prog_perc;

#define UPDI_BREAK 0x00

#define UPDI_LDS 0x00
#define UPDI_STS 0x40
#define UPDI_LD 0x20
#define UPDI_ST 0x60
#define UPDI_LDCS 0x80
#define UPDI_STCS 0xC0
#define UPDI_REPEAT 0xA0
#define UPDI_KEY 0xE0

#define UPDI_PTR 0x00
#define UPDI_PTR_INC 0x04
#define UPDI_PTR_ADDRESS 0x08

#define UPDI_ADDRESS_8 0x00
#define UPDI_ADDRESS_16 0x04

#define UPDI_DATA_8 0x00
#define UPDI_DATA_16 0x01

#define UPDI_KEY_SIB 0x04
#define UPDI_KEY_KEY 0x00

#define UPDI_KEY_64 0x00
#define UPDI_KEY_128 0x01

#define UPDI_SIB_8BYTES UPDI_KEY_64
#define UPDI_SIB_16BYTES UPDI_KEY_128

#define UPDI_REPEAT_BYTE 0x00
#define UPDI_REPEAT_WORD 0x01

#define UPDI_PHY_SYNC 0x55
#define UPDI_PHY_ACK 0x40

#define UPDI_MAX_REPEAT_SIZE 0xFF


// CS and ASI Register Address map
#define UPDI_CS_STATUSA 0x00
#define UPDI_CS_STATUSB 0x01
#define UPDI_CS_CTRLA 0x02
#define UPDI_CS_CTRLB 0x03
#define UPDI_ASI_KEY_STATUS 0x07
#define UPDI_ASI_RESET_REQ 0x08
#define UPDI_ASI_CTRLA 0x09
#define UPDI_ASI_SYS_CTRLA 0x0A
#define UPDI_ASI_SYS_STATUS 0x0B
#define UPDI_ASI_CRC_STATUS 0x0C

#define UPDI_CTRLA_IBDLY_BIT 7
#define UPDI_CTRLA_RSD_BIT 3
#define UPDI_CTRLB_CCDETDIS_BIT 3
#define UPDI_CTRLB_UPDIDIS_BIT 2

#define UPDI_KEY_NVM "NVMProg "
#define UPDI_KEY_CHIPERASE "NVMErase"
#define UPDI_KEY_USERROW_WRITE "NVMUs&te"

#define UPDI_ASI_STATUSA_REVID 4
#define UPDI_ASI_STATUSB_PESIG 0

#define UPDI_ASI_KEY_STATUS_CHIPERASE 3
#define UPDI_ASI_KEY_STATUS_NVMPROG 4
#define UPDI_ASI_KEY_STATUS_UROWWRITE 5

#define UPDI_ASI_SYS_STATUS_RSTSYS 5
#define UPDI_ASI_SYS_STATUS_INSLEEP 4
#define UPDI_ASI_SYS_STATUS_NVMPROG 3
#define UPDI_ASI_SYS_STATUS_UROWPROG 2
#define UPDI_ASI_SYS_STATUS_LOCKSTATUS 0

#define UPDI_ASI_SYS_CTRLA_UROWupdi_write_FINAL 1
#define UPDI_ASI_SYS_CTRLA_CLKREQ 0

#define UPDI_RESET_REQ_VALUE 0x59

// FLASH CONTROLLER
#define UPDI_NVMCTRL_CTRLA 0x00
#define UPDI_NVMCTRL_CTRLB 0x01
#define UPDI_NVMCTRL_STATUS 0x02
#define UPDI_NVMCTRL_INTCTRL 0x03
#define UPDI_NVMCTRL_INTFLAGS 0x04
#define UPDI_NVMCTRL_DATAL 0x06
#define UPDI_NVMCTRL_DATAH 0x07
#define UPDI_NVMCTRL_ADDRL 0x08
#define UPDI_NVMCTRL_ADDRH 0x09

// CTRLA
#define UPDI_NVMCTRL_CTRLA_NOP 0x00
#define UPDI_NVMCTRL_CTRLA_updi_write_PAGE 0x01
#define UPDI_NVMCTRL_CTRLA_ERASE_PAGE 0x02
#define UPDI_NVMCTRL_CTRLA_ERASE_updi_write_PAGE 0x03
#define UPDI_NVMCTRL_CTRLA_PAGE_BUFFER_CLR 0x04
#define UPDI_NVMCTRL_CTRLA_updi_erase_chip 0x05
#define UPDI_NVMCTRL_CTRLA_ERASE_EEPROM 0x06
#define UPDI_NVMCTRL_CTRLA_UPDI_WRITE_FUSE 0x07

#define UPDI_NVM_STATUS_UPDI_WRITE_ERROR 2
#define UPDI_NVM_STATUS_EEPROM_BUSY 1
#define UPDI_NVM_STATUS_FLASH_BUSY 0

#define AVR_SYSCFG_ADDRESS 0x0F00
#define AVR_OCD_ADDRESS 0x0F80
#define AVR_NVM_ADDRESS 0x1000
#define AVR_SIG_ADDRESS 0x1100
#define AVR_FUSES_ADDRESS 0x1280
#define AVR_USERSIG_ADDRESS 0x1300
#define AVR_EEPROM_ADDR 0x1400


// FUSE definitions
#define AVR_FUSE_UNINITIALIZED                                                 \
  0xFF // TODO need to find a value that is guaranteed to never be used
#define AVR_NUM_FUSES                                                          \
  11 // 3 fuses are marked 'reserved': the 4th, 5th, and 10th (0-based #3, #4,
     // and #9)
#define AVR_FUSE_BASE 0x1280
#define AVR_FUSE_WDTCFG 0x1280 // watch dog timer
#define AVR_FUSE_BODCFG 0x1281 // brown out detection
#define AVR_FUSE_OSCCFG 0x1282 // oscillator frequency
#define AVR_FUSE_RESV3 0x1283  // must be 0xFF
#define AVR_FUSE_RESV4 0x1284
#define AVR_FUSE_SYSCFG0 0x1285
#define AVR_FUSE_SYSCFG1 0x1286
#define AVR_FUSE_APPEND 0x1287
#define AVR_FUSE_BOOTEND 0x1288
#define AVR_FUSE_RESV9 0x1289
#define AVR_FUSE_LOCK 0x128A

#define AVR_PAGESIZE_MAX 256 // it is probably 128 but I have not checked all possible chips

/*! Detailed info about chip */
typedef struct {
  uint16_t signature; ///< all signatures begin with 0x1E and then 2 bytes
  char shortname[8];  ///< short name
  char longname[MAX_CHIP_NAME];  ///< long name
  uint8_t config;     ///< config byte
} DeviceIdentification;

// AVR configurations
#define AVR8X_TINY_2X 0
#define AVR8X_TINY_4X 1
#define AVR8X_TINY_8X 2
#define AVR8X_TINY_16X 3
#define AVR8X_MEGA_320 4
#define AVR8X_MEGA_321 5
#define AVR8X_MEGA_480 6

/*! Device configuration struct */
typedef struct {
  uint32_t flash_start;     ///< Flash mem offset start (e.g. 0x8000)
  uint32_t flash_size;      ///< Flash size in bytes
  uint16_t flash_pagesize;   ///< Page size in bytes
  uint32_t eeprom_size;     ///< EEPROM size in bytes
  uint32_t eeprom_pagesize; ///< EEPROM page in bytes
} DeviceConfiguration;

/*! data read from chip */
typedef struct {
  uint8_t family[7];             ///< Family name
  uint8_t reserve1;              ///< Reserved 
  uint8_t nvm_version[3];        ///< NVM version
  uint8_t ocd_version[3];        ///< OCD version
  uint8_t reserve2;              ///< Reserved
  uint8_t dbg_osc_freq;          ///< Debug freq
  uint8_t signature_bytes[3]; ///< Chip signature bytes
  uint8_t uid[10];            ///< UID
  int8_t temp_sense0;         ///< Temperature sensor calibration 0
  int8_t temp_sense1;         ///< Temperature sensor calibration 1
  int8_t error_16v3;          ///< Errors
  int8_t error_16v5;          ///< Errors
  int8_t error_20v3;          ///< Errors
  int8_t error_20v5;          ///< Errors
  uint8_t dev_rev;            ///< Devices rev
  uint8_t updi_rev;            ///< UPDI rev
} DeviceDetails;

typedef struct {
  DeviceIdentification *device; ///< Device info
  DeviceConfiguration *config;  ///< device config
  DeviceDetails details;        ///< this is data read from device
  uint8_t fuses[AVR_NUM_FUSES]; ///< Fuse memory
} UPDIData;


class UPDI {
private:
    HardwareSerial *uart;
    uint32_t max_baud;
    Storage* storage;
    byte pageBuffer[256];
    UPDIData g_updi;
    int updi_serial_read_wait();
    bool updi_serial_send(const uint8_t *data, const uint16_t size);
    bool updi_serial_send_receive(const uint8_t *data, const uint16_t size, uint8_t *buff, const uint32_t len);
    
    bool udpi_store_ctrl_stat(const uint8_t address, const uint8_t value);
    bool updi_store_byte(const uint16_t address, const uint8_t value);
    bool updi_set_pointer(const uint16_t address);
    bool updi_store_byte_to_pointer_inc(const uint8_t *data, const uint32_t size);
    bool updi_store_word_to_pointer_inc(const uint8_t *data, const uint32_t size);

    uint8_t updi_load_ctrl_stat(const uint8_t address);
    uint8_t updi_load_byte(const uint16_t address);
    bool updi_load_pointer_inc(uint8_t *buffer, const uint16_t size);

    bool updi_write_key(const uint8_t size, const uint8_t *key);
    bool updi_read_data(const uint32_t address, uint8_t *buf, const uint32_t size);
    bool updi_write_data(const uint32_t address, uint8_t *data, const uint32_t len);
    bool updi_write_data_words(const uint32_t address, uint8_t *data, const uint32_t numwords);
    bool updi_write_nvm(const uint32_t address, uint8_t *data, const uint32_t len, const bool use_word_acess);

    bool updi_set_repeat(uint16_t repeats);
    bool updi_apply_reset();
    bool updi_unlock();
    bool updi_init();
    bool updi_enter_NVMprogmode();
    bool updi_wait_flash_ready();
    #define is_in_NVMprogmode() (updi_load_ctrl_stat(UPDI_ASI_SYS_STATUS) & (1 << UPDI_ASI_SYS_STATUS_NVMPROG))
    #define is_in_UROWprogmode() (updi_load_ctrl_stat(UPDI_ASI_SYS_STATUS) & (1 << UPDI_ASI_SYS_STATUS_UROWPROG))
    #define is_in_reset() (updi_load_ctrl_stat(UPDI_ASI_SYS_STATUS) & (1 << UPDI_ASI_SYS_STATUS_RSTSYS))
    #define is_locked() (updi_load_ctrl_stat(UPDI_ASI_SYS_STATUS) & (1 << UPDI_ASI_SYS_STATUS_LOCKSTATUS))
    bool updi_run_tasks(UPDI_task tasks, uint8_t *data = NULL, uint32_t address = 0, uint32_t size = 0);
public:
    explicit UPDI(HardwareSerial *serial, uint32_t baud_rate, Storage* storagePtr)
        : uart(serial), max_baud(baud_rate), storage(storagePtr) {}

    UPDI_prog_error program(const fw_detail* fw);
    UPDI_dump_error dump(const char* dump_name);
};

#endif // UPDI_H