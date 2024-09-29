#ifndef SERVER_H
#define SERVER_H

#include "config.hpp"
#include <ESPAsyncWebServer.h>
#include <DNSServer.h>
#include <esp_wifi.h>			//Used for mpdu_rx_disable android workaround
#include <LittleFS.h>

enum class ServerEvent {
    CONNECTED,
    DISCONNECTED,
    ACCESSED
};

class Website{
    private:
        static DNSServer dnsServer;
        AsyncWebServer* website;

        // Private IP configuration
        IPAddress local_IP;
        IPAddress gateway;
        IPAddress subnet;

        // Callback function pointer for handling WiFi events
        static void (*eventCallback)(ServerEvent event);
        static void handleWiFiEvent(WiFiEvent_t event);

        static TimerHandle_t processDNSRequestTimer;
        static void onTimerCallback(TimerHandle_t xTimer);
    public:
        explicit Website(){
            // Initialize the web server
            website = new AsyncWebServer(80);

            // Initialize IP configuration
            local_IP = IPAddress(4, 3, 2, 1);
            gateway = IPAddress(4, 3, 2, 1);
            subnet = IPAddress(255, 255, 255, 0);

            // Create the timer
            processDNSRequestTimer = xTimerCreate("MyTimer",        // Timer name
                        pdMS_TO_TICKS(500), // Timer period in ticks (1 second)
                        pdTRUE,              // Auto-reload
                        (void *) 0,          // Timer ID
                        onTimerCallback);    // Callback function
    };

        ~Website() {
            delete website;
        };

        void start(void (*callback)(ServerEvent event));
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