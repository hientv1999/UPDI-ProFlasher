#ifndef _ADAFRUIT_AVRPROG_H
#define _ADAFRUIT_AVRPROG_H

#include <Arduino.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
#include "Adafruit_UPDIProg.h"
#include <cstring>
#define VERBOSE 0

#define FUSE_CLOCKSPEED 10000    ///< Fuses need to be programmed slowly
#define FLASH_CLOCKSPEED 1000000 ///< Once fuse'd you can flash fast!

/**! Struct for holding one 'program' fuses & code */
typedef struct image {
  char image_name[30];      ///< i.e. "optiboot_diecimila.hex"
  char image_chipname[12];  ///< i.e. "atmega168"
  uint16_t image_chipsig;   ///< Low two bytes of signature, check datasheet!
  byte image_progfuses[10]; ///< fuses to set during programming (e.g unlock)
  byte image_normfuses[10]; ///< fuses to set after programming (e.g lock)
  byte fusemask[10];   ///< Not all bits are used in the fuses, mask the ones we
                       ///< do use
  uint16_t chipsize;   ///< Total size for flash programming, in bytes. check
                       ///< datasheet!
  byte image_pagesize; ///< Page size for flash programming, in bytes. check
                       ///< datasheet!

  byte image_hexcode[32768]; ///< Max buffer for intel hex format image (text)
  byte eeprom_size;
  byte eeprom_pagesize;
  byte eeprom_code[512];

} image_t;

/*!
  @brief    Class for talking to an AVR chip with SPI to program flash and fuses
*/
class Adafruit_AVRProg {

  public:
    Adafruit_AVRProg();

    bool eraseChip(void);

    bool readFuses(byte *fuses, uint8_t numbytes);
    bool programFuses(const byte *fuses, uint8_t num_fuses = 5);
    bool programFuse(byte fuse, uint8_t num);

    bool writeImage(const byte *hextext, const size_t hexSize, uint32_t pagesize, uint32_t chipsize);
    bool verifyImage(const byte *hextext, const size_t hexSize, uint32_t pagesize, uint32_t chipsize);

    bool writeEEPROM(const byte *eeprom, const size_t eeprom_size, uint32_t pagesize, uint32_t chipsize);
    bool verifyEEPROM(const byte *eeprom, const size_t eeprom_size, uint32_t pagesize, uint32_t chipsize);

    void setUPDI(HardwareSerial *theUART, uint32_t baudrate,
                int8_t power_pin = -1, bool invertpower = false);

    bool UPDIunlock();

    bool startUPDI();
    uint16_t readSignature(void);
    DeviceIdentification *updi_chip_lookup(uint16_t sig, char *name);

    UPDI g_updi; ///< Global UPDI status

  private:
    void updi_serial_init(void);
    int updi_serial_read_wait(void);
    bool updi_serial_send(uint8_t *data, uint16_t size);
    bool updi_serial_send_receive(uint8_t *data, uint16_t size, uint8_t *buff,
                                  uint32_t len);

    void updi_send_handshake(void);
    void updi_serial_term();
    void updi_term();

    bool udpi_stcs(uint8_t address, uint8_t value);
    uint8_t updi_ldcs(uint8_t address);
    uint8_t updi_ld(uint16_t address);
    bool updi_st(uint32_t address, uint8_t value);
    bool updi_ld_ptr_inc(uint8_t *buffer, uint16_t size);

    bool updi_write_data(uint32_t address, uint8_t *data, uint32_t len);
    bool updi_write_data_words(uint32_t address, uint8_t *data,
                              uint32_t numwords);
    bool updi_read_data(uint32_t address, uint8_t *buf, uint32_t size);

    void updi_st_ptr_inc16(uint8_t *data, uint32_t numwords);
    void updi_set_repeat(uint16_t repeats);
    bool updi_st_ptr_inc(uint8_t *data, uint32_t size);
    bool updi_st_ptr(uint32_t address);

    bool updi_check(void);
    bool updi_device_force_reset(void);
    void updi_serial_force_break(void);
    bool updiIsConnected(bool silent);
    bool updi_init(bool force);
    bool updi_run_tasks(uint16_t tasks, uint8_t *data = NULL,
                        uint32_t address = 0, uint32_t size = 0);

    bool updi_wait_flash_ready();
    bool updi_write_nvm(uint32_t address, uint8_t *data, uint32_t len,
                        uint8_t command, bool use_word_acess,
                        bool block_on_flash = true, bool verify = true);
    bool updi_execute_nvm_command(uint8_t command);

    void updi_apply_reset();
    bool updi_wait_unlocked(uint32_t timeout);
    bool updi_is_prog_mode();
    bool updi_progmode_key();
    bool updi_enter_progmode();
    void updi_leave_progmode();
    bool updi_unlock_device();
    bool updi_get_device_info();

    bool updi_write_fuse(uint8_t fuse, uint8_t value);
    uint8_t updi_read_fuse(uint8_t fuse);

    bool updi_read_page(uint16_t address, uint16_t pagesize, uint8_t *data);
    bool updi_write_page(uint16_t address, uint16_t pagesize, uint8_t *pagedata);

    bool updi_erase_chip();
    void updi_write_key(uint8_t size, uint8_t *key);
    bool updi_chip_data_init_info(uint16_t sig, char *shortname, bool format);

    bool startProgramMode(uint32_t clockrate = 100000);

    bool flashPage(byte *pagebuff, uint16_t pageaddr, uint16_t pagesize);
    bool flashEEPROM(byte *pagebuff, uint16_t pageaddr, uint16_t pagesize);
    const byte *readImagePage(const byte *hextext, uint16_t pageaddr,
                              uint16_t pagesize, byte *page);
    bool flashEEPROMPage(byte *pagebuff, uint16_t pageaddr, uint16_t pagesize);
    const byte *readEEPROMPage(const byte *hextext, uint16_t pageaddr,
                              uint16_t pagesize, byte *page);
    byte hexToByte(byte h);


    HardwareSerial *uart = NULL;
    int8_t _power = -1;
    bool _invertpower = false;
    uint32_t _baudrate;
};

#endif
