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
  "Clock",
  "Voltage"
};

char* prog_mode_text[] = {
  "Dump",
  "Program"
};

char* prog_protocol_text[]= {
  "UPDI",
  "ISP",
  "NRF SWD"
};



#endif