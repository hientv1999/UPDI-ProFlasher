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

void Screen::drawStorage(bool on_ext_storage, uint8_t lx, uint8_t ty){
    display->fillRect(lx, ty, 16, 16, SH110X_BLACK);
    if (on_ext_storage){
        // Rounded SD card shell (12x14 inside 16x16 area)
        display->drawRoundRect(lx, ty, 12, 14, 2, SH110X_WHITE);
        // Diagonal top-right cut
        display->fillRect(lx + 8, ty, 4, 4, SH110X_BLACK);
        display->drawLine(lx + 8, ty, lx + 11, ty + 3, SH110X_WHITE);
        // Contact pins
        for (uint8_t i=0; i<4; i++){
            display->drawFastVLine(lx + 2 +2*i, ty + 3, 2, SH110X_WHITE);  // pin
        }
    } else {
        // Chip body (rounded rectangle centered in 16x16)
        display->drawRoundRect(lx + 2, ty + 2, 11, 11, 2, SH110X_WHITE);
        for (uint8_t i = 0; i < 3; i++) {
            // Left pins
            display->drawPixel(lx + 1, ty + 5 + i * 2, SH110X_WHITE);
            // Right pins
            display->drawPixel(lx + 13, ty + 5 + i * 2, SH110X_WHITE);
            // Top pins
            display->drawPixel(lx + 5 + i * 2, ty + 1, SH110X_WHITE);
            // Bottom pins
            display->drawPixel(lx + 5 + i * 2, ty + 13, SH110X_WHITE);
        }
        // Filled rectangle at center inside the chip body
        display->fillRect(lx + 5, ty + 5, 5, 5, SH110X_WHITE);
    }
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

void Screen::displayBusy(uint8_t &frame){
    display->clearDisplay();
    for (int i = 0; i < 12; i++) {
        if (i == frame % 12) continue;
        float angle = 2 * PI * i / 12;
        int x1 =  SCREEN_WIDTH / 2 + cos(angle) * 8;
        int y1 = SCREEN_HEIGHT / 2 + sin(angle) * 8;
        int x2 =  SCREEN_WIDTH / 2 + cos(angle) * (8 + 6);
        int y2 = SCREEN_HEIGHT / 2 + sin(angle) * (8 + 6);
        display->drawLine(x1, y1, x2, y2, SH110X_BLACK);
    }
    frame = (++frame) % 12;
}

void Screen::displayProcessingELF(uint8_t &frame, uint16_t &cursor1, const char* fw_name, const uint8_t perc){
    display->clearDisplay();
    // drop raw data matrix
    static bool bit[8];
    for (uint8_t i=0; i<8; i++){
        uint8_t start =  12 + (frame%10)*2;
        if (start == 12) bit[i] = (random(0, 2) == 1);
        if (bit[i]){
            display->drawFastVLine(28 + 10*i, start, 2, SH110X_WHITE);
        } else {
            display->drawCircle(28 + 10*i, start+1, 1, SH110X_WHITE);
        }
    }
    // drop process bit
    static uint8_t processed_bits[5][2];    // 0: radius, 1: y
    for (uint8_t i=0; i<5; i++){
        if (processed_bits[i][1] < 24+processed_bits[i][0]){
            processed_bits[i][1]++;
        } else {
            if (random(0, 4) == 1){
                processed_bits[i][0] = random(0, 3);
                processed_bits[i][1] = 0;
            }
        }
        display->fillCircle(30+17*i, 32+2+processed_bits[i][1], processed_bits[i][0], SH110X_WHITE);
    }
    // rolling gate
    for (uint8_t i=0; i< 6; i++){
        uint8_t local_frame = frame + 8*i;
        local_frame %= (SCREEN_WIDTH/2 - 24 + 8);
        uint8_t len = local_frame < 4 ? local_frame : 4;
        uint8_t start = SCREEN_WIDTH/2 - local_frame;
        if (start < 24){
            if (start < 24 - 4){
                len = 0;
            } else {
                len = 4+start-24;
            }
            start = 24;
        }
        display->drawFastHLine(start, SCREEN_HEIGHT/2, len, SH110X_WHITE);
        if (start == 24){
            display->drawFastHLine(SCREEN_WIDTH - start - len, SCREEN_HEIGHT/2, len, SH110X_WHITE);
        } else {
            display->drawFastHLine(SCREEN_WIDTH - start - 4, SCREEN_HEIGHT/2, len, SH110X_WHITE);
        }
    }
    ++frame;
    // wall
    display->drawRoundRect(-8, SCREEN_HEIGHT/2-3, 32, 7, 8, SH110X_WHITE);
    display->drawRoundRect(SCREEN_WIDTH-24, SCREEN_HEIGHT/2-3, 32, 7, 8, SH110X_WHITE);
    // firmware
    printScrollHorizontalTextInRestrictedArea(fw_name, 0, SCREEN_WIDTH, CHAR_HEIGHT/2, cursor1);
    // progress bar
    display->fillRoundRect(16, SCREEN_HEIGHT-8, SCREEN_WIDTH-32, 8, 3, SH110X_BLACK);
    display->drawRoundRect(16, SCREEN_HEIGHT-8, SCREEN_WIDTH-32, 8, 3, SH110X_WHITE);
    display->fillRoundRect(16, SCREEN_HEIGHT-8, uint16_t(SCREEN_WIDTH-32)*perc/100, 8, 3, SH110X_WHITE);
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
    uint8_t start_draw_x = SCREEN_WIDTH-16;
    // WiFi mode icon
    if (wifi_mode){
        display->drawBitmap(start_draw_x, 0, wifi_icon, 16, 16, SH110X_WHITE);
        start_draw_x -= 16;
    } else {
        // debug icon
        if (engineer_mode){
            // Outer circle
            display->drawCircle(start_draw_x + 8, 7, 7, SH110X_WHITE);
            // Draw the dot of the "i"
            display->drawPixel(start_draw_x + 8, 7 - 3, SH110X_WHITE);
            // Draw the stem of the "i"
            display->drawFastVLine(start_draw_x + 8, 7 - 1, 4, SH110X_WHITE);
            start_draw_x -= 16;
        }
    }
    // plug status
    if (usb_connected){
        display->drawBitmap(start_draw_x, 0, plug_status_icon, 16, 16, SH110X_WHITE);
        start_draw_x -= 16;
    }
    //  charging status 
    if (charging){
        display->drawBitmap(start_draw_x, 0, charging_status_icon, 16, 16, SH110X_WHITE);
        start_draw_x -= 16;
    }   
    // sd card
    if (ext_card_plug){
        // height: 13px, width: 10px
        drawStorage(true, start_draw_x, 0);
        switch (ext_card_status){
            case SDStatus::SUCCESS: // check mark
                display->drawLine(start_draw_x + 2, 9, start_draw_x+4, 11, SH110X_WHITE);
                display->drawLine(start_draw_x + 4, 11, start_draw_x+8, 7, SH110X_WHITE); 
            break;

            case SDStatus::MOUNT_FAIL:  // exclamation
                display->drawFastVLine(start_draw_x + 5, 6, 4, SH110X_WHITE);
                display->drawPixel(start_draw_x + 5, 11, SH110X_WHITE);
            break;

            case SDStatus::NO_CARD:     // X
                display->drawLine(start_draw_x + 3, 11, start_draw_x+7, 7, SH110X_WHITE);
                display->drawLine(start_draw_x + 3, 7, start_draw_x+7, 11, SH110X_WHITE);
            break;

            default:    // ...
                display->drawPixel(start_draw_x + 3, 9, SH110X_WHITE);
                display->drawPixel(start_draw_x + 5, 9, SH110X_WHITE);
                display->drawPixel(start_draw_x + 7, 9, SH110X_WHITE);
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
    for (uint8_t i = 0; i < 8; i++) {
        // Calculate distance from current dot 'i' to 'frame' (active dot) in circular manner
        uint8_t dist = (frame/4 - i + 8) % 8;
        if (dist == 0) {
            // Active big dot
            float angle = 2 * PI * i / 8;
            uint8_t x = 24 + cos(angle) * 16;
            uint8_t y = 40 + sin(angle) * 16;
            display->fillCircle(x, y, 3, SH110X_WHITE);
        } 
        else if (dist > 0 && dist <= 4) {
            // Trail dots visible with normal size
            float angle = 2 * PI * i / 8;
            uint8_t x = 24 + cos(angle) * 16;
            uint8_t y = 40 + sin(angle) * 16;
            display->fillCircle(x, y, 1, SH110X_WHITE);
        }
        // else hidden (do nothing)
    }
    frame = (++frame) % 32;
}

void Screen::displayUploadingProgress(const uint8_t perc, uint16_t &cursor){
    printScrollHorizontalTextInRestrictedArea((String(perc) + "%").c_str(), SCREEN_WIDTH/2, SCREEN_WIDTH, 16+CHAR_HEIGHT, cursor);
    display->drawRoundRect(SCREEN_WIDTH/2, SCREEN_HEIGHT/2+CHAR_HEIGHT, SCREEN_WIDTH/2, 8, 3, SH110X_WHITE);
    display->fillRoundRect(SCREEN_WIDTH/2, SCREEN_HEIGHT/2+CHAR_HEIGHT, SCREEN_WIDTH/2*perc/100, 8, 3, SH110X_WHITE);
}

void Screen::displayProgrammingProgress(uint8_t &frame, const bool programming, const uint8_t perc){
    display->fillRect(0 ,16, SCREEN_WIDTH, SCREEN_HEIGHT-16, SH110X_BLACK);
    // Top-left corner of 28x32 image
    int lx = 100;
    int ty = 18;

    // Chip body (rounded rectangle centered in 32x32)
    display->drawRoundRect(lx + 3, ty + 3, 22, 22, 3, SH110X_WHITE);
    // Left pins
    for (uint8_t i = 0; i < 6; i++) {
        // Left pins (horizontal lines going right)
        display->drawFastHLine(lx, ty + 6 + i * 3, 2, SH110X_WHITE);
        // Right pins (horizontal lines going left)
        display->drawFastHLine(lx + 26, ty + 6 + i * 3, 2, SH110X_WHITE);
        // Top pins (vertical lines going down)
        display->drawFastVLine(lx + 6 + i * 3, ty, 2, SH110X_WHITE);
        // Bottom pins (horizontal lines going right)
        display->drawFastVLine(lx + 6 + i * 3, ty + 26, 2, SH110X_WHITE);
    }
    // Filled rectangle at center inside the chip body
    display->fillRect(lx + 10, ty + 10, 8, 8, SH110X_WHITE);

    lx = 0;
    // Rounded SD card shell (24x30)
    display->drawRoundRect(lx, ty, 24, 30, 3, SH110X_WHITE);
    // Diagonal top-right cut
    display->fillRect(lx + 16, ty, 8, 8, SH110X_BLACK);
    display->drawLine(lx + 15, ty, lx + 23, ty + 8, SH110X_WHITE);
    // Contact pins
    for (uint8_t i=0; i<4; i++){
        display->drawFastVLine(lx + 4*i + 3, ty + 3, 4, SH110X_WHITE);  // pin
    }
    for (int i = 0; i < 3; i++) {
        uint8_t dotIndex = programming ? (frame + i) % 9 : (9 + (8 - ((frame + i) % 9))) % 9;
        display->fillCircle(32 + dotIndex * 8, 28, (i == 2) ? 2 : 1, SH110X_WHITE);
    }
    // progress bar
    display->fillRoundRect(32, 40, SCREEN_WIDTH-64, 8, 3, SH110X_BLACK);
    display->drawRoundRect(32, 40, SCREEN_WIDTH-64, 8, 3, SH110X_WHITE);
    display->fillRoundRect(32, 40, uint16_t(SCREEN_WIDTH-64)*perc/100, 8, 3, SH110X_WHITE);
}

void Screen::displayWiFi(uint8_t &frame){
    display->fillRect(0 ,16, 48, SCREEN_HEIGHT-16, SH110X_BLACK);
    for (uint8_t i = 0; i < 3; i++) {
        uint8_t phase = (frame + i * 18) % 57;
        uint8_t radius = map(phase, 0, 57 - 1, 3, 52);
        for (uint8_t r = radius; r > radius - 2; r--) {
            for (uint8_t i = 0; i <= 90; i++) {
                float angle = 225 + (315 - 225) * i / 90;
                float rad = angle * PI / 180.0;
                uint8_t x = 24 + cos(rad) * r;
                uint8_t y = 56 + sin(rad) * r;
                // Clip inside 48x48 box at (0,16) to (47,63)
                if (x >= 0 && x < 48 && y >= 16 && y < 64) display->drawPixel(x, y, SH110X_WHITE);
            }
        }
    }
    display->fillCircle(24, 56, 2, SH110X_WHITE);
    frame = (frame + 1) % 57;
}

void Screen::drawCheckmark(uint8_t x, uint8_t y){
    display->drawLine(x - 6, y + 2, x - 2, y + 6, SH110X_BLACK);
    display->drawLine(x - 2, y + 6, x + 6, y - 2, SH110X_BLACK);
}

void Screen::displayUpload(uint8_t &frame){
    display->fillRect(0 ,16, 48, SCREEN_HEIGHT-16, SH110X_BLACK);
    // Position file so it's centered at (24,40)
    const uint8_t fileX = 24 - (28 / 2); // 10
    const uint8_t fileY = 40 - (36 / 2); // 22

    // Draw file outline with folded corner
    display->drawRoundRect(fileX, fileY, 28, 36, 3, SH110X_WHITE);
    display->drawRoundRect(fileX + 28-8, fileY, 8, 8, 1, SH110X_WHITE);
    display->fillRect(fileX + 28-8+1, fileY, 7, 7, SH110X_BLACK);
    display->drawLine(fileX + 28-8+1, fileY, fileX + 28-1, fileY+6, SH110X_WHITE);

    // Animate arrow inside file (move up/down)
    uint8_t arrowMinY = fileY + 8;
    uint8_t arrowMaxY = fileY + 36 - 24;
    uint8_t arrowY = arrowMinY + (arrowMaxY - arrowMinY) * (sin(frame * 0.5 + PI/2) + 1) / 2;
    uint8_t arrowX = fileX + 28 / 2;
    display->drawLine(arrowX, arrowY, arrowX, arrowY + 14, SH110X_WHITE);
    display->drawLine(arrowX, arrowY + 14, arrowX - 3, arrowY + 9, SH110X_WHITE);
    display->drawLine(arrowX, arrowY + 14, arrowX + 3, arrowY + 9, SH110X_WHITE);
    display->drawFastHLine(arrowX - 8, fileY + 36-8, 17, SH110X_WHITE);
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

void Screen::displayAlert(const char* text, uint16_t &cursor){
   const int16_t left_x = 8;
    const int16_t right_x = SCREEN_WIDTH - 8;
    int16_t needed_height = occupiedHeight(text, right_x - left_x);
    static int16_t top_y = (SCREEN_HEIGHT - needed_height)/2;
    static int16_t bottom_y = SCREEN_HEIGHT - top_y;
    display->fillRoundRect(left_x-4, top_y-8, right_x - left_x+8, bottom_y - top_y+16, 10, SH110X_BLACK);
    printScrollVerticalTextInRestrictedArea(text, left_x, right_x, top_y-1, bottom_y+1, cursor);
    display->drawRoundRect(left_x-4, top_y-8, right_x - left_x+8, bottom_y - top_y+16, 10, SH110X_WHITE);
    display->drawRoundRect(left_x-3, top_y-7, right_x - left_x+6, bottom_y - top_y+14, 8, SH110X_WHITE);
    display->drawRoundRect(left_x-2, top_y-6, right_x - left_x+4, bottom_y - top_y+12, 6, SH110X_WHITE);
}