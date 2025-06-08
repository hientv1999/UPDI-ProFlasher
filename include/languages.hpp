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
  "Error 12",
  "Error 13",
  "Error 14",
};

char* status_full[] = {
  "OK",
  "No UPDI response detected",
  "Reading signature failed",
  "Mismatched signature",
  "Erasing chip failed",
  "Reading fuses failed",
  "Writing fuses failed",
  "Writing hex failed",
  "Verifying hex failed",
  "Writing EEPROM failed",
  "Verifying EEPROM failed",
  "Writing lockbit failed",
  "Pagesize too big",
  "Corrupted file"
};


char* progress_description[] = {
  "Checking connection",
  "Reading signature",
  "Checking signature",
  "Erasing chip",
  "Reading fuses",
  "Writing fuses",
  "Writing hex to chip",
  "Verifying hex",
  "Writing eeprom to chip",
  "Verifying eeprom",
  "Writing lock bit"
};

#endif