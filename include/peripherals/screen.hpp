#ifndef SCREEN_H
#define SCREEN_H

#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <U8g2_for_Adafruit_GFX.h>
#include "config.hpp"
#include "animations.hpp"

#define SCREEN_WIDTH 128 // Screen display width, in pixels
#define SCREEN_HEIGHT 64 // Screen display height, in pixels
#define OLED_ADDR 0x3C  
#define CHAR_HEIGHT 16

extern SemaphoreHandle_t wireSemaphore;
extern bool screen_flipped, wifi_mode, engineer_mode, usb_connected, charging, ext_card_plug;
extern SDStatus ext_card_status;
extern int8_t battery_level;
extern settingsWindow settings_screen;

class Screen {
    private:
        Adafruit_SH1106G* display;
        U8G2_FOR_ADAFRUIT_GFX u8g2;
        int8_t PRINT_OFFSET_Y;
        int8_t PRINT_OFFSET_X;

        uint8_t lengthOfCurrentChar(const char byte);
        uint16_t pixelLengthOfCurrentChar(const char* text, uint16_t index, uint8_t lengthOfChar);
        uint16_t indexOfLastCharFitInField(const char* text, uint16_t width_field);
        uint16_t indexOfFirstCharOutsideField(const char* text, uint16_t width_field);
        uint16_t occupiedHeight(const char* text, uint16_t screen_width); 
        


    public:
        explicit Screen(){
            display = new Adafruit_SH1106G(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire);
            u8g2.begin(*display);
            u8g2.setFont(u8g2_font_unifont_t_vietnamese1);
            PRINT_OFFSET_Y = u8g2.getFontAscent() - u8g2.getFontDescent() + 2;
            PRINT_OFFSET_X = u8g2.getFontDescent() + 2;
            TickType_t start_time = xTaskGetTickCount();
            bool connection = display->begin( OLED_ADDR, true);
            while(!connection && xTaskGetTickCount() - start_time <= configTICK_RATE_HZ) { // Address 0x3D for 128x64
                vTaskDelay(0.1*configTICK_RATE_HZ);
                connection = display->begin( OLED_ADDR, true);
            }
            if (connection){
                display->setTextColor(SH110X_WHITE);
                display->setTextSize(1);
                display->setTextWrap(false);
                display->clearDisplay();
                display->display();
                LOGLN("Screen is OK");
                
                // changeLanguageScreen();
            } else {
                LOGLN("Screen is FAILED");
            }
        }
        // backbone functions
        void setOrientation(const bool flipped);
        void clearDisplay();
        void refresh();
        void setContrast(const uint8_t val);
        void turnOffScreen();
        // supporting functions
        String formatNumberWithCommas(uint32_t number);
        void printScrollHorizontalTextInRestrictedArea(const char* text, const int16_t left_x_raw, const int16_t right_x_raw, const int16_t y_center, uint16_t &cursor);
        void printScrollVerticalTextInRestrictedArea(const char* text, const int16_t left_x_raw, const int16_t right_x_raw, const int16_t top_y_raw, const int16_t bottom_y, uint16_t &cursor_vertical);
        // animations
        void displayPointToLine(uint16_t &frame);
        void displayLineToRect(uint16_t &frame);
        void displayBusy(uint8_t &frame);
        void displayProcessingELF(uint8_t &frame);
        void displayProgrammingAnimation(uint8_t &frame, const bool programming);
        void displayWiFi(uint8_t &frame);        
        void displayPlugInUSB(uint8_t &frame);
        void displayUnPlugUSB(uint8_t &frame);
        void displayPlugInSD(uint8_t &frame);
        void displayUnPlugSD(uint8_t &frame);
        void displayUpload(uint8_t &frame);
        void displayLoading(uint8_t &frame);
        void displayAlert(const char* text, uint16_t &cursor);
        // void displayClock(uint8_t &frame, uint8_t prog_clk_100KHz);
        // static icon
        void drawStatusBar();
        void drawProgressBar(const uint8_t left_x, const uint8_t top_y, const uint8_t width, const uint8_t height, const uint8_t perc);
        void drawStorage(bool on_ext_storage, uint8_t lx, uint8_t ty);
        void drawSettingsFrame(const uint8_t cur_item, const uint8_t max_item);
        void drawPinLayout(protocolType protocol);
        void drawCheckmark(uint8_t x, uint8_t y);
        void drawChargingStandby(const bool show_next_bar);
        void drawSlider(float value, const float minValue, const float maxValue);
        void drawLightning();
};

#endif