#include "prog_protocols/swd.hpp"

uint32_t SWD::init(){ //Returns the ID
  write(0xffffffff, 32);
  write(0xffffffff, 32);
  write(0xe79e, 16);
  write(0xffffffff, 32);
  write(0xffffffff, 32);
  write(0, 32);
  write(0, 32);

  dpidr_t idcode; 
  DP_Read(DP_IDCODE, idcode.id);
  LOGF("SWD revision: %d\n", idcode.fields.version);
  LOGF("SWD part number: 0x%02X\n", idcode.fields.partno);
  LOGF("SWD reserved: %d\n", idcode.fields.res0);
  if (idcode.fields.minimal) LOGF("MINDP  implementation\n");
    else LOGF("Full implementation\n");
  if (idcode.fields.version == 0x1) LOGLN("JTA-DP");
    else LOGLN("SW-DP");
  LOGF("SWD Continuation code: %d\n", idcode.fields.continuation);
  LOGF("SWD identity: %s\n", get_jedec_vendor_name(idcode.fields.identity));
  return idcode.id;
}

bool SWD::calc_parity(uint32_t in_data){
  in_data = (in_data & 0xFFFF) ^ (in_data >> 16);
  in_data = (in_data & 0xFF) ^ (in_data >> 8);
  in_data = (in_data & 0xF) ^ (in_data >> 4);
  in_data = (in_data & 0x3) ^ (in_data >> 2);
  in_data = (in_data & 0x1) ^ (in_data >> 1);
  return in_data;
}

void SWD::turn(bool WR){ //1 = Write 0 = Read
  digitalWrite(swdio, HIGH);
  pinMode(swdio, INPUT_PULLUP);
  digitalWrite(swclk, LOW);
  delayMicroseconds(2);
  digitalWrite(swclk, HIGH);
  delayMicroseconds(2);
  if (WR) pinMode(swdio, OUTPUT);
  turn_state = WR;
}


void SWD::write(uint32_t in_data, uint8_t bits){
  if (turn_state == 0) turn(1);
  while (bits--){
    digitalWrite(swdio, in_data & 1);
    digitalWrite(swclk, LOW);
    delayMicroseconds(2);
    in_data >>= 1;
    digitalWrite(swclk, HIGH);
    delayMicroseconds(2);
  }
}

uint32_t SWD::read(uint8_t bits){
  uint32_t out_data = 0;
  uint32_t input_bit = 1;
  if (turn_state == 1) turn(0);
  while (bits--){
    if (digitalRead(swdio)) out_data |= input_bit;
    digitalWrite(swclk, LOW);
    delayMicroseconds(2);
    input_bit <<= 1;
    digitalWrite(swclk, HIGH);
    delayMicroseconds(2);
  }
  return out_data;
}

bool SWD::transfer(unsigned port_address, bool APorDP, bool RW, uint32_t &data){
  bool parity = APorDP ^ RW ^ ((port_address >> 2) & 1) ^ ((port_address >> 3) & 1);
  uint8_t filled_address = (1 << 0) | (APorDP << 1) | (RW << 2) | ((port_address & 0xC) << 1) | (parity << 5) | (1 << 7);
  write(filled_address, 8);
  if (read(3) == 1){
    if (RW){ // Reading 32 bits from SWD
      data = read(32);
      if (read(1) == calc_parity(data)){
        write(0, 1);
        return true;
      }
    }
    else { // Writing 32bits to SWD
      write(data, 32);
      write(calc_parity(data), 1);
      write(0, 1);
      return true;
    }
  }
  write(0, 32);
  return false;
}

bool SWD::AP_Write(unsigned addr, uint32_t data){
  uint8_t retry = 15;
  while (retry--){
    bool state = transfer(addr, 1, 0, data);
    if (state) return true;
  }
  return false;
}

bool SWD::AP_Read(unsigned addr, uint32_t &data){
  uint8_t retry = 15;
  while (retry--){
    bool state = transfer(addr, 1, 1, data);
    if (state) return true;
  }
  return false;
}

bool SWD::DP_Write(unsigned addr, uint32_t data){
  uint8_t retry = 15;
  while (retry--){
    bool state = transfer(addr, 0, 0, data);
    if (state) return true;
  }
  return false;
}

bool SWD::DP_Read(unsigned addr, uint32_t &data){
  uint8_t retry = 15;
  while (retry--){
    bool state = transfer(addr, 0, 1, data);
    if (state) return true;
  }
  return false;
}





