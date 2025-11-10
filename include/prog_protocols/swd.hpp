#ifndef SWD_HPP
#define SWD_HPP

#include "config.hpp"
#include <SPI.h>
#include "protocols.hpp"
#include "esp_private/esp_clk.h"

typedef union {
    uint32_t id;
    struct {
        uint8_t rao : 1;           // bit 0
        uint8_t identity : 7;      // bits 1–7
        uint8_t continuation : 4;  // bits 8–11
        uint8_t version : 4;       // bits 12–15
        uint8_t minimal : 1;       // bit 16
        uint8_t res0 : 3;          // bits 17–19
        uint8_t partno : 8;        // bits 20–27
        uint8_t revision : 4;      // bits 28–31
    } fields;
} dpidr_t;

#define AP_NRF_RESET 0x00
#define AP_NRF_ERASEALL 0x04
#define AP_NRF_ERASEALLSTATUS 0x08
#define AP_NRF_ERASEALL 0x04
#define AP_NRF_APPROTECTSTATUS 0x0c
#define AP_NRF_IDR 0xfc

#define AP_CSW 0x00
#define AP_TAR 0x04
#define AP_DRW 0x0c
#define AP_BD0 0x10
#define AP_BD1 0x14
#define AP_BD2 0x18
#define AP_BD3 0x1c
#define AP_DBGDRAR 0xf8
#define AP_IDR 0xfc

#define DP_ABORT 0x00
#define DP_IDCODE 0x00
#define DP_CTRLSTAT 0x04
#define DP_SELECT 0x08
#define DP_RDBUFF 0x0c



class SWD {
    private:
        SPIClass* spi_bus;
        uint32_t freq;

        bool turn_state;
        bool calc_parity(uint32_t in_data);
        void turn(const bool WR);
        void write(uint32_t data, uint8_t bits);
        uint32_t read(uint8_t bits);
        bool transfer(uint32_t address, bool APorDP, bool RW, uint32_t* p_data);
        
    public:
        explicit SWD(SPIClass *bus, uint32_t freq){
            turn_state = false;
            spi_bus = bus;
            freq = freq * 8;    // we use 1 SPI byte to present 1 bit of data
            if (freq == 0) freq = 4000000;
            if (freq > MAX_PROG_SPI_FREQ) freq = MAX_PROG_SPI_FREQ;
            this->freq = freq;
            spi_bus->begin(IO25, RX_UPDI, TX_UPDI);
            spi_bus->setFrequency(freq);
            spi_bus->setHwCs(false);
        }
        ~SWD(){
            if (spi_bus) {
                spi_bus->end();
            }
        }

        bool init(uint32_t* id);
        bool AP_Write(const uint8_t addr, uint32_t data);
        bool AP_Read(const uint8_t addr, uint32_t* p_data);
        bool DP_Write(const uint8_t addr, uint32_t data);
        bool DP_Read(const uint8_t addr, uint32_t* p_data);
};



#endif