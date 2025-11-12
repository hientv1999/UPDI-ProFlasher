#include "prog_protocols/NRF_SWD.hpp"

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



const char* NRF_SWD::map_lookup(const uint32_t val, const Map *map, const size_t map_size){
  for (size_t i = 0; i < map_size; i++) {
    if (map[i].value == val) return map[i].label;
  }
  return "Unknown";
}

bool NRF_SWD::write_port(const bool APorDP, const uint8_t address, const uint32_t value){
  uint32_t temp = 0;
  if (APorDP) swd.AP_Write(address, value);
    else swd.DP_Write(address, value);
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  return true;
}

bool NRF_SWD::read_port(const bool APorDP, const uint8_t address, uint32_t* p_value){
  *p_value = 0;
  if (APorDP) swd.AP_Read(address, p_value);
    else swd.DP_Read(address, p_value);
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
  swd.AP_Write(AP_TAR, address);
  swd.AP_Read(AP_DRW, p_value);
  if (!swd.DP_Read(DP_RDBUFF, p_value)) return false;
  if (!swd.DP_Read(DP_RDBUFF, p_value)) return false;
  return true;
}

bool NRF_SWD::write_register(const uint32_t address, const uint32_t value){
  uint32_t temp = 0;
  swd.AP_Write(AP_TAR, address);
  swd.AP_Write(AP_DRW, value);
  if (!swd.DP_Read(DP_RDBUFF, &temp)) return false;
  return true;
}

bool NRF_SWD::read_bank(const uint32_t address, uint32_t *buffer, const uint32_t size){
  uint32_t temp;
  swd.AP_Write(AP_CSW, 0xa2000012);
  swd.AP_Write(AP_TAR, address);
  swd.AP_Read(AP_DRW, &temp);
  uint32_t curr_word = 0;
  for (uint32_t posi = 0; posi < size; posi += 4){
    swd.AP_Read(AP_DRW, &curr_word);
    buffer[posi / 4] = curr_word;
  }
  swd.AP_Write(AP_CSW, 0xa2000002);
  swd.DP_Read(DP_RDBUFF, &temp);
  swd.DP_Read(DP_RDBUFF, &temp);
  return true;
}

bool NRF_SWD::write_bank(const uint32_t address, const uint32_t *buffer, const uint32_t size){
  uint32_t temp = 0;
  swd.AP_Write(AP_CSW, 0xa2000012);
  swd.AP_Write(AP_TAR, address);
  for (int posi = 0; posi < size; posi += 4){
    swd.AP_Write(AP_DRW, buffer[posi / 4]);
    delayMicroseconds(41); // small delay to ensure data is written
  }
  swd.AP_Write(AP_CSW, 0xa2000002);
  swd.DP_Read(DP_RDBUFF, &temp);
  swd.DP_Read(DP_RDBUFF, &temp);
  return true;
}

bool NRF_SWD::run_task(NRF_SWD_task tasks, uint8_t *data, uint32_t address, uint32_t size){
  uint32_t temp = 0;
  TickType_t timeout = xTaskGetTickCount();
  switch (tasks){
    case NRF_SWD_task::INITIALIZE:
      if (!swd.init(&temp)) return false;
      // abort all operations
      if (!write_port(0, DP_ABORT, 0x1E)) return false; // Clear all errors
      if (!write_port(0, DP_CTRLSTAT, 0x50000000)) return false;
      return (temp == 0x2ba01477);
      break;

    case NRF_SWD_task::HALT:
      if (!swd.AP_Write(AP_CSW, 0xa2000002)) return false;
      if (!swd.AP_Write(AP_TAR, 0xe000edf0)) return false;
      temp = 50;
      while (temp--){
        if (!swd.AP_Write(AP_DRW, 0xA05F0003)) return false;
      } 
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
      strcpy(device.info.name, map_lookup(device.data.info_part, part_map, sizeof(part_map)/sizeof(part_map[0])));
      if (!read_register(NRF_FICR_INFO_VARIANT, &device.data.info_variant)) return false;
      if (!read_register(NRF_FICR_INFO_PACKAGE, &device.data.info_package)) return false;
      if (!read_register(NRF_FICR_INFO_RAM, &device.data.info_ram)) return false;
      if (!read_register(NRF_FICR_INFO_FLASH, &device.data.info_flash)) return false;
      // LOGF("Device ID0: 0x%08X\n", device.data.device_id[0]);
      // LOGF("Device ID1: 0x%08X\n", device.data.device_id[1]);
      // LOGF("Device Address Type: %s\n", (device.data.deviceaddr_type == 0) ? "Public" : "Random");
      // LOGF("MAC Base Address: %02X:%02X:%02X:%02X:%02X:%02X\n",
      //       (device.data.deviceaddr[1] >> 8) & 0xFF,
      //       device.data.deviceaddr[1] & 0xFF,
      //       (device.data.deviceaddr[0] >> 24) & 0xFF,
      //       (device.data.deviceaddr[0] >> 16) & 0xFF,
      //       (device.data.deviceaddr[0] >> 8) & 0xFF,
      //       device.data.deviceaddr[0] & 0xFF);
      // LOGF("Detected device: %s\n", device.info.name);
      // LOGF("Package variant: %s%c%c\n", map_lookup(device.data.info_package, package_map, sizeof(package_map)/sizeof(package_map[0])),
      //      (device.data.info_variant >> 24) & 0xFF, (device.data.info_variant >> 16) & 0xFF);
      // LOGF("Build code: %c%c0\n", (device.data.info_variant >> 8) & 0xFF, device.data.info_variant & 0xFF);
      // LOGF("RAM size: %s\n", map_lookup(device.data.info_ram, ram_map, sizeof(ram_map)/sizeof(ram_map[0])));
      // LOGF("Flash size: %s\n", map_lookup(device.data.info_flash, flash_map, sizeof(flash_map)/sizeof(flash_map[0])));
      break;

    case NRF_SWD_task::CHIP_ERASE:
      if (!port_selection(1)) return false;
      if (!write_port(1, AP_NRF_ERASEALL, 1)) return false;
      vTaskDelay(pdMS_TO_TICKS(1));
      temp = 1;
      while (temp){
        if (!read_port(1, AP_NRF_ERASEALLSTATUS, &temp)) return false;
      }
      if (!write_port(1, AP_NRF_ERASEALL, 0)) return false;
      if (!port_selection(0)) return false;
      if (!run_task(NRF_SWD_task::RESET)) return false;
      if (!run_task(NRF_SWD_task::INITIALIZE)) return false;
      break;

    case NRF_SWD_task::SET_READ_MODE:
      if (!write_register(NRF_NVMC_CONFIG, 0)) return false; // NVIC Disable writing
      timeout = xTaskGetTickCount();
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 100) return false;
      }
      break;

    case NRF_SWD_task::SET_WRITE_MODE:
      if (!write_register(NRF_NVMC_CONFIG, 1)) return false; // NVIC Enable writing
      timeout = xTaskGetTickCount();
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 100) return false;
      }
      break;

    case NRF_SWD_task::SET_ERASE_MODE:
      if (!write_register(NRF_NVMC_CONFIG, 2)) return false; // NVIC Enable writing
      timeout = xTaskGetTickCount();
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > 100) return false;
      }
      break;
    
    case NRF_SWD_task::ERASE_PAGE:
      // Erase page
      if (!write_register(NRF_NVMC_ERASEPAGE, address)) return false;
      timeout = xTaskGetTickCount();
      temp = 0;
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > pdMS_TO_TICKS(85)) return false;
      }
      break;

    case NRF_SWD_task::ERASE_FLASH:
      // Erase page
      if (!write_register(NRF_NVMC_ERASEALL, address)) return false;
      timeout = xTaskGetTickCount();
      temp = 0;
      while (temp != 1){
        if (!read_register(NRF_NVMC_READY, &temp)) return false;
        if(xTaskGetTickCount() - timeout > pdMS_TO_TICKS(169)) return false;
      }
      break;

    case NRF_SWD_task::READ_FLASH:
      if (data == NULL) return false;
      if (size > device.data.codepage_size) return false;
      if (!read_bank(address, (uint32_t*)data, size)) return false;
      // print first 4 bytes for debug
      break;

    case NRF_SWD_task::WRITE_FLASH:
      if (data == NULL) return false;
      if (size > NRF_SWD_MAX_PAGE_SIZE) return false;
      if (!write_bank(address, (uint32_t*)data, size)) return false;
      break;

    case NRF_SWD_task::READ_UICR:
    {
      if (data == NULL) return false;
      Device_NRF_SWD_UCIR* uicr_data = reinterpret_cast<Device_NRF_SWD_UCIR*>(data);
      for (uint8_t i=0; i < 13; i++){
        if (!read_register(NRF_UICR_NRFFW(i), &uicr_data->nrffw[i])) return false;
        // LOGF("UICR NRFFW[%d]: 0x%08X\n", i, uicr_data->nrffw[i]);
      }
      for (uint8_t i=0; i < 12; i++){
        if (!read_register(NRF_UICR_NRFHW(i), &uicr_data->nrfhw[i])) return false;
        // LOGF("UICR NRFHW[%d]: 0x%08X\n", i, uicr_data->nrfhw[i]);
      }
      for (uint8_t i=0; i < 32; i++){
        if (!read_register(NRF_UICR_CUSTOMER(i), &uicr_data->customer[i])) return false;
        // LOGF("UICR CUSTOMER[%d]: 0x%08X\n", i, uicr_data->customer[i]);
      }
      for (uint8_t i=0; i < 2; i++){
        if (!read_register(NRF_UICR_PSELRESET(i), &uicr_data->pselreset[i])) return false;
        // LOGF("UICR PSELRESET[%d]: 0x%08X\n", i, uicr_data->pselreset[i]);
      }
      if (!read_register(NRF_UICR_APPROTECT, &uicr_data->approtect)) return false;
      if (!read_register(NRF_UICR_NFCPINS, &uicr_data->nfcpins)) return false;
      if (!read_register(NRF_UICR_DEBUGCTRL, &uicr_data->debugctrl)) return false;
      if (!read_register(NRF_UICR_REGOUT0, &uicr_data->regout0)) return false;
      // LOGF("UICR APPROTECT: 0x%08X\n", uicr_data->approtect);
      // LOGF("UICR NFCPINS: 0x%08X\n", uicr_data->nfcpins);
      // LOGF("UICR DEBUGCTRL: 0x%08X\n", uicr_data->debugctrl);
      // LOGF("UICR REGOUT0: 0x%08X\n", uicr_data->regout0);
    }
      break;

    case NRF_SWD_task::WRITE_UICR:
    {
      if (data == NULL) return false;
      Device_NRF_SWD_UCIR* uicr_write_data = reinterpret_cast<Device_NRF_SWD_UCIR*>(data);
      for (uint8_t i=0; i < 13; i++){
        if (!write_register(NRF_UICR_NRFFW(i), uicr_write_data->nrffw[i])) return false;
      }
      for (uint8_t i=0; i < 12; i++){
        if (!write_register(NRF_UICR_NRFHW(i), uicr_write_data->nrfhw[i])) return false;
      }
      for (uint8_t i=0; i < 32; i++){
        if (!write_register(NRF_UICR_CUSTOMER(i), uicr_write_data->customer[i])) return false;
      }
      for (uint8_t i=0; i < 2; i++){
        if (!write_register(NRF_UICR_PSELRESET(i), uicr_write_data->pselreset[i])) return false;
      }
      if (!write_register(NRF_UICR_APPROTECT, uicr_write_data->approtect)) return false;
      if (!write_register(NRF_UICR_NFCPINS, uicr_write_data->nfcpins)) return false;
      if (!write_register(NRF_UICR_DEBUGCTRL, uicr_write_data->debugctrl)) return false;
      if (!write_register(NRF_UICR_REGOUT0, uicr_write_data->regout0)) return false;  
    }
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

Protocol_ErrorCode NRF_SWD::program(const fw_detail* fw){
  // prepare variables
  uint32_t dataPointer, pagesize, programmingSize;
  uint16_t bufferChunkSize;
  size_t bufferSize, bufferReadPointer;
  bool is_erased = false;
  LOGLN("------------------------------");
  LOG("Firmware ");
  LOGLN(fw->fwName);
  TickType_t stamp = xTaskGetTickCount();
  // check NRF_SWD connection
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::NO_RESPONSE);
  prog_perc = 0;
  LOG(" - Checking NRF_SWD connection...");
  if (!run_task(NRF_SWD_task::INITIALIZE)){
    LOGLN("Failed!");
    return Protocol_ErrorCode::NO_RESPONSE;
  } 
  LOGLN("OK!");

  // ensure chip is unlocked
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::UNLOCK_FAIL);
  prog_perc = 3;
  LOG(" - Checking lock status...");
  if (!is_unlocked()){
    LOG("Chip is locked, trying to erase...");
    // if (!run_task(NRF_SWD_task::CHIP_ERASE)){
    //   LOGLN("Failed!");
    //   return Protocol_ErrorCode::UNLOCK_FAIL;
    // }
    // is_erased = true;
  }
  LOGLN("OK!");

  // ensure chip is halted
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::HALT_FAIL);
  prog_perc = 6;
  LOG(" - Halting the chip...");
  if (!run_task(NRF_SWD_task::HALT)){
    LOGLN("Failed!");
    return Protocol_ErrorCode::HALT_FAIL;
  }
  LOGLN("OK!");

  // get signature
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::GET_SIGNATURE_FAIL);
  prog_perc = 9;
  LOG(" - Reading signature...");
  if (!run_task(NRF_SWD_task::GET_SIGNATURE)){
    LOGLN("Failed!");
    return Protocol_ErrorCode::GET_SIGNATURE_FAIL;
  }
  LOGLN("OK!");

  // check firmware with signature
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::MISMATCHED_SIGNATURE);
  prog_perc = 12;
  LOG(" - Checking signature...");
  if (!chipNameMatches(fw->chipName, device.info.name) && !chipNameMatches(device.info.name, fw->chipName)){
    LOGLN("Failed!");
    LOGF("This chip is %s. The firmware is for %s\n", device.info.name, fw->chipName);
    return Protocol_ErrorCode::MISMATCHED_SIGNATURE;
  }
  LOGLN("OK!");

  if (device.data.codepage_size > NRF_SWD_MAX_PAGE_SIZE) return Protocol_ErrorCode::PAGESIZE_TOO_BIG;
  memset(pageBuffer, 0, device.data.codepage_size);

  // chip erase
  prog_perc = 15;
  
  if (!is_erased){
      prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::ERASE_CHIP_FAIL);
      LOG(" - Erasing chip...");
      if (!run_task(NRF_SWD_task::CHIP_ERASE)){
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
    pagesize = device.data.codepage_size;
    bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
    programmingSize = min(device.data.flash_size, (uint32_t)fw->hexSize);
    dataPointer = 0;
    bufferSize = 0;
    bufferReadPointer = 0;
    
    if (!run_task(NRF_SWD_task::SET_WRITE_MODE)){
      LOGLN("Failed!");
      return Protocol_ErrorCode::WRITE_HEX_FAIL;
    }
    while (dataPointer < programmingSize) {
      uint32_t chunkSize = min(pagesize, programmingSize - dataPointer);
      if (bufferReadPointer + chunkSize > bufferSize){
        if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(HEX_FILE)).c_str(), dataPointer, bufferChunkSize, progBuffer, &bufferSize, fw->on_ext_storage)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::CORRUPTED_FILE;
        }
        bufferReadPointer = 0;
      }
      uint8_t* pagePtr = progBuffer + bufferReadPointer;
      for (size_t i = 0; i < chunkSize; i++) {
        if (pagePtr[i] != 0xFF){
          // this is not a blank page, so you can write it
          if (!run_task(NRF_SWD_task::WRITE_FLASH, pagePtr, dataPointer, pagesize)){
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
    if (!run_task(NRF_SWD_task::SET_READ_MODE)){
      LOGLN("Failed!");
      return Protocol_ErrorCode::WRITE_HEX_FAIL;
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
          if (!storage->readFileBuffer(FIRMWARE_FOLDER, (String(fw->fwName) + "/" + String(HEX_FILE)).c_str(), dataPointer, bufferChunkSize, progBuffer, &bufferSize, fw->on_ext_storage)){
            LOGLN("Failed!");
            return Protocol_ErrorCode::CORRUPTED_FILE;
          }  
          bufferReadPointer = 0;
        }
        uint32_t chunkSize = min(pagesize, bufferSize - bufferReadPointer);
        prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_HEX_FAIL);
        if (!run_task(NRF_SWD_task::READ_FLASH, pageBuffer, dataPointer, chunkSize)){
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


  LOGLN(" - Resetting target MCU...");
  run_task(NRF_SWD_task::RESET);
  prog_perc = 100;
  LOG("\nTook (ms): "); 
  LOGLN(xTaskGetTickCount()-stamp);
  return Protocol_ErrorCode::NONE;
}

Protocol_ErrorCode NRF_SWD::dump(fw_detail* fw){
  // prepare variables
  memset(pageBuffer, 0, NRF_SWD_MAX_PAGE_SIZE);
  uint32_t dataPointer, pagesize, maxReadSize;
  uint16_t bufferChunkSize;
  size_t bufferReadPointer;
  LOGLN("------------------------------");
  LOGLN("Dumping firmware");
  TickType_t stamp = xTaskGetTickCount();
  // check NRF_SWD connection
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::NO_RESPONSE);
  prog_perc = 0;
  LOG(" - Checking NRF_SWD connection...");
  if (!run_task(NRF_SWD_task::INITIALIZE)){
      LOGLN("Failed!");
      return Protocol_ErrorCode::NO_RESPONSE;
  }
  LOGLN("OK!");

  // ensure chip is unlock
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::UNLOCK_FAIL);
  prog_perc = 3;
  LOG(" - Checking lock status...");
  if (!is_unlocked()){
      LOG("Chip is locked, cannot read...");
      return Protocol_ErrorCode::UNLOCK_FAIL;
  } 
  LOGLN("OK!");

  // ensure chip is halted
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::HALT_FAIL);
  prog_perc = 6;
  LOG(" - Halting the chip...");
  if (!run_task(NRF_SWD_task::HALT)){
    LOGLN("Failed!");
    return Protocol_ErrorCode::HALT_FAIL;
  }
  LOGLN("OK!");

  // get signature
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::GET_SIGNATURE_FAIL);
  prog_perc = 9;
  LOG(" - Reading signature...");
  if (!run_task(NRF_SWD_task::GET_SIGNATURE)){
    LOGLN("Failed!");
    return Protocol_ErrorCode::GET_SIGNATURE_FAIL;
  }
  strcpy(fw->chipName, device.info.name);
  if (!storage->writeChunkFirmwareFile(fw->fwName, CHIP_FILE, reinterpret_cast<uint8_t*>(fw->chipName), strlen(fw->chipName), fw->on_ext_storage)) return Protocol_ErrorCode::SAVE_FAIL;
  LOGLN("OK!");

  // read flash
  LOG(" - Reading flash...");
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_HEX_FAIL);
  prog_perc = 20;
  pagesize = device.data.codepage_size;
  maxReadSize = device.data.flash_size;
  bufferChunkSize = (MAX_BUFFER_SIZE_SUPPORT / pagesize) * pagesize;
  dataPointer = 0;
  bufferReadPointer = 0;
  while (dataPointer < maxReadSize) {
    // Stop if buffer full → flush to file
    if ((bufferReadPointer + pagesize) > bufferChunkSize) {
        if (!storage->writeChunkFirmwareFile(fw->fwName, HEX_FILE, progBuffer, bufferReadPointer, fw->on_ext_storage)) {
            LOGLN("Failed!");
            return Protocol_ErrorCode::SAVE_FAIL;
        }
        bufferReadPointer = 0;
    }
    // Read one page from flash into progBuffer
    uint8_t* pagePtr = progBuffer + bufferReadPointer;
    if (!run_task(NRF_SWD_task::READ_FLASH, pagePtr, dataPointer, pagesize)) {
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
    prog_perc = 20 + (uint8_t)(((uint64_t)70 * dataPointer) / maxReadSize);
  }
  fw->hexSize = dataPointer;
  if (bufferReadPointer > 0) {
      if (!storage->writeChunkFirmwareFile(fw->fwName, HEX_FILE, progBuffer, bufferReadPointer, fw->on_ext_storage)){
          LOGLN("Failed!");
          return Protocol_ErrorCode::SAVE_FAIL;
      } 
  }

  // read UICR
  LOG(" - Reading UICR...");
  prog_text_idx = static_cast<uint8_t>(Protocol_ErrorCode::READ_FUSE_FAIL);
  prog_perc = 90;
  // Read UICR
  if (!run_task(NRF_SWD_task::READ_UICR, (uint8_t*)&device.data.uicr)) {
      LOGLN("Failed!");
      return Protocol_ErrorCode::READ_UICR_FAIL;
  }
  // if (!storage->writeChunkFirmwareFile(fw->fwName, FUSE_FILE, (uint8_t*)&device.data.uicr, sizeof(device.data.uicr), fw->on_ext_storage)){
  //     LOGLN("Failed!");
  //     return Protocol_ErrorCode::SAVE_FAIL;
  // } 
  fw->fuseSize = sizeof(device.data.uicr)/sizeof(uint32_t);
  LOGLN("OK!");

  LOGLN(" - Resetting target MCU...");
  run_task(NRF_SWD_task::RESET);
  prog_perc = 100;
  LOG("\nTook (ms): "); 
  LOGLN(xTaskGetTickCount()-stamp);
  return Protocol_ErrorCode::NONE;
}