#ifndef SERVER_H
#define SERVER_H

#include "config.hpp"
#include <ESPAsyncWebServer.h>
#include <esp_wifi.h>			//Used for mpdu_rx_disable android workaround
#include <LittleFS.h>
#include "storage.hpp"
#include "elf_parser.hpp"
#include "ArduinoJson.h"
#include <Update.h>

extern char firmwareList[MAX_FIRMWARE_COUNT][MAX_FIRMWARE_NAME+1];
extern char selected_fw_name[MAX_FIRMWARE_NAME+1];
extern bool isFwOnExternal[MAX_FIRMWARE_COUNT];
extern uint8_t firmwareCount, selected_fw_id, firmwareCount;
extern bool engineer_mode, HV_mode;
extern uint8_t led_brightness, screen_brightness, sleep_timer, audio_volume; 
extern uint16_t auto_prog_delay_ms;
extern size_t hexUsage, eepUsage;
extern char expectedChipName[MAX_CHIP_NAME+1];
extern size_t usedInternal, totalInternal;
extern uint64_t usedExternal, totalExternal;
extern uint8_t upload_perc, update_perc;
extern SDStatus ext_card_status;
extern QueueHandle_t screenQueue;
extern screenWindow newest_screen;
extern uint8_t updiBuffer[UPDI_BUFFER_SIZE];
extern TimerHandle_t sleepTimer;
extern char deviceName[MAX_DEVICE_NAME_LEN+1];
extern char localIP[MAX_IP_LEN+1];
extern screen_t current_screen;
extern TaskHandle_t led_taskTH, audio_taskTH;

enum class ServerEvent {
    CONNECTED,
    DISCONNECTED,
    ACCESSED
};

class Website{
    private:
        AsyncWebServer* website;
        static Storage* storage;
        static ELF_parser* elf_parser;
        // Private IP configuration
        IPAddress local_IP;
        IPAddress gateway;
        IPAddress subnet;
        static char localIPURL[MAX_IP_LEN+10];
        

        // Callback function pointer for handling WiFi events
        static void (*eventCallback)(ServerEvent event);
        static void (*sleepCallback)(TimerHandle_t xTimer);
        static void handleWiFiEvent(WiFiEvent_t event);
        
        static void parseFirmwareData(void *parameter);
        static void parseOneFirmwareData(void *parameter);
        static void handleInitialDataRequest(AsyncWebServerRequest *request);
        static void handleFileUpload(AsyncWebServerRequest *request, String fileName, size_t index, uint8_t *data, size_t len, bool final);
        static void handleDeviceFirmwareUpdate(AsyncWebServerRequest *request, String fileName, size_t index, uint8_t *data, size_t len, bool final);
    public:
        explicit Website(Storage* storagePtr, ELF_parser* elfParserPtr){
            Website::storage = storagePtr;   // Assign the static member
            Website::elf_parser = elfParserPtr;  // Assign the static member
            // Initialize the web server
            website = new AsyncWebServer(80);

            // Initialize IP configuration
            local_IP = IPAddress(4, 3, 2, 1);
            gateway = IPAddress(4, 3, 2, 1);
            subnet = IPAddress(255, 255, 255, 0);
    };

        ~Website() {
            delete website;
        };

        void start(void (*wifi_cb)(ServerEvent event), void (*sleep_cb)(TimerHandle_t xTimer));
};

// class CaptiveRequestHandler : public AsyncWebHandler {
//     public:
//         CaptiveRequestHandler() {}
//         virtual ~CaptiveRequestHandler() {}

//         bool canHandle(AsyncWebServerRequest *request){
//             // request->addInterestingHeader("ANY HEADER HERE WE GO");
//             return true;
//         }

//         void handleRequest(AsyncWebServerRequest *request) {
//             LOGLN("redirecting");
//             request->redirect("/");
//         }
// };

#endif