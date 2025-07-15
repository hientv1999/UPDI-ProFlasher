# UPDI-ProFlasher

## Overview

This project is a **UPDI (Unified Program and Debug Interface) standalone programmer** designed for ease of use and flexibility. Equipped with a **screen**, **over-the-air (OTA) update** capability, and **battery-powered with USB-C charging**, it allows users to program AVR microcontrollers without needing a PC connection. The programmer supports **multiple firmware versions**, and users can easily switch between firmware via a web interface.

### Key Features:
- **Standalone Programmer**: No need for a PC to program AVR microcontrollers via UPDI.
- **OLED Display**: Provides real-time feedback during programming and firmware selection.
- **OTA Updates**: Update the programmer's firmware wirelessly, ensuring you always have the latest features and bug fixes.
- **Multiple Firmware Support**: Store multiple firmware versions and select the desired one directly from the web interface.
- **Web-Based Firmware Switching**: Intuitive and user-friendly web interface to browse and switch between firmware versions.
- **Battery Powered**: Operates on a built-in rechargeable battery, making it truly portable.
- **USB-C Charging**: Conveniently charge the programmer using a USB-C port.
- **Portable and Compact**: Designed to be easily carried and used on-the-go.

### How It Works:
1. **Power Up**: Connect the programmer to a power source via USB-C or use the built-in battery.
2. **Program a Device**: Click the onboard button to program the connected AVR microcontroller via UPDI.
3. **Switch Firmware**: Hold the program button then press reset to enter WiFi mode. Use the self-hosted web interface to browse available firmware versions and choose the one you need.
4. **OTA Updates**: Wirelessly update the programmer's firmware when a new version is released.
5. **Charge the Device**: Recharge the built-in battery using the USB-C port for long-term use.

### Use Cases:
- Firmware developers who need to flash different versions of firmware on AVR microcontrollers.
- Users who want to reprogram devices without connecting to a PC.
- Field technicians who need a portable, battery-powered solution for programming microcontrollers.
- Teams that want a simple, portable programmer with flexible OTA capabilities and USB-C charging.

### Requirements:
- AVR microcontrollers with UPDI interface.
- Access to Wi-Fi for OTA updates and firmware switching.
- Compatible OLED display.
- Hex file and eep file to upload to AVR MCU

### Additional Notes:
- Sleep current: ~0.22mA
- Standby current (no WiFi): 58.3mA