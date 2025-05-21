#include "server.hpp"

DNSServer Website::dnsServer;
Storage* Website::storage;
ELF_parser* Website::elf_parser;
void (*Website::eventCallback)(ServerEvent event);
void (*Website::sleepCallback)(TimerHandle_t xTimer);
TimerHandle_t Website::processDNSRequestTimer;
char Website::localIPURL[MAX_IP_LEN+10];

void Website::handleWiFiEvent(WiFiEvent_t event) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
            if (eventCallback){
                eventCallback(ServerEvent::CONNECTED);
            }
            xTimerStart(processDNSRequestTimer, 0);
            break;
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
            if (eventCallback){
                eventCallback(ServerEvent::DISCONNECTED);
            }
            break;
        default:
            break;
    }
}

void Website::parseFirmwareData(void *parameter) {
    

    vTaskDelete(NULL);  // Delete the task once the operation is done
}

void Website::parseOneFirmwareData(void *parameter) {
    AsyncWebServerRequest *request = (AsyncWebServerRequest *)parameter;
    // Get the filename from the request context (stored in the task's parameter)
    
    vTaskDelete(NULL);  // Delete the task once the operation is done
}

void Website::handleInitialDataRequest(AsyncWebServerRequest *request) {
    JsonDocument doc;

    JsonArray firmware_list = doc["firmwareArray"].to<JsonArray>();
    for (int i = 0; i < firmwareCount; i++) {
        esp_task_wdt_reset();
        JsonObject firmwareItem = firmware_list.add<JsonObject>();

        char chipName[MAX_CHIP_NAME];
        size_t hexSize, eepSize;
        storage->getFirmwareInfo(firmwareList[i], &hexSize, &eepSize, chipName, firmwareOnSD[i]);
        firmwareItem["fileName"] = firmwareList[i];   // File name
        firmwareItem["hexSize"] = hexSize;            // .hex size
        firmwareItem["eepSize"] = eepSize;            // .eep size
        firmwareItem["chipName"] = chipName;           // Chip name
    }

    storage->getUsage();
    if (strcmp(selected_fw_name, "") == 0) {
        doc["selectedFirmware"] = "None";             // Default if not set
    } else {
        doc["selectedFirmware"] = selected_fw_name;    // Selected firmware name
    }
    doc["usedInternal"] = usedInternal;
    doc["totalInternal"] = totalInternal;
    doc["SD"] = sdcard_ok;
    if (sdcard_ok){
        doc["usedSD"] = usedSD;
        doc["totalSD"] = totalSD;
    }
    doc["engineerMode"] = engineer_mode;
    doc["HVMode"] = HV_mode;
    doc["led_brightness"] = led_brightness;
    doc["screen_brightness"] = screen_brightness;
    doc["sleep_timer"] = sleep_timer;
    doc["fwVersion"] = FW_VERSION;
    doc["name"] = deviceName;

    // Serialize and send the response
    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void Website::handleFileUpload(AsyncWebServerRequest *request, String fileName, size_t index, uint8_t *data, size_t len, bool final) {
    // Static variable to track whether we've already sent an error response
    static bool errorSent = false;
    static size_t file_size = 0;
    static bool fw_on_sd = false;
    // Handle file upload
    String firmwareName = fileName.substring(0, fileName.lastIndexOf('.'));
    if (index == 0) {
        upload_perc = 0;
        hexUsage = 0;
        memset(updiBuffer, 0, UPDI_BUFFER_SIZE);
        String storageType = request->header("X-Storage-Type");
        fw_on_sd = (storageType == "sd");
        file_size = request->contentLength();
        LOGF("Uploading file: %s with total size %d\n", fileName.c_str(), file_size);
        if (firmwareCount >= MAX_FIRMWARE_COUNT){
            // If there are already 100 firmwares, send an error response
            request->send(400, "application/json", "{\"error\":\"Maximum firmware count is 100\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (firmwareName.length() > MAX_FIRMWARE_NAME){
            // If the file name is too long, send an error response
            request->send(400, "application/json", "{\"error\":\"Maximum file name is 32 characters\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        } 
        bool isUnique = storage->isFirmwareNameUnique(firmwareName.c_str());
        if (!isUnique) {
            // If the file already exists, send an error response
            request->send(400, "application/json", "{\"error\":\"File already existed\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (!fileName.endsWith(".elf")){
            // If the file format is not elf, send an error response
            request->send(400, "application/json", "{\"error\":\"File format is not .elf\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (fw_on_sd){
            if (file_size >= totalSD- usedSD- file_size){     // leave extra file_size headroom for binary extraction
                // If the file size is too big, send an error response
                request->send(400, "application/json", "{\"error\":\"File size is too big for SD card\"}");
                errorSent = true;  // Set the flag to indicate an error has been sent
                return;  // Exit immediately to stop further processing
            }
        } else {
            if (file_size >= totalInternal - usedInternal - file_size){     // leave extra file_size headroom for binary extraction
                // If the file size is too big, send an error response
                request->send(400, "application/json", "{\"error\":\"File size is too big for internal storage\"}");
                errorSent = true;  // Set the flag to indicate an error has been sent
                return;  // Exit immediately to stop further processing
            }
        }
        
        
        errorSent = false;  // Reset the flag for a new upload session
        ADD_SCREEN(screenWindow::UPLOADING_FIRMWARE);
    }

    // If an error has already been sent, do not process the data
    if (errorSent) {
        return;  // Ignore further chunks
    }
    // write data to storage
    if (len) {
        if (hexUsage + len > UPDI_BUFFER_SIZE){
            storage->writeChunkELFFile(firmwareName.c_str(), updiBuffer, hexUsage, fw_on_sd);
            hexUsage = 0;
            LOGF("%d / %d bytes\n", index+len, file_size);
        }
        memcpy(updiBuffer + hexUsage, data, len);
        hexUsage += len;
        upload_perc = uint8_t((uint32_t)(index+len)*100/file_size);
        
    }
    if (final) {
        if (hexUsage > 0){
            storage->writeChunkELFFile(firmwareName.c_str(), updiBuffer, hexUsage, fw_on_sd);
            hexUsage = 0;
        }
        upload_perc = 100;
        LOGF("File %s uploaded successfully\n", firmwareName.c_str());
        JsonDocument doc;
        // Interpret the ELF
        ADD_SCREEN(screenWindow::BUSY);
        elf_parser->loadFile(FIRMWARE_FOLDER, firmwareName.c_str(), fw_on_sd);
        if (!elf_parser->parseELF()){
            hexUsage = 0;
            eepUsage = 0;
            doc["error"] = "Uploaded file data is broken";
            storage->deleteFirmware(firmwareName.c_str(), fw_on_sd);
        } else {
            storage->cleanELF(firmwareName.c_str(), fw_on_sd);
        }
        
        storage->listFirmware(firmwareList, &firmwareCount, firmwareOnSD);
        ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
        doc["fileName"] = firmwareName;
        doc["hexSize"] = hexUsage;           // .hex size
        doc["eepSize"] = eepUsage;           // .eep size
        doc["chipName"] = expectedChipName;          // Chip name
        
        storage->getUsage();
        doc["usedInternal"] = usedInternal;
        doc["totalInternal"] = totalInternal;
        doc["SD"] = sdcard_ok;
        if (sdcard_ok){
            doc["usedSD"] = usedSD;
            doc["totalSD"] = totalSD;
        }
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
        update_perc = 0;
        firmware_size =  request->contentLength();
        if (fileName.indexOf("firmware") != -1){
            if (Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)){
                LOGF("Uploading firmware with total size %d\n", firmware_size);
                ADD_SCREEN(screenWindow::UPDATING_DEVICE_FW);
            } else {
                ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
                LOGLN("Update Failed:");
                request->send(400, "application/json", "{\"error\":\"Firmware size too big\"}");
            }
        } else if (fileName.indexOf("littlefs") != - 1){
            if (Update.begin(UPDATE_SIZE_UNKNOWN, U_SPIFFS)){
                LOGF("Uploading SPIFFS with total size %d\n", firmware_size);
                ADD_SCREEN(screenWindow::UPDATING_DEVICE_FW);
            } else {
                ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
                LOGLN("Update Failed:");
                request->send(400, "application/json", "{\"error\":\"Firmware size too big\"}");
            }
        } else {
            ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
            LOGLN("Update Failed:");
            request->send(400, "application/json", "{\"error\":\"Invalid firmware\"}");
        }
    }
    if (!Update.hasError()) {
        // Write the incoming data to flash
        Update.write(data, len);
        
        if (final) {
            ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
            if (Update.end(true)) { // true to set the next reboot
               LOGF("Update Success: %u bytes\n", index + len);
                // Serialize and send the response
                request->send(200);
                // ADD_SCREEN(screenWindow::UPDATE_SUCCESS);
            } else {
                LOGLN("Update Failed:");
                request->send(400, "application/json", "{\"error\":\"Corrupted file\"}");
            }
        } else {
            LOGF("%d / %d bytes\n", index+len, firmware_size);
            update_perc = uint8_t((uint32_t)(index+len)*100/firmware_size);
        }
    } else {
        LOGLN("Update Failed:");
        request->send(400, "application/json", "{\"error\":\"Corrupted file\"}");
    }
}

void Website::start(void (*wifi_cb)(ServerEvent event), void (*sleep_cb)(TimerHandle_t xTimer)){
    eventCallback = wifi_cb;
    sleepCallback = sleep_cb;

    // Set the WiFi mode to access point and station
	WiFi.mode(WIFI_MODE_AP);

    WiFi.setTxPower(WIFI_POWER_19_5dBm); // Maximum power (for better range)

    esp_wifi_set_ps(WIFI_PS_NONE);      // turn off power save mode

    // Configure a static IP in AP mode
    WiFi.softAPConfig(local_IP, gateway, subnet);
    
    // Start the WiFi Access Point
    WiFi.softAP(deviceName, WIFI_PASS, WIFI_CHANNEL, 0, MAX_CLIENT);

    // Attach WiFi event handler for client connection
    WiFi.onEvent(handleWiFiEvent);

    snprintf(localIP, MAX_IP_LEN, "%u.%u.%u.%u", local_IP[0], local_IP[1], local_IP[2], local_IP[3]); 
    snprintf(localIPURL, MAX_IP_LEN, "http://%s", localIP);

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
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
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

    website->on("/favicon.png", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(LittleFS, "/web/favicon.png", "image/png");
    });

    website->on("/logo.svg", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(LittleFS, "/web/logo.svg", "image/svg+xml");
    });

    // AJAX handlers
    website->on("/initialData", HTTP_GET, handleInitialDataRequest);

    website->on("/deleteFile", HTTP_POST, [&](AsyncWebServerRequest *request){
        LOGLN("Delete request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["del"].is<String>() && doc["sel"].is<String>() && doc["SD"].is<bool>()) {
                // Get the parameters from the JSON
                char deletedFileName[MAX_FIRMWARE_NAME];
                char selectedFileName[MAX_FIRMWARE_NAME];
                // Extract the file names from the JSON document
                strcpy(deletedFileName, doc["del"]);
                strcpy(selectedFileName, doc["sel"]);
                storage->deleteFirmware(deletedFileName, doc["SD"]);
                storage->updateSelectedFirmware(selectedFileName);
                // Prepare the JSON response
                storage->getUsage();
                doc.clear();  // Clear the previous JSON
                doc["usedInternal"] = usedInternal;
                doc["totalInternal"] = totalInternal;
                doc["SD"] = sdcard_ok;
                if (sdcard_ok){
                    doc["usedSD"] = usedSD;
                    doc["totalSD"] = totalSD;
                }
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
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["sel"].is<String>()) {
                // Get the parameters from the JSON
                strcpy(selected_fw_name, doc["sel"]);
                for (int i=0; i<firmwareCount; i++){
                    if (strcmp(selected_fw_name, firmwareList[i]) == 0){
                        selected_fw_id = i;
                    }
                }
                storage->updateSelectedFirmware(selected_fw_name);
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

    website->on("/engineerMode", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("engineer mode request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["engineer"].is<bool>()) {
                // Get the parameters from the JSON
                engineer_mode = doc["engineer"];
                storage->updateEngineerMode(engineer_mode);
                request->send(200);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    website->on("/HVMode", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("HV mode request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["HV"].is<bool>()) {
                // Get the parameters from the JSON
                HV_mode = doc["HV"];
                storage->updateHVMode(HV_mode);
                if (HV_mode){
                    digitalWrite(EN_5V, HIGH);
                } else {
                    digitalWrite(EN_5V, LOW);
                }
                request->send(200);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    website->on("/LEDBrightness", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("LED brightness request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["led_brightness"].is<int>()) {
                // Get the parameters from the JSON
                uint8_t num = doc["led_brightness"];
                if (num > 100) num = 100;
                led_brightness = num;
                storage->updateLEDBrightness(led_brightness);
                FastLED[0].showLeds(led_brightness);
                request->send(200);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    website->on("/screenBrightness", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("Screen brightness request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["screen_brightness"].is<int>()) {
                // Get the parameters from the JSON
                uint8_t num = doc["screen_brightness"];
                if (num > 100) num = 100;
                screen_brightness = num;
                storage->updateScreenBrightness(screen_brightness);
                if (current_screen.screen != screenWindow::UPDATE_ORIENTATION && current_screen.screen != screenWindow::UPDATE_BRIGHTNESS){
                    screenWindow holder = current_screen.screen;
                    ADD_SCREEN(screenWindow::UPDATE_BRIGHTNESS);
                    ADD_SCREEN(holder);
                }
                request->send(200);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    website->on("/sleepTimer", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("Sleep Timer request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["sleep_timer"].is<int>()) {
                // Get the parameters from the JSON
                uint8_t num = doc["sleep_timer"];
                if (num > 60) num = 100;
                sleep_timer = num;
                if (sleep_timer == 0){
                    if (sleepTimer != NULL) {
                        xTimerStop(sleepTimer, 0);
                        sleepTimer = NULL;
                    }
                } else {
                    if (sleepTimer != NULL){
                        xTimerChangePeriod(sleepTimer, pdMS_TO_TICKS(60000*sleep_timer), 0);
                    } else {
                        if (sleepCallback != NULL) sleepTimer = xTimerCreate("Sleep Timer", pdMS_TO_TICKS(60000*sleep_timer), pdFALSE, (void *) 0, sleepCallback);  
                        xTimerStart(sleepTimer, 0);
                    }
                }
                storage->updateSleepTimer(sleep_timer);
                request->send(200);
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

    website->on("/updateName", HTTP_POST, [](AsyncWebServerRequest *request) {
        LOGLN("udpate name request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (request->hasParam("body", true)) {
            String body = request->arg("body"); // Get the body of the request
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body); // Deserialize JSON
            if (error) {
                request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); // 400 Bad Request
                return;
            }
            // Check if the required parameters exist
            if (doc["name"].is<String>()) {
                // Get the parameters from the JSON
                const char* name = doc["name"];
                // Check if the name is not empty
                if (name != nullptr && strlen(name) > 0) {
                    if (strlen(name) > MAX_DEVICE_NAME_LEN) {
                        // If the name length exceeds MAX_DEVICE_NAME_LEN, send an error response
                        request->send(400, "application/json", "{\"error\":\"Maximum device name is 32 characters\"}"); // 400 Bad Request
                    } else {
                        // Copy the name to the deviceName char array, ensuring null termination
                        strncpy(deviceName, name, MAX_DEVICE_NAME_LEN - 1);
                        deviceName[MAX_DEVICE_NAME_LEN - 1] = '\0';  // Null-terminate the string

                        // Update the device name in storage
                        storage->updateDeviceName(deviceName);
                    }
                }
                request->send(200);
            } else {
                request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
            }
        } else {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}"); // 400 Bad Request
        }
    });

    // Start the web server
    website->begin();

    
    LOG("Website started at ");
    LOGLN(localIPURL);
}

void Website::onDNSTimerCallback(TimerHandle_t xTimer){

    dnsServer.processNextRequest();
}