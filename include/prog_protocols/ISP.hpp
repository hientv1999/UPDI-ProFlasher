#ifndef ISP_H
#define ISP_H

#include "config.hpp"
#include <SPI.h>
#include "storage.hpp"
#include "protocols.hpp"

extern uint8_t prog_text_idx;
extern uint8_t prog_perc;
extern byte pageBuffer[PAGE_SIZE]; 

#define ISP_MAX_PAGE_SIZE 256

enum class ISP_error{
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

extern char* error_isp_text[];

enum class ISP_task {
  GET_SIGNATURE,
  CHIP_ERASE,
  READ_HEX,
  WRITE_HEX,
  READ_EEP,
  WRITE_EEP,
  READ_FUSES,
  WRITE_FUSES,
};

// AVR configurations
#define AVR_TINY_1K     0
#define AVR_TINY_2K     1
#define AVR_TINY_4K     2
#define AVR_TINY_8K     3
#define AVR_MEGA_16K    4
#define AVR_MEGA_32K    5
#define AVR_MEGA_64K    6
#define AVR_MEGA_128K   7
#define AVR_MEGA_256K   8

// FUSE definitions
#define ISP_NUM_FUSES 3

/*! data read from ISP chip */
typedef struct {
  uint8_t signature_bytes[3];     ///< Chip signature bytes
  uint8_t fuses[ISP_NUM_FUSES];   ///< Fuse bytes: low, high, extended
  uint8_t lock_bits;              ///< Lock bits
  uint8_t calib_osc;              ///< Oscillator calibration (OSCCAL, 1 byte typical)
} Device_ISP_Data;

typedef struct {
  Device_Info *info; ///< Device info
  Device_Config *config;  ///< device config
  Device_ISP_Data details;        ///< this is data read from device
} ISP_Profile;


class ISP {
    private:
        SPIClass* spi_bus;
        uint32_t freq;
        Storage* storage;
        ISP_Profile device;
        uint8_t spi_transaction(uint8_t a, uint8_t b, uint8_t c, uint8_t d);
        
        bool run_task(ISP_task tasks, uint8_t *data = NULL, uint32_t address = 0, uint32_t size = 0);
    
        public:
        explicit ISP(SPIClass *bus, uint8_t baud_100KHz, Storage* storagePtr){
            spi_bus = bus;
            spi_bus->begin(IO25, IO26, IO27);
            spi_bus->setFrequency(freq);
            spi_bus->setHwCs(false);
            uint8_t maxFreq_100KHz = prog_protocol_settings[static_cast<uint8_t>(protocolType::ISP)].maxFreq_100KHz;
            uint8_t minFreq_100KHz = prog_protocol_settings[static_cast<uint8_t>(protocolType::ISP)].minFreq_100KHz;
            if (baud_100KHz > maxFreq_100KHz) freq = 100000*maxFreq_100KHz;
              else if (baud_100KHz < minFreq_100KHz) freq = 100000*minFreq_100KHz;
              else freq = 100000*baud_100KHz;
            storage = storagePtr;
        }
        ~ISP() {
          if (spi_bus) {
              spi_bus->end();
          }
          digitalWrite(RX_UPDI, true);
          vTaskDelay(pdMS_TO_TICKS(5));
          pinMode(RX_UPDI, INPUT);
          pinMode(IO25, INPUT);
          pinMode(IO26, INPUT);
          pinMode(IO27, INPUT);
        }
        ISP_error program(const fw_detail* fw);
        ISP_error dump(fw_detail* fw);
    };

#endif
