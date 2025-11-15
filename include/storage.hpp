#ifndef STORAGE_H
#define STORAGE_H

#include "config.hpp"
#include "LittleFS.h"
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include "peripherals/MCP4017.hpp"

extern byte progBuffer[MAX_BUFFER_SIZE_SUPPORT];
extern size_t usedInternal, totalInternal;
extern uint64_t usedExternal, totalExternal;
extern bool engineer_mode, ext_card_plug;
extern SDStatus ext_card_status;
extern MCP4017 pot;
extern uint8_t prog_mode, prog_protocol, prog_clk_100KHz, prog_volt_idx, pot_steps, led_brightness, screen_brightness, sleep_timer, audio_volume;
extern float cusVolt, prog_volt;
extern uint16_t auto_prog_delay_ms;
extern char deviceName[MAX_DEVICE_NAME_LEN+1];
extern SPIClass spi;
extern char external_card_type[10];


class Storage {
    private:
        bool folderExists(const char* folderName, const bool fw_on_sd);
        bool createFolder(const char* folderName, const bool fw_on_sd);
        bool fileExistsAndNonEmpty(const char* filePath, const bool fw_on_sd);
        Preferences preferences;
    public:
        explicit Storage(){
            vTaskDelay(10);
            // Mount LittleFS
            if (!LittleFS.begin(true)) {
                LOGLN("An Error has occurred while mounting LittleFS");
                return;
            }
            // Check if the folder exists ON LittleFS
            if (!folderExists(FIRMWARE_FOLDER, false)) {
                // Create the folder if it doesn't exist
                createFolder(FIRMWARE_FOLDER, false);
            }

            // show storage usage
            totalInternal = LittleFS.totalBytes();
            usedInternal = LittleFS.usedBytes();
            LOGF("%.2f %% usage (%.2f / %.2f KB)\n", (usedInternal)*100.0/(totalInternal), usedInternal/1024.0, totalInternal/1024.0);
        
            preferences.begin(DEVICE_NAME, false);

            engineer_mode = preferences.getBool(ENGINEER_MODE, DEFAULT_ENGR_MODE);
            prog_mode = preferences.getChar(PROG_MODE, DEFAULT_PROG_MODE);
            prog_protocol = preferences.getChar(PROG_PROTOCOL, DEFAULT_PROG_PROTOCOL);
            prog_clk_100KHz = preferences.getChar(PROG_CLK, DEFAULT_PROG_CLK);
            prog_volt_idx = preferences.getChar(PROG_VOLT_SELECT, DEFAULT_PROG_VOLT_SELECT);
            cusVolt = preferences.getFloat(CUS_VOLT, DEFAULT_CUS_VOLT);
            if (prog_volt_idx < sizeof(presetVolt)/sizeof(presetVolt[0])){
                prog_volt = presetVolt[prog_volt_idx];
            } else {
                prog_volt = cusVolt;
            }
            pot_steps = pot.getStep(R_POT(prog_volt*0.9)); // 90% to leave some margin
            led_brightness = preferences.getChar(LED_BRIGHTNESS, DEFAULT_BRIGHTNESS);
            screen_brightness = preferences.getChar(SCREEN_BRIGHTNESS, DEFAULT_BRIGHTNESS);
            sleep_timer = preferences.getChar(SLEEP_TIMER, DEFAULT_SLEEP_TIMER);
            auto_prog_delay_ms = preferences.getInt(AUTO_PROG_DELAY, DEFAULT_AUTO_PROG_DELAY);
            audio_volume = preferences.getChar(AUDIO_VOLUME, DEFAULT_AUDIO_VOLUME);
            if (preferences.getString(DEVICE_NAME, deviceName, MAX_DEVICE_NAME_LEN) == 0) {
                // If the length is 0, the device name wasn't found or there was an error.
                // You can use the default value
                strcpy(deviceName, DEVICE_NAME_DEFAULT);
            }
            LOGLN("Loaded settings");
            LOGF("Engineer Mode: %d\n", engineer_mode);
            LOGF("Prog Mode: %d\n", prog_mode);
            LOGF("Prog Protocol: %d\n", prog_protocol);
            LOGF("Programming Clock: %d00KHz\n", prog_clk_100KHz);
            LOGF("Prog Volt: %.2fV\n", prog_volt);
            LOGF("Custom Volt: %.2fV\n", cusVolt);
           
            LOGF("LED brightness : %d %%\n", led_brightness);
            LOGF("Screen brightness: %d %%\n", screen_brightness);
            LOGF("Sleep timer: %d minute(s)\n", sleep_timer);
            LOGF("Auto Prog Delay: %d ms\n", auto_prog_delay_ms);
            LOGF("Audio Volume: %d %\n", audio_volume);

            spi.begin(SCK, DO, DI, CS);
            
            if (ext_card_plug) ext_card_status = initSDcard(false);
        };
        SDStatus getSDcardInfo();
        SDStatus initSDcard(bool format);
        void deinitSDcard();
        bool getSelectedFileName(char* buffer);
        void updateBool(const char* key, const bool val);
        void updateChar(const char* key, const char val);
        void updateInt(const char* key, const int val);
        void updateFloat(const char* key, const float val);
        void updateString(const char* key, const char* val);
        
        size_t getFileSize(const char* folderName, const char* fileName, const bool fw_on_sd);
        void listFirmware(fw_detail fwList[MAX_FIRMWARE_COUNT], uint8_t* fw_count);
        bool isFirmwareNameUnique(const char* fwName);
        bool deleteFirmware(const fw_detail* fw);
        bool isFirmwareExistAndDecoded(const fw_detail fw);
        bool isFirmwareExistAndNotDecoded(const fw_detail fw);
        bool getSectionAddress(const char* decipher_format, const fw_detail fw, uint32_t* address_buf, const uint8_t max_len, uint8_t* section_count);
        void getFirmwareInfo(fw_detail* fw);
        bool updateChipName(fw_detail* fw);
        bool readFileBuffer(const char* folderName, const char* fileName, size_t offset, size_t readAmount, uint8_t* buffer, size_t* actualRead, const bool fw_on_sd);
        bool readLineBuffer(const char* folderName, const char* fileName, size_t offset, uint8_t* buffer, size_t bufferLen, size_t* actualRead, const bool fw_on_sd);
        bool writeChunkFirmwareFile(const char* firmwareName, const char* fileName, uint8_t* fileData, size_t len, const bool fw_on_sd);
        bool writeChunkRawFile(const fw_detail fw, uint8_t* fileData, size_t len, const bool fw_on_sd);
        void cleanRawFile(const fw_detail fw);
        void getUsage();
        
};

#endif