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

Device_Info isp_devices[] = {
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

Device_Config isp_device_configs[] = {
    {0x0000, 1 * 1024,   32, 64,  4},   // AVR_TINY_1K
    {0x0000, 2 * 1024,   32, 128, 4},   // AVR_TINY_2K
    {0x0000, 4 * 1024,   64, 256, 4},   // AVR_TINY_4K
    {0x0000, 8 * 1024,   64, 512, 4},   // AVR_TINY_8K
    {0x0000, 16 * 1024, 128, 512, 4},   // AVR_MEGA_16K
    {0x0000, 32 * 1024, 128, 1024, 4},  // AVR_MEGA_32K
    {0x0000, 128 * 1024, 256, 4096, 8}, // AVR_MEGA_128K
    {0x0000, 256 * 1024, 256, 4096, 8}  // AVR_MEGA_256K
};

uint8_t ISP::spi_transaction(uint8_t a, uint8_t b, uint8_t c, uint8_t d){
    spi_bus->transfer(a);
    spi_bus->transfer(b);
    spi_bus->transfer(c);
    return spi_bus->transfer(d);
}

bool ISP::isp_run_tasks(ISP_task tasks, uint8_t *data, uint32_t address, uint32_t size){
    switch (tasks){
        case ISP_task::GET_SIGNATURE:
        {   device.details.signature_bytes[0] = spi_transaction(0x30, 0x00, 0x00, 0x00);
            device.details.signature_bytes[1] = spi_transaction(0x30, 0x00, 0x01, 0x00);
            device.details.signature_bytes[2] = spi_transaction(0x30, 0x00, 0x02, 0x00);
            device.details.calib_osc = spi_transaction(0x38, 0x00, 0x00, 0x00);
            uint16_t signature = ((device.details.signature_bytes[1] << 8) + device.details.signature_bytes[2]);
            uint8_t max_LUT = sizeof(isp_devices) / sizeof(Device_Info);
            uint8_t device_idx;
            for (device_idx = 0; device_idx < max_LUT; device_idx++) {
                if (isp_devices[device_idx].signature == signature) {
                    device.info = &isp_devices[device_idx];
                    device.config = &isp_device_configs[device.info->config];
                    break;
                }
            }
            if (device_idx >= max_LUT) return false;    // cannot find in LUT
        }
            break;

        case ISP_task::CHIP_ERASE:
            spi_transaction(0xAC, 80, 0x00, 0x00);
            vTaskDelay(pdMS_TO_TICKS(20));
            break;

        case ISP_task::READ_HEX:

            break;  

        case ISP_task::WRITE_HEX:
            break;

        case ISP_task::READ_EEP:

            break;

        case ISP_task::WRITE_EEP:
            break;

        case ISP_task::READ_FUSES:
            data[0] = spi_transaction(0x50, 0x00, 0x00, 0x00);
            data[1] = spi_transaction(0x58, 0x08, 0x00, 0x00);
            data[2] = spi_transaction(0x50, 0x08, 0x00, 0x00);
            // lockbit = spi_transaction(0x58, 0x00, 0x00, 0x00); // read lock bits - not used
            break;

        case ISP_task::WRITE_FUSES: 
            // Only write fuses whose value needs to be changed
            // Especially important for lockbits, as writing any value
            // to lockbits (including 'valid key' 0xC5) seems to lock the device
            for (uint8_t i = 0; i < ISP_NUM_FUSES; i++) {
                if (data[i] != device.details.fuses[i]) {
                    uint8_t cmd;
                    switch (i) {
                        case 0: cmd = 0xA0; break; // low fuse
                        case 1: cmd = 0xA8; break; // high fuse
                        case 2: cmd = 0xA4; break; // extended fuse
                        default: return false;
                    }
                    spi_transaction(0xAC, cmd, 0x00, data[i]);
                    vTaskDelay(pdMS_TO_TICKS(10));
                }
            }
            // spi_transaction(0xAC, 0xE0, 0x00, 0xC5); // write lock bits
            break;

        default:
            break;
    }
    return true;
}

ISP_error ISP::program(const fw_detail* fw){
    memset(pageBuffer, 0, ISP_MAX_PAGE_SIZE);
    bool is_erased = false;
    LOGLN("------------------------------");
    LOG("Firmware ");
    LOGLN(fw->fwName);
    spi_bus->begin(IO25, IO26, IO27);
    spi_bus->setFrequency(freq);
    spi_bus->setHwCs(false);
    // Enter program mode
    prog_perc = 0;
    LOG(" - Entering program mode...");
    spi_bus->transfer(0x00);
    digitalWrite(RX_UDPI, true);
    vTaskDelay(pdMS_TO_TICKS(1));
    digitalWrite(RX_UDPI, false);
    vTaskDelay(pdMS_TO_TICKS(30));
    spi_bus->transfer(0xAC);
    spi_bus->transfer(0x53);
    uint8_t resp = spi_bus->transfer(0x00);
    if (resp != 0x53){
        LOGLN("Failed!");
        return ISP_error::ENTER_PROG_FAIL;
    }
    spi_bus->transfer(0x00);
    LOGLN("OK!");
    // ensure chip is unlock
    prog_text_idx = static_cast<uint8_t>(ISP_error::UNLOCK_FAIL);
    prog_perc = 3;
    LOG(" - Checking lock status...");
    if (spi_transaction(0x58, 0x00, 0x00, 0x00) != 0xFF){
        LOG("Chip is locked, trying to erase...");
        if (!isp_run_tasks(ISP_task::CHIP_ERASE)) {
            LOGLN("Failed!");
            return ISP_error::UNLOCK_FAIL;
        }
        is_erased = true;
        LOGLN("OK!");
    }

    // check signature
    prog_text_idx = static_cast<uint8_t>(ISP_error::SIGNATURE_FAIL);
    prog_perc = 5;
    LOG(" - Reading signature...");
    if (!isp_run_tasks(ISP_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return ISP_error::SIGNATURE_FAIL;
    }
    LOGLN("OK!");

    // check firmware with signature
    prog_text_idx = static_cast<uint8_t>(ISP_error::MISMATCHED_SIGNATURE);
    prog_perc = 10;
    LOG(" - Checking signature...");
    if (!chipNameMatches(fw->chipName, device.info->name) && !chipNameMatches(device.info->name, fw->chipName)){
        LOGLN("Failed!");
        LOGF("This chip is %s. The firmware is for %s\n", device.info->name, fw->chipName);
        return ISP_error::MISMATCHED_SIGNATURE;
    }

    if (device.config->flash_pagesize > BUFFER_SIZE || device.config->eeprom_pagesize > BUFFER_SIZE) return ISP_error::PAGESIZE_TOO_BIG;
    
    // chip erase
    if (!is_erased){
        prog_text_idx = static_cast<uint8_t>(ISP_error::ERASE_FAIL);
        prog_perc = 15;
        LOG(" - Erasing chip...");
        if (!isp_run_tasks(ISP_task::CHIP_ERASE)){
            LOGLN("Failed!");
            return ISP_error::ERASE_FAIL;
        }
        LOGLN("OK!");
    }

    
    
    return ISP_error::SUCCESS;
}

ISP_error ISP::dump(fw_detail* fw){
    return ISP_error::SUCCESS;
}
