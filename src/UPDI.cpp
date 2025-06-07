#include "UPDI.h"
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

bool UPDI::updi_serial_send(uint8_t *data, uint16_t size) {
    int b;
    // flush output and input
    uart->flush();
    while (uart->available()) {
        uart->read();
    }
    // write data
    if (uart->write(data, size) != size) return false;
    yield();
    // check echo
    uint16_t count = 0;
    for (uint16_t i = 0; i < size; i++) {
        b = updi_serial_read_wait(); // wait for data
        if (b != data[i]) return false;
        count++;
    }
    if (count != size) return false;
    return true; 
}

bool UPDI::updi_serial_send_receive(uint8_t *data, uint16_t size, uint8_t *buff, uint32_t len) {
    uint32_t count = 0;
    int b;
    if (updi_serial_send(data, size)) {
        for (uint32_t i = 0; i < len; i++) {
            b = updi_serial_read_wait(); // wait for data
            buff[count++] = b;
            if (b == -1) return false;
        }
        if (count != len) return false;
        return true;
    }
    return false;
}

bool UPDI::udpi_store_ctrl_stat(uint8_t address, uint8_t value) {
    uint8_t buf[3] = {UPDI_PHY_SYNC, (uint8_t)(UPDI_STCS | (address & 0x0F)), value};
    return updi_serial_send(buf, 3);
}

bool UPDI::updi_store_byte(uint16_t address, uint8_t value) {
    uint8_t buf[4] = {UPDI_PHY_SYNC, UPDI_STS | UPDI_ADDRESS_16 | UPDI_DATA_8,
                        (uint8_t)(address & 0xFF),
                        (uint8_t)((address >> 8) & 0xFF)};
    uint8_t recv = 0;
    if (!updi_serial_send_receive(buf, 4, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    buf[0] = value & 0xFF;
    if (!updi_serial_send_receive(buf, 1, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    return true;
}

bool UPDI::updi_set_pointer(uint16_t address) {
    uint8_t buf[4] = {UPDI_PHY_SYNC, UPDI_ST | UPDI_PTR_ADDRESS | UPDI_DATA_16,
                        (uint8_t)(address & 0xFF),
                        (uint8_t)((address >> 8) & 0xFF)};
    uint8_t recv = 0;
    if (!updi_serial_send_receive(buf, 4, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    return true;
}

bool UPDI::updi_store_byte_to_pointer_inc(uint8_t *data, uint32_t size) {
    uint8_t buf[3] = {UPDI_PHY_SYNC, UPDI_ST | UPDI_PTR_INC | UPDI_DATA_8, data[0]};
    uint8_t recv;
    if (!updi_serial_send_receive(buf, 3, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    for (uint32_t i = 1; i < size; i++) {
        recv = 0;
        if (!updi_serial_send_receive(data + i, 1, &recv, 1) || (recv != UPDI_PHY_ACK)) return false;
    }
    return true;
}

void UPDI::updi_store_word_to_pointer_inc(uint8_t *data, uint32_t size) {
    uint8_t buf[2] = {UPDI_PHY_SYNC, UPDI_ST | UPDI_PTR_INC | UPDI_DATA_16};
    uint8_t ctrla_ackon = 1 << UPDI_CTRLA_IBDLY_BIT;
    uint8_t ctrla_ackoff = ctrla_ackon | (1 << UPDI_CTRLA_RSD_BIT);
    // disable acks
    udpi_stcs(UPDI_CS_CTRLA, ctrla_ackoff);
    updi_serial_send(buf, 2); // no response expected
    updi_serial_send(data, size << 1);
    // reenable acks
    udpi_stcs(UPDI_CS_CTRLA, ctrla_ackon);
}

uint8_t UPDI::updi_load_ctrl_stat(uint8_t address) {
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

bool UPDI::updi_load_pointer_inc(uint8_t *buffer, uint16_t size) {
    uint8_t buf[2] = {UPDI_PHY_SYNC, UPDI_LD | UPDI_PTR_INC | UPDI_DATA_8};
    return updi_serial_send_receive(buf, 2, buffer, size);
}

void UPDI::updi_set_repeat(uint16_t repeats) {
    repeats -= 1;
    uint8_t buf[4] = {UPDI_PHY_SYNC, UPDI_REPEAT | UPDI_REPEAT_WORD,
                        (uint8_t)(repeats & 0xFF),
                        (uint8_t)((repeats >> 8) & 0xFF)};
    updi_serial_send(buf, 4);
}

bool UPDI::updi_check(){
    return (updi_load_ctrl_stat(UPDI_CS_STATUSA) != 0);
}

bool UPDI::updi_init() {
    // init serial
    uart->begin(min((uint32_t)max_baud, (uint32_t)57600), SERIAL_8E2);
    uart->setTimeout(10);
    // send handshake
    uint8_t buf = UPDI_BREAK;
    updi_serial_send(&buf, 1);
    delay(3);

    udpi_store_ctrl_stat(UPDI_CS_CTRLB, 1 << UPDI_CTRLB_CCDETDIS_BIT);
    udpi_store_ctrl_stat(UPDI_CS_CTRLA, 1 << UPDI_CTRLA_IBDLY_BIT);
    if (max_baud > 230000) {
        udpi_store_ctrl_stat(UPDI_ASI_CTRLA, 0x1); // set 16mhz for higher baudrate!
    }
    uart->begin(max_baud, SERIAL_8E2);

    return updi_check();
}

bool UPDI::start(){
    if (!updi_init()) {
    // updi_device_force_reset();
    // re-init the UPDI interface
    if (!updi_init()) {
      g_updi.initialized = false;
      g_updi.unlocked = false;
      return false;
    } else {
      g_updi.initialized = true;
    }
  }
  return true;
}