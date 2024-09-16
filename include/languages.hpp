#ifndef LANGUAGE_FUNCTIONS_HPP_
#define LANGUAGE_FUNCTIONS_HPP_

#include <map>

enum class Language {
    English, 
    Vietnamese
};

std::map<Language, const char**> translations; 

char* err_short[] = {
  "No connection detected",
  "Error code 1",
  "Error code 2",
  "Error code 3",
  "Error code 4",
  "Error code 5",
  "Error code 6",
  "Error code 7",
  "Error code 8",
};

char* error_full[] = {
  "No connection detected",
  "Reading signature failed",
  "Mismatched signature",
  "Reading fuses failed",
  "Erasing chip failed",
  "Writing hex failed",
  "Verifying hex failed",
  "Writing EEPROM failed",
  "Verifying EEPROM failed"
};

char* progress_short[] = {
  "Checking connection...",
  "Programming... 0%",
  "Programming... 5%",
  "Programming... 10%",
  "Programming... 15%",
  "Programming... 20%",
  "Programming... 50%",
  "Programming... 80%",
  "Programming... 90%",
  "Programmed Successfully"
};

char* progress_full[] = {
  "Checking connection...",
  "Reading signature...",
  "Checking signature...",
  "Reading fuses...",
  "Erasing chip...",
  "Writing hex to chip...",
  "Verifying hex...",
  "Writing eeprom to chip...",
  "Verifying eeprom...",
  "Programmed Successfully"
};

#endif