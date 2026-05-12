# UPDI-ProFlasher

## Overview

This project is a **standalone programmer** designed for ease of use and flexibility. It supports **nRF SWD** and **AVR ISP/UPDI** protocols, and is equipped with a **screen**, a built-in **accelerometer** for **automatic screen rotation based on user angle**, **over-the-air (OTA) update** capability, and **battery-powered with USB-C charging**. Firmware can be stored in either **onboard memory (1.4MB available)** or an **external microSD card (up to 32GB)**. The programmer supports **multiple firmware versions**, and users can easily switch between firmware via a web interface or onboard tactile button.

### Gallery:
#### PCB
| Top Layer | Bottom Layer |
| --- | --- |
| ![PCB top layer](photos/top_layer_PCB.jfif) | ![PCB bottom layer](photos/bottom_layer_PCB.jfif) |

#### Webpage hosted by the ESP32
| Upload Firmware | Settings Page 1 | Settings Page 2 |
| --- | --- | --- |
| ![Upload firmware page](photos/upload_fw_page.jfif) | ![Settings page 1](photos/settings_page1.jfif) | ![Settings page 2](photos/settings_page2.jfif) |

### Key Features:
- **Multi-Protocol Support**: Supports nRF SWD and AVR ISP/UPDI programming.
- **Standalone Programmer**: No need for a PC to program supported microcontrollers.
- **OLED Display**: Provides real-time feedback during programming and firmware selection.
- **Onboard LED Status Indicator**: A single RGB LED provides instant visual status feedback.
- **Auto Screen Orientation**: Built-in accelerometer detects device orientation and automatically rotates the screen to match the user's viewing angle.
- **OTA Updates**: Update the programmer's firmware wirelessly, ensuring you always have the latest features and bug fixes.
- **Flexible Firmware Storage**: Store firmware in onboard memory (1.4MB available) or on an external microSD card (32GB max).
- **Multiple Firmware Support**: Store multiple firmware versions and select the desired one directly from the web interface.
- **Web-Based Firmware Switching**: Intuitive and user-friendly web interface to browse and switch between firmware versions.
- **Battery Powered**: Operates on a built-in rechargeable battery, making it truly portable.
- **USB-C Charging**: Conveniently charge the programmer using a USB-C port.
- **Portable and Compact**: Designed to be easily carried and used on-the-go.

### Onboard LED Status Indicator
| Status | LED Color |
| --- | --- |
| READY | Black (off) |
| DETECTING | Turquoise |
| PROGRAMMING | White |
| FAILED | Red |
| SUCCESS | Green |
| WIFI | Yellow |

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
- AVR microcontrollers with ISP or UPDI interface.
- nRF devices with SWD interface.
- Access to Wi-Fi for OTA updates and firmware switching.
- Compatible OLED display.
- Hex and/or eep file, elf file to upload to AVR MCU

### Additional Notes:
- Sleep current: ~0.22mA
- Standby current (no WiFi): 58.3mA
- Highest battery size: 603040 800mAh 3.7V LiPO