import sys, os, esptool, subprocess, serial, struct
from io import StringIO
import serial.tools.list_ports
from PyQt5.QtCore import QTimer, pyqtSignal, QThread
from PyQt5.QtWidgets import QApplication, QWidget, QVBoxLayout, QHBoxLayout, QLabel, QComboBox, QPushButton, QFileDialog, QTextEdit, QLineEdit, QMessageBox


# Mapping of partitions subtypes based on ESP-IDF
APP_SUBTYPES = {
    0x00: "factory",
    0x10: "ota_0", 0x11: "ota_1", 0x12: "ota_2", 0x13: "ota_3",
    0x14: "ota_4", 0x15: "ota_5", 0x16: "ota_6", 0x17: "ota_7",
    0x18: "ota_8", 0x19: "ota_9", 0x1A: "ota_10", 0x1B: "ota_11",
    0x1C: "ota_12", 0x1D: "ota_13", 0x1E: "ota_14", 0x1F: "ota_15",
    0x20: "test"
}

DATA_SUBTYPES = {
    0x00: "ota",
    0x01: "phy",
    0x02: "nvs",
    0x03: "coredump",
    0x04: "nvs_keys",
    0x05: "efuse",
    0x06: "undefined",
    0x81: "fat",
    0x82: "spiffs",
    0x83: "littlefs"
}


# Default path for .pio build folder
DEFAULT_PATH = ".pio/build/esp32dev/"

class FlashThread(QThread):
    update_terminal = pyqtSignal(str)
    program_done = pyqtSignal()

    def __init__(self, chip_type, chip_size, port, upload_speed, bootloader, partition, firmware, littlefs, littlefs_addr):
        super().__init__()
        self.chip_type = chip_type
        self.chip_size = chip_size
        self.port = port
        self.upload_speed = upload_speed
        self.bootloader = bootloader
        self.partition = partition
        self.firmware = firmware
        self.littleFS = littlefs
        self.littlefs_addr = littlefs_addr
        self.process = None

    def run(self):
        try:
            self.update_terminal.emit("Erasing Flash...\n")
            command = [
                sys.executable, '-m', 'esptool',  # Run esptool using the Python executable
                '--chip', self.chip_type,
                '--port', self.port,
                '--baud', str(self.upload_speed),
                'erase_flash'
            ]
            self.process = subprocess.Popen(
                command,                # Command to run
                stdout=subprocess.PIPE, # Capture standard output
                stderr=subprocess.PIPE, # Capture standard error
                text=True               # Return output as string (text mode)
            )
            stdout, stderr = self.process.communicate()
            
            error_found = False
            for line in stdout.splitlines():
                if "error" in line.lower():  # Check for "error" in the line
                    error_found = True
                    self.update_terminal.emit(line + '\n')
            if not error_found:
                # Step 1: Flash Bootloader, Partition Table, Firmware, and LittleFS in one batch
                self.update_terminal.emit("Start programming... This can take up to 1 minute\n")
                if self.littlefs_addr != 0 and self.littleFS != "":
                    command = [
                        sys.executable, '-m', 'esptool',  # Run esptool using the Python executable
                        '--chip', self.chip_type,
                        '--port', self.port,
                        '--baud', str(self.upload_speed),
                        'write_flash',
                        '--flash_size', str(self.chip_size),  # Set flash size to specified size
                        '0x1000', self.bootloader,            # Bootloader address
                        '0x8000', self.partition,            # Partition table address
                        '0x10000', self.firmware,            # Firmware address
                        hex(self.littlefs_addr), self.littleFS  # LittleFS address and file
                    ]
                else:
                    command = [
                        sys.executable, '-m', 'esptool',  # Run esptool using the Python executable
                        '--chip', self.chip_type,
                        '--port', self.port,
                        '--baud', str(self.upload_speed),
                        'write_flash',
                        '--flash_size', str(self.chip_size),  # Set flash size to specified size
                        '0x1000', self.bootloader,            # Bootloader address
                        '0x8000', self.partition,            # Partition table address
                        '0x10000', self.firmware            # Firmware address
                    ]
                self.process = subprocess.Popen(
                    command,                # Command to run
                    stdout=subprocess.PIPE, # Capture standard output
                    stderr=subprocess.PIPE, # Capture standard error
                    text=True               # Return output as string (text mode)
                )
                stdout, stderr = self.process.communicate()
                error_found = False
                for line in stdout.splitlines():
                    if "error" in line.lower():  # Check for "error" in the line
                        error_found = True
                        self.update_terminal.emit(line + '\n')
                if not error_found:
                    self.update_terminal.emit("Programming successfully.\n")
                    self.program_done.emit()

        except esptool.util.FatalError as e:
            self.update_terminal.emit(f"Fatal error while flashing: {e}")
        except PermissionError as e:
            self.update_terminal.emit(f"Permission error: {e}. Please ensure you have access to the serial port.")
        except Exception as e:
            self.update_terminal.emit(f"An unexpected error occurred: {e}")
        
    def kill_thread(self):
        self.process.terminate()


class ESP32Flasher(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("ESP32 Flasher")
        self.setGeometry(100, 100, 900, 350)  # Window size

        # Layouts
        main_layout = QHBoxLayout()  # Split the screen into left and right sections
        left_layout = QVBoxLayout()
        right_layout = QVBoxLayout()

        # Left section: COM port and file selection
        self.label_comport = QLabel("Programming Port", self)
        self.combo_box_comport = QComboBox(self)
        
        # Check if the default binary files exist and pre-fill the text boxes
        self.firmware_default = os.path.join(DEFAULT_PATH, "firmware.bin")
        self.bootloader_default = os.path.join(DEFAULT_PATH, "bootloader.bin")
        self.partition_default = os.path.join(DEFAULT_PATH, "partitions.bin")
        self.littlefs_default = os.path.join(DEFAULT_PATH, "littlefs.bin")

        self.label_firmware = QLabel("Firmware File", self)
        self.firmware_path = QLineEdit(self)
        self.firmware_path.setText(self.firmware_default if os.path.exists(self.firmware_default) else "")
        self.firmware_button = QPushButton("Browse...", self)
        self.firmware_button.clicked.connect(self.select_firmware)

        self.label_bootloader = QLabel("Bootloader File", self)
        self.bootloader_path = QLineEdit(self)
        self.bootloader_path.setText(self.bootloader_default if os.path.exists(self.bootloader_default) else "")
        self.bootloader_button = QPushButton("Browse...", self)
        self.bootloader_button.clicked.connect(self.select_bootloader)

        self.label_partition = QLabel("Partition File", self)
        self.partition_path = QLineEdit(self)
        self.partition_path.setText(self.partition_default if os.path.exists(self.partition_default) else "")
        self.partition_button = QPushButton("Browse...", self)
        self.partition_button.clicked.connect(self.select_partition)

        self.label_littlefs = QLabel("LittleFS File", self)
        self.littlefs_path = QLineEdit(self)
        self.littlefs_path.setText(self.littlefs_default if os.path.exists(self.littlefs_default) else "")
        self.littlefs_button = QPushButton("Browse...", self)
        self.littlefs_button.clicked.connect(self.select_littlefs)
        self.littlefs_address = 0

        # Add widgets to the left layout
        left_layout.addWidget(self.label_comport)
        left_layout.addWidget(self.combo_box_comport)
        left_layout.addWidget(self.label_firmware)
        left_layout.addWidget(self.firmware_path)
        left_layout.addWidget(self.firmware_button)
        left_layout.addWidget(self.label_bootloader)
        left_layout.addWidget(self.bootloader_path)
        left_layout.addWidget(self.bootloader_button)
        left_layout.addWidget(self.label_partition)
        left_layout.addWidget(self.partition_path)
        left_layout.addWidget(self.partition_button)
        left_layout.addWidget(self.label_littlefs)
        left_layout.addWidget(self.littlefs_path)
        left_layout.addWidget(self.littlefs_button)

        # Right section: Terminal, Chip Type Dropdown, Upload Speed, Program ESP32 button
        self.terminal_output = QTextEdit(self)
        self.terminal_output.setReadOnly(True)

        self.chip_type_label = QLabel("Chip Type", self)
        self.chip_type_dropdown = QComboBox(self)
        self.chip_type_dropdown.addItems([
            "auto", "esp8266", "esp32", "esp32s2", "esp32s3beta2", "esp32s3", "esp32c3", "esp32c6beta",
            "esp32h2beta1", "esp32h2beta2", "esp32c2", "esp32c6", "esp32c61", "esp32c5", "esp32c5beta3",
            "esp32h2", "esp32p4"
        ])
        self.chip_type_dropdown.setCurrentText("esp32")  # Set the default chip type to "esp32"

        self.chip_size_label = QLabel("Chip Size", self)
        self.chip_size_dropdown = QComboBox(self)
        self.chip_size_dropdown.addItems(["4MB", "8MB", "16MB"])
        self.chip_size_dropdown.setCurrentText("4MB")  # Set the default chip size to "4MB"

        self.upload_speed_label = QLabel("Upload Speed:", self)
        self.upload_speed_dropdown = QComboBox(self)
        self.upload_speed_dropdown.addItems(["115200", "460800", "57600", "921600"])
        self.upload_speed_dropdown.setCurrentText("921600")  # Default value

        self.program_button = QPushButton("Start Programming", self)
        self.program_button.setEnabled(False)  # Disable initially
        self.program_button.clicked.connect(self.start_programming)
        self.update_program_button_state()

        # Add widgets to the right layout
        right_layout.addWidget(self.terminal_output)
        right_layout.addWidget(self.chip_type_label)
        right_layout.addWidget(self.chip_type_dropdown)
        right_layout.addWidget(self.chip_size_label)
        right_layout.addWidget(self.chip_size_dropdown)
        right_layout.addWidget(self.upload_speed_label)
        right_layout.addWidget(self.upload_speed_dropdown)
        right_layout.addWidget(self.program_button)

        # Add the left and right layouts to the main layout
        main_layout.addLayout(left_layout, 2)  # Left takes 2/3
        main_layout.addLayout(right_layout, 1)  # Right takes 1/3

        self.setLayout(main_layout)

        # Timer to auto-refresh COM ports every second
        self.flash_thread = None  # Make sure to initialize this to None

        self.timer = QTimer(self)
        self.timer.timeout.connect(self.refresh_ports)
        self.timer.start(1000)

        self.com_error_alert = None
        self.refresh_ports()

    def get_com_ports(self):
        """Detect available COM ports and return a list of (device, description). Exclude Bluetooth ports."""
        ports = serial.tools.list_ports.comports()
        return [(port.device, port.description) for port in ports if 'Bluetooth' not in port.description]

    def refresh_ports(self):
        """Update the dropdown menu if the COM port list changes."""
        ports = self.get_com_ports()
        if not ports:
            if self.com_error_alert is None:  # Show the message only once
                self.com_error_alert = QMessageBox(self)
                self.com_error_alert.setIcon(QMessageBox.Critical)
                self.com_error_alert.setWindowTitle("No COM port")
                self.com_error_alert.setText("No COM ports found! Connect your ESP32 and restart.")
                self.com_error_alert.setStandardButtons(QMessageBox.Ok)
                self.com_error_alert.setModal(False)
                self.com_error_alert.show()
                self.combo_box_comport.clear()
            return
        else:
            if self.combo_box_comport.count() != 0 and all(self.combo_box_comport.currentText().split(' - ')[0] != device for device,desc in ports): 
                self.stop_programming()
                QMessageBox.critical(self, "Closed Port", "Selected port is disconnected", QMessageBox.Ok, QMessageBox.Ok)
                    
            if self.com_error_alert is not None:
                self.com_error_alert.close()
                self.com_error_alert = None
                

        formatted_ports = [f"{device} - {desc}" for device, desc in ports]

        if self.combo_box_comport.count() != len(formatted_ports) or \
                any(self.combo_box_comport.itemText(i) != formatted_ports[i] for i in range(len(formatted_ports))):
            self.combo_box_comport.clear()
            self.combo_box_comport.addItems(formatted_ports)

    def select_firmware(self):
        """Select firmware file."""
        filename, _ = QFileDialog.getOpenFileName(self, "Select Firmware File", DEFAULT_PATH, "Binary Files (*.bin)")
        if filename:
            self.firmware_path.setText(filename)
        self.update_program_button_state()

    def select_bootloader(self):
        """Select bootloader file."""
        filename, _ = QFileDialog.getOpenFileName(self, "Select Bootloader File", DEFAULT_PATH, "Binary Files (*.bin)")
        if filename:
            self.bootloader_path.setText(filename)
        self.update_program_button_state()

    def select_partition(self):
        """Select partition file."""
        filename, _ = QFileDialog.getOpenFileName(self, "Select Partition File", DEFAULT_PATH, "Binary Files (*.bin)")
        if filename:
            self.partition_path.setText(filename)
        self.update_program_button_state()

    def select_littlefs(self):
        """Select LittleFS file."""
        filename, _ = QFileDialog.getOpenFileName(self, "Select LittleFS File", DEFAULT_PATH, "Binary Files (*.bin)")
        if filename:
            self.littlefs_path.setText(filename)
        self.update_program_button_state()

    def update_program_button_state(self):
        """Enable the program button if all required files are selected."""
        firmware = self.firmware_path.text()
        bootloader = self.bootloader_path.text()
        partition = self.partition_path.text()
        littlefs = self.littlefs_path.text()

        # Enable button if all required files are available
        if all([os.path.exists(firmware), os.path.exists(bootloader), os.path.exists(partition)]):
            self.program_button.setEnabled(True)
        else:
            self.program_button.setEnabled(False)

    def read_partitions_table(self, partitions_bin_path):
        self.append_terminal_output("Reading Partition Table...")
        self.littlefs_address = 0
        try:
            with open(partitions_bin_path, 'rb') as file:
                entries = []  # List to store partitions entries

                while True:
                    entry = file.read(32)  # Each partitions entry is 32 bytes
                    if len(entry) < 32:
                        break  # End of file

                    # Unpack entry
                    signature, type_field, subtype, offset, size, name, reserved = struct.unpack('<2s B B I I 16s 4s', entry)

                    # Check for valid entry
                    if signature != b'\xaa\x50':  
                        break  # Invalid entry, stop parsing

                    # Determine partitions type
                    partitions_type = "app" if type_field == 0 else "data" if type_field == 1 else f"unknown (0x{type_field:02X})"

                    # Determine subtype based on type
                    if partitions_type == "app":
                        subtype_name = APP_SUBTYPES.get(subtype, f"unknown (0x{subtype:02X})")
                    elif partitions_type == "data":
                        if subtype == 0x82:
                            self.littlefs_address = offset
                        subtype_name = DATA_SUBTYPES.get(subtype, f"custom (0x{subtype:02X})" if 0x80 <= subtype <= 0xFF else f"reserved (0x{subtype:02X})")
                    else:
                        subtype_name = f"unknown (0x{subtype:02X})"

                    # Convert name from bytes to string
                    name = name.decode('utf-8').strip('\x00')

                    # Store entry
                    entries.append([
                        name, partitions_type, subtype_name, 
                        f"{offset:#010x}", f"{size:#010x}", reserved.hex()
                    ])

                # # Print table
                # for entry in entries:
                #     self.append_terminal_output(f"Name: {entry[0]}, Type: {entry[1]}, Subtype: {entry[2]}, Offset: {entry[3]}, Size: {entry[4]}, Reserved: {entry[5]}\n")
                
                
        except Exception as e:
            print(f"Error reading the file: {e}")

    def start_programming(self):
        """Program the ESP32 with the selected binaries."""
        self.program_button.setText("Stop Programming")
        self.program_button.clicked.disconnect()
        self.program_button.clicked.connect(self.stop_programming)
        chip_type = self.chip_type_dropdown.currentText()
        chip_size = self.chip_size_dropdown.currentText()
        port = self.combo_box_comport.currentText().split(' - ')[0]  # Get the selected COM port
        bootloader = self.bootloader_path.text()
        partition = self.partition_path.text()
        firmware = self.firmware_path.text()
        littlefs = self.littlefs_path.text()
        upload_speed = self.upload_speed_dropdown.currentText()

        self.terminal_output.clear()
        self.read_partitions_table(partition)

        # Start the flashing in a separate thread
        self.flash_thread = FlashThread(chip_type, chip_size, port, upload_speed, bootloader, partition, firmware, littlefs, self.littlefs_address)
        self.flash_thread.update_terminal.connect(self.append_terminal_output)
        self.flash_thread.program_done.connect(self.stop_programming)
        self.flash_thread.start()


    def append_terminal_output(self, message):
        self.terminal_output.append(message)

    def closeEvent(self, event):
        """Handle the window close event."""
        if self.flash_thread is not None and self.flash_thread.isRunning():
            # Warn the user that the flashing process is ongoing
            reply = QMessageBox.question(self, 'Warning', 'Programming is still ongoing. Do you really want to close the window and stop the process?',
                                         QMessageBox.Yes | QMessageBox.No, QMessageBox.No)
            if reply == QMessageBox.Yes:
                # Forcefully stop the flashing thread (skip graceful stop)
                self.flash_thread.terminate()  # Forcefully terminate the thread
                self.flash_thread.wait()  # Wait for the thread to finish
                event.accept()  # Close the window
            else:
                event.ignore()  # Ignore the close event and keep the window open
        else:
            event.accept()  # Close the window if no thread is running

    def stop_programming(self):
        self.program_button.setText("Start Programming")
        self.program_button.clicked.disconnect()
        self.program_button.clicked.connect(self.start_programming)
        if self.flash_thread is not None and self.flash_thread.isRunning():
            self.flash_thread.kill_thread()
            self.flash_thread.terminate()  # Terminate the thread
            self.flash_thread.wait()  # Wait for the thread to finish
            self.append_terminal_output("Stop Programming")

if __name__ == "__main__":
    app = QApplication(sys.argv)
    window = ESP32Flasher()
    window.show()
    sys.exit(app.exec_())





# usage: esptool [-h] [--chip {auto,esp8266,esp32,esp32s2,esp32s3beta2,esp32s3,esp32c3,esp32c6beta,esp32h2beta1,esp32h2beta2,esp32c2,esp32c6,esp32c61,esp32c5,esp32c5beta3,esp32h2,esp32p4}] [--port PORT]
#                [--baud BAUD] [--port-filter PORT_FILTER] [--before {default_reset,usb_reset,no_reset,no_reset_no_sync}] [--after {hard_reset,soft_reset,no_reset,no_reset_stub}] [--no-stub] [--trace]
#                [--override-vddsdio [{1.8V,1.9V,OFF}]] [--connect-attempts CONNECT_ATTEMPTS]
#                {load_ram,dump_mem,read_mem,write_mem,write_flash,run,image_info,make_image,elf2image,read_mac,chip_id,flash_id,read_flash_status,write_flash_status,read_flash,verify_flash,erase_flash,erase_region,read_flash_sfdp,merge_bin,get_security_info,version}