#include "prog_protocols/swd.hpp"


bool SWD::calc_parity(uint32_t in_data){
  in_data = (in_data & 0xFFFF) ^ (in_data >> 16);
  in_data = (in_data & 0xFF) ^ (in_data >> 8);
  in_data = (in_data & 0xF) ^ (in_data >> 4);
  in_data = (in_data & 0x3) ^ (in_data >> 2);
  in_data = (in_data & 0x1) ^ (in_data >> 1);
  return in_data;
}

void SWD::write(uint32_t in_data, uint8_t bits){
  if (!turn_state){
    uint8_t dummy = 0xFF;
    spi_bus->transfer(&dummy, 1);
    turn_state = true;
  } 
  uint8_t tx_buf[32];
  for (uint8_t i = 0; i < bits; i++) {
      tx_buf[i] = (in_data & 1) ? 0xFF : 0x00; // 1-bit = 1 byte
      in_data >>= 1;
  }
  spi_bus->transferBytes(tx_buf, nullptr, bits);
}

uint32_t SWD::read(uint8_t bits){
  if (turn_state){
    uint8_t dummy = 0xFF;
    spi_bus->transfer(&dummy, 1);
    turn_state = false;
  }
  uint8_t tx_dummy[32];
  uint8_t rx_buf[32];
  memset(tx_dummy, 0xFF, bits); 
  spi_bus->transferBytes(tx_dummy, rx_buf, bits);

  // Reconstruct the bit stream (LSB first)
  uint32_t out_data = 0;
  uint32_t bit_mask = 1;
  for (uint8_t i = 0; i < bits; i++) {
      if (rx_buf[i]) out_data |= bit_mask;
      bit_mask <<= 1;
  }
  LOGF("SWD Read %d bits: 0x%08X\n", bits, out_data);
  return out_data;
}

bool SWD::transfer(uint32_t address, bool APorDP, bool RW, uint32_t* p_data){
  bool parity = APorDP ^ RW ^ ((address >> 2) & 1) ^ ((address >> 3) & 1);
  uint8_t filled_address = (1 << 0) | (APorDP << 1) | (RW << 2) | ((address & 0xC) << 1) | (parity << 5) | (1 << 7);
  write(filled_address, 8);
  if (read(3) == 1){
    if (RW){ // Reading 32 bits from SWD
      *p_data = read(32);
      if (read(1) == calc_parity(*p_data)){
        write(0, 1);
        return true;
      }
    }
    else { // Writing 32bits to SWD
      write(*p_data, 32);
      write(calc_parity(*p_data), 1);
      write(0, 1);
      return true;
    }
  }
  write(0, 32);
  return false;
}

bool SWD::init(uint32_t* id){ //Returns the ID
  write(0xffffffff, 32);
  write(0xffffffff, 32);
  write(0xe79e, 16);
  write(0xffffffff, 32);
  write(0xffffffff, 32);
  write(0, 32);
  write(0, 32);

  dpidr_t idcode; 
  if (!DP_Read(DP_IDCODE, &idcode.id)) return false;
  // LOGF("SWD revision: %d\n", idcode.fields.version);
  // LOGF("SWD part number: 0x%02X\n", idcode.fields.partno);
  // LOGF("SWD reserved: %d\n", idcode.fields.res0);
  // if (idcode.fields.minimal) LOGF("MINDP implementation\n"); else LOGF("Full implementation\n");
  // if (idcode.fields.version == 0x1) LOGLN("JTAG-DP"); else LOGLN("SW-DP");
  // LOGF("SWD Continuation code: %d\n", idcode.fields.continuation);
  // LOGF("SWD identity: %s\n", get_jedec_vendor_name(idcode.fields.identity));
  *id = idcode.id;
  return true;
}

bool SWD::AP_Write(const uint8_t addr, uint32_t data){
  uint8_t retry = 15;
  while (retry--) if (transfer(addr, 1, 0, &data)) return true;
  return false;
}

bool SWD::AP_Read(const uint8_t addr, uint32_t* p_data){
  uint8_t retry = 15;
  while (retry--) if (transfer(addr, 1, 1, p_data)) return true;
  return false;
}

bool SWD::DP_Write(const uint8_t addr, uint32_t data){
  uint8_t retry = 15;
  while (retry--) if (transfer(addr, 0, 0, &data)) return true;
  return false;
}

bool SWD::DP_Read(const uint8_t addr, uint32_t* p_data){
  uint8_t retry = 15;
  while (retry--) if (transfer(addr, 0, 1, p_data)) return true;
  return false;
}





