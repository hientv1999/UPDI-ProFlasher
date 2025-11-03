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
  uint32_t connected;
  uint32_t codepage_size;
  uint32_t codesize;
  uint32_t config_id;
  uint32_t device_id0;
  uint32_t device_id1;
  uint32_t info_part;
  uint32_t info_variant;
  uint32_t info_package;
  uint16_t sd_info_area;
  uint32_t ucir_lock;
} Device_NRF_SWD_Data;

typedef struct {
  Device_Info *info; ///< Device info
  Device_Config *config;  ///< device config
  Device_NRF_SWD_Data data; ///< this is data read from device
} NRF_SWD_Profile;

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
  READ_EEP,
  WRITE_EEP,
  READ_FUSES,
  WRITE_FUSES,
};

class NRF_SWD {
    private:
        SWD swd;
        NRF_SWD_Profile device;
        uint32_t freq;
        Storage* storage;
        void write_port(bool APorDP, uint8_t address, uint32_t value);
        uint32_t read_port(bool APorDP, uint8_t address);
        void port_selection(bool new_port);
        bool read_lock_state();
        void halt();
        uint32_t begin();
        void soft_reset();
        uint32_t read_register(uint32_t address);
        void write_register(uint32_t address, uint32_t value);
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
