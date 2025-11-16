#include "prog_protocols/ISP.hpp"

static Device_Info isp_devices[] = {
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

static Device_Config isp_device_configs[] = {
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

bool ISP::run_task(ISP_task tasks, uint8_t *data, uint32_t address, uint32_t size){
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
            if (data == NULL) return false;
            data[0] = spi_transaction(0x50, 0x00, 0x00, 0x00);
            data[1] = spi_transaction(0x58, 0x08, 0x00, 0x00);
            data[2] = spi_transaction(0x50, 0x08, 0x00, 0x00);
            data[3] = spi_transaction(0x58, 0x00, 0x00, 0x00); // read lock bits - not used
            break;

        case ISP_task::WRITE_FUSES: 
            // Only write fuses whose value needs to be changed
            // Especially important for lockbits, as writing any value
            // to lockbits (including 'valid key' 0xC5) seems to lock the device
            if (data == NULL) return false;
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
            if (device.details.fuses[ISP_NUM_FUSES-1] != 0xC5) {
                spi_transaction(0xAC, 0xE0, 0x00, 0xC5); // write lock bits
            }
            break;

        case ISP_task::RESET:
            digitalWrite(RX_UPDI, false);
            vTaskDelay(pdMS_TO_TICKS(1));
            digitalWrite(RX_UPDI, true);
            break;

        default:
            break;
    }
    return true;
}

Protocol_ErrorCode ISP::program(const fw_detail* fw){
    // prepare variables
    uint32_t dataPointer, pagesize, programmingSize;
    uint16_t bufferChunkSize;
    size_t bufferSize, bufferReadPointer;
    bool is_erased = false;
    char filePath[MAX_FIRMWARE_NAME + 40];
    LOGLN("------------------------------");
    LOG("Firmware ");
    LOGLN(fw->fwName);
    TickType_t stamp = xTaskGetTickCount();
    // Enter program mode
    prog_perc = 0;
    LOG(" - Initializing ISP connection...");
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
        return Protocol_ErrorCode::ENTER_PROG_FAIL;
    }
    spi_bus->transfer(0x00);
    LOGLN("OK!");
    // ensure chip is unlocked
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::UNLOCK_FAIL);
    prog_perc = 3;
    LOG(" - Checking lock status...");
    if (spi_transaction(0x58, 0x00, 0x00, 0x00) != 0xFF){
        LOG("Chip is locked, trying to erase...");
        if (!run_task(ISP_task::CHIP_ERASE)) {
            LOGLN("Failed!");
            return Protocol_ErrorCode::UNLOCK_FAIL;
        }
        is_erased = true;
    }
    LOGLN("OK!");
    // check signature
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::GET_SIGNATURE_FAIL);
    prog_perc = 5;
    LOG(" - Reading signature...");
    if (!run_task(ISP_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::GET_SIGNATURE_FAIL;
    }
    LOGLN("OK!");

    // check firmware with signature
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::MISMATCHED_SIGNATURE);
    prog_perc = 10;
    LOG(" - Checking signature...");
    if (!chipNameMatches(fw->chipName, device.info->name) && !chipNameMatches(device.info->name, fw->chipName)){
        LOGLN("Failed!");
        LOGF("This chip is %s. The firmware is for %s\n", device.info->name, fw->chipName);
        return Protocol_ErrorCode::MISMATCHED_SIGNATURE;
    }

    if (device.config->flash_pagesize > ISP_MAX_PAGE_SIZE || device.config->eeprom_pagesize > ISP_MAX_PAGE_SIZE) return Protocol_ErrorCode::PAGESIZE_TOO_BIG;
    memset(pageBuffer, 0, device.config->flash_pagesize);

    // chip erase
    prog_perc = 15;
    if (!is_erased){
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::ERASE_CHIP_FAIL);
        LOG(" - Erasing chip...");
        if (!run_task(ISP_task::CHIP_ERASE)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::ERASE_CHIP_FAIL;
        }
        LOGLN("OK!");
    }

    if (fw->hexSize > 0){
        // write hex
        LOG(" - Writing hex to chip...");
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::WRITE_HEX_FAIL);
        prog_perc = 20;
        pagesize = device.config->flash_pagesize;
        bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
        programmingSize = min(device.config->flash_size, (uint32_t)fw->hexSize);
        dataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, HEX_FILE);

        while (dataPointer < programmingSize) {
            uint32_t chunkSize = min(pagesize, programmingSize - dataPointer);
            if (bufferReadPointer + chunkSize > bufferSize){
                if (!storage->readFileBuffer(filePath, dataPointer, bufferChunkSize, progBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return Protocol_ErrorCode::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint8_t* pagePtr = progBuffer + bufferReadPointer;
            for (size_t i = 0; i < chunkSize; i++) {
                if (pagePtr[i] != 0xFF){
                    // this is not a blank page, so you can write it
                    if (!run_task(ISP_task::WRITE_HEX, pagePtr, device.config->flash_start + dataPointer, pagesize)){
                        LOGLN("Failed!");
                        return Protocol_ErrorCode::WRITE_HEX_FAIL;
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
                if (!storage->readFileBuffer(filePath, dataPointer, bufferChunkSize, progBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return Protocol_ErrorCode::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
            prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_HEX_FAIL);
            if (!run_task(ISP_task::READ_HEX, pageBuffer, device.config->flash_start + dataPointer, chunkSize)){
                LOGLN("Failed!");
                return Protocol_ErrorCode::READ_HEX_FAIL;
            }
            prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::VERIFY_HEX_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (progBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return Protocol_ErrorCode::VERIFY_HEX_FAIL;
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
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::WRITE_EEP_FAIL);
        prog_perc = 80;
        pagesize = device.config->eeprom_pagesize;
        bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
        programmingSize = min(device.config->eeprom_size, (uint32_t)fw->eepSize);
        dataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, EEP_FILE);
        while (dataPointer < programmingSize) {
            uint32_t chunkSize = min(pagesize, programmingSize - dataPointer);
            if (bufferReadPointer + chunkSize > bufferSize){
                if (!storage->readFileBuffer(filePath, dataPointer, bufferChunkSize, progBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return Protocol_ErrorCode::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint8_t* pagePtr = progBuffer + bufferReadPointer;
            for (size_t i = 0; i < chunkSize; i++) {
                if (pagePtr[i] != 0xFF){
                    // this is not a blank page, so you can write it
                    if (!run_task(ISP_task::WRITE_EEP, pagePtr, dataPointer, chunkSize)){
                        LOGLN("Failed!");
                        return Protocol_ErrorCode::WRITE_EEP_FAIL;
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
                if (!storage->readFileBuffer(filePath, dataPointer, bufferChunkSize, progBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return Protocol_ErrorCode::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
            prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_EEP_FAIL);
            if (!run_task(ISP_task::READ_EEP, pageBuffer, dataPointer, chunkSize)){
                LOGLN("Failed!");
                return Protocol_ErrorCode::READ_EEP_FAIL;
            }  
            prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::VERIFY_EEP_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (progBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return Protocol_ErrorCode::VERIFY_EEP_FAIL;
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
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_FUSE_FAIL);
        prog_perc = 88;
        if (!run_task(ISP_task::READ_FUSES, device.details.fuses)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::READ_FUSE_FAIL;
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
        snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, FUSE_FILE);
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::WRITE_FUSE_FAIL);
        prog_perc = 92;
        memcpy(progBuffer, device.details.fuses, ISP_NUM_FUSES);
        if (!storage->readFileBuffer(filePath, 0, fw->fuseSize, progBuffer, &bufferSize, fw->on_ext_storage)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::CORRUPTED_FILE;
        }
        LOG("\t");
        for (uint8_t i=0; i<ISP_NUM_FUSES; i++) {
            LOGHEX(progBuffer[i]);
            if (i < ISP_NUM_FUSES-1){
                LOG(", ");
            } else {
                LOG("\t");
            }
        }
        if (!run_task(ISP_task::WRITE_FUSES, progBuffer)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::WRITE_FUSE_FAIL;
        }
        LOGLN("OK!");

        //verify fuses
        LOG(" - Verifying fuses...");
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::VERIFY_FUSE_FAIL);
        prog_perc = 96;
        if (!run_task(ISP_task::READ_FUSES, device.details.fuses)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::READ_FUSE_FAIL;
        }
        if (memcmp(progBuffer, device.details.fuses, ISP_NUM_FUSES) != 0){
            LOGLN("Failed!");
            return Protocol_ErrorCode::VERIFY_FUSE_FAIL;
        }
        LOGLN("OK!");
    }  
    
    // reset target MCU
    LOGLN(" - Resetting target MCU...");
    run_task(ISP_task::RESET);

    prog_perc = 100;
    LOG("\nTook (ms): "); 
    LOGLN(xTaskGetTickCount()-stamp);
    return Protocol_ErrorCode::NONE;
}

Protocol_ErrorCode ISP::dump(fw_detail* fw){
    char path[MAX_FIRMWARE_NAME + 20];
    snprintf(path, sizeof(path), "/%s/%s", FIRMWARE_FOLDER, fw->fwName);
    if (!storage->folderExists(path, fw->on_ext_storage)){
        storage->createFolder(path, fw->on_ext_storage);  // create dump firmware folder
    }
    // prepare variables
    memset(pageBuffer, 0, ISP_MAX_PAGE_SIZE);
    uint32_t dataPointer, pagesize, maxReadSize;
    uint16_t bufferChunkSize;
    size_t bufferSize, bufferReadPointer;
    char filePath[MAX_FIRMWARE_NAME + 40];
    LOGLN("------------------------------");
    LOG("Dumping Firmware ");
    TickType_t stamp = xTaskGetTickCount();
    // check ISP connection
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::NO_RESPONSE);
    prog_perc = 0;
    LOG(" - Entering program mode...");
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
        return Protocol_ErrorCode::ENTER_PROG_FAIL;
    }
    spi_bus->transfer(0x00);
    LOGLN("OK!");
    // ensure chip is unlocked
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::UNLOCK_FAIL);
    prog_perc = 5;
    LOG(" - Checking lock status...");
    if (spi_transaction(0x58, 0x00, 0x00, 0x00) != 0xFF){
        LOG("Chip is locked, cannot read...");
        return Protocol_ErrorCode::UNLOCK_FAIL;
    } 
    LOGLN("OK!");
    return Protocol_ErrorCode::NONE;

    // check signature
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::GET_SIGNATURE_FAIL);
    prog_perc = 10;
    LOG(" - Reading signature...");
    if (!run_task(ISP_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::GET_SIGNATURE_FAIL;
    }
    strcpy(fw->chipName, device.info->name);
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, CHIP_FILE);
    if (!storage->appendChunkToFile(filePath, reinterpret_cast<uint8_t*>(fw->chipName), strlen(fw->chipName), fw->on_ext_storage)) return Protocol_ErrorCode::SAVE_FAIL;
    LOGLN("OK!");

    // read hex
    LOG(" - Reading hex...");
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_HEX_FAIL);
    prog_perc = 20;
    pagesize = device.config->flash_pagesize;
    maxReadSize = device.config->flash_size;
    bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
    dataPointer = 0;
    bufferReadPointer = 0;
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, HEX_FILE);
    while (dataPointer < maxReadSize) {
        // Stop if buffer full → flush to file
        if ((bufferReadPointer + pagesize) > bufferChunkSize) {
            if (!storage->appendChunkToFile(filePath, progBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return Protocol_ErrorCode::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into progBuffer
        uint8_t* pagePtr = progBuffer + bufferReadPointer;
        if (!run_task(ISP_task::READ_HEX, pagePtr, device.config->flash_start + dataPointer, pagesize)) {
            LOGLN("Failed!");
            return Protocol_ErrorCode::READ_HEX_FAIL;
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
        if (!storage->appendChunkToFile(filePath, progBuffer, bufferReadPointer, fw->on_ext_storage)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::SAVE_FAIL;
        } 
    }
    LOGLN("OK!");

    // read eep
    LOG(" - Reading eep...");
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_EEP_FAIL);
    prog_perc = 60;
    pagesize = device.config->eeprom_pagesize;
    maxReadSize = device.config->eeprom_size;
    bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
    dataPointer = 0;
    bufferReadPointer = 0;
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, EEP_FILE);
    while (dataPointer < maxReadSize) {
        // Stop if buffer full → flush to file
        if ((bufferReadPointer + pagesize) > bufferChunkSize) {
            if (!storage->appendChunkToFile(filePath, progBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return Protocol_ErrorCode::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into progBuffer
        uint8_t* pagePtr = progBuffer + bufferReadPointer;
        if (!run_task(ISP_task::READ_EEP, pagePtr, dataPointer, pagesize)) {
            LOGLN("Failed!");
            return Protocol_ErrorCode::READ_EEP_FAIL;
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
        if (!storage->appendChunkToFile(filePath, progBuffer, bufferReadPointer, fw->on_ext_storage)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::SAVE_FAIL;
        } 
    }
    LOGLN("OK!");

    // read fuse
    LOG(" - Reading fuse...");
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_FUSE_FAIL);
    prog_perc = 90;
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, FUSE_FILE);
    // Read fuses
    if (!run_task(ISP_task::READ_FUSES, device.details.fuses)) {
        LOGLN("Failed!");
        return Protocol_ErrorCode::READ_FUSE_FAIL;
    }
    if (!storage->appendChunkToFile(filePath, device.details.fuses, ISP_NUM_FUSES, fw->on_ext_storage)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::SAVE_FAIL;
    } 
    fw->fuseSize = ISP_NUM_FUSES;
    LOGLN("OK!");

    // reset target MCU
    LOGLN(" - Resetting target MCU...");
    run_task(ISP_task::RESET);

    prog_perc = 100;
    LOG("\nTook (ms): "); 
    LOGLN(xTaskGetTickCount()-stamp);
    return Protocol_ErrorCode::NONE;
}
