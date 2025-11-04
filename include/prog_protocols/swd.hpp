#ifndef SWD_HPP
#define SWD_HPP

#include "config.hpp"
#include "protocols.hpp"

typedef union {
    uint32_t id;
    struct {
        uint8_t revision : 4;
        uint8_t partno : 8;
        uint8_t res0 : 3;
        uint8_t minimal : 1;
        uint8_t version : 4;
        uint8_t continuation : 4;   // 0x4    for ARM
        uint8_t identity : 7;
        uint8_t rao : 1;           // this bit is always 1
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
        uint8_t swclk;
        uint8_t swdio;
        bool turn_state = 0;
        bool calc_parity(uint32_t in_data);
        void turn(bool WR);
        void write(uint32_t data, uint8_t bits);
        uint32_t read(uint8_t bits);
        bool transfer(unsigned port_address, bool APorDP, bool RW, uint32_t* p_data);
        
    public:
        explicit SWD(uint8_t swclk_pin, uint8_t swdio_pin){
            swclk = swclk_pin;
            swdio = swdio_pin;
            pinMode(swclk, OUTPUT);
            pinMode(swdio, INPUT_PULLUP);
        }
        ~SWD(){
            pinMode(swclk, INPUT);
            pinMode(swdio, INPUT);
        }

        uint32_t init();
        bool AP_Write(unsigned addr, uint32_t data);
        bool AP_Read(unsigned addr, uint32_t* p_data);
        bool DP_Write(unsigned addr, uint32_t data);
        bool DP_Read(unsigned addr, uint32_t* p_data);

};



#endif