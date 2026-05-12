import struct, os
from dataclasses import dataclass
MAX_FIRMWARE_NAME = 32
MAX_CHIP_NAME = 16
MAX_SECTION_NAME = 64

SHT_PROGBITS = 1
SHF_ALLOC = 0x2

base_dir = 'data/firmware'  # Base directory where folders with hex and eep files are located

@dataclass
class ElfHeader:
    e_ident: bytes
    e_type: int
    e_machine: int
    e_version: int
    e_entry: int
    e_phoff: int
    e_shoff: int
    e_flags: int
    e_ehsize: int
    e_phentsize: int
    e_phnum: int
    e_shentsize: int
    e_shnum: int
    e_shstrndx: int

    @classmethod
    def from_bytes(cls, data):
        FORMAT = '<16sHHIIIIIHHHHHH'  # Little endian format
        unpacked = struct.unpack(FORMAT, data)
        return cls(*unpacked)
    
    @classmethod
    def get_size(cls):
        # Define the struct format and calculate size
        FORMAT = '<16sHHIIIIIHHHHHH'  # Little endian format
        return struct.calcsize(FORMAT)

@dataclass
class SectionHeader:
    sh_name: int
    sh_type: int
    sh_flags: int
    sh_addr: int
    sh_offset: int
    sh_size: int
    sh_link: int
    sh_info: int
    sh_addralign: int
    sh_entsize: int

    @classmethod
    def from_bytes(cls, data):
        FORMAT = '<IIIIIIIIII'  # Little endian
        unpacked = struct.unpack(FORMAT, data)
        return cls(*unpacked)
    
    @classmethod
    def get_size(cls):
        # Define the struct format and calculate size
        FORMAT = '<IIIIIIIIII'  # Little endian
        return struct.calcsize(FORMAT)
    
def read_file_buffer(file, offset: int, read_byte_max: int):
    file.seek(offset)
    data = file.read(read_byte_max)
    return data

def write_binary_file(file_path: str, file_data: bytes):
    # Open in write-binary mode (this truncates or creates the file)
    with open(file_path, "ab") as file:
        file.write(file_data)

def extractHexData(fw_name, header, elf_file):
    header_file_path = f"{base_dir}/{fw_name}/table.bin"
    
    output_size = 0
    hex_sections_count = 0
    for i in range(1, header.e_shnum):
        # Read section header
        
        section_offset = header.e_shoff + i * SectionHeader.get_size()
        section_data = read_file_buffer(elf_file, section_offset, SectionHeader.get_size())
        section = SectionHeader.from_bytes(section_data)

        # Retrieve the string table section header
        strtab_offset = header.e_shoff + header.e_shstrndx * SectionHeader.get_size()
        strtab_data = read_file_buffer(elf_file, strtab_offset, SectionHeader.get_size())
        strtab = SectionHeader.from_bytes(strtab_data)

        # Read section name
        section_name_offset = strtab.sh_offset + section.sh_name
        name_data = read_file_buffer(elf_file, section_name_offset, MAX_SECTION_NAME)
        section_name = name_data.split(b'\x00', 1)[0].decode('utf-8')
        
        if section.sh_size > 0 and section.sh_type & SHT_PROGBITS and section.sh_flags & SHF_ALLOC and section_name not in [".eeprom", ".fuse", ".user_signatures", ".lock"]:
            # Read the section data from the file
            data_chunk = read_file_buffer(elf_file, section.sh_offset, section.sh_size)
            output_size += len(data_chunk)
            file_name = f"hex{hex_sections_count:02X}.bin"
            file_path = f"{base_dir}/{fw_name}/{file_name}"
            write_binary_file(file_path, data_chunk)
            write_binary_file(header_file_path, f"{section.sh_addr:08X}{file_name}\n".encode('utf-8'))
            print(f"\t\tGenerated {file_name} file with size: {len(data_chunk)} bytes")
            hex_sections_count += 1

    if hex_sections_count == 0:
        print(f"\t\tWarning: Hex data is not found")
    else:
        print(f"\tTotal hex size: {output_size} bytes")   

def extractBinaryData(fw_name, output_name, selected_sections, header, elf_file, process_func=None):
    file_name = f"{output_name}.bin"
    file_path = f"{base_dir}/{fw_name}/{file_name}"
    table_path = f"{base_dir}/{fw_name}/table.bin"

    output_size = 0
    for section_name in selected_sections:
        section_found = False
        for i in range(1, header.e_shnum):
            # Read section header
            
            section_offset = header.e_shoff + i * SectionHeader.get_size()
            section_data = read_file_buffer(elf_file, section_offset, SectionHeader.get_size())
            section = SectionHeader.from_bytes(section_data)

            # Retrieve the string table section header
            strtab_offset = header.e_shoff + header.e_shstrndx * SectionHeader.get_size()
            strtab_data = read_file_buffer(elf_file, strtab_offset, SectionHeader.get_size())
            strtab = SectionHeader.from_bytes(strtab_data)

            # Read section name
            section_name_offset = strtab.sh_offset + section.sh_name
            name_data = read_file_buffer(elf_file, section_name_offset, MAX_SECTION_NAME)
            current_section_name = name_data.split(b'\x00', 1)[0].decode('utf-8')
            #  print all data of this section
            if current_section_name == section_name:
                section_found = True
                # Read the section data from the file
                data_chunk = read_file_buffer(elf_file, section.sh_offset, section.sh_size)
                if process_func != None:
                    data_chunk = process_func(data_chunk)
                else:
                    write_binary_file(table_path, f"{section.sh_addr:08X}{file_name}\n".encode('utf-8'))
                output_size = len(data_chunk)
                write_binary_file(file_path, data_chunk)
                print(f"\t\tGenerated {file_name} file with size: {output_size} bytes")
                break  # Move to the next section name after finding a match
        if not section_found:
            print(f"\t\tWarning: Section {section_name} not found")


def get_AVR_name(raw_name: bytes) -> bytes:
    """
    Extract AVR CPU name from raw bytes.
    Returns: a single bytes object with newline appended.
    """
    processed_name = bytearray()
    for j in range(1, len(raw_name) - 1):
        if len(processed_name) >= MAX_CHIP_NAME:
            break
        byte = raw_name[j]
        if byte != 0 and (raw_name[j - 1] != 0 or raw_name[j + 1] != 0):
            processed_name.append(byte)
    return bytes(processed_name)


def get_ARM_name(raw_name: bytes) -> bytes:
    """
    Extract CPU name/profile (Tag 5) from ARM attributes section.
    Returns: a single bytes object with newline appended.
    """
    # Step 1: Skip header (2) + reserved (4)
    pos = 2 + 4

    # Step 2: Skip vendor string (null-terminated)
    vendor_end = raw_name.find(b'\x00', pos)
    pos = vendor_end + 1

    # Step 3: Skip subsection version (1 byte) + subsection length (4 bytes)
    pos += 1 + 4

    subsection_data = raw_name[pos:]
    i = 0
    processed_name = bytearray()

    while i < len(subsection_data):
        tag = subsection_data[i]
        i += 1
        if tag == 5:  # Tag 5 = CPU name/profile
            while i < len(subsection_data) and subsection_data[i] != 0 and len(processed_name) < MAX_CHIP_NAME:
                processed_name.append(subsection_data[i])
                i += 1
            break
        else:
            # Skip other tags (ULEB128 encoded)
            while i < len(subsection_data) and (subsection_data[i] & 0x80):
                i += 1
            i += 1

    if not processed_name:
        return b'Unknown'

    return bytes(processed_name)


def decompress_ELF(fw_filename):
    # Read the ELF header
    elf_file_path = f"{base_dir}/{fw_filename}"
    fw_no_ext , _ = os.path.splitext(fw_filename)
    short_fw_name = fw_filename[:min(len(fw_no_ext), MAX_FIRMWARE_NAME)]

    elf_file = open(elf_file_path, "rb")
    header_data = read_file_buffer(elf_file, 0, ElfHeader.get_size())
    if header_data is None or len(header_data) != ElfHeader.get_size():
        return

    header = ElfHeader.from_bytes(header_data)
    if (header.e_ident[0:4] != b'\x7fELF'):
        print("Not a valid ELF file")
    else:
        if (header.e_type != 2):  # ET_EXEC
            print("Not an executable ELF file")
        else:
            if (header.e_machine == 0x0053):  # EM_AVR
                print("\tProcessing AVR ELF file")
                # Array for .hex sections
                extractBinaryData(short_fw_name, "chip", [".note.gnu.avr.deviceinfo"], header, elf_file, get_AVR_name)
                extractHexData(short_fw_name, header, elf_file)
                extractBinaryData(short_fw_name, "eep", [".eeprom"], header, elf_file)
                extractBinaryData(short_fw_name, "usr", [".user_signatures"], header, elf_file)
                extractBinaryData(short_fw_name, "fuse", [".fuse"], header, elf_file)
                extractBinaryData(short_fw_name, "lock", [".lock"], header, elf_file)
            elif (header.e_machine == 0x0028):  # EM_ARM
                print("\tProcessing ARM ELF file")
                extractBinaryData(short_fw_name, "chip", [".ARM.attributes"], header, elf_file, get_ARM_name)
                extractHexData(short_fw_name, header, elf_file)
            else:
                print("\tUnsupported machine type %s in ELF file" % header.e_machine)
            
    elf_file.close()   

def decompress_HEX(chipname, fw_name, extension):
    hex_file_path = f"{base_dir}/{fw_name}{extension}"
    
    table_file_path = f"{base_dir}/{fw_name}/table.bin"
    chip_file_path = f"{base_dir}/{fw_name}/chip.bin"
    write_binary_file(chip_file_path, chipname.encode('utf-8'))
    print(f"\t\tGenerated chip.bin file with size: {len(chipname)} bytes")
    is_nrf5 = "nRF5" in chipname

    hex_sections_count = 0
    fuse_sections_count = 0
    current_ext_addr = 0
    section_start_addr = 0
    section_length = 0

    bin_total_size = 0
    fuse_total_size = 0
    
    with open(hex_file_path, 'r') as f:
        bin_data = bytearray()
        last_line_addr = 0
        for line in f:
            line = line.strip()
            if not line.startswith(':'):
                continue
            byte_count = int(line[1:3], 16)
            addr = int(line[3:7], 16)
            record_type = int(line[7:9], 16)
            data = bytes(int(line[9+i*2:11+i*2], 16) for i in range(byte_count))
            if record_type != 0x00:  # Extended Linear Address
                if record_type == 0x04:
                    current_ext_addr = int.from_bytes(data, 'big') << 16
                elif record_type == 0x01:  # End Of File
                    # Write remaining data
                    if section_length > 0:
                        if is_nrf5 and (section_start_addr >= 0x10000000):
                            fuse_total_size += section_length
                            fuse_filename = f"fuse{fuse_sections_count:02X}.bin"
                            fuse_file_path = f"{base_dir}/{fw_name}/{fuse_filename}"
                            write_binary_file(fuse_file_path, bin_data)
                            print(f"\t\t\tGenerated {fuse_filename} with length {section_length} bytes")
                            write_binary_file(table_file_path, f"{section_start_addr:08X}{fuse_filename}\n".encode('utf-8'))
                            fuse_sections_count += 1
                        else:
                            bin_total_size += section_length
                            flash_filename = f"hex{hex_sections_count:02X}.bin"
                            flash_file_path = f"{base_dir}/{fw_name}/{flash_filename}"
                            write_binary_file(flash_file_path, bin_data)
                            print(f"\t\t\tGenerated {flash_filename} with length {section_length} bytes")
                            write_binary_file(table_file_path, f"{section_start_addr:08X}{flash_filename}\n".encode('utf-8'))
                            hex_sections_count += 1
                    break
                continue
            # Check for address jump
            this_line_addr = addr + current_ext_addr
            if (this_line_addr > last_line_addr + 16):
                if is_nrf5 and (section_start_addr >= 0x10000000):
                    fuse_total_size += section_length
                    fuse_filename = f"fuse{fuse_sections_count:02X}.bin"
                    fuse_file_path = f"{base_dir}/{fw_name}/{fuse_filename}"
                    write_binary_file(fuse_file_path, bin_data)
                    print(f"\t\t\tGenerated {fuse_filename} with length {section_length} bytes")
                    write_binary_file(table_file_path, f"{section_start_addr:08X}{fuse_filename}\n".encode('utf-8'))
                    fuse_sections_count += 1
                else:
                    bin_total_size += section_length
                    flash_filename = f"hex{hex_sections_count:02X}.bin"
                    flash_file_path = f"{base_dir}/{fw_name}/{flash_filename}"
                    write_binary_file(flash_file_path, bin_data)
                    print(f"\t\t\tGenerated {flash_filename} with length {section_length} bytes")
                    write_binary_file(table_file_path, f"{section_start_addr:08X}{flash_filename}\n".encode('utf-8'))
                    hex_sections_count += 1
                section_start_addr = this_line_addr
                bin_data.clear()
                section_length = 0
            last_line_addr = this_line_addr          
            bin_data.extend(data)
            section_length += len(data)

    if hex_sections_count > 0:
        print("\tTotal hex size:", bin_total_size, "bytes")   
    else:
        print("\tWarning: No data found in HEX file")     
    if fuse_sections_count > 0:
        print("\tTotal fuse size:", fuse_total_size, "bytes")
    else:
        print("\tNo fuse sections found in HEX file")
    
for root, dirs, files in os.walk(base_dir):
    for name in files:
        fw_title, extension = os.path.splitext(name)
        extension_lower = extension.lower()
        # if extension is either .elf, .out, or .hex
        if (extension_lower in ['.elf', '.out', '.hex']):
            print("-" * 50)
            print("Processing file:", name)
            if len(fw_title) > MAX_FIRMWARE_NAME:
                print("Please shorten firmware name to at most", MAX_FIRMWARE_NAME, "characters long.")
                continue
            # check if folder already exists, clear content inside folder
            fw_folder_path = os.path.join(base_dir, fw_title)
            if os.path.exists(fw_folder_path):
                print("Clearing existing folder:", fw_folder_path)
                for f in os.listdir(fw_folder_path):
                    file_path = os.path.join(fw_folder_path, f)
                    if os.path.isfile(file_path):
                        os.remove(file_path)
            else:
                os.makedirs(fw_folder_path)
            if (extension_lower == '.hex'):
                while True:
                    chip_name = input("Enter the target chip name (e.g., nRF52832): ").strip()
                    if chip_name:
                        break
                    elif len(chip_name) > MAX_CHIP_NAME:
                        print("Chip name must be at most", MAX_CHIP_NAME, "characters long.")
                    print("Chip name cannot be empty. Please enter a valid name.")
                decompress_HEX(chip_name, fw_title, extension)
            else:
                decompress_ELF(name)
            print("Deleting original file:", name)
            os.remove(f"{base_dir}/{name}")

            
            