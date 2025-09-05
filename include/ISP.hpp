#ifndef ISP_H
#define ISP_H

#include "config.hpp"
#include <SPI.h>
#include "storage.hpp"
#include "protocols.hpp"
extern SPIClass spi2;

enum class ISP_error{
  NO_RESPONSE,
//   UNLOCK_FAIL,
//   ENTER_PROG_FAIL,
//   SIGNATURE_FAIL,
//   MISMATCHED_SIGNATURE,
//   ERASE_FAIL,
//   WRITE_HEX_FAIL,
//   READ_HEX_FAIL,
//   VERIFY_HEX_FAIL,
//   WRITE_EEP_FAIL,
//   READ_EEP_FAIL,
//   VERIFY_EEP_FAIL,
//   WRITE_USR_FAIL,
//   READ_USR_FAIL,
//   VERIFY_USR_FAIL,
//   READ_FUSE_FAIL,
//   WRITE_FUSE_FAIL,
//   VERIFY_FUSE_FAIL,
  PAGESIZE_TOO_BIG,
  CORRUPTED_FILE,
  SAVE_FAIL,
  SUCCESS,
};

extern char* error_isp_text[];

enum class ISP_task {
//   GET_SIGNATURE,
//   CHIP_ERASE,
//   READ_HEX,
//   WRITE_HEX,
//   READ_EEP,
//   WRITE_EEP,
//   READ_FUSES,
//   WRITE_FUSES,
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


class ISP {
    private:
        SPIClass* spi_bus;
        uint32_t frequency;
        Storage* storage;
        bool isp_run_tasks(ISP_task tasks, uint8_t *data = NULL, uint32_t address = 0, uint32_t size = 0);
    public:
        explicit ISP(SPIClass *bus, uint32_t freq = 300000, Storage* storagePtr = nullptr): spi_bus(bus), frequency(freq), storage(storagePtr) {}
        ISP_error program(const fw_detail* fw);
        ISP_error dump(fw_detail* fw);
    };

#endif
