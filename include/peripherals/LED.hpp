#ifndef LED_HPP_
#define LED_HPP_
#include <Arduino.h>
#include <vector>
#include "driver/rmt.h"
#include "config.hpp"

struct Color {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

// Predefined colors
const Color Black     = {0,   0,   0};
const Color White     = {255, 255, 255};
const Color Red       = {255, 0,   0};
const Color Green     = {0,   255, 0};
const Color Yellow    = {255, 255, 0};
const Color Turquoise = {0,   255, 255};

class WS2812B {
    private:
        gpio_num_t pin_;
        uint8_t brightness_;
        uint16_t num_leds_;
        std::vector<uint8_t> leds_;      // GRB format
        std::vector<rmt_item32_t> items_;

    public:
        explicit WS2812B(const gpio_num_t pin, const uint16_t num_leds): pin_(pin), num_leds_(num_leds), leds_(num_leds * 3, 0) {
            rmt_config_t config = {};
            config.rmt_mode = RMT_MODE_TX;
            config.channel = RMT_CHANNEL_LED;
            config.gpio_num = pin_;
            config.mem_block_num = 1;
            config.clk_div = 2;     // 80MHz / 2 = 40MHz -> 25ns per tick

            config.tx_config.loop_en = false;
            config.tx_config.carrier_en = false;
            config.tx_config.idle_output_en = true;
            config.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;

            rmt_config(&config);
            rmt_driver_install(RMT_CHANNEL_LED, 0, 0);
        };
        void setBrightness(const uint8_t value);
        void setPixel(const uint16_t index, const uint8_t r, const uint8_t g, const uint8_t b);
        void fill(const uint8_t r, const uint8_t g, const uint8_t b);
        void setPixelColor(const uint16_t index, const Color color);
        void fillColor(const Color color);
        void clear();
        void show();


};


#endif