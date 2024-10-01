#include "server.hpp"

DNSServer Website::dnsServer;
Storage* Website::storage;
ELF_parser* Website::elf_parser;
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

void Website::parseFirmwareData(void *parameter) {
    AsyncWebServerRequest *request = (AsyncWebServerRequest *)parameter;

    JsonDocument doc;

    String firmwareArray[MAX_FILE_IN_FOLDER];
    uint8_t firmwareCount;
    storage->listFilesInFolder(FIRMWARE_FOLDER, firmwareArray, &firmwareCount);

    JsonArray firmwareList = doc.createNestedArray("firmwareArray");
    for (int i = 0; i < firmwareCount; i++) {
        JsonObject firmwareItem = firmwareList.createNestedObject();

        uint8_t* elfFile = (uint8_t*)malloc(MAX_ELF_SIZE * sizeof(uint8_t));
        String chipName;
        size_t elfDataSize, hexUsage, eepUsage;
        if (storage->readFile("firmware", firmwareArray[i], elfFile, &elfDataSize)) {
            elf_parser->getInfo(elfFile, elfDataSize, chipName, &hexUsage, &eepUsage);

            firmwareItem["fileName"] = firmwareArray[i];   // File name
            firmwareItem["fileSize"] = elfDataSize;        // File size in bytes
            firmwareItem["hexSize"] = hexUsage;            // .hex size
            firmwareItem["eepSize"] = eepUsage;            // .eep size
            firmwareItem["chipName"] = chipName;           // Chip name
        }
        free(elfFile); // Free memory after usage
    }

    // Add more data
    doc["selectedFirmware"] = storage->getSelectedFileName();
    doc["usedSpace"] = LittleFS.usedBytes();
    doc["totalSpace"] = LittleFS.totalBytes();
    doc["debugMode"] = debug_mode;
    doc["fwVersion"] = FW_VERSION;

    // Serialize and send the response
    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);

    vTaskDelete(NULL);  // Delete the task once the operation is done
}

void Website::parseOneFirmwareData(void *parameter) {
    AsyncWebServerRequest *request = (AsyncWebServerRequest *)parameter;
    // Get the filename from the request context (stored in the task's parameter)
    
    vTaskDelete(NULL);  // Delete the task once the operation is done
}

void Website::handleInitialDataRequest(AsyncWebServerRequest *request) {
    // Create a new task for file parsing and data preparation
    xTaskCreate(parseFirmwareData, "ParseFirmwareTask", 8192, (void *)request, 1, NULL);
}

void Website::handleFileUpload(AsyncWebServerRequest *request, String fileName, size_t index, uint8_t *data, size_t len, bool final) {
    // Static variable to track whether we've already sent an error response
    static bool errorSent = false;
    static size_t file_size = 0;
    // Handle file upload
    if (index == 0) {
        file_size = request->contentLength();
        LOGF("Uploading file: %s with total size %d\n", fileName.c_str(), file_size);
        // Check if the file name is unique
        bool isUnique = storage->isFirmwareNameUnique(fileName);
        if (!isUnique) {
            // If the file already exists, send an error response
            request->send(400, "application/json", "{\"error\":\"File already existed\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        errorSent = false;  // Reset the flag for a new upload session
    }

    // If an error has already been sent, do not process the data
    if (errorSent) {
        return;  // Ignore further chunks
    }
    // write data to storage
    if (len) {
        storage->writeChunkFirmwareFile(fileName, data, len);
        LOGF("%d / %d bytes\n", index+len, file_size);
    }
    if (final) {
        LOGF("File %s uploaded successfully\n", fileName.c_str());
        JsonDocument doc;
        uint8_t* elfFile = (uint8_t*)malloc(MAX_ELF_SIZE * sizeof(uint8_t));
        String chipName;
        size_t elfDataSize, hexUsage, eepUsage;
        // Read the ELF file using the correct filename
        if (storage->readFile("firmware", fileName, elfFile, &elfDataSize)) {
            elf_parser->getInfo(elfFile, elfDataSize, chipName, &hexUsage, &eepUsage);

            doc["fileName"] = fileName;           // File name
            doc["fileSize"] = elfDataSize;       // File size in bytes
            doc["hexSize"] = hexUsage;           // .hex size
            doc["eepSize"] = eepUsage;           // .eep size
            doc["chipName"] = chipName;          // Chip name
        }
        free(elfFile); // Free memory after usage
        // Add more data
        doc["usedSpace"] = LittleFS.usedBytes();
        doc["totalSpace"] = LittleFS.totalBytes();
        // Serialize and send the response
        String response;
        serializeJson(doc, response);
        request->send(200, "application/json", response);
    }
}

void Website::handleDeviceFirmwareUpdate(AsyncWebServerRequest *request, String fileName, size_t index, uint8_t *data, size_t len, bool final){
    static size_t firmware_size = 0;
    JsonDocument doc;
    if (index == 0){
        if (Update.begin(UPDATE_SIZE_UNKNOWN)){
            firmware_size =  request->contentLength();
            LOGF("Uploading firmware with total size %d\n", firmware_size);
        }
        // Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH, LED_BUSY, HIGH, NULL);
    }
    if (!Update.hasError()) {
        // Write the incoming data to flash
        Update.write(data, len);
        if (final) {
            if (Update.end(true)) { // true to set the next reboot
               LOGF("Update Success: %u bytes\n", index + len);
                // Serialize and send the response
                String response;
                serializeJson(doc, response);
                request->send(200, "application/json", response);
                ESP.restart();
            } else {
                LOGLN("Update Failed:");
                request->send(400, "application/json", "{\"error\":\"File already existed\"}");
            }
        } else {
            LOGF("%d / %d bytes\n", index+len, firmware_size);
        }
    } else {
        LOGLN("Update Failed:");
        request->send(400, "application/json", "{\"error\":\"File already existed\"}");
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
    website->on("/styles.css", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(LittleFS, "/web/styles.css", "text/css");
    });
    website->on("/scripts.js", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(LittleFS, "/web/scripts.js", "application/javascript");
    });
    website->onNotFound([](AsyncWebServerRequest *request) {
        LOGLN("Unknown page requested");
        request->send(404);
    });

    // AJAX handlers
    website->on("/initialData", HTTP_GET, handleInitialDataRequest);

    website->on("/deleteFile", HTTP_POST, [&](AsyncWebServerRequest *request){
        LOGLN("Delete request");
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc.containsKey("del") && doc.containsKey("sel")) {
                // Get the parameters from the JSON
                String deletedFileName = doc["del"];
                String selectedFileName = doc["sel"];
                storage->deleteFirmware(deletedFileName);
                storage->updateSelectedFirmware(selectedFileName);
                // Prepare the JSON response
                size_t usedSpace, totalSpace;
                storage->getUsage(&usedSpace, &totalSpace);
                doc.clear();  // Clear the previous JSON
                doc["usedSpace"] = usedSpace;
                doc["totalSpace"] = totalSpace;
                // Send the JSON response back to the client
                String response;
                serializeJson(doc, response);
                request->send(200, "application/json", response);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    website->on("/selectFile", HTTP_POST, [&](AsyncWebServerRequest *request){
        LOGLN("Select request");
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc.containsKey("sel")) {
                // Get the parameters from the JSON
                String selectedFileName = doc["sel"];
                storage->updateSelectedFirmware(selectedFileName);
                String response;
                serializeJson(doc, response);
                request->send(200, "application/json", response);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    website->on("/uploadFile", HTTP_POST, [](AsyncWebServerRequest *request) {
        LOGLN("upload request finish");
    }, handleFileUpload);

    website->on("/debugMode", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("debug mode request");
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc.containsKey("debug")) {
                // Get the parameters from the JSON
                debug_mode = doc["debug"];
                String response;
                serializeJson(doc, response);
                request->send(200, "application/json", response);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    website->on("/updateDeviceFirmware", HTTP_POST, [](AsyncWebServerRequest *request) {
        LOGLN("update device firmware request finish");
    }, handleDeviceFirmwareUpdate);

    // Start the web server
    website->begin();

    
    LOG("Website started at ");
    LOGLN(localIPURL);
}

void Website::onTimerCallback(TimerHandle_t xTimer){

    dnsServer.processNextRequest();
}