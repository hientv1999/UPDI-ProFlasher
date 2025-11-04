#ifndef NRF_SWD_HPP
#define NRF_SWD_HPP

#include "config.hpp"
#include "storage.hpp"
#include "SWD.hpp"
#include "protocols.hpp"

extern uint8_t prog_text_idx;
extern uint8_t prog_perc;
extern byte pageBuffer[PAGE_SIZE]; 

#define NRF_SWD_MAX_PAGE_SIZE 4096

typedef struct {
  int flash_size;
  uint32_t codepage_size;
  uint32_t codesize;
  uint32_t device_id[2];
  uint32_t deviceaddr_type;
  uint32_t deviceaddr[2];
  uint32_t info_part;
  uint32_t info_variant;
  uint32_t info_package;
  uint32_t info_ram;
  uint32_t info_flash;
  uint16_t sd_info_area;
  uint32_t bootloader_addr;
  uint32_t mbr_params_page_addr;
  uint32_t ucir_lock;
} Device_NRF_SWD_Data;

typedef struct {
  Device_Info *info; ///< Device info
  Device_NRF_SWD_Data data; ///< this is data read from device
} NRF_SWD_Profile;

typedef struct {
    uint32_t value;
    const char *label;
} Map;

enum class NRF_SWD_error{
  NO_RESPONSE,
  UNLOCK_FAIL,
  ENTER_PROG_FAIL,
  SIGNATURE_FAIL,
  MISMATCHED_SIGNATURE,
  ERASE_FAIL,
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
  PAGESIZE_TOO_BIG,
  CORRUPTED_FILE,
  SAVE_FAIL,
  SUCCESS,
};

extern char* error_nrf_swd_text[];

enum class NRF_SWD_task {
  GET_SIGNATURE,
  CHIP_ERASE,
  READ_HEX,
  WRITE_HEX,
  READ_FUSES,
  WRITE_FUSES,
};
/* ---------- FICR ----------*/
#define NRF_FICR_BASE               0x10000000UL

// Word offset macros
#define NRF_FICR_DEVICEID_OFFSET              0x060
#define NRF_FICR_ER_OFFSET                    0x080
#define NRF_FICR_IR_OFFSET                    0x090
#define NRF_FICR_DEVICEADDRESS_OFFSET         0x0A4
#define NRF_FICR_PRODTEST_OFFSET              0x350
#define NRF_FICR_TEMP_A_OFFSET                0x404
#define NRF_FICR_TEMP_B_OFFSET                0x41C
#define NRF_FICR_TEMP_T_OFFSET                0x434
#define NRF_FICR_NRF_TAGHEADER_OFFSET         0x450
#define NRF_FICR_NRF_TRNG90B_ROSC_OFFSET      0xC00

// Read-only access macros
#define NRF_FICR_CODEPAGESIZE           0x10000010UL
#define NRF_FICR_CODESIZE               0x10000014UL
#define NRF_FICR_DEVICEID(i)            (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_DEVICEID_OFFSET + (4U*(i))))
#define NRF_FICR_ER(i)                  (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_ER_OFFSET + (4U*(i))))
#define NRF_FICR_IR(i)                  (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_IR_OFFSET + (4U*(i))))
#define NRF_FICR_DEVICEADDRTYPE         0x100000A0UL
#define NRF_FICR_DEVICEADDRESS(i)       (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_DEVICEADDRESS_OFFSET + (4U*(i))))
#define NRF_FICR_INFO_PART              0x10000100UL
#define NRF_FICR_INFO_VARIANT           0x10000104UL
#define NRF_FICR_INFO_PACKAGE           0x10000108UL
#define NRF_FICR_INFO_RAM               0x1000010CUL
#define NRF_FICR_INFO_FLASH             0x10000110UL
#define NRF_FICR_PRODTEST(i)            (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_PRODTEST_OFFSET + (4U*(i))))
#define NRF_FICR_TEMP_A(i)              (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_TEMP_A_OFFSET + (4U*(i))))
#define NRF_FICR_TEMP_B(i)              (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_TEMP_B_OFFSET + (4U*(i))))
#define NRF_FICR_TEMP_T(i)              (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_TEMP_T_OFFSET + (4U*(i))))
#define NRF_FICR_NRF_TAGHEADER(i)       (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_NRF_TAGHEADER_OFFSET + (4U*(i))))
#define NRF_FICR_NRF_TRNG90B_BYTES      0x10000C00UL
#define NRF_FICR_NRF_TRNG90B_RCCUTOFF   0x10000C04UL
#define NRF_FICR_NRF_TRNG90B_APCUTOFF   0x10000C08UL
#define NRF_FICR_NRF_TRNG90B_STARTUP    0x10000C0CUL
#define NRF_FICR_NRF_TRNG90B_ROSC(i)    (*(volatile uint32_t *)(NRF_FICR_BASE + NRF_FICR_NRF_TRNG90B_ROSC_OFFSET + (4U*(i)))))

/* ---------- UICR ----------*/
#define NRF_UICR_BASE               0x10001000UL

// Word offset macros
#define NRF_UICR_NRFFW_OFFSET       0x014
#define NRF_UICR_NRFHW_OFFSET       0x050
#define NRF_UICR_CUSTOMER_OFFSET    0x080
#define NRF_UICR_PSELRESET_OFFSET   0x200

#define NRF_UICR_NRFFW(i)           (*(volatile uint32_t *)(NRF_UICR_BASE + NRF_UICR_NRFFW_OFFSET + (4U * (i))))
#define NRF_UICR_NRFHW(i)           (*(volatile uint32_t *)(NRF_UICR_BASE + NRF_UICR_NRFHW_OFFSET + (4U * (i))))
#define NRF_UICR_CUSTOMER(i)        (*(volatile uint32_t *)(NRF_UICR_BASE + NRF_UICR_CUSTOMER_OFFSET + (4U * (i))))
#define NRF_UICR_PSELRESET(i)       (*(volatile uint32_t *)(NRF_UICR_BASE + NRF_UICR_PSELRESET_OFFSET + (4U * (i))))
#define NRF_UICR_APPROTECT          0x10001208UL
#define NRF_UICR_NFCPINS            0x1000120CUL
#define NRF_UICR_DEBUGCTRL          0x10001210UL
#define NRF_UICR_REGOUT0            0x10001304UL

/* ---------- NVMC ----------*/
#define NRF_NVMC_BASE                   0x4001E000UL

#define NRF_NVMC_READY                  0x4001E400UL
#define NRF_NVMC_READYNEXT              0x4001E404UL
#define NRF_NVMC_CONFIG                 0x4001E504UL
#define NRF_NVMC_ERASEPAGE              0x4001E508UL
#define NRF_NVMC_ERASEALL               0x4001E50CUL
#define NRF_NVMC_ERASEUICR              0x4001E514UL
#define NRF_NVMC_ERASEPAGEPARTIAL       0x4001E518UL
#define NRF_NVMC_ERASEPAGEPARTIALCFG    0x4001E51CUL
#define NRF_NVMC_ICACHECNF              0x4001E540UL
#define NRF_NVMC_IHIT                   0x4001E548UL
#define NRF_NVMC_IMISS                  0x4001E54CUL

class NRF_SWD {
    private:
        SWD swd;
        NRF_SWD_Profile device;
        uint32_t freq;
        Storage* storage;
        const char* map_lookup(uint32_t val, const Map *map, size_t map_size, const char *default_label);
        void write_port(bool APorDP, uint8_t address, uint32_t value);
        uint32_t read_port(bool APorDP, uint8_t address);
        void port_selection(bool new_port);
        bool read_lock_state();
        void halt();
        bool begin();
        void soft_reset();
        bool read_register(const uint32_t address, uint32_t* value);
        bool write_register(const uint32_t address, const uint32_t value);
        bool read_bank(const uint32_t address, uint8_t *buffer, const uint32_t size);
        bool write_bank(const uint32_t address, const uint8_t *buffer, const uint32_t size);
        bool run_tasks(NRF_SWD_task tasks, uint8_t *data = NULL, uint32_t address = 0, uint32_t size = 0);
    

    public:
        explicit NRF_SWD(uint8_t baud_100KHz, Storage* storagePtr) : swd(IO25, IO26){
            uint8_t maxFreqKHz = prog_protocol_settings[static_cast<uint8_t>(protocolType::NRF_SWD)].maxFreqKHz;
            uint8_t minFreqKHz = prog_protocol_settings[static_cast<uint8_t>(protocolType::NRF_SWD)].minFreqKHz;
            if (baud_100KHz > maxFreqKHz) freq = 100000*maxFreqKHz;
            if (baud_100KHz < minFreqKHz) freq = 100000*minFreqKHz;
            storage = storagePtr;
        }

        ~NRF_SWD(){
            pinMode(IO25, INPUT);
            pinMode(IO26, INPUT);
        }

        NRF_SWD_error program(const fw_detail* fw);
        NRF_SWD_error dump(fw_detail* fw);
};

#endif
