#include "prog_protocols/UPDI.hpp"



static Device_Info updi_devices[] = {
    //	signature, short id, descriptive name, config
    {0x9123, "ATtiny202", AVR8X_TINY_2X},
    {0x9122, "ATtiny204", AVR8X_TINY_2X},
    {0x9121, "ATtiny212", AVR8X_TINY_2X},
    {0x9120, "ATtiny214", AVR8X_TINY_2X},
    {0x9223, "ATtiny402", AVR8X_TINY_4X},
    {0x9226, "ATtiny404", AVR8X_TINY_4X},
    {0x9225, "ATtiny406", AVR8X_TINY_4X},
    {0x9223, "ATtiny412", AVR8X_TINY_4X},
    {0x9222, "ATtiny414", AVR8X_TINY_4X},
    {0x9221, "ATtiny416", AVR8X_TINY_4X},
    {0x9220, "ATtiny417", AVR8X_TINY_4X},
    {0x9325, "ATtiny804", AVR8X_TINY_8X},
    {0x9324, "ATtiny806", AVR8X_TINY_8X},
    {0x9323, "ATtiny807", AVR8X_TINY_8X},
    {0x9322, "ATtiny814", AVR8X_TINY_8X},
    {0x9321, "ATtiny816", AVR8X_TINY_8X},
    {0x9320, "ATtiny817", AVR8X_TINY_8X},
    {0x9425, "ATtiny1604", AVR8X_TINY_16X},
    {0x9424, "ATtiny1606", AVR8X_TINY_16X},
    {0x9423, "ATtiny1607", AVR8X_TINY_16X},
    {0x9422, "ATtiny1614", AVR8X_TINY_16X},
    {0x9421, "ATtiny1616", AVR8X_TINY_16X},
    {0x9420, "ATtiny1617", AVR8X_TINY_16X},
    {0x9552, "ATmega3208", AVR8X_MEGA_320},
    {0x9553, "ATmega3209", AVR8X_MEGA_320},
    {0x9520, "ATtiny3214", AVR8X_MEGA_321},
    {0x9521, "ATtiny3216", AVR8X_MEGA_321},
    {0x9522, "ATtiny3217", AVR8X_MEGA_321},
    {0x9650, "ATmega4808", AVR8X_MEGA_480},
    {0x9651, "ATmega4809", AVR8X_MEGA_480}
};

static Device_Config updi_device_configs[] = {
    // flash address, flash size, flash page size, eeprom size, eeprom page size
    {0x8000, 2 * 1024, 64, 64, 32},    
    {0x8000, 4 * 1024, 64, 128, 32},
    {0x8000, 8 * 1024, 64, 128, 32},   
    {0x8000, 16 * 1024, 64, 256, 32},
    {0x4000, 32 * 1024, 128, 256, 64}, 
    {0x8000, 32 * 1024, 128, 256, 64},
    {0x4000, 48 * 1024, 128, 256, 64}
};

int UPDI::updi_serial_read_wait() {
    uint32_t timeout = millis() + 250;
    int b = -1;
    // try to wait for data
    while (millis() < timeout) {
        if (uart->available()) {
            b = uart->read();
            break;
        }
    }
    return b;
}

bool UPDI::updi_serial_send(const uint8_t *data, const uint16_t size) {
    // flush output and input
    uart->flush();
    while (uart->available()) uart->read();
    // write data
    if (uart->write(data, size) != size) return false;
    yield();
    // check echo
    uint16_t count = 0;
    for (uint16_t i = 0; i < size; i++) {
        if (updi_serial_read_wait() != data[i]) return false;
        count++;
    }
    if (count != size) return false;
    return true; 
}

bool UPDI::updi_serial_send_receive(const uint8_t *data, const uint16_t size, uint8_t *buff, const uint32_t len) {
    int b;
    if (!updi_serial_send(data, size)) return false;
    for (uint32_t count = 0; count < len; count++) {
        b = updi_serial_read_wait(); // wait for data
        buff[count] = b;
        if (b == -1) return false;
    }
    return true;
}

bool UPDI::udpi_store_ctrl_stat(const uint8_t address, const uint8_t value) {
    uint8_t buf[3] = {UPDI_PHY_SYNC, (uint8_t)(UPDI_STCS | (address & 0x0F)), value};
    return updi_serial_send(buf, 3);
}

bool UPDI::updi_store_byte(const uint16_t address, const uint8_t value) {
    uint8_t buf[4] = {UPDI_PHY_SYNC, UPDI_STS | UPDI_ADDRESS_16 | UPDI_DATA_8,
                        (uint8_t)(address & 0xFF),
                        (uint8_t)((address >> 8) & 0xFF)};
    uint8_t recv = 0;
    if (!updi_serial_send_receive(buf, 4, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    buf[0] = value & 0xFF;
    if (!updi_serial_send_receive(buf, 1, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    return true;
}

bool UPDI::updi_set_pointer(const uint16_t address) {
    uint8_t buf[4] = {UPDI_PHY_SYNC, UPDI_ST | UPDI_PTR_ADDRESS | UPDI_DATA_16,
                        (uint8_t)(address & 0xFF),
                        (uint8_t)((address >> 8) & 0xFF)};
    uint8_t recv = 0;
    if (!updi_serial_send_receive(buf, 4, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    return true;
}

bool UPDI::updi_store_byte_to_pointer_inc(const uint8_t *data, const uint32_t size) {
    uint8_t buf[3] = {UPDI_PHY_SYNC, UPDI_ST | UPDI_PTR_INC | UPDI_DATA_8, data[0]};
    uint8_t recv;
    if (!updi_serial_send_receive(buf, 3, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    for (uint32_t i = 1; i < size; i++) {
        recv = 0;
        if (!updi_serial_send_receive(data + i, 1, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    }
    return true;
}

bool UPDI::updi_store_word_to_pointer_inc(const uint8_t *data, const uint32_t size) {
    uint8_t buf[2] = {UPDI_PHY_SYNC, UPDI_ST | UPDI_PTR_INC | UPDI_DATA_16};
    uint8_t ctrla_ackon = 1 << UPDI_CTRLA_IBDLY_BIT;
    uint8_t ctrla_ackoff = ctrla_ackon | (1 << UPDI_CTRLA_RSD_BIT);
    // disable acks
    if (!udpi_store_ctrl_stat(UPDI_CS_CTRLA, ctrla_ackoff)) return false;
    if (!updi_serial_send(buf, 2)) return false;
    if (!updi_serial_send(data, size << 1)) return false;
    // reenable acks
    return udpi_store_ctrl_stat(UPDI_CS_CTRLA, ctrla_ackon);
}

uint8_t UPDI::updi_load_ctrl_stat(const uint8_t address) {
    uint8_t buf[2] = {UPDI_PHY_SYNC, (uint8_t)(UPDI_LDCS | (address & 0x0F))};
    uint8_t recv = 0;
    if (!updi_serial_send_receive(buf, 2, &recv, 1)) {
        return 0;
    } else {
        return recv;
    }
}

uint8_t UPDI::updi_load_byte(uint16_t address) {
    uint8_t buf[4] = {UPDI_PHY_SYNC, UPDI_LDS | UPDI_ADDRESS_16 | UPDI_DATA_8,
                        (uint8_t)(address & 0xFF),
                        (uint8_t)((address >> 8) & 0xFF)};
    uint8_t recv = 0;
    if (!updi_serial_send_receive(buf, 4, &recv, 1)) {
        return 0;
    } else {
        return recv;
    }
}

bool UPDI::updi_load_pointer_inc(uint8_t *buffer, const uint16_t size) {
    uint8_t buf[2] = {UPDI_PHY_SYNC, UPDI_LD | UPDI_PTR_INC | UPDI_DATA_8};
    return updi_serial_send_receive(buf, 2, buffer, size);
}

bool UPDI::updi_write_key(const uint8_t size, const uint8_t *key){
    uint16_t len = 8 << size;
    uint8_t buf[2] = {UPDI_PHY_SYNC, (uint8_t)(UPDI_KEY | UPDI_KEY_KEY | size)};
    uint8_t key_reversed[len];

    for (uint16_t i = 0; i < len; i++) {
        key_reversed[i] = key[len - 1 - i];
    }

    if (!updi_serial_send(buf, 2)) return false;
    return updi_serial_send(key_reversed, 8 << size);
}

bool UPDI::updi_read_data(const uint32_t address, uint8_t *buf, const uint32_t size){
    // Range updi_check
    if (size > UPDI_MAX_REPEAT_SIZE + 1) return false;
    if (!updi_set_pointer(address)) return false;
    if (size > 1) if (!updi_set_repeat(size)) return false; // Set repeat
    return updi_load_pointer_inc(buf, size);
}

bool UPDI::updi_write_data(const uint32_t address, const uint8_t *data, const uint32_t len){
    if (len == 1) {
        if (!updi_store_byte(address, data[0])) return false;
    } else if (len == 2) {
        if (!updi_store_byte(address, data[0])) return false;
        if (!updi_store_byte(address+1, data[1])) return false;
    } else {
        // Range updi_check
        if (len > UPDI_MAX_REPEAT_SIZE + 1) return false;
        // store address
        if (!updi_set_pointer(address)) return false;
        // set up repeat
        if (!updi_set_repeat(len)) return false;
        if (!updi_store_byte_to_pointer_inc(data, len)) return false;
    }
    return true;
}

bool UPDI::updi_write_data_words(const uint32_t address, uint8_t *data, const uint32_t numwords){
    if (numwords == 1) {
        return updi_write_data(address, data, 2);
    } else {
        // Range updi_check
        if (numwords > ((UPDI_MAX_REPEAT_SIZE >> 1) + 1)) return false;
        // Store address
        if (!updi_set_pointer(address)) return false;
        // Set up repeat
        if (!updi_set_repeat(numwords)) return false;
        return updi_store_word_to_pointer_inc(data, numwords);
    }
}

bool UPDI::updi_write_nvm(const uint32_t address, uint8_t *data, const uint32_t len, const bool use_word_acess){
    // wait for NVM controller to be ready
    if (!updi_wait_flash_ready()) return false;
    // Clear page buffer
    if (!updi_store_byte(AVR_NVM_ADDRESS + UPDI_NVMCTRL_CTRLA, UPDI_NVMCTRL_CTRLA_PAGE_BUFFER_CLR)) return false;
    // wait for NVM controller to be ready
    if (!updi_wait_flash_ready()) return false;
    // Load the page buffer by writing directly to location
    // FYI: word access is significantly faster for write but no faster for read
    if (use_word_acess) {
        if (!updi_write_data_words(address, data, len >> 1)) return false;
    } else {
        if (!updi_write_data(address, data, len)) return false;
    }
    // Write the page to NVM, maybe erase first
    return updi_store_byte(AVR_NVM_ADDRESS + UPDI_NVMCTRL_CTRLA, UPDI_NVMCTRL_CTRLA_updi_write_PAGE);
}

bool UPDI::updi_set_repeat(uint16_t repeats) {
    repeats -= 1;
    uint8_t buf[4] = {UPDI_PHY_SYNC, UPDI_REPEAT | UPDI_REPEAT_WORD,
                        (uint8_t)(repeats & 0xFF),
                        (uint8_t)((repeats >> 8) & 0xFF)};
    return updi_serial_send(buf, 4);
}

bool UPDI::updi_wait_flash_ready(){
    TickType_t end = xTaskGetTickCount() + pdMS_TO_TICKS(10000);
    while (millis() < end) {
        uint8_t status = updi_load_byte(AVR_NVM_ADDRESS + UPDI_NVMCTRL_STATUS);
        if (status & (1 << UPDI_NVM_STATUS_UPDI_WRITE_ERROR)) return false;
        if (!(status & ((1 << UPDI_NVM_STATUS_EEPROM_BUSY) | (1 << UPDI_NVM_STATUS_FLASH_BUSY)))) return true;
    }
    return false;
}

bool UPDI::run_task(UPDI_task tasks, uint8_t *data, uint32_t address, uint32_t size){
    uint8_t config;
    uint8_t buf[2];
    switch (tasks){
        case UPDI_task::INITIALIZE:
            uart->setTimeout(10);
            // go very slow to double break
            uart->begin(min((uint32_t)freq, (uint32_t)2000), SERIAL_8E2);    // ensure BREAK character duration is longer than 24.6ms
            buf[0] = UPDI_BREAK;
            buf[1] = UPDI_BREAK;
            if (!updi_serial_send(buf, 2)) return false;
            // we can go a bit faster now
            uart->begin(min((uint32_t)freq, (uint32_t)225000), SERIAL_8E2);
            if (!udpi_store_ctrl_stat(UPDI_CS_CTRLB, 1 << UPDI_CTRLB_CCDETDIS_BIT)) return false;  // collision and contention detection disable
            if (!udpi_store_ctrl_stat(UPDI_CS_CTRLA, 1 << UPDI_CTRLA_IBDLY_BIT)) return false;     // inter-byte delay enable
            // we are on Autobahn now
            if (freq > 450000) {
                config = 0x01; // set 16mhz for 0.3-0.9Mbps
            } else if (freq > 225000){
                config = 0x02; // set 16mhz for 0.15-0.45Mbps
            } else {
                config = 0x03; // set 16mhz for 0.075-0.225Mbps
            }
            if (!udpi_store_ctrl_stat(UPDI_ASI_CTRLA, config)) return false;
            uart->begin(freq, SERIAL_8E2); // reset baud to max
            device.data.updi_rev = (updi_load_ctrl_stat(UPDI_CS_STATUSA) >> 4);
            break;

        case UPDI_task::UNLOCK:
            if (!updi_write_key(UPDI_KEY_64, (uint8_t *)UPDI_KEY_CHIPERASE)) return false;
            if (!(updi_load_ctrl_stat(UPDI_ASI_KEY_STATUS) & (1 << UPDI_ASI_KEY_STATUS_CHIPERASE))) return false;
            if (!run_task(UPDI_task::RESET)) return false;
            // check if we are unlocked now
            for (uint8_t i=0 ;i<1000; i++){
                vTaskDelay(pdMS_TO_TICKS(1));
                if (!is_locked()) break;
            }
            break;

        case UPDI_task::ENTER_PROGMODE:
            // Enter NVMProg key
            if (!updi_write_key(UPDI_KEY_64, (uint8_t *)UPDI_KEY_NVM)) return false;
            // check if the key is accepted
            if (!(updi_load_ctrl_stat(UPDI_ASI_KEY_STATUS) & (1 << UPDI_ASI_KEY_STATUS_NVMPROG))) return false;
            if (!run_task(UPDI_task::RESET)) return false;
            // check if we are in prog mode now
            for (uint8_t i=0 ;i<100; i++){
                vTaskDelay(pdMS_TO_TICKS(1));
                if (is_in_NVMprogmode()) return true;
            }
            break;

        case UPDI_task::GET_SIGNATURE: 
        {   memset(&device, 0, sizeof(UPDI_Profile)); // clear out any prior data
            buf[0] = UPDI_PHY_SYNC;
            buf[1] = UPDI_KEY | UPDI_KEY_SIB | UPDI_SIB_8BYTES;
            if (!updi_serial_send_receive(buf, 2, device.data.family, 16)) return false;
            if (!updi_read_data(AVR_SIG_ADDRESS, device.data.signature_bytes, 13)) return false;
            if (!updi_read_data(AVR_SIG_ADDRESS + 0x20, (uint8_t *)&(device.data.temp_sense0), 6)) return false;
            if (!updi_read_data(AVR_SYSCFG_ADDRESS, &device.data.dev_rev, 1)) return false;
            // our data lookup uses the 16 bit value of the chip type (ignoring the leading 0x1E)
            uint16_t signature = ((device.data.signature_bytes[1] << 8) + device.data.signature_bytes[2]);
            uint8_t max_LUT = sizeof(updi_devices) / sizeof(Device_Info);
            uint8_t device_idx;
            for (device_idx = 0; device_idx < max_LUT; device_idx++) {
                if (updi_devices[device_idx].signature == signature) {
                    device.info = &updi_devices[device_idx];
                    device.config = &updi_device_configs[device.info->config];
                    break;
                }
            }
            if (device_idx >= max_LUT) return false;    // cannot find in LUT            
        }
            break;
            
        case UPDI_task::CHIP_ERASE:
            // Wait until NVM CTRL is ready to erase
            if (!updi_wait_flash_ready()) return false;
            // Erase
            if (!updi_store_byte(AVR_NVM_ADDRESS + UPDI_NVMCTRL_CTRLA, UPDI_NVMCTRL_CTRLA_updi_erase_chip)) return false;
            // Wait to finish
            if (!updi_wait_flash_ready()) return false;
            break;

        case UPDI_task::READ_HEX:
            if (data == NULL) return false;
            if (size > device.config->flash_pagesize) return false;
            if (!updi_read_data(address, data, size)) return false;
            break;

        case UPDI_task::WRITE_HEX:
            if (data == NULL) return false;
            if (size > AVR_PAGESIZE_MAX) return false;
            if (!updi_write_nvm(address, data, size, true)) return false;
            break;

        case UPDI_task::READ_EEP:
            if (data == NULL) return false;
            if (size > device.config->eeprom_pagesize) return false;
            if (!updi_read_data(address, data, size)) return false;
            break;

        case UPDI_task::WRITE_EEP:
            if (data == NULL) return false;
            if (size > AVR_PAGESIZE_MAX) return false;
            if (!updi_write_nvm(address, data, size, false)) return false;
            break;

        case UPDI_task::READ_FUSES:
        if (data == NULL) return false;
            for (uint8_t i = 0; i < AVR_NUM_FUSES; i++) {
                data[i] = updi_load_byte(AVR_FUSE_BASE + i);
            }
            break;

        case UPDI_task::WRITE_FUSES:
            // Only write fuses whose value needs to be changed
            // Especially important for lockbits, as writing any value
            // to lockbits (including 'valid key' 0xC5) seems to lock the device
            if (data == NULL) return false;
            for (uint8_t i = 0; i < AVR_NUM_FUSES; i++) {
                if (data[i] != device.data.fuses[i]) {
                    if (!updi_wait_flash_ready()) return false;
                    uint8_t updi_data = (AVR_FUSE_BASE + i) & 0xff;
                    if (!updi_write_data(AVR_NVM_ADDRESS + UPDI_NVMCTRL_ADDRL, &updi_data, 1)) return false;
                    updi_data = (AVR_FUSE_BASE + i) >> 8;
                    if (!updi_write_data(AVR_NVM_ADDRESS + UPDI_NVMCTRL_ADDRH, &updi_data, 1)) return false;
                    if (!updi_write_data(AVR_NVM_ADDRESS + UPDI_NVMCTRL_DATAL, &data[i], 1)) return false;
                    if (!updi_store_byte(AVR_NVM_ADDRESS + UPDI_NVMCTRL_CTRLA, UPDI_NVMCTRL_CTRLA_UPDI_WRITE_FUSE)) return false;
                }
            }
            break;

        case UPDI_task::RESET:
            if (!udpi_store_ctrl_stat(UPDI_ASI_RESET_REQ, UPDI_RESET_REQ_VALUE)) return false;
            if (!udpi_store_ctrl_stat(UPDI_ASI_RESET_REQ, 0x00)) return false;
            break;

        default:
            return false;
            break;

    }
    return true;
}

Protocol_ErrorCode UPDI::program(const fw_detail* fw){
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
    // check UPDI connection
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::NO_RESPONSE);
    prog_perc = 0;
    LOG(" - Checking UPDI connection...");
    if (!run_task(UPDI_task::INITIALIZE)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::NO_RESPONSE;
    }
    LOGLN("OK!");
    // ensure chip is unlocked
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::UNLOCK_FAIL);
    prog_perc = 3;
    LOG(" - Checking lock status...");
    if (is_locked()){
        LOG("Chip is locked, trying to erase...");
        if (!run_task(UPDI_task::UNLOCK)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::UNLOCK_FAIL;
        }
        is_erased = true;
    }
    LOGLN("OK!");
    // ensure chip is in NVM progmode
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::ENTER_PROG_FAIL);
    prog_perc = 6;
    LOG(" - Checking NVM Prog mode...");
    if (!is_in_NVMprogmode()){
        LOG("Chip is not in NVM Prog Mode, trying to enter...");
        if (!run_task(UPDI_task::ENTER_PROGMODE)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::ENTER_PROG_FAIL;        
        }
    }
    LOGLN("OK!");

    // check signature
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::GET_SIGNATURE_FAIL);
    prog_perc = 9;
    LOG(" - Reading signature...");
    if (!run_task(UPDI_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::GET_SIGNATURE_FAIL;
    }
    LOGLN("OK!");
    
    // check firmware with signature
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::MISMATCHED_SIGNATURE);
    prog_perc = 12;
    LOG(" - Checking signature...");
    if (!chipNameMatches(fw->chipName, device.info->name) && !chipNameMatches(device.info->name, fw->chipName)){
      LOGLN("Failed!");
      LOGF("This chip is %s. The firmware is for %s\n", device.info->name, fw->chipName);
      return Protocol_ErrorCode::MISMATCHED_SIGNATURE;
    }
    LOGLN("OK!");
    
    if (device.config->flash_pagesize > UPDI_MAX_PAGE_SIZE || device.config->eeprom_pagesize > UPDI_MAX_PAGE_SIZE) return Protocol_ErrorCode::PAGESIZE_TOO_BIG;
    memset(pageBuffer, 0, device.config->flash_pagesize);
    // chip erase
    prog_perc = 15;
    if (!is_erased){
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::ERASE_CHIP_FAIL);
        LOG(" - Erasing chip...");
        if (!run_task(UPDI_task::CHIP_ERASE)){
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
                    if (!run_task(UPDI_task::WRITE_HEX, pagePtr, device.config->flash_start + dataPointer, pagesize)){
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
            if (!run_task(UPDI_task::READ_HEX, pageBuffer, device.config->flash_start + dataPointer, chunkSize)){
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
                    if (!run_task(UPDI_task::WRITE_EEP, pagePtr, AVR_EEPROM_ADDR + dataPointer, chunkSize)){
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
            if (!run_task(UPDI_task::READ_EEP, pageBuffer, AVR_EEPROM_ADDR + dataPointer, chunkSize)){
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

     if (fw->usrSize > 0){
        // Write userrow
        LOG(" - Writing userrow to chip...");
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::WRITE_USR_FAIL);
        prog_perc = 88;
        pagesize = device.config->eeprom_pagesize;
        bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
        programmingSize = min(device.config->eeprom_pagesize, (uint32_t)fw->usrSize);       // userrow size = 1 EEPROM page
        dataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, USR_FILE);
        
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
                    if (!run_task(UPDI_task::WRITE_EEP, pagePtr, AVR_USERSIG_ADDRESS + dataPointer, chunkSize)){
                        LOGLN("Failed!");
                        return Protocol_ErrorCode::WRITE_USR_FAIL;
                    }  
                    break;
                }
            }
            dataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 88 + (uint8_t)(((uint64_t)2 * dataPointer) / programmingSize);
        }
        LOGLN("OK!");
        
        // Verify userrow
        LOG(" - Verifying userrow...");
        prog_perc = 90;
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
            prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_USR_FAIL);
            if (!run_task(UPDI_task::READ_EEP, pageBuffer, AVR_USERSIG_ADDRESS + dataPointer, chunkSize)){
                LOGLN("Failed!");
                return Protocol_ErrorCode::READ_USR_FAIL;
            }  
            prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::VERIFY_USR_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (progBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return Protocol_ErrorCode::VERIFY_USR_FAIL;
                }  
            }
            dataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 90 + (uint8_t)(((uint64_t)2 * dataPointer) / programmingSize);
        }
        LOGLN("OK!");
    }

    if (fw->fuseSize > 0 && fw->fuseSize <= AVR_NUM_FUSES || fw->lockSize > 0){
        // read fuse
        LOG(" - Reading fuses...");
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_FUSE_FAIL);
        prog_perc = 92;
        if (!run_task(UPDI_task::READ_FUSES, device.data.fuses)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::READ_FUSE_FAIL;
        }
        LOG("\t");
        for (uint8_t i=0; i<AVR_NUM_FUSES; i++) {
            LOGHEX(device.data.fuses[i]);
            if (i < AVR_NUM_FUSES-1){
                LOG(", ");
            } else {
                LOG("\t");
            }
        }
        LOGLN("OK!");

        // write fuse
        snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, FUSE_FILE);
        LOG(" - Writing fuses...");
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::WRITE_FUSE_FAIL);
        prog_perc = 95;
        memcpy(progBuffer, device.data.fuses, AVR_NUM_FUSES);
        if (!storage->readFileBuffer(filePath, 0, fw->fuseSize, progBuffer, &bufferSize, fw->on_ext_storage)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::CORRUPTED_FILE;
        }  
        if (fw->lockSize > 0){
            snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, LOCKBIT_FILE);
            if (!storage->readFileBuffer(filePath, 0, fw->lockSize, progBuffer+AVR_NUM_FUSES-1, &bufferSize, fw->on_ext_storage)){
                LOGLN("Failed!");
                return Protocol_ErrorCode::CORRUPTED_FILE;
            }  
        }
        LOG("\t");
        for (uint8_t i=0; i<AVR_NUM_FUSES; i++) {
            LOGHEX(progBuffer[i]);
            if (i < AVR_NUM_FUSES-1){
                LOG(", ");
            } else {
                LOG("\t");
            }
        }
        if (!run_task(UPDI_task::WRITE_FUSES, progBuffer)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::WRITE_FUSE_FAIL;
        }
        LOGLN("OK!");

        //verify fuses
        LOG(" - Verifying fuses...");
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::VERIFY_FUSE_FAIL);
        prog_perc = 98;
        if (!run_task(UPDI_task::READ_FUSES, device.data.fuses)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::READ_FUSE_FAIL;
        }
        if (memcmp(progBuffer, device.data.fuses, AVR_NUM_FUSES) != 0){
            LOGLN("Failed!");
            return Protocol_ErrorCode::VERIFY_FUSE_FAIL;
        }
        LOGLN("OK!");
    }    

    LOGLN(" - Resetting target MCU...");
    run_task(UPDI_task::RESET);
    prog_perc = 100;
    LOG("\nTook (ms): "); 
    LOGLN(xTaskGetTickCount()-stamp);
    return Protocol_ErrorCode::NONE;
}

Protocol_ErrorCode UPDI::dump(fw_detail* fw){
    char path[MAX_FIRMWARE_NAME + 20];
    snprintf(path, sizeof(path), "/%s/%s", FIRMWARE_FOLDER, fw->fwName);
    if (!storage->folderExists(path, fw->on_ext_storage)){
        storage->createFolder(path, fw->on_ext_storage);  // create dump firmware folder
    }
    // prepare variables
    memset(pageBuffer, 0, UPDI_MAX_PAGE_SIZE);
    uint32_t dataPointer, pagesize, maxReadSize;
    uint16_t bufferChunkSize;
    size_t bufferReadPointer;
    char filePath[MAX_FIRMWARE_NAME + 40];
    LOGLN("------------------------------");
    LOGLN("Dumping firmware");
    TickType_t stamp = xTaskGetTickCount();
    // check UPDI connection
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::NO_RESPONSE);
    prog_perc = 0;
    LOG(" - Checking UPDI connection...");
    if (!run_task(UPDI_task::INITIALIZE)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::NO_RESPONSE;
    }
    LOGLN("OK!");

    // ensure chip is unlock
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::UNLOCK_FAIL);
    prog_perc = 3;
    LOG(" - Checking lock status...");
    if (is_locked()){
        LOG("Chip is locked, cannot read...");
        return Protocol_ErrorCode::UNLOCK_FAIL;
    } 
    LOGLN("OK!");

    // ensure chip is in NVM progmode
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::ENTER_PROG_FAIL);
    prog_perc = 6;
    LOG(" - Checking NVM Prog mode...");
    if (!is_in_NVMprogmode()){
        LOG("Chip is not in NVM Prog Mode, trying to enter...");
        if (!run_task(UPDI_task::ENTER_PROGMODE)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::ENTER_PROG_FAIL;        
        }
    }
    LOGLN("OK!");

    // get signature
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::GET_SIGNATURE_FAIL);
    prog_perc = 9;
    LOG(" - Reading signature...");
    if (!run_task(UPDI_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::GET_SIGNATURE_FAIL;
    }
    strcpy(fw->chipName, device.info->name);
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, CHIP_FILE);
    // save chip name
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
        if (!run_task(UPDI_task::READ_HEX, pagePtr, device.config->flash_start + dataPointer, pagesize)) {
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
            if (!storage->appendChunkToFile(fw->fwName, progBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return Protocol_ErrorCode::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into progBuffer
        uint8_t* pagePtr = progBuffer + bufferReadPointer;
        if (!run_task(UPDI_task::READ_EEP, pagePtr, AVR_EEPROM_ADDR + dataPointer, pagesize)) {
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

    // read userrow
    LOG(" - Reading userrow...");
    prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_USR_FAIL);
    prog_perc = 90;
    pagesize = device.config->eeprom_pagesize;
    maxReadSize = device.config->eeprom_pagesize;
    bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
    dataPointer = 0;
    bufferReadPointer = 0;
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, USR_FILE);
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
        if (!run_task(UPDI_task::READ_EEP, pagePtr, AVR_USERSIG_ADDRESS + dataPointer, pagesize)) {
            LOGLN("Failed!");
            return Protocol_ErrorCode::READ_USR_FAIL;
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
        prog_perc = 90 + (uint8_t)(((uint64_t)5 * dataPointer) / maxReadSize);
    }
    fw->usrSize = dataPointer;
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
    if (!run_task(UPDI_task::READ_FUSES, device.data.fuses)) {
        LOGLN("Failed!");
        return Protocol_ErrorCode::READ_FUSE_FAIL;
    }
    if (!storage->appendChunkToFile(filePath, device.data.fuses, AVR_NUM_FUSES, fw->on_ext_storage)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::SAVE_FAIL;
    } 
    fw->fuseSize = AVR_NUM_FUSES;
    LOGLN("OK!");

    // enforce setting lock bit
    snprintf(filePath, sizeof(filePath), "/%s/%s/%s", FIRMWARE_FOLDER, fw->fwName, LOCKBIT_FILE);
    device.data.fuses[AVR_NUM_FUSES-1] = 0x00;  // any value not 0xC5
    if (!storage->appendChunkToFile(filePath, &device.data.fuses[AVR_NUM_FUSES-1], 1, fw->on_ext_storage)){
        LOGLN("Failed!");
        return Protocol_ErrorCode::SAVE_FAIL;
    }

    LOGLN(" - Resetting target MCU...");
    run_task(UPDI_task::RESET);
    prog_perc = 100;
    LOG("\nTook (ms): "); 
    LOGLN(xTaskGetTickCount()-stamp);
    return Protocol_ErrorCode::NONE;
}