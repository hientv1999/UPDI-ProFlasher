import os
from intelhex import IntelHex

def extract_binary_from_hex(hex_file):
    """Extracts binary data from an Intel HEX file as a continuous byte sequence."""
    ih = IntelHex(hex_file)
    return ih.tobinarray()  # This returns a bytearray

def write_data_to_file(file_path, data):
    """Writes binary data to a file."""
    with open(file_path, 'wb') as file:  # Open file in binary write mode
        for byte in data:
            file.write(byte.to_bytes(1, byteorder='big'))  # Write each byte

def remove_original_files(hex_file, eep_file):
    """Removes the original .hex and .eep files."""
    if os.path.exists(hex_file):
        os.remove(hex_file)
    if os.path.exists(eep_file):
        os.remove(eep_file)

def main():
    base_dir = 'data/firmware'  # Base directory where folders with hex and eep files are located
    for folder_name in os.listdir(base_dir):
        folder_path = os.path.join(base_dir, folder_name)

        if os.path.isdir(folder_path):
            hex_file = None
            eep_file = None

            # Find .hex and .eep files in the folder
            for file_name in os.listdir(folder_path):
                if file_name.endswith('.hex'):
                    hex_file = os.path.join(folder_path, file_name)
                elif file_name.endswith('.eep'):
                    eep_file = os.path.join(folder_path, file_name)

            # Proceed if both .hex and .eep files are found
            if hex_file and eep_file:
                # Extract binary data
                hex_data = extract_binary_from_hex(hex_file)
                eep_data = extract_binary_from_hex(eep_file)

                # Write to hex.txt and eep.txt files
                write_data_to_file(os.path.join(folder_path, 'hex.txt'), hex_data)
                write_data_to_file(os.path.join(folder_path, 'eep.txt'), eep_data)

                # Remove original files
                remove_original_files(hex_file, eep_file)

                # Check if chip.txt exists, otherwise prompt for chip name
                chip_txt_path = os.path.join(folder_path, 'chip.txt')
                if not os.path.exists(chip_txt_path):
                    chip_name = input(f"Enter the chip name for folder '{folder_name}': ")
                    with open(chip_txt_path, 'w') as chip_file:
                        chip_file.write(chip_name)

if __name__ == "__main__":
    main()
