#include "server.hpp"

Storage* Website::storage;
ELF_parser* Website::elf_parser;
void (*Website::eventCallback)(ServerEvent event);
void (*Website::sleepCallback)(TimerHandle_t xTimer);
char Website::localIPURL[MAX_IP_LEN+10];

void Website::handleWiFiEvent(WiFiEvent_t event) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
            if (eventCallback){
                eventCallback(ServerEvent::CONNECTED);
            }
            break;
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
            if (eventCallback){
                eventCallback(ServerEvent::DISCONNECTED);
            }
            break;
    }
}


void Website::handleFileUpload(AsyncWebServerRequest *request, String fileName, size_t index, uint8_t *data, size_t len, bool final) {
    // Static variable to track whether we've already sent an error response
    static bool errorSent = false;
    static fw_detail upload_fw = {};
    upload_fw.on_ext_storage = false;
    static size_t file_size = 0;
    static size_t bufferIdx = 0;
    static char rawFilePath[MAX_FIRMWARE_NAME + 20];
    // Handle file upload
    String fwName, fwExt;
    if (index == 0) {
        snprintf(rawFilePath, sizeof(rawFilePath), "/%s/%s", FIRMWARE_FOLDER, fileName.c_str());
        int dotIndex = fileName.lastIndexOf('.');
        fwName = fileName.substring(0, dotIndex);
        fwExt = fileName.substring(dotIndex + 1);
        upload_perc = 0;
        bufferIdx = 0;
        memset(progBuffer, 0, MAX_BUFFER_SIZE_SUPPORT);
        String storageType = request->header("X-Storage-Type");
        upload_fw.on_ext_storage = (storageType == "ext");
        file_size = request->contentLength();
        if (upload_fw.on_ext_storage){
            LOGF("Uploading file %s with total size %d to SD card\n", fileName.c_str(), file_size);
        } else {
            LOGF("Uploading file %s with total size %d to LittleFS\n", fileName.c_str(), file_size);
        }
        if (firmwareCount >= MAX_FIRMWARE_COUNT){
            // If there are already 100 firmwares, send an error response
            request->send(400, "application/json", "{\"error\":\"Maximum firmware count is 100\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (fwName.length() > MAX_FIRMWARE_NAME){
            // If the file name is too long, send an error response
            request->send(400, "application/json", "{\"error\":\"Maximum file name is 16 characters\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        } 
        strcpy(upload_fw.fwName, fwName.c_str());
        upload_fw.fwName[fwName.length()] = '\0';
        if (!strncmp(upload_fw.fwName, DUMP_FIRMWARE, strlen(DUMP_FIRMWARE))){
            // If the file already exists, send an error response
            request->send(400, "application/json", "{\"error\":\"File name starting with 'dump' is reserved\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (strcmp(upload_fw.fwName, FIRMWARE_FOLDER) == 0){
            // If the file already exists, send an error response
            request->send(400, "application/json", "{\"error\":\"File name 'firmware' is reserved\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (!storage->isFirmwareNameUnique(upload_fw.fwName)) {
            // If the file already exists, send an error response
            request->send(400, "application/json", "{\"error\":\"File name already existed\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (fwExt == "elf"){
            upload_fw.type = fileType::ELF_FORMAT;
        } else if (fwExt == "out"){
            upload_fw.type = fileType::OUT_FORMAT;
        } else if (fwExt == "hex"){
            upload_fw.type = fileType::HEX_FORMAT;
        } else {
            // If the file format is not supported, send an error response
            request->send(400, "application/json", "{\"error\":\"File format is not supported\"}");
            errorSent = true;  // Set the flag to indicate an error has been sent
            return;  // Exit immediately to stop further processing
        }
        if (upload_fw.on_ext_storage){
            if (file_size >= totalExternal- usedExternal- file_size/4){     // leave extra file_size headroom for binary extraction
                // If the file size is too big, send an error response
                request->send(400, "application/json", "{\"error\":\"File size is too big for SD card\"}");
                errorSent = true;  // Set the flag to indicate an error has been sent
                return;  // Exit immediately to stop further processing
            }
        } else {
            if (file_size >= totalInternal - usedInternal - file_size/4){     // leave extra file_size headroom for binary extraction
                // If the file size is too big, send an error response
                request->send(400, "application/json", "{\"error\":\"File size is too big for internal storage\"}");
                errorSent = true;  // Set the flag to indicate an error has been sent
                return;  // Exit immediately to stop further processing
            }
        }
        errorSent = false;  // Reset the flag for a new upload session
        ADD_SCREEN(screenWindow::UPLOADING_FILE);
    }

    // If an error has already been sent, do not process the data
    if (errorSent) {
        return;  // Ignore further chunks
    }
    // write data to storage
    if (len) {
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (bufferIdx + len > MAX_BUFFER_SIZE_SUPPORT){
            if (!storage->writeChunkRawFile(rawFilePath, progBuffer, bufferIdx, upload_fw.on_ext_storage)){
                if (upload_fw.on_ext_storage){
                    if (file_size >= totalExternal- usedExternal- file_size){     // leave extra file_size headroom for binary extraction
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
            }
            bufferIdx = 0;
            LOGF("%d / %d bytes\n", index+len, file_size);
        }
        memcpy(progBuffer + bufferIdx, data, len);
        bufferIdx += len;
        upload_perc = uint8_t((uint32_t)(index+len)*100/file_size);
        
    }
    if (final) {
        if (bufferIdx > 0){
            if (!storage->writeChunkRawFile(rawFilePath, progBuffer, bufferIdx, upload_fw.on_ext_storage)){
                if (upload_fw.on_ext_storage){
                    if (file_size >= totalExternal- usedExternal- file_size){     // leave extra file_size headroom for binary extraction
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
            }
            bufferIdx = 0;
        }
        upload_perc = 100;
        LOGF("File %s uploaded successfully\n", upload_fw.fwName);
        JsonDocument doc;
        // Interpret the Raw file
        upload_fw.on_ext_storage = upload_fw.on_ext_storage;
        strcpy(selected_fw_name, upload_fw.fwName);
        ADD_SCREEN(screenWindow::PROCESSING_FILE);
        if (!elf_parser->extract(&upload_fw, process_perc)){
            doc["error"] = "Uploaded file data is broken";
            storage->deleteFirmware(&upload_fw);
        } 
        storage->cleanRawFile(rawFilePath, upload_fw.on_ext_storage);
        strcpy(selected_fw_name, firmwareList[selected_fw_id].fwName);
        storage->listFirmware(firmwareList, &firmwareCount);
        ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
        doc["fileName"] = upload_fw.fwName;
        doc["chipName"] = upload_fw.chipName; 
        doc["hexSize"] = upload_fw.hexSize;           
        doc["eepSize"] = upload_fw.eepSize;
        doc["usrSize"] = upload_fw.usrSize;           
        doc["fuseSize"] = upload_fw.fuseSize;
        doc["lockSize"] = upload_fw.lockSize;         
        
        storage->getUsage();
        doc["usedInt"] = usedInternal;
        doc["totalInt"] = totalInternal;
        doc["extPlug"] = ext_card_plug;
        doc["extStatus"] = static_cast<uint8_t>(ext_card_status);
        if (ext_card_status == SDStatus::SUCCESS){
            doc["usedExt"] = usedExternal;
            doc["totalExt"] = totalExternal;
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
        upload_perc = 0;
        firmware_size =  request->contentLength();
        if (fileName.indexOf("firmware") != -1){
            if (Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)){
                LOGF("Uploading firmware with total size %d\n", firmware_size);
                ADD_SCREEN(screenWindow::UPLOADING_FILE);
            } else {
                ADD_SCREEN(screenWindow::BROWSER_ACCESSED);
                LOGLN("Update Failed:");
                request->send(400, "application/json", "{\"error\":\"Firmware size too big\"}");
            }
        } else if (fileName.indexOf("littlefs") != - 1){
            if (Update.begin(UPDATE_SIZE_UNKNOWN, U_SPIFFS)){
                LOGF("Uploading SPIFFS with total size %d\n", firmware_size);
                ADD_SCREEN(screenWindow::UPLOADING_FILE);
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
            upload_perc = uint8_t((uint32_t)(index+len)*100/firmware_size);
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
    WiFi.setSleep(false);
    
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
        request->send(LittleFS, "/web/index.html", "text/html");
	});
    website->on("/styles.min.css", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(LittleFS, "/web/styles.min.css", "text/css");
    });
    website->on("/scripts.min.js", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(LittleFS, "/web/scripts.min.js", "application/javascript");
    });

    website->on("/favicon.png", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(LittleFS, "/web/favicon.png", "image/png");
    });

    website->on("/logo.svg", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(LittleFS, "/web/logo.svg", "image/svg+xml");
    });

    // AJAX handlers
    website->on("/uploadFile", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("upload request finish");
    }, handleFileUpload);

    website->on("/updateParam", HTTP_POST, [](AsyncWebServerRequest *request){
        LOGLN("Update parameters request");
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);

        if (!request->hasParam("body", true)) {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}");
            return;
        }

        String body = request->arg("body");
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, body);
        if (error) {
            request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
            return;
        }
        bool valid = false;
        // Engineer mode
        if (doc[ENGINEER_MODE].is<bool>()) {
            engineer_mode = doc[ENGINEER_MODE];
            storage->updateBool(ENGINEER_MODE, engineer_mode);
            valid = true;
        }

        // Mode
        if (doc[PROG_MODE].is<int>()) {
            uint8_t num = doc[PROG_MODE];
            if (num > 1) num = 0; // Only 0 and 1 are valid
            prog_mode = num;
            storage->updateChar(PROG_MODE, static_cast<char>(prog_mode));
            valid = true;
        }

        // Protocol
        if (doc[PROG_PROTOCOL].is<int>()) {
            uint8_t num = doc[PROG_PROTOCOL];
            if (num > static_cast<uint8_t>(protocolType::ENUM_MAX)) num = 0; // Only 0, 1, and 2 are valid
            prog_protocol = num;
            storage->updateChar(PROG_PROTOCOL, static_cast<char>(prog_protocol));
            valid = true;
        }

        // Prog Clock
        if (doc[PROG_CLK].is<int>()) {
            uint8_t num = doc[PROG_CLK];
            uint8_t maxFreq = prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].maxFreq_100KHz;
            uint8_t minFreq = prog_protocol_settings[static_cast<uint8_t>(prog_protocol)].minFreq_100KHz;
            if (num > maxFreq) num = maxFreq;
            if (num < minFreq) num = minFreq;
            prog_clk_100KHz = num;
            storage->updateChar(PROG_CLK, prog_clk_100KHz);
            valid = true;
        }

        // Prog Volt select
        if (doc[PROG_VOLT_SELECT].is<int>()) {
            uint8_t num = doc[PROG_VOLT_SELECT];
            if (num > 4) num = 0;
            prog_volt_idx = num;
            storage->updateChar(PROG_VOLT_SELECT, prog_volt_idx);
            if (prog_volt_idx < sizeof(presetVolt)/sizeof(presetVolt[0])){
                prog_volt = presetVolt[prog_volt_idx];
            } else {
                prog_volt = cusVolt;
            }
            pot_steps = pot.getStep(R_POT(prog_volt));
            valid = true;
        }

        // Custom Volt select
        if (doc[CUS_VOLT].is<float>()) {
            float num = doc[CUS_VOLT];
            if (num < 1.2) num = 1.2;
            if (num > 5.5) num = 5.5;
            cusVolt = num;
            storage->updateFloat(CUS_VOLT, cusVolt);
            
            valid = true;
        }

        // LED Brightness
        if (doc[LED_BRIGHTNESS].is<int>()) {
            uint8_t num = doc[LED_BRIGHTNESS];
            if (num > 100) num = 100;
            led_brightness = num;
            storage->updateChar(LED_BRIGHTNESS, led_brightness);
            xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::WIFI), eSetValueWithOverwrite);
            valid = true;
        }

        // LED brightness
        if (doc[LED_BRIGHTNESS].is<int>()) {
            uint8_t num = doc[LED_BRIGHTNESS];
            if (num > 100) num = 100;
            led_brightness = num;
            storage->updateChar(LED_BRIGHTNESS, led_brightness);
            xTaskNotify(led_taskTH, static_cast<uint32_t>(ledStatus::WIFI), eSetValueWithOverwrite);
            valid = true;
        }

        // Screen brightness
        if (doc[SCREEN_BRIGHTNESS].is<int>()) {
            uint8_t num = doc[SCREEN_BRIGHTNESS];
            if (num > 100) num = 100;
            screen_brightness = num;
            storage->updateChar(SCREEN_BRIGHTNESS, screen_brightness);
            if (current_screen != screenWindow::UPDATE_ORIENTATION &&
                current_screen != screenWindow::UPDATE_BRIGHTNESS) {
                screenWindow holder = current_screen;
                ADD_SCREEN(screenWindow::UPDATE_BRIGHTNESS);
                ADD_SCREEN(holder);
            }
            valid = true;
        }

        // Sleep timer
        if (doc[SLEEP_TIMER].is<int>()) {
            uint8_t num = doc[SLEEP_TIMER];
            if (num > 60) num = 60;
            sleep_timer = num;

            if (sleep_timer == 0) {
                if (sleepTimer != NULL) {
                    xTimerStop(sleepTimer, 0);
                    sleepTimer = NULL;
                }
            } else {
                if (sleepTimer != NULL) {
                    xTimerChangePeriod(sleepTimer, pdMS_TO_TICKS(60000 * sleep_timer), 0);
                } else {
                    if (sleepCallback != NULL)
                        sleepTimer = xTimerCreate("Sleep Timer", pdMS_TO_TICKS(60000 * sleep_timer), pdFALSE, (void *)0, sleepCallback);
                    xTimerStart(sleepTimer, 0);
                }
            }

            storage->updateChar(SLEEP_TIMER, sleep_timer);
            valid = true;
        }

        // Auto Prog Delay
        if (doc[AUTO_PROG_DELAY].is<int>()) {
            uint16_t num = doc[AUTO_PROG_DELAY];
            if (num > 3000) num = 3000;
            auto_prog_delay_ms = num;
            storage->updateInt(AUTO_PROG_DELAY, auto_prog_delay_ms);
            valid = true;
        }

        // Audio Volume
        if (doc[AUDIO_VOLUME].is<int>()) {
            uint8_t num = doc[AUDIO_VOLUME];
            if (num > 100) num = 100;
            audio_volume = num;
            storage->updateChar(AUDIO_VOLUME, audio_volume);
            xTaskNotify(audio_taskTH, static_cast<uint32_t>(audioSFX::TEST_VOLUME), eSetValueWithOverwrite);
            valid = true;
        }

        // Device name
        if (doc[DEVICE_NAME].is<String>()) {
            const char* name = doc[DEVICE_NAME];
            if (name != nullptr && strlen(name) > 0) {
                if (strlen(name) > MAX_DEVICE_NAME_LEN) {
                    request->send(400, "application/json", "{\"error\":\"Maximum device name is 32 characters\"}");
                    return;
                }
                strncpy(deviceName, name, MAX_DEVICE_NAME_LEN - 1);
                deviceName[MAX_DEVICE_NAME_LEN - 1] = '\0';
                storage->updateString(DEVICE_NAME, deviceName);
                valid = true;
            }
        }

        if (valid) {
            request->send(200);
        } else {
            request->send(400, "application/json", "{\"error\":\"Missing or invalid parameters\"}");
        }
    });

    website->on("/action", HTTP_POST, [&](AsyncWebServerRequest *request){
        if (sleepTimer != NULL) xTimerReset(sleepTimer, 0);
        if (!request->hasParam("body", true)) {
            request->send(400, "application/json", "{\"error\":\"No body in request\"}");
            return;
        }
        String body = request->arg("body");
        JsonDocument doc;
        String response;
        DeserializationError error = deserializeJson(doc, body);
        if (error) {
            request->send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
            return;
        }
        // action type
        if (doc["type"].is<int>()) {
            uint8_t type = doc["type"];
            switch (static_cast<ActionType>(type)){
                case ActionType::RESET: 
                    LOGLN("Reset request");
                    ESP.restart();
                break;

                case ActionType::FETCH_DATA:
                {
                    LOGLN("Fetch request");
                    doc.clear();  // Clear the request JSON
                    JsonArray firmware_list = doc["firmwareArray"].to<JsonArray>();
                    for (int i = 0; i < firmwareCount; i++) {
                        esp_task_wdt_reset();
                        JsonObject firmwareItem = firmware_list.add<JsonObject>();

                        firmwareItem["fileName"] = firmwareList[i].fwName;   
                        firmwareItem["chipName"] = firmwareList[i].chipName; 
                        firmwareItem["hexSize"] = firmwareList[i].hexSize;   
                        firmwareItem["eepSize"] = firmwareList[i].eepSize;   
                        firmwareItem["usrSize"] = firmwareList[i].usrSize; 
                        firmwareItem["fuseSize"] = firmwareList[i].fuseSize;
                        firmwareItem["lockSize"] = firmwareList[i].lockSize;
                        firmwareItem["onExt"] = firmwareList[i].on_ext_storage;
                    }

                    storage->getUsage();
                    if (strcmp(selected_fw_name, "") == 0) {
                        doc["selectedFirmware"] = "None";             // Default if not set
                    } else {
                        doc["selectedFirmware"] = selected_fw_name;    // Selected firmware name
                    }
                    doc["usedInt"] = usedInternal;
                    doc["totalInt"] = totalInternal;
                    doc["extPlug"] = ext_card_plug;
                    doc["extStatus"] = static_cast<uint8_t>(ext_card_status);
                    if (ext_card_status == SDStatus::SUCCESS){
                        doc["usedExt"] = usedExternal;
                        doc["totalExt"] = totalExternal;
                    }
                    doc[ENGINEER_MODE] = engineer_mode;
                    doc[PROG_MODE] = prog_mode;
                    doc[PROG_PROTOCOL] = prog_protocol;
                    doc[PROG_CLK] = prog_clk_100KHz;
                    doc[PROG_VOLT_SELECT] = prog_volt_idx;
                    doc[CUS_VOLT] = cusVolt;
                    doc[LED_BRIGHTNESS] = led_brightness;
                    doc[SCREEN_BRIGHTNESS] = screen_brightness;
                    doc[SLEEP_TIMER] = sleep_timer;
                    doc[AUTO_PROG_DELAY] = auto_prog_delay_ms;
                    doc[AUDIO_VOLUME] = audio_volume;
                    doc["fwVersion"] = FW_VERSION;
                    doc[DEVICE_NAME] = deviceName;
                    serializeJson(doc, response);
                    request->send(200, "application/json", response);
                }
                break;

                case ActionType::SELECT_FW:
                    LOGLN("Select firmware request");
                    // Check if the required parameters exist
                    if (doc[SELECTED_FIRMWARE].is<String>()) {
                        // Get the parameters from the JSON
                        for (int i=0; i<firmwareCount; i++){
                            if (strcmp(doc[SELECTED_FIRMWARE], firmwareList[i].fwName) == 0){
                                selected_fw_id = i;
                                strcpy(selected_fw_name, doc[SELECTED_FIRMWARE]);
                                storage->updateString(SELECTED_FIRMWARE, selected_fw_name);
                                request->send(200);
                                return;
                            }
                        }
                        request->send(400, "application/json", "{\"error\":\"Firmware does not exist\"}");
                    } else {
                        request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
                    }
                break;

                case ActionType::RENAME_CHIPNAME:
                    LOGLN("Rename chip name request");    
                    // Check if the required parameters exist
                    if (doc[SELECTED_FIRMWARE].is<String>()) {
                        // Get the parameters from the JSON
                        for (int i=0; i<firmwareCount; i++){
                            if (strcmp(doc[SELECTED_FIRMWARE], firmwareList[i].fwName) == 0){
                                if (doc[CHIP_NAME].is<String>()){
                                    strcpy(firmwareList[i].chipName, doc[CHIP_NAME]);
                                    storage->updateChipName(&firmwareList[i]);
                                    request->send(200);
                                    return;
                                } else {
                                    request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
                                }
                            }
                        }
                    } else {
                        request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
                    }
                break;

                case ActionType::DELETE_FW:
                    LOGLN("Delete firmware request");    
                    // Check if the required parameters exist
                    if (doc["del"].is<String>() && doc[SELECTED_FIRMWARE].is<String>() && doc["onExt"].is<bool>()) {
                        // Get the parameters from the JSON
                        char selectedFileName[MAX_FIRMWARE_NAME];
                        // Extract the file names from the JSON document
                        strcpy(selectedFileName, doc[SELECTED_FIRMWARE]);
                        fw_detail delete_fw = {};
                        strncpy(delete_fw.fwName, doc["del"], MAX_FIRMWARE_NAME+1);
                        delete_fw.on_ext_storage = doc["onExt"];
                        storage->deleteFirmware(&delete_fw);
                        firmwareCount --;
                        storage->updateString(SELECTED_FIRMWARE, selectedFileName);
                        for (int i=0; i<firmwareCount; i++){
                            if (strcmp(selected_fw_name, firmwareList[i].fwName) == 0){
                                selected_fw_id = i;
                                break;
                            }
                        }
                        // Prepare the JSON response
                        storage->getUsage();
                        doc.clear();  // Clear the request JSON
                        doc["usedInt"] = usedInternal;
                        doc["totalInt"] = totalInternal;
                        doc["extPlug"] = ext_card_plug;
                        doc["extStatus"] = static_cast<uint8_t>(ext_card_status);
                        if (ext_card_status == SDStatus::SUCCESS){
                            doc["usedExt"] = usedExternal;
                            doc["totalExt"] = totalExternal;
                        }
                        // Send the JSON response back to the client
                        serializeJson(doc, response);
                        request->send(200, "application/json", response);
                    } else {
                        request->send(400, "application/json", "{\"error\":\"Missing parameters\"}"); // 400 Bad Request
                    }
                break;

                case ActionType::FORMAT_CARD:
                    if (ext_card_plug && (ext_card_status == SDStatus::SUCCESS || ext_card_status == SDStatus::MOUNT_FAIL)){
                        xTaskNotify(storage_taskTH, static_cast<uint8_t>(storageAction::FORMAT_SD), eSetValueWithoutOverwrite);
                        request->send(200);
                    } else {
                        request->send(400, "application/json", "{\"error\":\"No external storage detected\"}");
                    }
                break;

                default:
                    request->send(400, "application/json", "{\"error\":\"Unknown action\"}");
            }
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