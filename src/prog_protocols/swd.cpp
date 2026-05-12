#include "prog_protocols/swd.hpp"

void SWD::pulse_clock() {
  GPIO.out_w1tc = (1UL << swclk); // drive LOW
  for (volatile uint32_t i = 0; i < half_period_cycles; ++i) { __asm__ volatile("nop"); }
  GPIO.out_w1ts = (1UL << swclk); // drive HIGH
  for (volatile uint32_t i = 0; i < half_period_cycles; ++i) { __asm__ volatile("nop"); }  
}

bool SWD::calc_parity(uint32_t in_data){
  in_data = (in_data & 0xFFFF) ^ (in_data >> 16);
  in_data = (in_data & 0xFF) ^ (in_data >> 8);
  in_data = (in_data & 0xF) ^ (in_data >> 4);
  in_data = (in_data & 0x3) ^ (in_data >> 2);
  in_data = (in_data & 0x1) ^ (in_data >> 1);
  return in_data;
}

void SWD::turn(const bool WR) {
  // Generate a short clock pulse before switching
  digitalWrite(swdio, HIGH);       // pull SWDIO high briefly
  pinMode(swdio, INPUT_PULLUP);    // prepare for read
  pulse_clock();                   // generate short clock pulse before switching direction
  if (WR) pinMode(swdio, OUTPUT);  // set SWDIO as output for write
  turn_state = WR;
}

void SWD::write(uint32_t in_data, uint8_t bits){
  if (!turn_state) turn(1);
  while (bits--){
    digitalWrite(swdio, in_data & 1);
    pulse_clock();
    in_data >>= 1;
  }
}

uint32_t SWD::read(uint8_t bits){
  uint32_t out_data = 0;
  uint32_t input_bit = 1;
  if (turn_state) turn(0);
  while (bits--){
    if (digitalRead(swdio)) out_data |= input_bit;
    pulse_clock();
    input_bit <<= 1;
  }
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





