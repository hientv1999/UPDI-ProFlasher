#include "prog_protocols/protocols.hpp"

const jedec_vendor_t jedec_vendors[] = {
    {0x01, "T-RAM Incorporated"},
    {0x02, "Innovics Wireless"},
    {0x83, "Teknovus"},
    {0x04, "KeyEye Communications"},
    {0x85, "Runcom Technologies"},
    {0x86, "RedSwitch"},
    {0x07, "Dotcast"},
    {0x08, "Silicon Mountain Memory"},
    {0x89, "Signia Technologies"},
    {0x8A, "Pixim"},
    {0x0B, "Galazar Networks"},
    {0x8C, "White Electronic Designs"},
    {0x0D, "Patriot Scientific"},
    {0x0E, "Neoaxiom Corporation"},
    {0x8F, "3Y Power Technology"},
    {0x10, "Scaleo Chip"},
    {0x91, "Potentia Power Systems"},
    {0x92, "C-guys Incorporated"},
    {0x13, "Digital Communications Technology Inc"},
    {0x94, "Silicon-Based Technology"},
    {0x15, "Fulcrum Microsystems"},
    {0x16, "Positivo Informatica Ltd"},
    {0x97, "XIOtech Corporation"},
    {0x98, "PortalPlayer"},
    {0x19, "Zhiying Software"},
    {0x1A, "ParkerVision Inc"},
    {0x9B, "Phonex Broadband"},
    {0x1C, "Skyworks Solutions"},
    {0x9D, "Entropic Communications"},
    {0x9E, "I’M Intelligent Memory Ltd"},
    {0x1F, "Zensys A/S"},
    {0x20, "Legend Silicon Corp"},
    {0xA1, "Sci-worx GmbH"},
    {0xA2, "SMSC (Standard Microsystems)"},
    {0x23, "Renesas Electronics"},
    {0xA4, "Raza Microelectronics"},
    {0x25, "Phyworks"},
    {0x26, "MediaTek"},
    {0xA7, "Non-cents Productions"},
    {0xA8, "US Modular"},
    {0x29, "Wintegra Ltd"},
    {0x2A, "Mathstar"},
    {0xAB, "StarCore"},
    {0x2C, "Oplus Technologies"},
    {0xAD, "Mindspeed"},
    {0xAE, "Just Young Computer"},
    {0x2F, "Radia Communications"},
    {0xB0, "OCZ"},
    {0x31, "Emuzed"},
    {0x32, "LOGIC Devices"},
    {0xB3, "Inphi Corporation"},
    {0x34, "Quake Technologies"},
    {0xB5, "Vixel"},
    {0xB6, "SolusTek"},
    {0x37, "Kongsberg Maritime"},
    {0x38, "Faraday Technology"},
    {0xB9, "Altium Ltd"},
    {0xBA, "Insyte"},
    {0x3B, "ARM Ltd"},
    {0xBC, "DigiVision"},
    {0x3D, "Vativ Technologies"},
    {0x3E, "Endicott Interconnect Technologies"},
    {0xBF, "Pericom"},
    {0x40, "Bandspeed"},
    {0xC1, "LeWiz Communications"},
    {0xC2, "CPU Technology"},
    {0x43, "Ramaxel Technology"},
    {0xC4, "DSP Group"},
    {0x45, "Axis Communications"},
    {0x46, "Legacy Electronics"},
    {0xC7, "Chrontel"},
    {0xC8, "Powerchip Semiconductor"},
    {0x49, "MobilEye Technologies"},
    {0x4A, "Excel Semiconductor"},
    {0xCB, "A-DATA Technology"},
    {0x4C, "VirtualDigm"},
    {0xCD, "G Skill Intl"},
    {0xCE, "Quanta Computer"},
    {0x4F, "Yield Microelectronics"},
    {0xD0, "Afa Technologies"},
    {0x51, "KINGBOX Technology Co Ltd"},
    {0x52, "Ceva"},
    {0xD3, "iStor Networks"},
    {0x54, "Advance Modules"},
    {0xD5, "Microsoft"},
    {0xD6, "Open-Silicon"},
    {0x57, "Goal Semiconductor"},
    {0x58, "ARC International"},
    {0xD9, "Simmtec"},
    {0xDA, "Metanoia"},
    {0x5B, "Key Stream"},
    {0xDC, "Lowrance Electronics"},
    {0x5D, "Adimos"},
    {0x5E, "SiGe Semiconductor"},
    {0xDF, "Fodus Communications"},
    {0xE0, "Credence Systems Corp"},
    {0x61, "Genesis Microchip Inc"},
    {0x62, "Vihana Inc"},
    {0xE3, "WIS Technologies"},
    {0x64, "GateChange Technologies"},
    {0xE5, "High Density Devices AS"},
    {0xE6, "Synopsys"},
    {0x67, "Gigaram"},
    {0x68, "Enigma Semiconductor Inc"},
    {0xE9, "Century Micro Inc"},
    {0xEA, "Icera Semiconductor"},
    {0x6B, "Mediaworks Integrated Systems"},
    {0xEC, "O’Neil Product Development"},
    {0x6D, "Supreme Top Technology Ltd"},
    {0x6E, "MicroDisplay Corporation"},
    {0xEF, "Team Group Inc"},
    {0x70, "Sinett Corporation"},
    {0xF1, "Toshiba Corporation"},
    {0xF2, "Tensilica"},
    {0x73, "SiRF Technology"},
    {0xF4, "Bacoc Inc"},
    {0x75, "SMaL Camera Technologies"},
    {0x76, "Thomson SC"},
    {0xF7, "Airgo Networks"},
    {0xF8, "Wisair Ltd"},
    {0x79, "SigmaTel"},
    {0x7A, "Arkados"},
    {0xFB, "Compete IT gmbH Co KG"},
    {0x7C, "Eudar Technology Inc"},
    {0xFD, "Focus Enhancements"},
    {0xFE, "Xyratex"},
};

const char* get_jedec_vendor_name(uint16_t jedec_id) {
    for (size_t i = 0; i < sizeof(jedec_vendors)/sizeof(jedec_vendors[0]); i++) {
        if (jedec_vendors[i].id == jedec_id) {
            return jedec_vendors[i].name;
        }
    }
    return "Unknown Manufacturer";
}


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

