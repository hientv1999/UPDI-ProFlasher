#include "ISP.hpp"

char* error_isp_text[] = {
  "No response",
  "Pagesize too big",
  "Enter prog mode failed",
  "Get chip failed",
  "Wrong chip",
  "Erase chip failed",
  "Write hex failed",
  "Reading hex failed",
  "Verify hex failed",
  "Write eep failed",
  "Reading eep failed",
  "Verify eep failed",
  "Write usr failed",
  "Reading usr failed",
  "Verify usr failed",
  "Reading fuses failed",
  "Write fuses failed",
  "Verify fuses failed",
  "Pagesize too big",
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
    TickType_t start_wait = xTaskGetTickCount();
    while (spi_transaction(0xF0, 0x00, 0x00, 0x00) & 0x01 == 1) {
        if (xTaskGetTickCount() - start_wait > pdMS_TO_TICKS(10)) {
            return false; // timeout waiting for device ready
        }
    }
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
            vTaskDelay(pdMS_TO_TICKS(15));
            break;

        case ISP_task::READ_HEX:
            if (data == NULL) return false;
            if (size > device.config->flash_pagesize) return false;
            for (uint32_t i = 0; i < size/2; i++) {
                data[2*i] = spi_transaction(0x20, (address >> 8) & 0xFF, address & 0xFF, 0x00);
                data[2*i+1] = spi_transaction(0x28, (address >> 8) & 0xFF, address & 0xFF, 0x00);
                address++;
            }
            break;  

        case ISP_task::WRITE_HEX:
            if (data == NULL) return false;
            if (size > device.config->flash_pagesize) return false;
            // load to program memory page
            for (uint32_t i = 0; i < size/2; i++) {
                spi_transaction(0x40, 0x00, address & 0xFF, data[2*i]);
                spi_transaction(0x48, 0x00, address & 0xFF, data[2*i+1]);
                address++;
            }
            // commit page write
            spi_transaction(0x4C, ((address - size/2) >> 8) & 0xFF, (address - size/2) & 0xFF, 0x00);
            vTaskDelay(pdMS_TO_TICKS(5)); // wait for operation to complete
            break;

        case ISP_task::READ_EEP:
            if (data == NULL) return false;
            if (size > device.config->eeprom_pagesize) return false;
            for (uint32_t i = 0; i < size/2; i++) {
                data[i] = spi_transaction(0xA0, (address >> 8) & 0x03, address & 0xFF, 0x00);
                address++;
            }

            break;

        case ISP_task::WRITE_EEP:
            if (data == NULL) return false;
            if (size > device.config->eeprom_pagesize) return false;
            // load to eeprom memory page
            for (uint32_t i = 0; i < size; i++) {
                spi_transaction(0xC1, 0x00, address & 0x03, data[i]);
                address++;
            }
            // commit eeprom write
            spi_transaction(0xC2, ((address - size) >> 8) & 0x03, (address - size) & 0xFC, 0x00);
            vTaskDelay(pdMS_TO_TICKS(5)); // wait for previous to complete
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
    uint32_t dataPointer, pagesize, programmingSize;
    uint16_t bufferChunkSize;
    size_t bufferSize, bufferReadPointer;
    bool is_erased = false;
    LOGLN("------------------------------");
    LOG("Firmware ");
    LOGLN(fw->fwName);
    spi_bus->begin(IO25, IO26, IO27);
    spi_bus->setFrequency(freq);
    spi_bus->setHwCs(false);
    // Enter program mode
    prog_perc = 0;
    LOG(" - Initializing ISP connection...");
    TickType_t stamp = xTaskGetTickCount();
    spi_bus->transfer(0x00);
    // positive pulse on RESET for at least 1ms
    digitalWrite(RX_UPDI, false);
    vTaskDelay(pdMS_TO_TICKS(1));
    digitalWrite(RX_UPDI, true);
    vTaskDelay(pdMS_TO_TICKS(1));
    // wait at least 25ms before enable serial programming
    vTaskDelay(pdMS_TO_TICKS(25));
    LOG(" - Entering program mode...");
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
    prog_perc = 15;
    if (!is_erased){
        prog_text_idx = static_cast<uint8_t>(ISP_error::ERASE_FAIL);
        LOG(" - Erasing chip...");
        if (!isp_run_tasks(ISP_task::CHIP_ERASE)){
            LOGLN("Failed!");
            return ISP_error::ERASE_FAIL;
        }
        LOGLN("OK!");
    }

    if (fw->hexSize > 0){
        // write hex
        LOG(" - Writing hex to chip...");
        prog_text_idx = static_cast<uint8_t>(ISP_error::WRITE_HEX_FAIL);
        prog_perc = 20;
        pagesize = device.config->flash_pagesize;
        bufferChunkSize = (BUFFER_SIZE / pagesize) * pagesize;
        programmingSize = min(device.config->flash_size, (uint32_t)fw->hexSize);
        dataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;

        while (dataPointer < programmingSize) {
            uint32_t chunkSize = min(pagesize, programmingSize - dataPointer);
            if (bufferReadPointer + chunkSize > bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(HEX_FILE)).c_str(), dataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return ISP_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint8_t* pagePtr = updiBuffer + bufferReadPointer;
            for (size_t i = 0; i < chunkSize; i++) {
                if (pagePtr[i] != 0xFF){
                    // this is not a blank page, so you can write it
                    if (!isp_run_tasks(ISP_task::WRITE_HEX, pagePtr, device.config->flash_start + dataPointer, pagesize)){
                        LOGLN("Failed!");
                        return ISP_error::WRITE_HEX_FAIL;
                    }  
                    break;
                }
            }
            dataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 20 + (uint8_t)(((uint64_t)30 * dataPointer) / programmingSize);
        }
        LOGLN("OK!");

        // verify hex
        LOG(" - Verifying hex...");
        prog_perc = 50;
        dataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        while (dataPointer < programmingSize) {
            if (bufferReadPointer == bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(HEX_FILE)).c_str(), dataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return ISP_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
            prog_text_idx = static_cast<uint8_t>(ISP_error::READ_HEX_FAIL);
            if (!isp_run_tasks(ISP_task::READ_HEX, pageBuffer, device.config->flash_start + dataPointer, chunkSize)){
                LOGLN("Failed!");
                return ISP_error::READ_HEX_FAIL;
            }
            prog_text_idx = static_cast<uint8_t>(ISP_error::VERIFY_HEX_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (updiBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return ISP_error::VERIFY_HEX_FAIL;
                }  
            }
            dataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 50 + (uint8_t)(((uint64_t)30 * dataPointer) / programmingSize);
        }
        LOGLN("OK!");
    }

    if (fw->eepSize > 0){
        // Write eeprom
        LOG(" - Writing eeprom to chip...");
        prog_text_idx = static_cast<uint8_t>(ISP_error::WRITE_EEP_FAIL);
        prog_perc = 80;
        pagesize = device.config->eeprom_pagesize;
        bufferChunkSize = (BUFFER_SIZE / pagesize) * pagesize;
        programmingSize = min(device.config->eeprom_size, (uint32_t)fw->eepSize);
        dataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        while (dataPointer < programmingSize) {
            uint32_t chunkSize = min(pagesize, programmingSize - dataPointer);
            if (bufferReadPointer + chunkSize > bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(EEP_FILE)).c_str(), dataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return ISP_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint8_t* pagePtr = updiBuffer + bufferReadPointer;
            for (size_t i = 0; i < chunkSize; i++) {
                if (pagePtr[i] != 0xFF){
                    // this is not a blank page, so you can write it
                    if (!isp_run_tasks(ISP_task::WRITE_EEP, pagePtr, dataPointer, chunkSize)){
                        LOGLN("Failed!");
                        return ISP_error::WRITE_EEP_FAIL;
                    }  
                    break;
                }
            }
            dataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 80 + (uint8_t)(((uint64_t)4 * dataPointer) / programmingSize);
        }
        LOGLN("OK!");
        
        // Verify EEPROM
        LOG(" - Verifying eeprom...");
        prog_perc = 84;
        dataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        while (dataPointer < programmingSize) {
            if (bufferReadPointer == bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(EEP_FILE)).c_str(), dataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return ISP_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
            prog_text_idx = static_cast<uint8_t>(ISP_error::READ_EEP_FAIL);
            if (!isp_run_tasks(ISP_task::READ_EEP, pageBuffer, dataPointer, chunkSize)){
                LOGLN("Failed!");
                return ISP_error::READ_EEP_FAIL;
            }  
            prog_text_idx = static_cast<uint8_t>(ISP_error::VERIFY_EEP_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (updiBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return ISP_error::VERIFY_EEP_FAIL;
                }  
            }
            dataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 84 + (uint8_t)(((uint64_t)4 * dataPointer) / programmingSize);
        }
        LOGLN("OK!");
    }
    
    if (fw->fuseSize > 0 && fw->fuseSize <= ISP_NUM_FUSES || fw->lockSize > 0){
        // read fuse
        LOG(" - Reading fuses...");
        prog_text_idx = static_cast<uint8_t>(ISP_error::READ_FUSE_FAIL);
        prog_perc = 88;
        if (!isp_run_tasks(ISP_task::READ_FUSES, device.details.fuses, 0, ISP_NUM_FUSES)){
            LOGLN("Failed!");
            return ISP_error::READ_FUSE_FAIL;
        }
        LOG("\t");
        for (uint8_t i=0; i<ISP_NUM_FUSES; i++) {
            LOGHEX(device.details.fuses[i]);
            if (i < ISP_NUM_FUSES-1){
                LOG(", ");
            } else {
                LOG("\t");
            }
        }
        LOGLN("OK!");

        // write fuse
        LOG(" - Writing fuses...");
        prog_text_idx = static_cast<uint8_t>(ISP_error::WRITE_FUSE_FAIL);
        prog_perc = 92;
        memcpy(updiBuffer, device.details.fuses, ISP_NUM_FUSES);
        if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(FUSE_FILE)).c_str(), 0, fw->fuseSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
            LOGLN("Failed!");
            return ISP_error::CORRUPTED_FILE;
        }  
        if (fw->lockSize > 0){
            if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(LOCKBIT_FILE)).c_str(), 0, fw->lockSize, updiBuffer+ISP_NUM_FUSES-1, &bufferSize, fw->on_ext_storage)){
                LOGLN("Failed!");
                return ISP_error::CORRUPTED_FILE;
            }  
        }
        LOG("\t");
        for (uint8_t i=0; i<ISP_NUM_FUSES; i++) {
            LOGHEX(updiBuffer[i]);
            if (i < ISP_NUM_FUSES-1){
                LOG(", ");
            } else {
                LOG("\t");
            }
        }
        if (!isp_run_tasks(ISP_task::WRITE_FUSES, updiBuffer, 0, ISP_NUM_FUSES)){
            LOGLN("Failed!");
            return ISP_error::WRITE_FUSE_FAIL;
        }
        LOGLN("OK!");

        //verify fuses
        LOG(" - Verifying fuses...");
        prog_text_idx = static_cast<uint8_t>(ISP_error::VERIFY_FUSE_FAIL);
        prog_perc = 96;
        if (!isp_run_tasks(ISP_task::READ_FUSES, device.details.fuses, 0, ISP_NUM_FUSES)){
            LOGLN("Failed!");
            return ISP_error::READ_FUSE_FAIL;
        }
        if (memcmp(updiBuffer, device.details.fuses, ISP_NUM_FUSES) != 0){
            LOGLN("Failed!");
            return ISP_error::VERIFY_FUSE_FAIL;
        }
        LOGLN("OK!");
    }  
    
    // reset target MCU
    LOGLN(" - Resetting target MCU...");
    digitalWrite(RX_UPDI, false);
    vTaskDelay(pdMS_TO_TICKS(1));
    digitalWrite(RX_UPDI, true);

    prog_perc = 100;
    LOG("\nTook (ms): "); 
    LOGLN(xTaskGetTickCount()-stamp);
    return ISP_error::SUCCESS;
}

ISP_error ISP::dump(fw_detail* fw){
    // prepare variables
    memset(pageBuffer, 0, ISP_MAX_PAGE_SIZE);
    uint32_t dataPointer, pagesize, maxReadSize;
    uint16_t bufferChunkSize;
    size_t bufferSize, bufferReadPointer;
    LOGLN("------------------------------");
    LOG("Dumping Firmware ");
    spi_bus->begin(IO25, IO26, IO27);
    spi_bus->setFrequency(freq);
    spi_bus->setHwCs(false);
    // check ISP connection
    prog_text_idx = static_cast<uint8_t>(ISP_error::NO_RESPONSE);
    prog_perc = 0;
    LOG(" - Entering program mode...");
    TickType_t stamp = xTaskGetTickCount();
    spi_bus->transfer(0x00);
    // positive pulse on RESET for at least 1ms
    digitalWrite(RX_UPDI, false);
    vTaskDelay(pdMS_TO_TICKS(1));
    digitalWrite(RX_UPDI, true);
    vTaskDelay(pdMS_TO_TICKS(1));
    // wait at least 25ms before enable serial programming
    vTaskDelay(pdMS_TO_TICKS(25));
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
    prog_perc = 5;
    LOG(" - Checking lock status...");
    if (spi_transaction(0x58, 0x00, 0x00, 0x00) != 0xFF){
        LOG("Chip is locked, cannot read...");
        return ISP_error::UNLOCK_FAIL;
    } 
    LOGLN("OK!");
    return ISP_error::SUCCESS;

    // check signature
    prog_text_idx = static_cast<uint8_t>(ISP_error::SIGNATURE_FAIL);
    prog_perc = 10;
    LOG(" - Reading signature...");
    if (!isp_run_tasks(ISP_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return ISP_error::SIGNATURE_FAIL;
    }
    strcpy(fw->chipName, device.info->name);
    if (!storage->writeChunkFirmwareFile(fw->fwName, CHIP_FILE, reinterpret_cast<uint8_t*>(fw->chipName), strlen(fw->chipName), fw->on_ext_storage)) return ISP_error::SAVE_FAIL;
    LOGLN("OK!");

    // read hex
    LOG(" - Reading hex...");
    prog_text_idx = static_cast<uint8_t>(ISP_error::READ_HEX_FAIL);
    prog_perc = 20;
    pagesize = device.config->flash_pagesize;
    maxReadSize = device.config->flash_size;
    bufferChunkSize = (BUFFER_SIZE / pagesize) * pagesize;
    dataPointer = 0;
    bufferReadPointer = 0;
    while (dataPointer < maxReadSize) {
        // Stop if buffer full → flush to file
        if ((bufferReadPointer + pagesize) > bufferChunkSize) {
            if (!storage->writeChunkFirmwareFile(fw->fwName, HEX_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return ISP_error::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into updiBuffer
        uint8_t* pagePtr = updiBuffer + bufferReadPointer;
        if (!isp_run_tasks(ISP_task::READ_HEX, pagePtr, device.config->flash_start + dataPointer, pagesize)) {
            LOGLN("Failed!");
            return ISP_error::READ_HEX_FAIL;
        }
        // Check if page is all 0xFF
        bool blank_page = true;
        for (size_t i = 0; i < pagesize; i++) {
            if (pagePtr[i] != 0xFF) {
                blank_page = false;
                break;
            }
        }
        if (blank_page) break;
        bufferReadPointer += pagesize;
        dataPointer += pagesize;
        prog_perc = 20 + (uint8_t)(((uint64_t)40 * dataPointer) / maxReadSize);
    }
    fw->hexSize = dataPointer;
    if (bufferReadPointer > 0) {
        if (!storage->writeChunkFirmwareFile(fw->fwName, HEX_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)){
            LOGLN("Failed!");
            return ISP_error::SAVE_FAIL;
        } 
    }
    LOGLN("OK!");

    // read eep
    LOG(" - Reading eep...");
    prog_text_idx = static_cast<uint8_t>(ISP_error::READ_EEP_FAIL);
    prog_perc = 60;
    pagesize = device.config->eeprom_pagesize;
    maxReadSize = device.config->eeprom_size;
    bufferChunkSize = (BUFFER_SIZE / pagesize) * pagesize;
    dataPointer = 0;
    bufferReadPointer = 0;
    while (dataPointer < maxReadSize) {
        // Stop if buffer full → flush to file
        if ((bufferReadPointer + pagesize) > bufferChunkSize) {
            if (!storage->writeChunkFirmwareFile(fw->fwName, EEP_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return ISP_error::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into updiBuffer
        uint8_t* pagePtr = updiBuffer + bufferReadPointer;
        if (!isp_run_tasks(ISP_task::READ_EEP, pagePtr, dataPointer, pagesize)) {
            LOGLN("Failed!");
            return ISP_error::READ_EEP_FAIL;
        }
        // Check if page is all 0xFF
        bool blank_page = true;
        for (size_t i = 0; i < pagesize; i++) {
            if (pagePtr[i] != 0xFF) {
                blank_page = false;
                break;
            }
        }
        if (blank_page) break;
        bufferReadPointer += pagesize;
        dataPointer += pagesize;
        prog_perc = 60 + (uint8_t)(((uint64_t)30 * dataPointer) / maxReadSize);
    }
    fw->eepSize = dataPointer;
    if (bufferReadPointer > 0) {
        if (!storage->writeChunkFirmwareFile(fw->fwName, EEP_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)){
            LOGLN("Failed!");
            return ISP_error::SAVE_FAIL;
        } 
    }
    LOGLN("OK!");

    // read fuse
    LOG(" - Reading fuse...");
    prog_text_idx = static_cast<uint8_t>(ISP_error::READ_FUSE_FAIL);
    prog_perc = 90;
    // Read fuses
    if (!isp_run_tasks(ISP_task::READ_FUSES, device.details.fuses, 0, ISP_NUM_FUSES)) {
        LOGLN("Failed!");
        return ISP_error::READ_FUSE_FAIL;
    }
    if (!storage->writeChunkFirmwareFile(fw->fwName, FUSE_FILE, device.details.fuses, ISP_NUM_FUSES, fw->on_ext_storage)){
        LOGLN("Failed!");
        return ISP_error::SAVE_FAIL;
    } 
    fw->fuseSize = dataPointer;
    LOGLN("OK!");

    // reset target MCU
    LOGLN(" - Resetting target MCU...");
    digitalWrite(RX_UPDI, false);
    vTaskDelay(pdMS_TO_TICKS(1));
    digitalWrite(RX_UPDI, true);

    prog_perc = 100;
    LOG("\nTook (ms): "); 
    LOGLN(xTaskGetTickCount()-stamp);
    return ISP_error::SUCCESS;
}
