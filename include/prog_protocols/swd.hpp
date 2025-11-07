#ifndef SWD_HPP
#define SWD_HPP

#include "config.hpp"
#include "protocols.hpp"
#include "driver/rmt.h"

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
        uint8_t swclk;
        uint8_t swdio;
        bool turn_state;
        void pulse_clock();
        bool calc_parity(uint32_t in_data);
        void turn(const bool WR);
        void write(uint32_t data, uint8_t bits);
        uint32_t read(uint8_t bits);
        bool transfer(uint32_t address, bool APorDP, bool RW, uint32_t* p_data);
        
    public:
        explicit SWD(uint8_t swdio_pin, uint8_t swclk_pin, uint32_t freq)
            : swdio(swdio_pin), swclk(swclk_pin), turn_state(false) {
            
                // Configure SWCLK as RMT output
            rmt_config_t rmt_tx;
            rmt_tx.rmt_mode = RMT_MODE_TX;
            rmt_tx.channel = RMT_CHANNEL_SWD;
            rmt_tx.gpio_num = gpio_num_t(swclk_pin);
            uint32_t tick_raw = 80000000 / (2 * freq);
            if (tick_raw > 255) tick_raw = 255;
            if (tick_raw == 0 ) tick_raw = 1;
            rmt_tx.clk_div = tick_raw; // half period per tick
            rmt_tx.mem_block_num = 1;
            rmt_tx.tx_config.loop_en = false;
            rmt_tx.tx_config.carrier_en = false;
            rmt_tx.tx_config.idle_output_en = true;
            rmt_tx.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
            rmt_config(&rmt_tx);
            rmt_driver_install(rmt_tx.channel, 0, 0);    
            pinMode(swdio, INPUT_PULLUP);
        }
        ~SWD(){
            rmt_driver_uninstall(RMT_CHANNEL_SWD);
            pinMode(swclk, INPUT);
            pinMode(swdio, INPUT);
        }

        bool init(uint32_t* id);
        bool AP_Write(const uint8_t addr, uint32_t data);
        bool AP_Read(const uint8_t addr, uint32_t* p_data);
        bool DP_Write(const uint8_t addr, uint32_t data);
        bool DP_Read(const uint8_t addr, uint32_t* p_data);

};



#endif