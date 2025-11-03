#include "prog_protocols/NRF_SWD.hpp"

char* error_nrf_swd_text[] = {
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

void NRF_SWD::write_port(bool APorDP, uint8_t address, uint32_t value){
  uint32_t temp = 0;
  if (APorDP) swd.AP_Write(address, value);
  else swd.DP_Write(address, value);
  swd.DP_Read(DP_RDBUFF, temp);
  swd.DP_Read(DP_RDBUFF, temp);
}

uint32_t NRF_SWD::read_port(bool APorDP, uint8_t address){
  uint32_t temp = 0;
  if (APorDP) swd.AP_Read(address, temp);
  else swd.DP_Read(address, temp);
  swd.DP_Read(DP_RDBUFF, temp);
  swd.DP_Read(DP_RDBUFF, temp);
  return temp;
}

void NRF_SWD::port_selection(bool new_port){
  swd.DP_Write(DP_SELECT, new_port ? 0x01000000 : 0x00); //Select AP
}

bool NRF_SWD::read_lock_state(){
  uint32_t temp;
  port_selection(1);
  temp = read_port(1, AP_NRF_APPROTECTSTATUS);
  port_selection(0);
  return temp & 1;
}

void NRF_SWD::halt(){
  swd.AP_Write(AP_CSW, 0xa2000002);
  swd.AP_Write(AP_TAR, 0xe000edf0);
  uint32_t retry = 500;
  while (retry--) swd.AP_Write(AP_DRW, 0xA05F0003);
}

uint32_t NRF_SWD::read_register(uint32_t address){
  uint32_t temp = 0;
  swd.AP_Write(AP_TAR, address);
  swd.AP_Read(AP_DRW, temp);
  swd.DP_Read(DP_RDBUFF, temp);
  swd.DP_Read(DP_RDBUFF, temp);
  return temp;
}

uint32_t NRF_SWD::begin(){
  uint32_t temp = swd.init();
  write_port(0, DP_ABORT, 0x1E); // Clear all errors
  write_port(0, DP_CTRLSTAT, 0x50000000);
  if (temp == 0x2ba01477){ //if core id is readable the connection is working
    device.data.connected = 1;
    if (read_lock_state()){ //nRF is unlocked so we can talk to the debugging interface
      halt();
      device.data.connected = 2;
    }
  }
  else {
    device.data.connected = 0;
  }
  return temp;
}

void NRF_SWD::soft_reset(){
  port_selection(1);
  write_port(1, AP_NRF_RESET, 1);
  delay(100);
  write_port(1, AP_NRF_RESET, 0);
  port_selection(0);
}

void NRF_SWD::write_register(uint32_t address, uint32_t value){
  uint32_t temp = 0;
  swd.AP_Write(AP_TAR, address);
  swd.AP_Write(AP_DRW, value);
  swd.DP_Read(DP_RDBUFF, temp);
}

bool NRF_SWD::read_bank(const uint32_t address, uint8_t *buffer, const uint32_t size){
  uint32_t temp;
  swd.AP_Write(AP_CSW, 0xa2000012);
  swd.AP_Write(AP_TAR, address);
  swd.AP_Read(AP_DRW, temp);
  uint32_t curr_word = 0;
  for (uint32_t posi = 0; posi < size; posi += 4){
    swd.AP_Read(AP_DRW, curr_word);
    uint32_t i = posi / 4;
    buffer[i]     = (curr_word >> 24) & 0xFF;
    buffer[i + 1] = (curr_word >> 16) & 0xFF;
    buffer[i + 2] = (curr_word >> 8)  & 0xFF;
    buffer[i + 3] =  curr_word        & 0xFF;
  }
  swd.AP_Write(AP_CSW, 0xa2000002);
  swd.DP_Read(DP_RDBUFF, temp);
  swd.DP_Read(DP_RDBUFF, temp);
  return true;
}

bool NRF_SWD::write_bank(const uint32_t address, const uint8_t *buffer, const uint32_t size){
  uint32_t temp;
  write_register(0x4001e504, 1); // NVIC Enable writing
  long timeout = millis();
  while (read_register(0x4001e400) != 1){
    if(millis()-timeout>100) return false;
  }
  swd.AP_Write(AP_CSW, 0xa2000012);
  swd.AP_Write(AP_TAR, address);
  for (int posi = 0; posi < size; posi += 4){
    long end_micros = micros() + 400; //wait till writing of nRF memory is done without asking for ready state
    uint32_t i = posi / 4;
    swd.AP_Write(AP_DRW, buffer[i] << 24 | buffer[i + 1] << 16 | buffer[i + 2] << 8 | buffer[i + 3]);
    while (micros() < end_micros);
  }
  swd.AP_Write(AP_CSW, 0xa2000002);
  swd.DP_Read(DP_RDBUFF, temp);
  swd.DP_Read(DP_RDBUFF, temp);
  write_register(0x4001e504, 0); // NVIC Diasble writing
  timeout = millis();
  while (read_register(0x4001e400) != 1){
    if(millis()-timeout>100) return false;
  }
  return true;
}

bool NRF_SWD::run_tasks(NRF_SWD_task tasks, uint8_t *data, uint32_t address, uint32_t size){
  switch (tasks){
    case NRF_SWD_task::GET_SIGNATURE:
      memset(&device, 0, sizeof(NRF_SWD_Profile)); // clear out any prior data
      device.data.codepage_size = read_register(0x10000010);
      device.data.codesize = read_register(0x10000014);
      device.data.flash_size = device.data.codepage_size * device.data.codesize;
      device.data.config_id = read_register(0x1000005c);
      device.data.device_id0 = read_register(0x10000060);
      device.data.device_id1 = read_register(0x10000064);
      device.data.info_part = read_register(0x10000100);
      device.data.info_variant = read_register(0x10000104);
      device.data.info_package = read_register(0x10000108);
      device.data.sd_info_area = read_register(0x0000300C) & 0xffff;
      device.data.ucir_lock = read_register(0x10001208);

      break;

    case NRF_SWD_task::CHIP_ERASE:
      port_selection(1);
      write_port(1, AP_NRF_ERASEALL, 1);
      delayMicroseconds(100);
      while (read_port(1, AP_NRF_ERASEALLSTATUS));
      write_port(1, AP_NRF_ERASEALL, 0);
      port_selection(0);
      soft_reset();
      begin();
      break;

    case NRF_SWD_task::READ_HEX:
      if (data == NULL) return false;
      if (size > device.config->flash_pagesize) return false;
      if (!read_bank(address, data, size)) return false;
      break;

    case NRF_SWD_task::WRITE_HEX:
      if (data == NULL) return false;
      if (size > NRF_SWD_MAX_PAGE_SIZE) return false;
      if (!write_bank(address, data, size)) return false;
      break;

    case NRF_SWD_task::READ_EEP:
      // Implementation of READ_EEP task
      break;

    case NRF_SWD_task::WRITE_EEP:
      // Implementation of WRITE_EEP task
      break;

    case NRF_SWD_task::READ_FUSES:
      // Implementation of READ_FUSES task
      break;

    case NRF_SWD_task::WRITE_FUSES:
      // Implementation of WRITE_FUSES task
      break;
  }
  return true;
}

NRF_SWD_error NRF_SWD::program(const fw_detail* fw){
  
}

NRF_SWD_error NRF_SWD::dump(fw_detail* fw){
    // Implementation of dumping logic
}