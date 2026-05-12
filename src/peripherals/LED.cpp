#include "peripherals/LED.hpp"

void WS2812B::setPixel(const uint16_t index, const uint8_t r, const uint8_t g, const uint8_t b) {
    if (index >= num_leds_) return;
    leds_[index * 3] = g;
    leds_[index * 3 + 1] = r;
    leds_[index * 3 + 2] = b;
}

void WS2812B::fill(const uint8_t r, const uint8_t g, const uint8_t b) {
    for (uint16_t i = 0; i < num_leds_; ++i) {
        setPixel(i, r, g, b);
    }
}

void WS2812B::setPixelColor(const uint16_t index, const Color color) {
    setPixel(index, color.r, color.g, color.b);
}

void WS2812B::fillColor(const Color color) {
    fill(color.r, color.g, color.b);
}

void WS2812B::clear() {
    for (size_t i = 0; i < leds_.size(); ++i) {
        leds_[i] = 0;
    }
}

void WS2812B::setBrightness(const uint8_t value) {
    brightness_ = value;
}

void WS2812B::show() {
    // Wait for previous transmission to complete
    rmt_wait_tx_done(RMT_CHANNEL_LED, portMAX_DELAY);

    items_.clear();
    items_.reserve(num_leds_ * 24);

    for (size_t i = 0; i < leds_.size(); ++i) {
        // Apply brightness scaling
        uint8_t scaled = (leds_[i] * brightness_) >> 8;

        for (int8_t bit = 7; bit >= 0; --bit) {
            rmt_item32_t item;
            if (scaled & (1 << bit)) {
                // '1' bit
                item.level0 = 1;
                item.duration0 = 32;
                item.level1 = 0;
                item.duration1 = 16;
            } else {
                // '0' bit
                item.level0 = 1;
                item.duration0 = 16;
                item.level1 = 0;
                item.duration1 = 32;
            }
            items_.push_back(item);
        }
    }

    rmt_write_items(RMT_CHANNEL_LED, items_.data(), items_.size(), true);
}