#include "server.hpp"

DNSServer Website::dnsServer;
void (*Website::eventCallback)(ServerEvent event);
TimerHandle_t Website::processDNSRequestTimer;

void Website::handleWiFiEvent(WiFiEvent_t event) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
            LOGLN("Someone is connected to WiFi");
            if (eventCallback){
                eventCallback(ServerEvent::CONNECTED);
            }
            xTimerStart(processDNSRequestTimer, 0);
            break;
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
            LOGLN("Someone is disconnected from WiFi");
            if (eventCallback){
                eventCallback(ServerEvent::DISCONNECTED);
            }
            break;
        default:
            break;
    }
}

String localIPURL;

void Website::start(void (*callback)(ServerEvent event)){
    eventCallback = callback;

    // Set the WiFi mode to access point and station
	WiFi.mode(WIFI_MODE_AP);

    // Configure a static IP in AP mode
    WiFi.softAPConfig(local_IP, gateway, subnet);
    
    // Start the WiFi Access Point
    WiFi.softAP(WIFI_NAME, WIFI_PASS, WIFI_CHANNEL, 0, MAX_CLIENT);

    // Attach WiFi event handler for client connection
    WiFi.onEvent(handleWiFiEvent);

    String localIP = WiFi.softAPIP().toString();  // Get the IP address of ESP32 in AP mode
    localIPURL = "http://" + localIP;

    // Disable AMPDU RX on the ESP32 WiFi to fix a bug on Android
	esp_wifi_stop();
	esp_wifi_deinit();
	wifi_init_config_t my_config = WIFI_INIT_CONFIG_DEFAULT();
	my_config.ampdu_rx_enable = false;
	esp_wifi_init(&my_config);
	esp_wifi_start();
	vTaskDelay(100 / portTICK_PERIOD_MS);  // Add a small delay
    LOGLN("WiFi started");

    // Start the DNS server, resolving all domains to the local IP
    // dnsServer.setTTL(3600);         // 1 hour TTL cache time
    dnsServer.start(53, "*", local_IP);
    LOGLN("DNS started");

    // Serve the webpage
    // Required
	website->on("/connecttest.txt", [](AsyncWebServerRequest *request) { request->redirect("http://logout.net"); });	// windows 11 captive portal workaround
	website->on("/wpad.dat", [](AsyncWebServerRequest *request) { request->send(404); });								// Honestly don't understand what this is but a 404 stops win 10 keep calling this repeatedly and panicking the esp32 :)

	// Background responses: Probably not all are Required, but some are. Others might speed things up?
	// A Tier (commonly used by modern systems)
	website->on("/generate_204", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });		   // android captive portal redirect
	website->on("/redirect", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });			   // microsoft redirect
	website->on("/hotspot-detect.html", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });  // apple call home
	website->on("/canonical.html", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });	   // firefox captive portal call home
	website->on("/success.txt", [](AsyncWebServerRequest *request) { request->send(200); });					   // firefox captive portal call home
	website->on("/ncsi.txt", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });			

    // return 404 to webpage icon
	website->on("/favicon.ico", [](AsyncWebServerRequest *request) { request->send(404); });	// webpage icon

    website->on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
		LOGLN("Someone is accessing website");
        if (eventCallback){
            eventCallback(ServerEvent::ACCESSED);
        }
        xTimerStop(processDNSRequestTimer, 0);
        request->send(LittleFS, "/web/index.html", "text/html");
	});

    website->onNotFound([](AsyncWebServerRequest *request) {
        LOGLN("Unknown page requested, redirecting to index.html");
         request->redirect(localIPURL);
    });

    // Start the web server
    website->begin();

    
    LOG("Website started at ");
    LOGLN(localIPURL);
}

void Website::onTimerCallback(TimerHandle_t xTimer){

    dnsServer.processNextRequest();
}