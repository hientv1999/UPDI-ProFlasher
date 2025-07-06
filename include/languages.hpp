#ifndef LANGUAGE_FUNCTIONS_HPP_
#define LANGUAGE_FUNCTIONS_HPP_

#include <map>

enum class Language {
    English, 
    Vietnamese
};

std::map<Language, const char**> translations; 

char* alert_text[] = {
  "Overtemperature! Please let it cool",
  "Dangerous temperature! Auto shutting off."
};

char* settings_text[] = {
  "Firmware",
  "Mode",
  "Protocol",
  "Programming Clock",
  "Voltage Select"
};

char* prog_mode_text[] = {
  "Program",
  "Dump"
};

char* prog_protocol_text[]= {
  "UPDI"
};

char* error_updi_text[] = {
  "No response",
  "Unlock failed",
  "Enter NVM failed",
  "Get chip failed",
  "Wrong chip",
  "Erase chip failed",
  "Write hex failed",
  "Reading hex failed",
  "Verify hex failed",
  "Write eep failed",
  "Reading eep failed",
  "Verify eep failed",
  "Write usr failed",
  "Reading usr failed",
  "Verify usr failed",
  "Reading fuses failed",
  "Write fuses failed",
  "Verify fuses failed",
  "Pagesize too big",
  "Corrupted file",
  "Saving failed",
  "OK",
};

#endif