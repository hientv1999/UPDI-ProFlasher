#include "prog_protocols/NRF_SWD.hpp"

char* error_nrf_swd_text[] = {
  "No response",
  "Unlock failed",
  "Halt failed",
  "Get chip failed",
  "Wrong chip",
  "Erase chip failed",
  "Write flash failed",
  "Reading flash failed",
  "Verify flash failed",
  "Pagesize too big",
  "Corrupted file",
  "Saving failed",
  "OK",
};

static const Map part_map[] = {
  {0x52840, "nRF52840"},
  {0x52833, "nRF52833"},
  {0x52832, "nRF52832"},
  {0x52820, "nRF52820"},
  {0x52811, "nRF52811"},
  {0x52810, "nRF52810"},
  {0x52805, "nRF52805"},
};

static const Map package_map[] = {
  {0x2000, "QF"},
  {0x2004, "QI"},
  {0x2005, "CK"},
};

static const Map ram_map[] = {
  {16, "16 KB"},
  {32, "32 KB"},
  {64, "64 KB"},
  {128, "128 KB"},
  {256, "256 KB"},
};

static const Map flash_map[] = {
  {128, "128 KB"},
  {256, "256 KB"},
  {512, "512 KB"},
  {1024, "1 MB"},
  {2048, "2 MB"},
};



const char* NRF_SWD::map_lookup(const uint32_t val, const Map *map, const size_t map_size, const char *default_label){
  for (size_t i = 0; i < map_size; i++) {
    if (map[i].value == val) return map[i].label;
  }
  return default_label;
}

bool NRF_SWD::write_port(const bool APorDP, const uint8_t address, const uint32_t value){
  uint32_t temp = 0;
  if (APorDP) if (!swd.AP_Write(address, value)) return false;
    else if (!swd.DP_Write(address, value)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  return true;
}

bool NRF_SWD::read_port(const bool APorDP, const uint8_t address, uint32_t* p_value){
  *p_value = 0;
  if (APorDP) if (!swd.AP_Read(address, p_value)) return false;
    else if (!swd.DP_Read(address, p_value)) return false;
  if (!swd.DP_Read(DP_RDBUFF, p_value)) return false;
  if (!swd.DP_Read(DP_RDBUFF, p_value)) return false;
  return true;
}

bool NRF_SWD::port_selection(const bool new_port){
  return swd.DP_Write(DP_SELECT, new_port ? 0x01000000 : 0x00); //Select AP
}

bool NRF_SWD::is_unlocked(){
  uint32_t temp;
  if (!port_selection(1)) return false;
  if (!read_port(1, AP_NRF_APPROTECTSTATUS, &temp)) return false;
  if (!port_selection(0)) return false;
  return temp & 1;
}

bool NRF_SWD::read_register(const uint32_t address, uint32_t* p_value){
  *p_value = 0;
  if (!swd.AP_Write(AP_TAR, address)) return false;
  if (!swd.AP_Read(AP_DRW, p_value)) return false;
  if (!swd.DP_Read(DP_RDBUFF, p_value)) return false;
  if (!swd.DP_Read(DP_RDBUFF, p_value)) return false;
  return true;
}

bool NRF_SWD::write_register(const uint32_t address, const uint32_t value){
  uint32_t temp = 0;
  if (!swd.AP_Write(AP_TAR, address)) return false;
  if (!swd.AP_Write(AP_DRW, value)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  return true;
}

bool NRF_SWD::read_bank(const uint32_t address, uint8_t *buffer, const uint32_t size){
  uint32_t temp;
  if (!swd.AP_Write(AP_CSW, 0xa2000012)) return false;
  if (!swd.AP_Write(AP_TAR, address)) return false;
  if (!swd.AP_Read(AP_DRW, &temp)) return false;
  uint32_t curr_word = 0;
  for (uint32_t posi = 0; posi < size; posi += 4){
    if (!swd.AP_Read(AP_DRW, &curr_word)) return false;
    uint32_t i = posi / 4;
    buffer[i]     = (curr_word >> 24) & 0xFF;
    buffer[i + 1] = (curr_word >> 16) & 0xFF;
    buffer[i + 2] = (curr_word >> 8)  & 0xFF;
    buffer[i + 3] =  curr_word        & 0xFF;
  }
  if (!swd.AP_Write(AP_CSW, 0xa2000002)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  return true;
}

bool NRF_SWD::write_bank(const uint32_t address, const uint8_t *buffer, const uint32_t size){
  uint32_t temp = 0;
  if (!write_register(NRF_NVMC_CONFIG, 1)) return false; // NVIC Enable writing
  long timeout = millis();
  while (temp != 1){
    if (!read_register(NRF_NVMC_READY, &temp)) return false;
    if(millis() - timeout > 100) return false;
  }
  
  if (!swd.AP_Write(AP_CSW, 0xa2000012)) return false;
  if (!swd.AP_Write(AP_TAR, address)) return false;
  for (int posi = 0; posi < size; posi += 4){
    long end_micros = micros() + 400; //wait till writing of nRF memory is done without asking for ready state
    uint32_t i = posi / 4;
    if (!swd.AP_Write(AP_DRW, buffer[i] << 24 | buffer[i + 1] << 16 | buffer[i + 2] << 8 | buffer[i + 3])) return false;
    while (micros() < end_micros);
  }
  if (!swd.AP_Write(AP_CSW, 0xa2000002)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;

  temp = 0;
  if (!write_register(NRF_NVMC_CONFIG, 0)) return false; // NVIC Disable writing
  timeout = millis();
  while (temp != 1){
    if (!read_register(NRF_NVMC_READY, &temp)) return false;
    if (millis() - timeout > 100) return false;
  }
  return true;
}

bool NRF_SWD::run_task(NRF_SWD_task tasks, uint8_t *data, uint32_t address, uint32_t size){
  uint32_t temp = 0;
  TickType_t timeout = xTaskGetTickCount();
  switch (tasks){
    case NRF_SWD_task::INITIALIZE:
      temp = swd.init();
      if (!write_port(0, DP_ABORT, 0x1E)) return false; // Clear all errors
      if (!write_port(0, DP_CTRLSTAT, 0x50000000)) return false;
      if (temp != 0x2ba01477) return false;
      break;

    case NRF_SWD_task::HALT:
      if (!swd.AP_Write(AP_CSW, 0xa2000002)) return false;
      if (!swd.AP_Write(AP_TAR, 0xe000edf0)) return false;
      temp = 500;
      while (temp--) if (!swd.AP_Write(AP_DRW, 0xA05F0003)) return false;
      break;
    
    case NRF_SWD_task::GET_SIGNATURE:
      memset(&device, 0, sizeof(NRF_SWD_Profile)); // clear out any prior data
      if (!read_register(NRF_FICR_CODEPAGESIZE, &device.data.codepage_size)) return false;
      if (!read_register(NRF_FICR_CODESIZE, &device.data.codesize)) return false;
      device.data.flash_size = device.data.codepage_size * device.data.codesize;
      if (!read_register(NRF_FICR_DEVICEID(0), &device.data.device_id[0])) return false;
      if (!read_register(NRF_FICR_DEVICEID(1), &device.data.device_id[1])) return false;
      if (!read_register(NRF_FICR_DEVICEADDRTYPE, &device.data.deviceaddr_type)) return false;
      if (!read_register(NRF_FICR_DEVICEADDRESS(0), &device.data.deviceaddr[0])) return false;
      if (!read_register(NRF_FICR_DEVICEADDRESS(1), &device.data.deviceaddr[1])) return false;
      if (!read_register(NRF_FICR_INFO_PART, &device.data.info_part)) return false;
      strncpy(device.info->name,
              map_lookup(device.data.info_part, part_map, sizeof(part_map)/sizeof(part_map[0]), "Unknown nRF52"),
              sizeof(device.info->name));
      device.info->name[sizeof(device.info->name)-1] = '\0';
      if (!read_register(NRF_FICR_INFO_VARIANT, &device.data.info_variant)) return false;
      if (!read_register(NRF_FICR_INFO_PACKAGE, &device.data.info_package)) return false;
      if (!read_register(NRF_FICR_INFO_RAM, &device.data.info_ram)) return false;
      if (!read_register(NRF_FICR_INFO_FLASH, &device.data.info_flash)) return false;
      LOGF("Device ID0: 0x%08X\n", device.data.device_id[0]);
      LOGF("Device ID1: 0x%08X\n", device.data.device_id[1]);
      if (device.data.deviceaddr_type == 0) {
        LOGLN("Device Address Type: Public");
      } else {
        LOGLN("Device Address Type: Random");
      }
      LOGF("Device Address: %02X:%02X:%02X:%02X:%02X:%02X\n",
            (device.data.deviceaddr[1] >> 8) & 0xFF,
            device.data.deviceaddr[1] & 0xFF,
            (device.data.deviceaddr[0] >> 24) & 0xFF,
            (device.data.deviceaddr[0] >> 16) & 0xFF,
            (device.data.deviceaddr[0] >> 8) & 0xFF,
            device.data.deviceaddr[0] & 0xFF);
      LOGF("Detected device: %s\n", device.info->name);
      LOGF("Package variant: %s", map_lookup(device.data.info_package, package_map, sizeof(package_map)/sizeof(package_map[0]), "Unknown"));
      LOGF("%c%c\n",
          (device.data.info_variant >> 24) & 0xFF,
          (device.data.info_variant >> 16) & 0xFF);
      LOGF("Build code: %c%c0\n",
          (device.data.info_variant >> 8) & 0xFF,
          device.data.info_variant & 0xFF);
      LOGF("RAM size: %s\n", map_lookup(device.data.info_ram, ram_map, sizeof(ram_map)/sizeof(ram_map[0]), "Unknown"));
      LOGF("Flash size: %s\n", map_lookup(device.data.info_flash, flash_map, sizeof(flash_map)/sizeof(flash_map[0]), "Unknown"));
      if (!read_register(0x0000300C, &temp)) return false;
      device.data.sd_info_area = temp & 0xffff;
      for (uint8_t i=0; i<=12; i++){
        if (!read_register(NRF_UICR_NRFFW(i), &temp)) return false;
        LOGF("Device FW%d: 0x%08X\n", i, temp);
      }
      if (!read_register(NRF_UICR_APPROTECT, &device.data.ucir_lock)) return false;
      break;

    case NRF_SWD_task::CHIP_ERASE:
      if (!port_selection(1)) return false;
      if (!write_port(1, AP_NRF_ERASEALL, 1)) return false;
      delayMicroseconds(100);
      temp = 1;
      while (temp){
        if (!read_port(1, AP_NRF_ERASEALLSTATUS, &temp)) return false;
      }
      if (!write_port(1, AP_NRF_ERASEALL, 0)) return false;
      if (!port_selection(0)) return false;
      if (!run_task(NRF_SWD_task::RESET)) return false;
      if (!run_task(NRF_SWD_task::INITIALIZE)) return false;
      break;

    
    case NRF_SWD_task::ERASE_PAGE:
      // Enable erase
      write_register(NRF_NVMC_CONFIG, 2);
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 100) return false;
      }
      // Erase page
      if (!write_register(NRF_NVMC_ERASEPAGE, address)) return false;
      timeout = xTaskGetTickCount();
      temp = 0;
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 500) return false;
      }
      // Disable erase
      if (!write_register(NRF_NVMC_CONFIG, 0)) return false;
      timeout = xTaskGetTickCount();
      temp = 0;
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 100) return false;
      }
      break;

    case NRF_SWD_task::ERASE_FLASH:
      // Enable erase
      write_register(NRF_NVMC_CONFIG, 2);
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 100) return false;
      }
      // Erase page
      if (!write_register(NRF_NVMC_ERASEALL, address)) return false;
      timeout = xTaskGetTickCount();
      temp = 0;
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 1000) return false;
      }
      // Disable erase
      if (!write_register(NRF_NVMC_CONFIG, 0)) return false;
      timeout = xTaskGetTickCount();
      temp = 0;
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 100) return false;
      }
      break;

    case NRF_SWD_task::READ_FLASH:
      if (data == NULL) return false;
      if (size > device.data.codepage_size) return false;
      if (!read_bank(address, data, size)) return false;
      break;

    case NRF_SWD_task::WRITE_FLASH:
      if (data == NULL) return false;
      if (size > NRF_SWD_MAX_PAGE_SIZE) return false;
      if (!write_bank(address, data, size)) return false;
      break;

    case NRF_SWD_task::RESET:
      if (!port_selection(1)) return false;
      if (!write_port(1, AP_NRF_RESET, 1)) return false;
      vTaskDelay(pdMS_TO_TICKS(100));
      if (!write_port(1, AP_NRF_RESET, 0)) return false;
      if (!port_selection(0)) return false;
      break;

  }
  return true;
}

NRF_SWD_error NRF_SWD::program(const fw_detail* fw){
  // prepare variables
  memset(pageBuffer, 0, NRF_SWD_MAX_PAGE_SIZE);
  uint32_t dataPointer, pagesize, programmingSize;
  uint16_t bufferChunkSize;
  size_t bufferSize, bufferReadPointer;
  bool is_erased = false;
  LOGLN("------------------------------");
  LOG("Firmware ");
  LOGLN(fw->fwName);
  TickType_t stamp = xTaskGetTickCount();
  // check NRF SWD connection
  prog_text_idx = static_cast<uint8_t>(NRF_SWD_error::NO_RESPONSE);
  prog_perc = 0;
  LOG(" - Checking NRF SWD connection...");
  if (!run_task(NRF_SWD_task::INITIALIZE)){
    LOGLN("Failed!");
    return NRF_SWD_error::NO_RESPONSE;
  } 
  LOGLN("OK!");
  // ensure chip is unlocked
  prog_text_idx = static_cast<uint8_t>(NRF_SWD_error::UNLOCK_FAIL);
  prog_perc = 3;
  LOG(" - Checking lock status...");
  if (!is_unlocked()){
    LOG("Chip is locked, trying to erase...");
    // if (!run_task(NRF_SWD_task::CHIP_ERASE)){
    //   LOGLN("Failed!");
    //   return NRF_SWD_error::UNLOCK_FAIL;
    // }
    // is_erased = true;
    LOGLN("OK!");
  }
  // ensure chip is halted
  prog_text_idx = static_cast<uint8_t>(NRF_SWD_error::HALT_FAIL);
  prog_perc = 6;
  LOG(" - Halting the chip...");
  if (!run_task(NRF_SWD_task::HALT)){
    LOGLN("Failed!");
    return NRF_SWD_error::HALT_FAIL;
  }
  LOGLN("OK!");

  // check signature
  prog_text_idx = static_cast<uint8_t>(NRF_SWD_error::SIGNATURE_FAIL);
  prog_perc = 9;
  LOG(" - Reading signature...");
  if (!run_task(NRF_SWD_task::GET_SIGNATURE)){
    LOGLN("Failed!");
    return NRF_SWD_error::SIGNATURE_FAIL;
  }
  LOGLN("OK!");

  // check firmware with signature
  prog_text_idx = static_cast<uint8_t>(NRF_SWD_error::MISMATCHED_SIGNATURE);
  prog_perc = 12;
  LOG(" - Checking signature...");
  if (!chipNameMatches(fw->chipName, device.info->name) && !chipNameMatches(device.info->name, fw->chipName)){
    LOGLN("Failed!");
    LOGF("This chip is %s. The firmware is for %s\n", device.info->name, fw->chipName);
    return NRF_SWD_error::MISMATCHED_SIGNATURE;
  }
  LOGLN("OK!");

  if (device.data.codepage_size > BUFFER_SIZE) return NRF_SWD_error::PAGESIZE_TOO_BIG;
    
  // // chip erase
  // prog_perc = 15;
  // if (!is_erased){
  //     prog_text_idx = static_cast<uint8_t>(NRF_SWD_error::ERASE_FAIL);
  //     LOG(" - Erasing chip...");
  //     if (!run_task(NRF_SWD_task::CHIP_ERASE)){
  //         LOGLN("Failed!");
  //         return NRF_SWD_error::ERASE_FAIL;
  //     }
  //     LOGLN("OK!");
  // }

  LOGLN(" - Resetting target MCU...");
  run_task(NRF_SWD_task::RESET);
  prog_perc = 100;
  LOG("\nTook (ms): "); 
  LOGLN(xTaskGetTickCount()-stamp);
  return NRF_SWD_error::SUCCESS;
}

NRF_SWD_error NRF_SWD::dump(fw_detail* fw){
  return NRF_SWD_error::SUCCESS;
}