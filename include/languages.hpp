#ifndef LANGUAGE_FUNCTIONS_HPP_
#define LANGUAGE_FUNCTIONS_HPP_

#include <map>

enum class Language {
    English, 
    Vietnamese
};

std::map<Language, const char**> translations; 

char* status_short[] = {
  "OK"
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
};

char* status_full[] = {
  "OK",
  "No UPDI response detected",
  "Reading signature failed",
  "Mismatched signature",
  "Reading fuses failed",
  "Erasing chip failed",
  "Writing hex failed",
  "Verifying hex failed",
  "Writing EEPROM failed",
  "Verifying EEPROM failed",
  "Pagesize too big",
  "Corrupted file"
};


char* progress_description[] = {
  "Checking connection...",
  "Reading signature...",
  "Checking signature...",
  "Reading fuses...",
  "Erasing chip...",
  "Writing hex to chip...",
  "Verifying hex...",
  "Writing eeprom to chip...",
  "Verifying eeprom..."
};

#endif