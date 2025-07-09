#include "UPDI.h"

DeviceIdentification g_updi_devices[] = {
    //	signature, short id, descriptive name, config
    {0x9123, "t202", "ATtiny202", AVR8X_TINY_2X},
    {0x9122, "t204", "ATtiny204", AVR8X_TINY_2X},
    {0x9121, "t212", "ATtiny212", AVR8X_TINY_2X},
    {0x9120, "t214", "ATtiny214", AVR8X_TINY_2X},
    {0x9223, "t402", "ATtiny402", AVR8X_TINY_4X},
    {0x9226, "t404", "ATtiny404", AVR8X_TINY_4X},
    {0x9225, "t406", "ATtiny406", AVR8X_TINY_4X},
    {0x9223, "t412", "ATtiny412", AVR8X_TINY_4X},
    {0x9222, "t414", "ATtiny414", AVR8X_TINY_4X},
    {0x9221, "t416", "ATtiny416", AVR8X_TINY_4X},
    {0x9220, "t417", "ATtiny417", AVR8X_TINY_4X},
    {0x9325, "t804", "ATtiny804", AVR8X_TINY_8X},
    {0x9324, "t806", "ATtiny806", AVR8X_TINY_8X},
    {0x9323, "t807", "ATtiny807", AVR8X_TINY_8X},
    {0x9322, "t814", "ATtiny814", AVR8X_TINY_8X},
    {0x9321, "t816", "ATtiny816", AVR8X_TINY_8X},
    {0x9320, "t817", "ATtiny817", AVR8X_TINY_8X},
    {0x9425, "t1604", "ATtiny1604", AVR8X_TINY_16X},
    {0x9424, "t1606", "ATtiny1606", AVR8X_TINY_16X},
    {0x9423, "t1607", "ATtiny1607", AVR8X_TINY_16X},
    {0x9422, "t1614", "ATtiny1614", AVR8X_TINY_16X},
    {0x9421, "t1616", "ATtiny1616", AVR8X_TINY_16X},
    {0x9420, "t1617", "ATtiny1617", AVR8X_TINY_16X},
    {0x9552, "m3208", "ATmega3208", AVR8X_MEGA_320},
    {0x9553, "m3209", "ATmega3209", AVR8X_MEGA_320},
    {0x9520, "t3214", "ATtiny3214", AVR8X_MEGA_321},
    {0x9521, "t3216", "ATtiny3216", AVR8X_MEGA_321},
    {0x9522, "t3217", "ATtiny3217", AVR8X_MEGA_321},
    {0x9650, "m4808", "ATmega4808", AVR8X_MEGA_480},
    {0x9651, "m4809", "ATmega4809", AVR8X_MEGA_480}};

DeviceConfiguration g_device_configs[] = {
    // flash address, flash size, flash page size, eeprom size, eeprom page size
    {0x8000, 2 * 1024, 64, 64, 32},    
    {0x8000, 4 * 1024, 64, 128, 32},
    {0x8000, 8 * 1024, 64, 128, 32},   
    {0x8000, 16 * 1024, 64, 256, 32},
    {0x4000, 32 * 1024, 128, 256, 64}, 
    {0x8000, 32 * 1024, 128, 256, 64},
    {0x4000, 48 * 1024, 128, 256, 64}};

bool chipNameMatches(const char *canonicalName, const char *fullName) {
    size_t lenCan = strlen(canonicalName);
    if (lenCan == 0) return false;
    // Scan fullName for a matching substring
    for (const char *p = fullName; *p; p++) {
        size_t i = 0;
        while (i < lenCan &&
               p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)canonicalName[i])) {
            i++;
        }
        if (i == lenCan) {
            return true;  // full match found
        }
    }
    return false;
}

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

bool UPDI::updi_write_data(const uint32_t address, uint8_t *data, const uint32_t len){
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

bool UPDI::updi_apply_reset(){
    if (!udpi_store_ctrl_stat(UPDI_ASI_RESET_REQ, UPDI_RESET_REQ_VALUE)) return false;
    return udpi_store_ctrl_stat(UPDI_ASI_RESET_REQ, 0x00);
}

bool UPDI::updi_unlock() {
    if (!updi_write_key(UPDI_KEY_64, (uint8_t *)UPDI_KEY_CHIPERASE)) return false;
    if (!(updi_load_ctrl_stat(UPDI_ASI_KEY_STATUS) & (1 << UPDI_ASI_KEY_STATUS_CHIPERASE))) return false;
    if (!updi_apply_reset()) return false;
    // check if we are unlocked now
    for (uint8_t i=0 ;i<1000; i++){
        vTaskDelay(pdMS_TO_TICKS(1));
        if (!is_locked()) return true;
    }
    return false;
}

bool UPDI::updi_init() {
    uart->setTimeout(10);
    // go very slow to double break
    uart->begin(min((uint32_t)max_baud, (uint32_t)2000), SERIAL_8E2);    // ensure BREAK character duration is longer than 24.6ms
    uint8_t data[2] = {UPDI_BREAK, UPDI_BREAK};
    if (!updi_serial_send(data, 2)) return false;
    // we can go a bit faster now
    uart->begin(min((uint32_t)max_baud, (uint32_t)225000), SERIAL_8E2);
    if (!udpi_store_ctrl_stat(UPDI_CS_CTRLB, 1 << UPDI_CTRLB_CCDETDIS_BIT)) return false;  // collision and contention detection disable
    if (!udpi_store_ctrl_stat(UPDI_CS_CTRLA, 1 << UPDI_CTRLA_IBDLY_BIT)) return false;     // inter-byte delay enable
    // we are on Autobahn now
    uint8_t config;
    if (max_baud > 450000) {
        config = 0x01; // set 16mhz for 0.3-0.9Mbps
    } else if (max_baud > 225000){
        config = 0x02; // set 16mhz for 0.15-0.45Mbps
    } else {
        config = 0x03; // set 16mhz for 0.075-0.225Mbps
    }
    if (!udpi_store_ctrl_stat(UPDI_ASI_CTRLA, config)) return false;
    uart->begin(max_baud, SERIAL_8E2); // reset baud to max
    g_updi.details.updi_rev = (updi_load_ctrl_stat(UPDI_CS_STATUSA) >> 4);
    return g_updi.details.updi_rev;
}

bool UPDI::updi_enter_NVMprogmode(){
    // Enter NVMProg key
    if (!updi_write_key(UPDI_KEY_64, (uint8_t *)UPDI_KEY_NVM)) return false;
    // check if the key is accepted
    if (!(updi_load_ctrl_stat(UPDI_ASI_KEY_STATUS) & (1 << UPDI_ASI_KEY_STATUS_NVMPROG))) return false;
    if (!updi_apply_reset()) return false;
    // check if we are in prog mode now
    for (uint8_t i=0 ;i<100; i++){
        vTaskDelay(pdMS_TO_TICKS(1));
        if (is_in_NVMprogmode()) return true;
    }
    return false;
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

bool UPDI::updi_run_tasks(UPDI_task tasks, uint8_t *data, uint32_t address, uint32_t size){
    switch (tasks){
        case UPDI_task::GET_SIGNATURE:
        {    
            memset(&g_updi, 0, sizeof(UPDIData)); // clear out any prior data
            uint8_t buf[2] = {UPDI_PHY_SYNC, UPDI_KEY | UPDI_KEY_SIB | UPDI_SIB_16BYTES};
            if (!updi_serial_send_receive(buf, 2, g_updi.details.family, 16)) return false;
            if (!updi_read_data(AVR_SIG_ADDRESS, g_updi.details.signature_bytes, 13)) return false;
            if (!updi_read_data(AVR_SIG_ADDRESS + 0x20, (uint8_t *)&(g_updi.details.temp_sense0), 6)) return false;
            if (!updi_read_data(AVR_SYSCFG_ADDRESS, &g_updi.details.dev_rev, 1)) return false;
            // our data lookup uses the 16 bit value of the chip type (ignoring the leading 0x1E)
            uint16_t signature = ((g_updi.details.signature_bytes[1] << 8) + g_updi.details.signature_bytes[2]);
            uint8_t max_LUT = sizeof(g_updi_devices) / sizeof(DeviceIdentification);
            uint8_t device_idx;
            for (device_idx = 0; device_idx < max_LUT; device_idx++) {
                if (g_updi_devices[device_idx].signature == signature) {
                    g_updi.device = &g_updi_devices[device_idx];
                    g_updi.config = &g_device_configs[g_updi.device->config];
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
        {
            if (data == NULL) return false;
            if (size > g_updi.config->flash_pagesize) return false;
            uint8_t err_count = 0;
            while (!updi_read_data(address, data, size)){
                err_count ++;
                if (err_count > 4) return false;
            }
        }
            break;

        case UPDI_task::WRITE_HEX:
            if (data == NULL) return false;
            if (size > AVR_PAGESIZE_MAX) return false;
            if (!updi_write_nvm(address, data, size, true)) return false;
            break;

        case UPDI_task::READ_EEP:
        {
            if (data == NULL) return false;
            if (size > g_updi.config->eeprom_pagesize) return false;
            uint8_t err_count = 0;
            while (!updi_read_data(address, data, size)){
                err_count ++;
                if (err_count > 4) return false;
            }
        }
            break;

        case UPDI_task::WRITE_EEP:
            if (data == NULL) return false;
            if (size > AVR_PAGESIZE_MAX) return false;
            if (!updi_write_nvm(address, data, size, false)) return false;
            break;

        case UPDI_task::READ_FUSES:
            for (uint8_t i = 0; i < size; i++) {
                data[i] = updi_load_byte(AVR_FUSE_BASE + i);
            }
            break;

        case UPDI_task::WRITE_FUSES:
            // Only write fuses whose value needs to be changed
            // Especially important for lockbits, as writing any value
            // to lockbits (including 'valid key' 0xC5) seems to lock the device
            for (uint8_t i = 0; i < size; i++) {
                if (data[i] != g_updi.fuses[i]) {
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

        default:
            return false;
            break;

    }
    return true;
}

UPDI_error UPDI::program(const fw_detail* fw){
    // prepare variables
    uint32_t updiDataPointer, pagesize, programmingSize;
    uint16_t bufferChunkSize;
    size_t bufferSize, bufferReadPointer;
    bool is_erased = false;
    LOGLN("------------------------------");
    LOG("Firmware ");
    LOGLN(fw->fwName);
    // check UPDI connection
    prog_text_idx = static_cast<uint8_t>(UPDI_error::NO_RESPONSE);
    prog_perc = 0;
    LOG(" - Checking UPDI connection...");
    TickType_t stamp = xTaskGetTickCount();
    // initialize UPDI
    if (!updi_init()){
        LOGLN("Failed!");
        return UPDI_error::NO_RESPONSE;
    }
    LOGLN("OK!");
    // ensure chip is unlock
    prog_text_idx = static_cast<uint8_t>(UPDI_error::UNLOCK_FAIL);
    prog_perc = 3;
    LOG(" - Checking lock status...");
    if (is_locked()){
        LOG("Chip is locked, trying to erase...");
        if (!updi_unlock()){
            LOGLN("Failed!");
            return UPDI_error::UNLOCK_FAIL;
        }
        is_erased = true;
        LOGLN("OK!");
    }
    // ensure chip is in NVM progmode
    prog_text_idx = static_cast<uint8_t>(UPDI_error::ENTER_PROG_FAIL);
    prog_perc = 6;
    LOG(" - Checking NVM Prog mode...");
    if (!is_in_NVMprogmode()){
        LOG("Chip is not in NVM Prog Mode, trying to enter...");
        if (!updi_enter_NVMprogmode()){
            LOGLN("Failed!");
            return UPDI_error::ENTER_PROG_FAIL;        
        }
    }
    LOGLN("OK!");

    // check signature
    prog_text_idx = static_cast<uint8_t>(UPDI_error::SIGNATURE_FAIL);
    prog_perc = 9;
    LOG(" - Reading signature...");
    if (!updi_run_tasks(UPDI_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return UPDI_error::SIGNATURE_FAIL;
    }
    LOGLN("OK!");
    
    // check firmware with signature
    prog_text_idx = static_cast<uint8_t>(UPDI_error::MISMATCHED_SIGNATURE);
    prog_perc = 12;
    LOG(" - Checking signature...");
    if (!chipNameMatches(fw->chipName, g_updi.device->longname) && !chipNameMatches(g_updi.device->longname, fw->chipName)){
      LOGLN("Failed!");
      LOGF("This chip is %s. The firmware is for %s\n", g_updi.device->longname, fw->chipName);
      return UPDI_error::MISMATCHED_SIGNATURE;
    }
    LOGLN("OK!");
    
    if (g_updi.config->flash_pagesize > UPDI_BUFFER_SIZE || g_updi.config->eeprom_pagesize > UPDI_BUFFER_SIZE) return UPDI_error::PAGESIZE_TOO_BIG;
    
    // chip erase
    prog_perc = 15;
    if (!is_erased){
        prog_text_idx = static_cast<uint8_t>(UPDI_error::ERASE_FAIL);
        LOG(" - Erasing chip...");
        if (!updi_run_tasks(UPDI_task::CHIP_ERASE)){
            LOGLN("Failed!");
            return UPDI_error::ERASE_FAIL;
        }
        LOGLN("OK!");
    }
    
    
    if (fw->hexSize > 0){
        // write hex
        LOG(" - Writing hex to chip...");
        prog_text_idx = static_cast<uint8_t>(UPDI_error::WRITE_HEX_FAIL);
        prog_perc = 20;
        pagesize = g_updi.config->flash_pagesize;
        bufferChunkSize = (UPDI_BUFFER_SIZE / pagesize) * pagesize;
        programmingSize = min(g_updi.config->flash_size, (uint32_t)fw->hexSize);
        updiDataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        
        while (updiDataPointer < programmingSize) {
            uint32_t chunkSize = min(pagesize, programmingSize - updiDataPointer);
            if (bufferReadPointer + chunkSize > bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(HEX_FILE)).c_str(), updiDataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return UPDI_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint8_t* pagePtr = updiBuffer + bufferReadPointer;
            for (size_t i = 0; i < chunkSize; i++) {
                if (pagePtr[i] != 0xFF){
                    // this is not a blank page, so you can write it
                    if (!updi_run_tasks(UPDI_task::WRITE_HEX, pagePtr, g_updi.config->flash_start + updiDataPointer, pagesize)){
                        LOGLN("Failed!");
                        return UPDI_error::WRITE_HEX_FAIL;
                    }  
                    break;
                }
            }
            updiDataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 20 + (uint8_t)(((uint64_t)30 * updiDataPointer) / programmingSize);
        }
        LOGLN("OK!");

        // verify hex
        LOG(" - Verifying hex...");
        prog_perc = 50;
        updiDataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        while (updiDataPointer < programmingSize) {
            if (bufferReadPointer == bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(HEX_FILE)).c_str(), updiDataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return UPDI_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
            prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_HEX_FAIL);
            if (!updi_run_tasks(UPDI_task::READ_HEX, pageBuffer, g_updi.config->flash_start + updiDataPointer, chunkSize)){
                LOGLN("Failed!");
                return UPDI_error::READ_HEX_FAIL;
            }  
            prog_text_idx = static_cast<uint8_t>(UPDI_error::VERIFY_HEX_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (updiBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return UPDI_error::VERIFY_HEX_FAIL;
                }  
            }
            updiDataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 50 + (uint8_t)(((uint64_t)30 * updiDataPointer) / programmingSize);
        }
        LOGLN("OK!");
    }
    
    if (fw->eepSize > 0){
        // Write eeprom
        LOG(" - Writing eeprom to chip...");
        prog_text_idx = static_cast<uint8_t>(UPDI_error::WRITE_EEP_FAIL);
        prog_perc = 80;
        pagesize = g_updi.config->eeprom_pagesize;
        bufferChunkSize = (UPDI_BUFFER_SIZE / pagesize) * pagesize;
        programmingSize = min(g_updi.config->eeprom_size, (uint32_t)fw->eepSize);
        updiDataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        while (updiDataPointer < programmingSize) {
            uint32_t chunkSize = min(pagesize, programmingSize - updiDataPointer);
            if (bufferReadPointer + chunkSize > bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(EEP_FILE)).c_str(), updiDataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return UPDI_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint8_t* pagePtr = updiBuffer + bufferReadPointer;
            for (size_t i = 0; i < chunkSize; i++) {
                if (pagePtr[i] != 0xFF){
                    // this is not a blank page, so you can write it
                    if (!updi_run_tasks(UPDI_task::WRITE_EEP, pagePtr, AVR_EEPROM_ADDR + updiDataPointer, chunkSize)){
                        LOGLN("Failed!");
                        return UPDI_error::WRITE_EEP_FAIL;
                    }  
                    break;
                }
            }
            updiDataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 80 + (uint8_t)(((uint64_t)4 * updiDataPointer) / programmingSize);
        }
        LOGLN("OK!");
        
        // Verify EEPROM
        LOG(" - Verifying eeprom...");
        prog_perc = 84;
        updiDataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        while (updiDataPointer < programmingSize) {
            if (bufferReadPointer == bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(EEP_FILE)).c_str(), updiDataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return UPDI_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
            prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_EEP_FAIL);
            if (!updi_run_tasks(UPDI_task::READ_EEP, pageBuffer, AVR_EEPROM_ADDR + updiDataPointer, chunkSize)){
                LOGLN("Failed!");
                return UPDI_error::READ_EEP_FAIL;
            }  
            prog_text_idx = static_cast<uint8_t>(UPDI_error::VERIFY_EEP_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (updiBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return UPDI_error::VERIFY_EEP_FAIL;
                }  
            }
            updiDataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 84 + (uint8_t)(((uint64_t)4 * updiDataPointer) / programmingSize);
        }
        LOGLN("OK!");
    }

     if (fw->usrSize > 0){
        // Write userrow
        LOG(" - Writing userrow to chip...");
        prog_text_idx = static_cast<uint8_t>(UPDI_error::WRITE_USR_FAIL);
        prog_perc = 88;
        pagesize = g_updi.config->eeprom_pagesize;
        bufferChunkSize = (UPDI_BUFFER_SIZE / pagesize) * pagesize;
        programmingSize = min(g_updi.config->eeprom_pagesize, (uint32_t)fw->usrSize);       // userrow size = 1 EEPROM page
        updiDataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        
        while (updiDataPointer < programmingSize) {
            uint32_t chunkSize = min(pagesize, programmingSize - updiDataPointer);
            if (bufferReadPointer + chunkSize > bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(USR_FILE)).c_str(), updiDataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return UPDI_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint8_t* pagePtr = updiBuffer + bufferReadPointer;
            for (size_t i = 0; i < chunkSize; i++) {
                if (pagePtr[i] != 0xFF){
                    // this is not a blank page, so you can write it
                    if (!updi_run_tasks(UPDI_task::WRITE_EEP, pagePtr, AVR_USERSIG_ADDRESS + updiDataPointer, chunkSize)){
                        LOGLN("Failed!");
                        return UPDI_error::WRITE_USR_FAIL;
                    }  
                    break;
                }
            }
            updiDataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 88 + (uint8_t)(((uint64_t)2 * updiDataPointer) / programmingSize);
        }
        LOGLN("OK!");
        
        // Verify userrow
        LOG(" - Verifying userrow...");
        prog_perc = 90;
        updiDataPointer = 0;
        bufferSize = 0;
        bufferReadPointer = 0;
        while (updiDataPointer < programmingSize) {
            if (bufferReadPointer == bufferSize){
                if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(USR_FILE)).c_str(), updiDataPointer, bufferChunkSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
                    LOGLN("Failed!");
                    return UPDI_error::CORRUPTED_FILE;
                }  
                bufferReadPointer = 0;
            }
            uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
            prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_USR_FAIL);
            if (!updi_run_tasks(UPDI_task::READ_EEP, pageBuffer, AVR_USERSIG_ADDRESS + updiDataPointer, chunkSize)){
                LOGLN("Failed!");
                return UPDI_error::READ_USR_FAIL;
            }  
            prog_text_idx = static_cast<uint8_t>(UPDI_error::VERIFY_USR_FAIL);
            for (size_t i = 0; i < chunkSize; i++) {
                if (updiBuffer[i + bufferReadPointer] != pageBuffer[i]){
                    LOGLN("Failed!");
                    return UPDI_error::VERIFY_USR_FAIL;
                }  
            }
            updiDataPointer += chunkSize;
            bufferReadPointer += chunkSize;
            prog_perc = 90 + (uint8_t)(((uint64_t)2 * updiDataPointer) / programmingSize);
        }
        LOGLN("OK!");
    }

    if (fw->fuseSize > 0 && fw->fuseSize <= AVR_NUM_FUSES || fw->lockSize > 0){
        // read fuse
        LOG(" - Reading fuses...");
        prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_FUSE_FAIL);
        prog_perc = 92;
        if (!updi_run_tasks(UPDI_task::READ_FUSES, g_updi.fuses, 0, AVR_NUM_FUSES)){
            LOGLN("Failed!");
            return UPDI_error::READ_FUSE_FAIL;
        }
        LOG("\t");
        for (uint8_t i=0; i<AVR_NUM_FUSES; i++) {
            LOGHEX(g_updi.fuses[i]);
            if (i < AVR_NUM_FUSES-1){
                LOG(", ");
            } else {
                LOG("\t");
            }
        }
        LOGLN("OK!");

        // write fuse
        LOG(" - Writing fuses...");
        prog_text_idx = static_cast<uint8_t>(UPDI_error::WRITE_FUSE_FAIL);
        prog_perc = 95;
        memcpy(updiBuffer, g_updi.fuses, AVR_NUM_FUSES);
        if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(FUSE_FILE)).c_str(), 0, fw->fuseSize, updiBuffer, &bufferSize, fw->on_ext_storage)){
            LOGLN("Failed!");
            return UPDI_error::CORRUPTED_FILE;
        }  
        if (fw->lockSize > 0){
            if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(LOCKBIT_FILE)).c_str(), 0, fw->lockSize, updiBuffer+AVR_NUM_FUSES-1, &bufferSize, fw->on_ext_storage)){
                LOGLN("Failed!");
                return UPDI_error::CORRUPTED_FILE;
            }  
        }
        LOG("\t");
        for (uint8_t i=0; i<AVR_NUM_FUSES; i++) {
            LOGHEX(updiBuffer[i]);
            if (i < AVR_NUM_FUSES-1){
                LOG(", ");
            } else {
                LOG("\t");
            }
        }
        if (!updi_run_tasks(UPDI_task::WRITE_FUSES, updiBuffer, 0, AVR_NUM_FUSES)){
            LOGLN("Failed!");
            return UPDI_error::WRITE_FUSE_FAIL;
        }
        LOGLN("OK!");

        //verify fuses
        LOG(" - Verifying fuses...");
        prog_text_idx = static_cast<uint8_t>(UPDI_error::VERIFY_FUSE_FAIL);
        prog_perc = 98;
        if (!updi_run_tasks(UPDI_task::READ_FUSES, g_updi.fuses, 0, AVR_NUM_FUSES)){
            LOGLN("Failed!");
            return UPDI_error::READ_FUSE_FAIL;
        }
        if (memcmp(updiBuffer, g_updi.fuses, AVR_NUM_FUSES) != 0){
            LOGLN("Failed!");
            return UPDI_error::VERIFY_FUSE_FAIL;
        }
        LOGLN("OK!");
    }    
    prog_perc = 100;
    LOG("\nTook (ms): "); 
    LOGLN(xTaskGetTickCount()-stamp);
    updi_apply_reset();
    return UPDI_error::SUCCESS;
}

UPDI_error UPDI::dump(fw_detail* fw){
    // prepare variables
    uint32_t updiDataPointer, pagesize, maxReadSize;
    uint16_t bufferChunkSize;
    size_t bufferReadPointer;
    LOGLN("------------------------------");
    LOGLN("Dumping firmware");
    // check UPDI connection
    prog_text_idx = static_cast<uint8_t>(UPDI_error::NO_RESPONSE);
    prog_perc = 0;
    LOG(" - Checking UPDI connection...");
    TickType_t stamp = xTaskGetTickCount();
    // initialize UPDI
    if (!updi_init()){
        LOGLN("Failed!");
        return UPDI_error::NO_RESPONSE;
    }
    LOGLN("OK!");

     // ensure chip is unlock
    prog_text_idx = static_cast<uint8_t>(UPDI_error::UNLOCK_FAIL);
    prog_perc = 3;
    LOG(" - Checking lock status...");
    if (is_locked()) return UPDI_error::UNLOCK_FAIL;
    LOGLN("OK!");

    // ensure chip is in NVM progmode
    prog_text_idx = static_cast<uint8_t>(UPDI_error::ENTER_PROG_FAIL);
    prog_perc = 6;
    LOG(" - Checking NVM Prog mode...");
    if (!is_in_NVMprogmode()){
        LOG("Chip is not in NVM Prog Mode, trying to enter...");
        if (!updi_enter_NVMprogmode()){
            LOGLN("Failed!");
            return UPDI_error::ENTER_PROG_FAIL;        
        }
    }
    LOGLN("OK!");

    // get signature
    prog_text_idx = static_cast<uint8_t>(UPDI_error::SIGNATURE_FAIL);
    prog_perc = 9;
    LOG(" - Reading signature...");
    if (!updi_run_tasks(UPDI_task::GET_SIGNATURE)){
        LOGLN("Failed!");
        return UPDI_error::SIGNATURE_FAIL;
    }
    strcpy(fw->chipName, g_updi.device->longname);
    if (!storage->writeChunkFirmwareFile(fw->fwName, CHIP_FILE, reinterpret_cast<uint8_t*>(fw->chipName), strlen(fw->chipName), fw->on_ext_storage)) return UPDI_error::SAVE_FAIL;
    LOGLN("OK!");
    
    // read hex
    LOG(" - Reading hex...");
    prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_HEX_FAIL);
    prog_perc = 20;
    pagesize = g_updi.config->flash_pagesize;
    maxReadSize = g_updi.config->flash_size;
    bufferChunkSize = (UPDI_BUFFER_SIZE / pagesize) * pagesize;
    updiDataPointer = 0;
    bufferReadPointer = 0;
    while (updiDataPointer <maxReadSize) {
        // Stop if buffer full → flush to file
        if ((bufferReadPointer + pagesize) > bufferChunkSize) {
            if (!storage->writeChunkFirmwareFile(fw->fwName, HEX_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return UPDI_error::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into updiBuffer
        uint8_t* pagePtr = updiBuffer + bufferReadPointer;
        if (!updi_run_tasks(UPDI_task::READ_HEX, pagePtr, g_updi.config->flash_start + updiDataPointer, pagesize)) {
            LOGLN("Failed!");
            return UPDI_error::READ_HEX_FAIL;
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
        updiDataPointer += pagesize;
        prog_perc = 20 + (uint8_t)(((uint64_t)40 * updiDataPointer) / maxReadSize);
    }
    fw->hexSize = updiDataPointer;
    if (bufferReadPointer > 0) {
        if (!storage->writeChunkFirmwareFile(fw->fwName, HEX_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)){
            LOGLN("Failed!");
            return UPDI_error::SAVE_FAIL;
        } 
    }
    LOGLN("OK!");

    // read eep
    LOG(" - Reading eep...");
    prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_EEP_FAIL);
    prog_perc = 60;
    pagesize = g_updi.config->eeprom_pagesize;
    maxReadSize = g_updi.config->eeprom_size;
    bufferChunkSize = (UPDI_BUFFER_SIZE / pagesize) * pagesize;
    updiDataPointer = 0;
    bufferReadPointer = 0;
    while (updiDataPointer < maxReadSize) {
        // Stop if buffer full → flush to file
        if ((bufferReadPointer + pagesize) > bufferChunkSize) {
            if (!storage->writeChunkFirmwareFile(fw->fwName, EEP_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return UPDI_error::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into updiBuffer
        uint8_t* pagePtr = updiBuffer + bufferReadPointer;
        if (!updi_run_tasks(UPDI_task::READ_EEP, pagePtr, AVR_EEPROM_ADDR + updiDataPointer, pagesize)) {
            LOGLN("Failed!");
            return UPDI_error::READ_EEP_FAIL;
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
        updiDataPointer += pagesize;
        prog_perc = 60 + (uint8_t)(((uint64_t)30 * updiDataPointer) / maxReadSize);
    }
    fw->eepSize = updiDataPointer;
    if (bufferReadPointer > 0) {
        if (!storage->writeChunkFirmwareFile(fw->fwName, EEP_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)){
            LOGLN("Failed!");
            return UPDI_error::SAVE_FAIL;
        } 
    }
    LOGLN("OK!");

    // read userrow
    LOG(" - Reading userrow...");
    prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_USR_FAIL);
    prog_perc = 90;
    pagesize = g_updi.config->eeprom_pagesize;
    maxReadSize = g_updi.config->eeprom_pagesize;
    bufferChunkSize = (UPDI_BUFFER_SIZE / pagesize) * pagesize;
    updiDataPointer = 0;
    bufferReadPointer = 0;
    while (updiDataPointer < maxReadSize) {
        // Stop if buffer full → flush to file
        if ((bufferReadPointer + pagesize) > bufferChunkSize) {
            if (!storage->writeChunkFirmwareFile(fw->fwName, USR_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)) {
                LOGLN("Failed!");
                return UPDI_error::SAVE_FAIL;
            }
            bufferReadPointer = 0;
        }
        // Read one page from flash into updiBuffer
        uint8_t* pagePtr = updiBuffer + bufferReadPointer;
        if (!updi_run_tasks(UPDI_task::READ_EEP, pagePtr, AVR_USERSIG_ADDRESS + updiDataPointer, pagesize)) {
            LOGLN("Failed!");
            return UPDI_error::READ_USR_FAIL;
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
        updiDataPointer += pagesize;
        prog_perc = 90 + (uint8_t)(((uint64_t)5 * updiDataPointer) / maxReadSize);
    }
    fw->usrSize = updiDataPointer;
    if (bufferReadPointer > 0) {
        if (!storage->writeChunkFirmwareFile(fw->fwName, USR_FILE, updiBuffer, bufferReadPointer, fw->on_ext_storage)){
            LOGLN("Failed!");
            return UPDI_error::SAVE_FAIL;
        } 
    }
    LOGLN("OK!");

    // read fuse
    LOG(" - Reading fuse...");
    prog_text_idx = static_cast<uint8_t>(UPDI_error::READ_FUSE_FAIL);
    prog_perc = 90;
    // Read fuses
    if (!updi_run_tasks(UPDI_task::READ_FUSES, g_updi.fuses, 0, AVR_NUM_FUSES)) {
        LOGLN("Failed!");
        return UPDI_error::READ_FUSE_FAIL;
    }
    if (!storage->writeChunkFirmwareFile(fw->fwName, FUSE_FILE, g_updi.fuses, AVR_NUM_FUSES, fw->on_ext_storage)){
        LOGLN("Failed!");
        return UPDI_error::SAVE_FAIL;
    } 
    fw->fuseSize = updiDataPointer;
    LOGLN("OK!");

    updi_apply_reset();
    return UPDI_error::SUCCESS;
}