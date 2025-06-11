// Useful message printing definitions
#include "Adafruit_AVRProg.h"
#include "Adafruit_UPDIProg.h"

static byte pageBuffer[AVR_PAGESIZE_MAX]; /* One page of flash */


/**************************************************************************/
/*!
    @brief  Instantiate a new programmer, no pins are defined to start
*/
/**************************************************************************/
Adafruit_AVRProg::Adafruit_AVRProg(Storage* storage, const String firmwareName) {
  str = storage;
  fwName = firmwareName;
}



/**************************************************************************/
/*!
    @brief  Set up programming to use UPDI interface
    @param  theSerial Hardware serial interface (CANNOT use software serial!)
    @param  baudrate Try 115200 or less to start
    @param  power_pin pin connected to target chip power (can help with UPDI
   since theres no reset line)
    @param invertpower Set true if the power pin is low to enable target
*/
/**************************************************************************/
void Adafruit_AVRProg::setUPDI(HardwareSerial *theSerial, uint32_t baudrate,
                               int8_t power_pin, bool invertpower) {
  uart = theSerial;
  _baudrate = baudrate;
  _power = power_pin;
  _invertpower = invertpower;
}



/**************************************************************************/
/*!
    @brief    Begin/end programming, turn on/off a programming LED if we have
   one
    @return True if we were able to connect to an AVR target on start. Always
    true on end programming.
*/
/**************************************************************************/
bool Adafruit_AVRProg::startUPDI() {
  DEBUG_VERBOSE("%s", F("Starting Program Mode..."));
  if (startProgramMode()) {
    DEBUG_VERBOSE("%s", F(" [OK]"));
    return true;
  } else {
    DEBUG_VERBOSE("%s", F(" [FAIL]"));
    return false;
  }
}

bool Adafruit_AVRProg::startProgramMode() {
  if (!updi_init(true)) {
    Serial.printf("%s\n", "UPDI not initialised");
    updi_device_force_reset();
    // re-init the UPDI interface
    if (!updi_init(false)) {
      DEBUG_VERBOSE("%s", "Cannot initialise UPDI, aborting.");
      // TODO find out why these are not already correct
      g_updi.initialized = false;
      g_updi.unlocked = false;
      return false;
    } else {
      DEBUG_VERBOSE("%s", "UPDI INITIALISED");
      g_updi.initialized = true;
    }
  }
  if (!updi_enter_progmode()) {
    DEBUG_TASK("Couldnt enter progmode\n");

    updi_unlock_device();
    updi_enter_progmode();
    if (updi_is_prog_mode()) {
      DEBUG_PHYSICAL("IN PROG MODE HARD\n");
      g_updi.unlocked = true;
    } else {
      Serial.printf("Could not enter programming mode, aborting.\n");
      g_updi.unlocked = false;
    }
  } else {
    DEBUG_PHYSICAL("IN PROG MODE EASY\n");
    g_updi.unlocked = true;
  }
  return true;
}

/*******************************************************
 * ISP high level commands
 */

/**************************************************************************/
/*!
    @brief  Read the bottom two signature bytes (if possible) and return them
    Note that the highest signature byte is the same over all AVRs so we skip it
    @returns The two bytes as one uint16_t
*/
/**************************************************************************/
uint16_t Adafruit_AVRProg::readSignature(void) {
  updi_run_tasks(UPDI_TASK_GET_INFO, NULL);
  uint16_t sig = 0;
  sig = g_updi.details.signature_bytes[1];
  sig <<= 8;
  sig |= g_updi.details.signature_bytes[2];
  return sig;
}

/**************************************************************************/
/*!
    @brief    Send the erase command, then busy wait until the chip is erased
    @returns  True if erase command succeeds
*/
/**************************************************************************/
bool Adafruit_AVRProg::eraseChip(void) {
  return updi_run_tasks(UPDI_TASK_ERASE, NULL);
}

/**************************************************************************/
/*!
    @brief    Read the fuses on a device
    @param    fuses Pointer to 4-byte array of fuses
    @param    numbytes How many fuses to read (UPDI has 10?)
    @return True if we were able to send data and get a response from the chip.
*/
/**************************************************************************/
bool Adafruit_AVRProg::readFuses(byte *fuses, uint8_t numbytes) {
  (void)fuses[0];
  (void)numbytes;
  if (!updi_run_tasks(UPDI_TASK_READ_FUSES, NULL)) {
    return false;
  }
  for (uint8_t i = 0; i < numbytes; i++) {
    fuses[i] = g_updi.fuses[i];
  }
  return true;
}

/**************************************************************************/
/*!
    @brief    Program the fuses on a device
    @param    fuses Pointer to byte array of fuses
    @param    num_fuses How many fuses are in the fusearray
    @return True if we were able to send data and get a response from the chip.
    You could still run verifyFuses() afterwards!
*/
/**************************************************************************/
bool Adafruit_AVRProg::programFuses(const byte *fuses, uint8_t num_fuses) {
  startProgramMode();

  uint8_t old_fuses[10];
  if (!updi_run_tasks(UPDI_TASK_READ_FUSES, NULL)) {
    return false;
  }
  Serial.print("Old fuses: ");
  for (uint8_t i = 0; i < num_fuses; i++) {
    old_fuses[i] = g_updi.fuses[i];
    Serial.print("0x");
    Serial.print(old_fuses[i], HEX);
    Serial.print(", ");
  }

  for (uint8_t f = 0; f < num_fuses; f++) {
    if (f == (AVR_FUSE_LOCK - AVR_FUSE_BASE)) {
      Serial.println(
          "Nope: we are not going to let you change the lock bits\n");
      continue;
    }

    g_updi.fuses[f] = fuses[f];
  }

  if (!updi_run_tasks(UPDI_TASK_WRITE_FUSES, NULL)) {
    return false;
  }

  return true;
}

/**************************************************************************/
/*!
    @brief    Program a single fuse (currently for UPDI only)
    @param    fuse Value to write
    @param    num Fuse address offset (start at 0)
    @return  UPDI command success status
*/
/**************************************************************************/
bool Adafruit_AVRProg::programFuse(byte fuse, uint8_t num) {
  uint8_t old_fuses[10];
  if (!updi_run_tasks(UPDI_TASK_READ_FUSES, NULL)) {
    return false;
  }
  Serial.print("Old fuses: ");
  for (uint8_t i = 0; i < 10; i++) {
    old_fuses[i] = g_updi.fuses[i];
    Serial.print("0x");
    Serial.print(old_fuses[i], HEX);
    Serial.print(", ");
  }

  if (num == (AVR_FUSE_LOCK - AVR_FUSE_BASE)) {
    Serial.println(
        "Nope: we are not going to let you change the lock bits\n");
    return false;
  }

  g_updi.fuses[num] = fuse;

  Serial.printf("\nWriting fuse #%d -> 0x%02x\n", num, fuse);
  if (!updi_run_tasks(UPDI_TASK_WRITE_FUSES, NULL)) {
    return false;
  }

  return true;
}

/**************************************************************************/
/*!
    @brief    Program the chip flash
    @param    hextext A pointer to a array of bytes in INTEL HEX format
    @param    pagesize The flash-page size of this chip, in bytes. Check
   datasheet!
    @param    chipsize The flash size of this chip, in bytes. Check datasheet!
    @return True if flashing worked out, check the data with verifyImage!
*/
/**************************************************************************/
bool Adafruit_AVRProg::writeImage(const size_t codeSize, const bool fw_on_sd) {
  uint32_t flash_start = g_updi.config->flash_start;
  uint32_t flashWritePointer = 0;
  uint32_t pagesize = min(g_updi.config->flash_pagesize*64, UPDI_BUFFER_SIZE);
  uint32_t flashsize = g_updi.config->flash_size;
  uint32_t maxsize = min(flashsize, (uint32_t)codeSize);   // size to be programmed
  size_t bufferSize = 0;
  size_t bufferReadPointer = 0;
  while (flashWritePointer < maxsize) {
    uint16_t readPageSize = min(maxsize - flashWritePointer, pagesize);
    bool blankpage = true;
    if (bufferSize - bufferReadPointer < readPageSize){
      if (!str->readFileBuffer(FIRMWARE_FOLDER, (fwName + "/" + String(HEX_FILE)).c_str(), flashWritePointer, (UPDI_BUFFER_SIZE/pagesize)*pagesize, updiBuffer, &bufferSize, fw_on_sd)) return false;
      bufferReadPointer = 0;
    }
    for (size_t i = 0; i < readPageSize; i++) {
      if (updiBuffer[i + bufferReadPointer] != 0xFF)
        blankpage = false;
        break;
    }
    if (!blankpage) {
      if (!flashPage(updiBuffer + bufferReadPointer, flash_start + flashWritePointer, readPageSize))
        return false;
    }
    flashWritePointer += readPageSize;
    bufferReadPointer += readPageSize;
  }
  return true;
}

/*
 * readImagePage
 *
 * Read a page of intel hex image from a string in pgm memory. Returns a pointer
 * to where we ended
 */

const byte *Adafruit_AVRProg::readImagePage(const byte *hextext,
                                            uint16_t pageaddr,
                                            uint16_t pagesize, byte *page) {
  uint16_t len;
  uint16_t page_idx = 0;
  const byte *beginning = hextext;

  byte b, cksum = 0;

  // 'empty' the page by filling it with 0xFF's
  for (uint16_t i = 0; i < pagesize; i++)
    page[i] = 0xFF;

  while (1) {
    uint16_t lineaddr;
    char c;

    // read one line!
    c = pgm_read_byte(hextext++);
    if (c == '\n' || c == '\r') {
      continue;
    }
    if (c != ':') {
      DEBUG_VERBOSE("%s", F(" No colon?"));
      break;
    }
    // Read the byte count into 'len'
    len = hexToByte(pgm_read_byte(hextext++));
    len = (len << 4) + hexToByte(pgm_read_byte(hextext++));
    cksum = len;
    // Serial.print(len);

    // read high address byte
    b = hexToByte(pgm_read_byte(hextext++));
    b = (b << 4) + hexToByte(pgm_read_byte(hextext++));
    cksum += b;
    lineaddr = b;

    // read low address byte
    b = hexToByte(pgm_read_byte(hextext++));
    b = (b << 4) + hexToByte(pgm_read_byte(hextext++));
    cksum += b;
    lineaddr = (lineaddr << 8) + b;

    if (lineaddr >= (pageaddr + pagesize)) {
      return beginning;
    }

    b = hexToByte(pgm_read_byte(hextext++)); // record type
    b = (b << 4) + hexToByte(pgm_read_byte(hextext++));
    cksum += b;
    // Serial.print("Record type "); Serial.println(b, HEX);
    if (b == 0x1) {
      // end record, return nullptr to indicate we're done
      hextext = nullptr;
      break;
    }
    for (byte i = 0; i < len; i++) {
      // read 'n' bytes
      b = hexToByte(pgm_read_byte(hextext++));
      b = (b << 4) + hexToByte(pgm_read_byte(hextext++));

      cksum += b;

      page[page_idx] = b;
      page_idx++;

      if (page_idx > pagesize) {
        DEBUG_VERBOSE("%s", "Too much code!");
        break;
      }
    }
    b = hexToByte(pgm_read_byte(hextext++)); // chxsum
    b = (b << 4) + hexToByte(pgm_read_byte(hextext++));
    cksum += b;
    if (cksum != 0) {
      DEBUG_VERBOSE("%s", F("Bad checksum: "));
      Serial.print(cksum, HEX);
    }
    if (pgm_read_byte(hextext++) != '\n') {
      DEBUG_VERBOSE("%s", F("No end of line"));
      break;
    }
    if (page_idx == pagesize)
      break;
  }
  return hextext;
}

/**************************************************************************/
/*!
    @brief    Does a byte-by-byte verify of the flash hex against the chip
    Thankfully this does not have to be done by pages!
    @param    hextext A pointer to a array of bytes in INTEL HEX format
    @return True if the image is the same as the hextext, returns false on any
    DEBUG_VERBOSE
*/
/**************************************************************************/
bool Adafruit_AVRProg::verifyImage(const size_t codeSize, const bool fw_on_sd) {
  uint32_t flash_start = g_updi.config->flash_start;
  uint32_t flashWritePointer = 0;
  uint32_t pagesize = min(AVR_PAGESIZE_MAX, UPDI_BUFFER_SIZE);
  uint32_t flashsize = g_updi.config->flash_size;
  uint32_t maxsize = min(flashsize, (uint32_t)codeSize);
  size_t bufferSize = 0;
  size_t bufferReadPointer = 0;
  while (flashWritePointer < maxsize) {
    uint16_t readPageSize = min(maxsize - flashWritePointer, pagesize);
    if (bufferSize - bufferReadPointer < readPageSize){
      if (!str->readFileBuffer(FIRMWARE_FOLDER, (fwName + "/" + String(HEX_FILE)).c_str(), flashWritePointer, (UPDI_BUFFER_SIZE/pagesize)*pagesize, updiBuffer, &bufferSize, fw_on_sd)) return false;
      bufferReadPointer = 0;
    }
    if (!updi_run_tasks(UPDI_TASK_READ_FLASH, pageBuffer, flash_start + flashWritePointer, readPageSize)) return false;
    
    for (size_t i = 0; i < readPageSize; i++) {
      if (updiBuffer[i + bufferReadPointer] != pageBuffer[i]) {
        return false;
      }
    }
    flashWritePointer += readPageSize;
    bufferReadPointer += readPageSize;
  }
  return true;
}

bool Adafruit_AVRProg::verifyEEPROM(const size_t codeSize, const bool fw_on_sd) {
  uint32_t eeprom_start = AVR_EEPROM_ADDR;
  uint32_t eepromWritePointer = 0;
  uint32_t pagesize = min(AVR_PAGESIZE_MAX, UPDI_BUFFER_SIZE);
  uint32_t eepromSize = g_updi.config->eeprom_size;
  uint32_t maxsize = min(eepromSize, (uint32_t)codeSize);
  size_t bufferSize = 0;
  size_t bufferReadPointer = 0;
  while (eepromWritePointer < maxsize) {
    uint16_t readPageSize = min(maxsize - eepromWritePointer, pagesize);
    if (bufferSize - bufferReadPointer < readPageSize){
      if (!str->readFileBuffer(FIRMWARE_FOLDER, (fwName + "/" + String(EEP_FILE)).c_str(), eepromWritePointer, (UPDI_BUFFER_SIZE/pagesize)*pagesize, updiBuffer, &bufferSize, fw_on_sd)) return false;
      bufferReadPointer = 0;
    }
    if (!updi_run_tasks(UPDI_TASK_READ_FLASH, pageBuffer, eeprom_start + eepromWritePointer, readPageSize)) return false;
    for (uint16_t i = 0; i < readPageSize; i++) {
      if (updiBuffer[i + bufferReadPointer] != pageBuffer[i]) {
        return false;
      }
    }
    eepromWritePointer += readPageSize;
    bufferReadPointer += readPageSize;
  }
  return true;
}

// Basically, write the pagebuff (with pagesize bytes in it) into page $pageaddr
bool Adafruit_AVRProg::flashPage(byte *pagebuff, uint16_t pageaddr,
                                 uint16_t pagesize) {
  return updi_run_tasks(UPDI_TASK_WRITE_FLASH, pagebuff, pageaddr, pagesize);
}

// Basically, write the eeprombuff (with pagesize bytes in it) into page $pageaddr
bool Adafruit_AVRProg::flashEEPROM(byte *pagebuff, uint16_t pageaddr,
                                 uint16_t pagesize) {
  
  return updi_run_tasks(UPDI_TASK_WRITE_EEPROM, pagebuff, pageaddr, pagesize);
}

bool Adafruit_AVRProg::writeEEPROM(const size_t codeSize, const bool fw_on_sd) {
  uint32_t eeprom_start = AVR_EEPROM_ADDR;
  uint32_t eepromWritePointer = 0;
  uint32_t pagesize = min(g_updi.config->eeprom_pagesize, static_cast<uint16_t>(UPDI_BUFFER_SIZE));
  uint32_t eepromSize = g_updi.config->eeprom_size;
  uint32_t maxsize = min(eepromSize, (uint32_t)codeSize);   // size to be programmed
  size_t bufferSize = 0;
  size_t bufferReadPointer = 0;
  
  while (eepromWritePointer < maxsize) {
    uint16_t readPageSize = min(maxsize - eepromWritePointer, pagesize);
    bool blankpage = true;
    if (bufferSize - bufferReadPointer < readPageSize){
      if (!str->readFileBuffer(FIRMWARE_FOLDER, (fwName + "/" + String(EEP_FILE)).c_str(), eepromWritePointer, (UPDI_BUFFER_SIZE/pagesize)*pagesize, updiBuffer, &bufferSize, fw_on_sd)) return false;
      bufferReadPointer = 0;
    }
    for (uint16_t i = 0; i < readPageSize; i++) {
      if (updiBuffer[i + bufferReadPointer] != 0xFF)
        blankpage = false;
        break;
    }
    if (!blankpage) {
      if (!flashEEPROM(updiBuffer + bufferReadPointer, eeprom_start + eepromWritePointer, readPageSize))
        return false;
    }
    eepromWritePointer += readPageSize;
    bufferReadPointer += readPageSize;
  }
  return true;
}




/*******************************************************
 * Low level support functions
 */

/*
 * hexToByte
 * Turn a Hex digit (0..9, A..F) into the equivalent binary value (0-16)
 */
byte Adafruit_AVRProg::hexToByte(byte h) {
  if (h >= '0' && h <= '9')
    return (h - '0');
  if (h >= 'A' && h <= 'F')
    return ((h - 'A') + 10);
  if (h >= 'a' && h <= 'f')
    return ((h - 'a') + 10);
  Serial.print("Read odd char 0x");
  Serial.print(h, HEX);
  Serial.println();

  return -1;
}

