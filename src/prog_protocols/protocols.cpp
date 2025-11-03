#include "prog_protocols/protocols.hpp"

bool chipNameMatches(const char *canonicalName, const char *fullName) {
    size_t lenCan = strlen(canonicalName);
    if (lenCan == 0) return false;
    // Scan fullName for a matching substring
    for (const char *p = fullName; *p; p++) {
        size_t i = 0;
        while (i < lenCan &&
               p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)canonicalName[i])) {
            i++;
        }
        if (i == lenCan) {
            return true;  // full match found
        }
    }
    return false;
}