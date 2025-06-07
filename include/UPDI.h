#ifndef UPDI_H
#define UPDI_H

#include "config.hpp"
#include "storage.hpp"

class UPDI {
private:
    HardwareSerial *uart;
    uint32_t max_baud;
    Storage* storage;
    String fwName;
    byte pageBuffer[256];
    int updi_serial_read_wait();
    bool updi_serial_send(uint8_t *data, uint16_t size);
    bool updi_serial_send_receive(uint8_t *data, uint16_t size, uint8_t *buff, uint32_t len);
    
    bool udpi_store_ctrl_stat(uint8_t address, uint8_t value);
    bool updi_store_byte(uint16_t address, uint8_t value);
    bool updi_set_pointer(uint16_t address);
    bool updi_store_byte_to_pointer_inc(uint8_t *data, uint32_t size);
    void updi_store_word_to_pointer_inc(uint8_t *data, uint32_t size);

    uint8_t updi_load_ctrl_stat(uint8_t address);
    uint8_t updi_load_byte(uint16_t address);
    bool updi_load_pointer_inc(uint8_t *buffer, uint16_t size);

    void updi_set_repeat(uint16_t repeats);
    bool updi_check();
    bool updi_init();
public:
    explicit UPDI(HardwareSerial *serial, uint32_t baud_rate, Storage* storagePtr, const String firmwareName)
        : uart(serial), max_baud(baud_rate), storage(storagePtr), fwName(firmwareName) {}

    bool start();

};

#endif // UPDI_H