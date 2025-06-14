#include "screen.hpp"

uint16_t Screen::indexOfLastCharFitInField(const char* text, uint16_t width_field) {
    uint16_t index = 0;
    uint8_t charLength = 0;
    uint8_t lastCharLength = 0;
    char copied[strlen(text)+1] = "";
    while (text[index] != '\0') {
        charLength = lengthOfCurrentChar(text[index]);
        strncpy(copied, text, index + charLength);
        copied[index + charLength + 1] = '\0';
        if (u8g2.getUTF8Width(copied) > width_field){
            break;
        }
        index += charLength;
        lastCharLength = charLength;
    }
    return index - lastCharLength;
}

uint16_t Screen::indexOfFirstCharOutsideField(const char* text, uint16_t width_field) {
    uint16_t index = indexOfLastCharFitInField(text, width_field);
    if (index == 0 && pixelLengthOfCurrentChar(text, 0, lengthOfCurrentChar(text[0])) > width_field){
        return 0;   // the width field is even shorter than the first char in string
    }
    return index + lengthOfCurrentChar(text[index]);
}


uint8_t Screen::lengthOfCurrentChar(const char byte){
    if ((byte & 0x80) == 0x00) {
        // Single-byte character
        return 1;
    } else if ((byte & 0xE0) == 0xC0) {
        // Two-byte character
        return 2;
    } else if ((byte & 0xF0) == 0xE0) {
        // Three-byte character
        return 3;
    } else if ((byte & 0xF8) == 0xF0) {
        // Four-byte character
        return 4;
    }
    return 1;
}

uint16_t Screen::pixelLengthOfCurrentChar(const char* text, uint16_t index, uint8_t lengthOfChar){
    char substring[lengthOfChar + 1];
    strncpy(substring, text + index, lengthOfChar);
    substring[lengthOfChar] = '\0';
    return u8g2.getUTF8Width(substring);          
}

uint16_t Screen::occupiedHeight(const char* text, uint16_t screen_width) {
    uint16_t occupied_height = 0;  // Start with one line
    std::string buffer_line = "";
    std::string future_buffer = "";
    uint16_t index = 0;
    uint8_t lengthOfChar = 0;
    uint8_t lengthOfLastChar = 0;
    while (text[index] != '\0'){
        lengthOfChar = lengthOfCurrentChar(text[index]);
        future_buffer = buffer_line + std::string(text + index, text + index + lengthOfChar);
        // line will overflow if adding current char
        if (u8g2.getUTF8Width(future_buffer.c_str()) > screen_width){
            if (text[index] == ' '){    // current char is space so ignore it
                occupied_height += CHAR_HEIGHT;
                buffer_line = "";
            } else {
                uint16_t sub_index = 0;
                size_t lastSpace = buffer_line.find_last_of(" ");
                if (lastSpace != std::string::npos){      // keep the longest complete sentence
                    buffer_line = buffer_line.substr(lastSpace+1);
                    occupied_height += CHAR_HEIGHT;                    
                } else {                            // this is a long word so we print all
                    buffer_line = "";
                    occupied_height += CHAR_HEIGHT;
                }
            }
        }
        for (int i=0; i < lengthOfChar; i++){
            buffer_line.push_back(text[index+i]);
        }
        index += lengthOfChar;
        lengthOfLastChar = lengthOfChar;
    }
    if (buffer_line != ""){
        occupied_height += CHAR_HEIGHT;
    } 
    return occupied_height;
}


void Screen::printScrollHorizontalTextInRestrictedArea(const char* text, const int16_t left_x_raw, const int16_t right_x_raw, const int16_t y_center, uint16_t &cursor){
    int left_x = left_x_raw + 1;
    int right_x = right_x_raw - 1;
    int16_t y = y_center - CHAR_HEIGHT/2;
    uint8_t width_field = right_x - left_x;
    
    // std::string processedText = filterNonPrintableChar(raw_text);
    // char text[processedText.length() + 1];
    // strcpy(text, processedText.c_str());
    uint16_t string_pixel_length = u8g2.getUTF8Width(text);
    display->fillRect(left_x_raw, y, right_x_raw - left_x_raw, CHAR_HEIGHT, SH110X_BLACK);
    if (width_field <= 0){
        return;
    }
    if (string_pixel_length > (right_x_raw - 1) - (left_x_raw + 1)){
        cursor ++;
        if (cursor > width_field){
            if (cursor >= string_pixel_length+width_field){
                cursor = 0;
            } else {
                // find the width of split char + any space between 2 adjacent chars
                uint8_t indexOfBeforeSplitChar = indexOfLastCharFitInField(text, cursor-width_field);
                uint16_t lengthOfBeforeSplitChar = lengthOfCurrentChar(text[indexOfBeforeSplitChar]);
                uint16_t indexOfSplitChar = indexOfBeforeSplitChar + lengthOfCurrentChar(text[indexOfBeforeSplitChar]);
                std::string beforeSplitString = std::string(text, text + indexOfSplitChar + 1);
                if (indexOfBeforeSplitChar == 0 && pixelLengthOfCurrentChar(text, 0, lengthOfBeforeSplitChar) > cursor-width_field){
                    indexOfSplitChar = 0;   // the width field is even shorter than the first char in string
                } else {
                    if (u8g2.getUTF8Width(beforeSplitString.c_str()) == cursor - width_field){
                        indexOfSplitChar = indexOfBeforeSplitChar;
                    }
                }
                uint8_t lengthOfSplitChar = lengthOfCurrentChar(text[indexOfSplitChar]);
                uint16_t sub_cursor = indexOfSplitChar + lengthOfSplitChar;
                std::string sub_string = std::string(text + sub_cursor);
                // find pixel length of cutOutString
                uint16_t lengthOfAfterSplitChar = lengthOfCurrentChar(text[sub_cursor]);
                char cutOutString[sub_cursor + lengthOfAfterSplitChar + 1];
                strncpy(cutOutString, text, sub_cursor + lengthOfAfterSplitChar);
                cutOutString[sub_cursor + lengthOfAfterSplitChar] = '\0';

                // find the cursor x
                uint16_t cursor_x = right_x - (cursor + pixelLengthOfCurrentChar(text, sub_cursor, lengthOfAfterSplitChar) - u8g2.getUTF8Width(cutOutString));
                u8g2.setCursor(cursor_x + PRINT_OFFSET_X, y + PRINT_OFFSET_Y);
                if (u8g2.getUTF8Width(sub_string.c_str()) > left_x-cursor_x){
                    uint16_t lastCharIndex = indexOfFirstCharOutsideField(sub_string.c_str(), width_field-cursor_x+left_x);
                    std::string sub_text = sub_string.substr(0, lastCharIndex);
                    u8g2.print(sub_text.c_str());
                } else {
                    u8g2.print(&text[sub_cursor]);
                }
            }
        } else {
            u8g2.setCursor(right_x-cursor+PRINT_OFFSET_X,y+PRINT_OFFSET_Y);
            uint16_t indexEndOfString = indexOfFirstCharOutsideField(text, cursor);
            std::string sub_text = std::string(text, indexEndOfString);
            uint8_t indexOfSplitChar = indexOfFirstCharOutsideField(sub_text.c_str(), cursor);
            u8g2.print(sub_text.substr(0, indexOfSplitChar).c_str());
        }
    } else {
        u8g2.setCursor((width_field-string_pixel_length)/2+left_x+PRINT_OFFSET_X,y+PRINT_OFFSET_Y); 
        if (string_pixel_length > width_field){
            uint16_t indexOfSplitChar = indexOfFirstCharOutsideField(text, width_field);
            std::string sub_text = std::string(text, indexOfSplitChar);
            u8g2.setCursor((width_field-string_pixel_length)/2+left_x+PRINT_OFFSET_X,y+PRINT_OFFSET_Y); 
            u8g2.print(sub_text.c_str());
        } else {
            u8g2.print(text);
        }
        
    }
}

void Screen::printScrollVerticalTextInRestrictedArea(const char* text, const int16_t left_x_raw, const int16_t right_x_raw, const int16_t top_y_raw, const int16_t bottom_y, uint16_t &cursor_vertical){
    int16_t left_x = left_x_raw + 1;
    int16_t right_x = right_x_raw - 1;
    int16_t top_y = top_y_raw;
    uint8_t width_field = right_x - left_x;
    uint8_t height_field = bottom_y - top_y;
    int16_t current_cursor = top_y;
    std::string buffer_line = "";
    std::string future_buffer = "";
    uint8_t index = 0;
    uint8_t height_occupied_text = occupiedHeight(text, width_field);
    uint8_t lengthOfChar = 0;
    uint8_t lengthOfLastChar = 0;
    display->fillRect(left_x, top_y, width_field, height_field, SH110X_BLACK);
    // the entire string may fit in 1 screen
    if (height_occupied_text <= height_field){ 
        current_cursor = top_y + (height_field - height_occupied_text)/2;
    } else {
        current_cursor = bottom_y-cursor_vertical-(height_field%CHAR_HEIGHT);
        cursor_vertical += 2;
        if (current_cursor + height_occupied_text - CHAR_HEIGHT < top_y){
            cursor_vertical = 0;
        }
    }
    while (text[index] != '\0'){
        lengthOfChar = lengthOfCurrentChar(text[index]);
        future_buffer = buffer_line + std::string(text + index, text + index + lengthOfChar);
        if (u8g2.getUTF8Width(future_buffer.c_str()) > width_field){
            if (text[index] == ' '){    // current char is space so ignore it
                if (current_cursor >= top_y && current_cursor + CHAR_HEIGHT <= bottom_y){
                    u8g2.setCursor(left_x + (width_field - u8g2.getUTF8Width(buffer_line.c_str()))/2+PRINT_OFFSET_X, current_cursor + PRINT_OFFSET_Y);
                    u8g2.print(buffer_line.c_str());
                }
                buffer_line = "";
                current_cursor += CHAR_HEIGHT;
                index += lengthOfChar;
                lengthOfLastChar = lengthOfChar;
                continue;
            } else {
                uint16_t sub_index = 0;
                size_t lastSpace = buffer_line.find_last_of(" ");
                if (lastSpace != std::string::npos){      // keep the longest complete sentence by removing trailing space
                    std::string current_line = buffer_line.substr(0, lastSpace);
                    size_t lastNonSpace = current_line.find_last_not_of(" \t\r\n");
                    if (lastNonSpace != std::string::npos) {
                       current_line = current_line.substr(0, lastNonSpace + 1);
                    }
                    if (current_cursor >= top_y && current_cursor + CHAR_HEIGHT <= bottom_y){
                        u8g2.setCursor(left_x + (width_field - u8g2.getUTF8Width(current_line.c_str()))/2+PRINT_OFFSET_X, current_cursor + PRINT_OFFSET_Y);
                        u8g2.print(current_line.c_str());
                    }
                    buffer_line = buffer_line.substr(lastSpace+1);
                } else {                            // this is a long word so we print all
                    if (current_cursor >= top_y && current_cursor + CHAR_HEIGHT <= bottom_y){
                        u8g2.setCursor(left_x + (width_field - u8g2.getUTF8Width(buffer_line.c_str()))/2+PRINT_OFFSET_X, current_cursor + PRINT_OFFSET_Y);
                        u8g2.print(buffer_line.c_str());
                    }   
                    buffer_line = "";
                }
            }
            current_cursor += CHAR_HEIGHT;
        }
        for (int i=0; i < lengthOfChar; i++){
            buffer_line.push_back(text[index+i]);
        }
        index += lengthOfChar;
        lengthOfLastChar = lengthOfChar;
    }
    // process whatever left over in buffer_line
    if (buffer_line != ""){
        size_t lastNonSpace = buffer_line.find_last_not_of(" \t\r\n");
        if (lastNonSpace != std::string::npos) {
            buffer_line = buffer_line.substr(0, lastNonSpace + lengthOfCurrentChar(text[lastNonSpace]));
        }
        if (current_cursor >= top_y && current_cursor + CHAR_HEIGHT <= bottom_y){
            u8g2.setCursor(left_x + (width_field - u8g2.getUTF8Width(buffer_line.c_str()))/2+PRINT_OFFSET_X, current_cursor + PRINT_OFFSET_Y);
            u8g2.print(buffer_line.c_str());
        }
    }
}

void Screen::displayPointToLine(uint16_t &frame){
    display->clearDisplay();
    display->drawRoundRect(frame,SCREEN_HEIGHT/2-1, (SCREEN_WIDTH/2-frame)*2, 3, 5, SH110X_WHITE);
    display->display();
}

void Screen::displayLineToRect(uint16_t &frame){
    display->fillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT/2-frame, SH110X_BLACK);
    display->fillRect(0, SCREEN_HEIGHT/2+frame+1, SCREEN_WIDTH, SCREEN_HEIGHT/2-frame, SH110X_BLACK);
    display->drawRoundRect(-1, SCREEN_HEIGHT/2-1-frame, SCREEN_WIDTH+2, 3+frame*2, 5, SH110X_WHITE);
    display->display();
}

void Screen::turnOffScreen(){
    Wire.beginTransmission(0x3C);
    Wire.write(0x00);
    Wire.write(SH110X_DISPLAYOFF);
    Wire.endTransmission();
}

void Screen::setOrientation(const bool flipped){
    if (flipped){
        display->setRotation(2);
    } else {
        display->setRotation(0);
    }
    display->display();
}

void Screen::refresh(){
    display->display();
}

void Screen::clearDisplay(){
    display->clearDisplay();
}

void Screen::setContrast(const uint8_t val){
    display->setContrast(val*2.55);
}

void Screen::displayProcessingFile(uint8_t &frame){
    display->fillRect((SCREEN_WIDTH-64)/2 ,(SCREEN_HEIGHT-64)/2, 64, 64, SH110X_BLACK);
    frame %= sizeof(processing)/sizeof(processing[0]);
    display->drawBitmap((SCREEN_WIDTH-64)/2, (SCREEN_HEIGHT-64)/2, processing[frame], 64, 64, SH110X_WHITE);
    frame++;
}

void Screen::showStatusBar(){
    display->fillRect(0, 0, SCREEN_WIDTH, 16, SH110X_BLACK);
    // battery icon (left most)
    display->drawRoundRect(0 ,2, 20, 12, 1, SH110X_WHITE);
    display->fillRect(20, 4, 2, 8, SH110X_WHITE);
    display->fillRect(1, 3, 18*battery_level/100, 10, SH110X_WHITE);
    if (battery_level>0){
        u8g2.setCursor(24+PRINT_OFFSET_X, PRINT_OFFSET_Y);
        u8g2.print(String(battery_level)+"%");
    } else {
        // crossbar
        display->drawLine(1, 3, 19, 13, SH110X_WHITE);
        display->drawLine(19, 3, 1, 13, SH110X_WHITE);
    }
    uint8_t status_count = 0;
    // WiFi mode icon
    if (wifi_mode){
        display->drawBitmap(SCREEN_WIDTH-16, 0, wifi_icon, 16, 16, SH110X_WHITE);
        status_count ++;
    } else {
        // debug icon
        if (engineer_mode){
            display->drawBitmap(SCREEN_WIDTH-16-20*status_count, 0, debug_icon, 16, 16, SH110X_WHITE);
            status_count ++;
        }
    }
    // plug status
    if (usb_connected){
        display->drawBitmap(SCREEN_WIDTH-16-20*status_count, 0, plug_status_icon, 16, 16, SH110X_WHITE);
        status_count ++;
    }
    //  charging status 
    if (charging){
        display->drawBitmap(SCREEN_WIDTH-16-20*status_count+4, 0, charging_status_icon, 16, 16, SH110X_WHITE);
        status_count ++;
    }   
    // sd card
    if (ext_card_plug){
        // height: 13px, width: 10px
        display->drawFastHLine(SCREEN_WIDTH-8-20*status_count, 14, 10, SH110X_WHITE);   // bottom edge
        display->drawFastVLine(SCREEN_WIDTH-8-20*status_count+10, 0, 15, SH110X_WHITE);       // right edge
        display->drawFastVLine(SCREEN_WIDTH-8-20*status_count, 4, 10, SH110X_WHITE);    // left edge
        display->drawFastHLine(SCREEN_WIDTH-8-20*status_count+4, 0, 6, SH110X_WHITE);   // top edge
        display->drawLine(SCREEN_WIDTH-8-20*status_count, 4, SCREEN_WIDTH-8-20*status_count+4, 0, SH110X_WHITE); // top edge
        display->drawFastVLine(SCREEN_WIDTH-8-20*status_count+4, 2, 2, SH110X_WHITE);   // first tap
        display->drawFastVLine(SCREEN_WIDTH-8-20*status_count+6, 2, 2, SH110X_WHITE);   // second tap
        display->drawFastVLine(SCREEN_WIDTH-8-20*status_count+8, 2, 2, SH110X_WHITE);   // third tap
        switch (ext_card_status){
            case SDStatus::SUCCESS: // check mark
                display->drawLine(SCREEN_WIDTH-8-20*status_count + 2, 9, SCREEN_WIDTH-8-20*status_count+4, 11, SH110X_WHITE);
                display->drawLine(SCREEN_WIDTH-8-20*status_count + 4, 11, SCREEN_WIDTH-8-20*status_count+8, 7, SH110X_WHITE); 
            break;

            case SDStatus::MOUNT_FAIL:  // exclamation
                display->drawFastVLine(SCREEN_WIDTH-8-20*status_count + 5, 6, 4, SH110X_WHITE);
                display->drawPixel(SCREEN_WIDTH-8-20*status_count + 5, 11, SH110X_WHITE);
            break;

            case SDStatus::NO_CARD:     // X
                display->drawLine(SCREEN_WIDTH-8-20*status_count + 3, 11, SCREEN_WIDTH-8-20*status_count+7, 7, SH110X_WHITE);
                display->drawLine(SCREEN_WIDTH-8-20*status_count + 3, 7, SCREEN_WIDTH-8-20*status_count+7, 11, SH110X_WHITE);
            break;

            default:    // ...
                display->drawPixel(SCREEN_WIDTH-8-20*status_count + 3, 9, SH110X_WHITE);
                display->drawPixel(SCREEN_WIDTH-8-20*status_count + 5, 9, SH110X_WHITE);
                display->drawPixel(SCREEN_WIDTH-8-20*status_count + 7, 9, SH110X_WHITE);
        }
    }
    display->drawFastHLine(0, 15, SCREEN_WIDTH, SH110X_WHITE);
}

void Screen::displayFinishProgramIcon(const bool success){
    if (success){
        display->drawBitmap(0, 16, ok_icon, 48, 48, SH110X_WHITE);
    } else {
        display->drawBitmap(0, 16, error_icon, 48, 48, SH110X_WHITE);
    }
}

void Screen::displayLoading(uint8_t &frame){
    display->fillRect(0 ,16, 48, SCREEN_HEIGHT-16, SH110X_BLACK);
    frame %= sizeof(loading)/sizeof(loading[0]);
    display->drawBitmap(0, 16, loading[frame], 48, 48, SH110X_WHITE);
    frame++;    
}

void Screen::displayProgrammingProgress(const uint8_t perc, uint16_t &cursor){
    printScrollHorizontalTextInRestrictedArea((String(perc) + "%").c_str(), SCREEN_WIDTH/2, SCREEN_WIDTH, SCREEN_HEIGHT/2-CHAR_HEIGHT, cursor);
    display->drawRoundRect(SCREEN_WIDTH/2, SCREEN_HEIGHT/2+CHAR_HEIGHT, SCREEN_WIDTH/2, 8, 3, SH110X_WHITE);
    display->fillRoundRect(SCREEN_WIDTH/2, SCREEN_HEIGHT/2+CHAR_HEIGHT, SCREEN_WIDTH/2*perc/100, 8, 3, SH110X_WHITE);
}

void Screen::displayWiFi(uint8_t &frame){
    display->fillRect(0 ,16, 48, SCREEN_HEIGHT-16, SH110X_BLACK);
    frame %= sizeof(wifi)/sizeof(wifi[0]);
    display->drawBitmap(0, 16, wifi[frame], 48, 48, SH110X_WHITE);
    frame++;  
}

void Screen::displayAccessed(uint8_t &frame){
    display->fillRect(0 ,16, 48, SCREEN_HEIGHT-16, SH110X_BLACK);
    frame %= sizeof(accessed)/sizeof(accessed[0]);
    display->drawBitmap(0, 16, accessed[frame], 48, 48, SH110X_WHITE);
    frame++;  
}

void Screen::displayUpload(uint8_t &frame){
    display->fillRect(0 ,16, 48, SCREEN_HEIGHT-16, SH110X_BLACK);
    frame %= sizeof(upload)/sizeof(upload[0]);
    display->drawBitmap(0, 16, upload[frame], 48, 48, SH110X_WHITE);
    frame++;  
}

void Screen::displayUpdate(uint8_t &frame){
    display->fillRect(0 ,16, 48, SCREEN_HEIGHT-16, SH110X_BLACK);
    frame %= sizeof(update)/sizeof(update[0]);
    display->drawBitmap(0, 16, update[frame], 48, 48, SH110X_WHITE);
    frame++;  
}

void Screen::displayPlugInUSB(uint8_t &frame){
    display->clearDisplay();
    // draw cable
    display->drawBitmap(frame+24, (SCREEN_HEIGHT-26)/2, usb_c_cable_plugin, 192, 26, SH110X_WHITE);
    display->drawRoundRect(frame+10, (SCREEN_HEIGHT-20)/2, 16, 20, 2, SH110X_WHITE);  
    display->drawRoundRect(frame+9, (SCREEN_HEIGHT-22)/2, 18, 22, 3, SH110X_WHITE); 
    // black box
    display->fillRect(0, (SCREEN_HEIGHT-26)/2 , 24, 26, SH110X_BLACK);
    // draw socket
    display->drawRoundRect(19, (SCREEN_HEIGHT-32)/2, 11, 32, 6, SH110X_WHITE);
    display->drawRoundRect(20, (SCREEN_HEIGHT-30)/2, 9, 30, 5, SH110X_WHITE);  
    display->drawFastVLine(24, (SCREEN_HEIGHT-24)/2, 24, SH110X_WHITE);
    if (frame > 40){
        frame-=8;
    } else if (frame>15){
        frame-=4;
    } else if (frame>5){
        frame-=2;
    } else if (frame>0){
        frame-=1;
    }
}

void Screen::displayUnPlugUSB(uint8_t &frame){
    display->clearDisplay();
    // draw cable
    display->drawBitmap(frame+24, (SCREEN_HEIGHT-26)/2, usb_c_cable_plugin, 192, 26, SH110X_WHITE);
    display->drawRoundRect(frame+10, (SCREEN_HEIGHT-20)/2, 16, 20, 2, SH110X_WHITE);  
    display->drawRoundRect(frame+9, (SCREEN_HEIGHT-22)/2, 18, 22, 3, SH110X_WHITE); 
    // black box
    display->fillRect(0, (SCREEN_HEIGHT-26)/2 , 24, 26, SH110X_BLACK);
    // draw socket
    display->drawRoundRect(19, (SCREEN_HEIGHT-32)/2, 11, 32, 6, SH110X_WHITE);
    display->drawRoundRect(20, (SCREEN_HEIGHT-30)/2, 9, 30, 5, SH110X_WHITE);  
    display->drawFastVLine(24, (SCREEN_HEIGHT-24)/2, 24, SH110X_WHITE);
    if (frame<5){
        frame+=1;
    } else if (frame<15){
        frame+=2;
    } else if (frame<40){
        frame+=4;
    } else if (frame<128){
        frame+=8;
    }
}

void Screen::displayPlugInSD(uint8_t &frame){
    display->fillRect(0 ,0, SCREEN_WIDTH/2, SCREEN_HEIGHT, SH110X_BLACK);
    // draw card
    display->drawBitmap(16, SCREEN_HEIGHT-frame, sd_card_plugin, 32, 32, SH110X_WHITE);
    // black box
    display->fillRect(16, 0 , 32, 16, SH110X_BLACK);
    // draw device
    display->drawRoundRect(0, -48, 64, 64, 5, SH110X_WHITE);
    if (frame < 32){
        frame += 4;
    } else if (frame < 48){
        frame += 3;
    } else if (frame < 60){
        frame += 2;
    } else  if (frame < 64){
        frame += 1;
    }
}

void Screen::displayUnPlugSD(uint8_t &frame){
  display->fillRect(0 ,0, SCREEN_WIDTH/2, SCREEN_HEIGHT, SH110X_BLACK);
  // draw card
  display->drawBitmap(16, SCREEN_HEIGHT-frame, sd_card_plugin, 32, 32, SH110X_WHITE);
  // black box
  display->fillRect(16, 0 , 32, 16, SH110X_BLACK);
  // draw device
  display->drawRoundRect(0, -48, 64, 64, 5, SH110X_WHITE);
  if (frame > 32){
    frame -= 4;
  } else if (frame > 16){
    frame -= 3;
  } else if (frame > 4){
    frame -= 2;
  } else  if (frame > 0){
    frame -= 1;
  }
}


void Screen::displayChargingStandby(const bool show_next_bar){
    display->clearDisplay();
    display->drawRoundRect(0, 0, 114, SCREEN_HEIGHT, 4, SH110X_WHITE);
    display->fillRoundRect(114, SCREEN_HEIGHT/2 - 14, 3, 28, 1, SH110X_WHITE);
    display->drawFastVLine(114, SCREEN_HEIGHT/2 - 14, 28, SH110X_WHITE);
    if (battery_level > 0){
        for (uint8_t i=0; i<battery_level/10; i++){
            display->fillRoundRect(3+11*i, 3, 9, SCREEN_HEIGHT-6, 1, SH110X_WHITE);
        }
        if (charging){
            display->drawBitmap(114, (SCREEN_HEIGHT-18)/2, charge_lightning, 18, 18, SH110X_WHITE);
            if (show_next_bar){
                display->fillRoundRect(3+11*battery_level/10, 3, 9, SCREEN_HEIGHT-6, 1, SH110X_WHITE);
            }
        } else {
            display->fillRoundRect(3+99, 3, 9, SCREEN_HEIGHT-6, 1, SH110X_WHITE);
        }
    } else {
        display->drawLine(0, 0, 114, SCREEN_HEIGHT, SH110X_WHITE);
        display->drawLine(0, SCREEN_HEIGHT, 114, 0, SH110X_WHITE);
    }
}