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

char* error_short[] = {
  "Error 1",
  "Error 2",
  "Error 3",
  "Error 4",
  "Error 5",
  "Error 6",
  "Error 7",
  "Error 8",
  "Error 9",
  "Error 10",
  "Error 11",
  "Error 12",
  "Error 13",
  "Error 14",
  "Error 15",
  "Error 16",
  "Error 17",
  "Error 18",
  "Error 19",
  "Error 20",
  "Error 21",
  "OK"
};

char* error_full[] = {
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


char* prog_desc[] = {
  "Waiting response",
  "Unlocking chip",
  "Entering NVM",
  "Reading signature",
  "Checking signature",
  "Erasing chip",
  "Writing hex",
  "Reading hex",
  "Verifying hex",
  "Writing eeprom",
  "Reading eeprom",
  "Verifying eeprom",
  "Writing userrow",
  "Reading userrow",
  "Verifying userrow",
  "Reading fuses",
  "Writing fuses",
  "Verifying fuses",
};

#endif