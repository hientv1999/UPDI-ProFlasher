#include "ISP.hpp"

char* error_isp_text[] = {
  "No response",
  "Pagesize too big",
//   "Enter NVM failed",
//   "Get chip failed",
//   "Wrong chip",
//   "Erase chip failed",
//   "Write hex failed",
//   "Reading hex failed",
//   "Verify hex failed",
//   "Write eep failed",
//   "Reading eep failed",
//   "Verify eep failed",
//   "Write usr failed",
//   "Reading usr failed",
//   "Verify usr failed",
//   "Reading fuses failed",
//   "Write fuses failed",
//   "Verify fuses failed",
//   "Pagesize too big",
  "Corrupted file",
  "Saving failed",
  "OK",
};

Device_ID g_isp_devices[] = {
    {0x9007, "ATtiny13A",  AVR_TINY_1K },
    {0x910B, "ATtiny24A",  AVR_TINY_2K },
    {0x9207, "ATtiny44A",  AVR_TINY_4K },
    {0x930C, "ATtiny84A",  AVR_TINY_8K },
    {0x910A, "ATtiny25",   AVR_TINY_2K },
    {0x9206, "ATtiny45",   AVR_TINY_4K },
    {0x930B, "ATtiny85",   AVR_TINY_8K },
    {0x950F, "ATmega328P", AVR_MEGA_32K },
    {0x940B, "ATmega16",   AVR_MEGA_16K },
    {0x9801, "ATmega2560", AVR_MEGA_256K },
    {0x9703, "ATmega1280", AVR_MEGA_128K }
};

Device_Config g_isp_device_configs[] = {
    {0x0000, 1 * 1024,   32, 64,  4},   // AVR_TINY_1K
    {0x0000, 2 * 1024,   32, 128, 4},   // AVR_TINY_2K
    {0x0000, 4 * 1024,   64, 256, 4},   // AVR_TINY_4K
    {0x0000, 8 * 1024,   64, 512, 4},   // AVR_TINY_8K
    {0x0000, 16 * 1024, 128, 512, 4},   // AVR_MEGA_16K
    {0x0000, 32 * 1024, 128, 1024, 4},  // AVR_MEGA_32K
    {0x0000, 128 * 1024, 256, 4096, 8}, // AVR_MEGA_128K
    {0x0000, 256 * 1024, 256, 4096, 8}  // AVR_MEGA_256K
};

bool ISP::isp_run_tasks(ISP_task tasks, uint8_t *data, uint32_t address, uint32_t size){
    switch (tasks){
        
    }
}

ISP_error ISP::program(const fw_detail* fw){
    return ISP_error::SUCCESS;
}

ISP_error ISP::dump(fw_detail* fw){
    return ISP_error::SUCCESS;
}
