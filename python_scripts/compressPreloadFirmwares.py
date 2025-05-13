import struct, os
from dataclasses import dataclass
MAX_FIRMWARE_NAME = 32
MAX_CHIP_NAME = 128
MAX_SECTION_NAME = 64
UPDI_BUFFER_SIZE = 32768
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
    # Ensure parent directory exists
    parent = os.path.dirname(file_path)
    if parent:
        os.makedirs(parent, exist_ok=True)
    # Open in write-binary mode (this truncates or creates the file)
    with open(file_path, "wb") as file:
        file.write(file_data)

def write_text_file(file_path: str, file_text: str):
    # Ensure parent directory exists
    parent = os.path.dirname(file_path)
    if parent:
        os.makedirs(parent, exist_ok=True)
    # Open in write-text mode (this truncates or creates the file)
    with open(file_path, "w", encoding="utf-8") as file:
        file.write(file_text)

def compress_ELF(fw_name):
    # Read the ELF header
    elf_file_path = f"{base_dir}/{fw_name}.elf"
    limited_fw_name = fw_name
    if len(fw_name) > MAX_FIRMWARE_NAME:
        limited_fw_name = fw_name[:MAX_FIRMWARE_NAME]
    hex_file_path = f"{base_dir}/{limited_fw_name}/hex.txt"
    eep_file_path = f"{base_dir}/{limited_fw_name}/eep.txt"
    chip_file_path = f"{base_dir}/{limited_fw_name}/chip.txt"
    elf_file = open(elf_file_path, "rb")
    header_data = read_file_buffer(elf_file, 0, ElfHeader.get_size())
    if header_data is None or len(header_data) != ElfHeader.get_size():
        return False

    header = ElfHeader.from_bytes(header_data)
    chip_name = ""

    for i in range(header.e_shnum):
        # Read section header
        offset = header.e_shoff + i * SectionHeader.get_size()
        section_data = read_file_buffer(elf_file, offset, SectionHeader.get_size())
        section = SectionHeader.from_bytes(section_data)

        # Read string table section header
        strtab_offset = header.e_shoff + header.e_shstrndx * SectionHeader.get_size()
        strtab_data = read_file_buffer(elf_file, strtab_offset, SectionHeader.get_size())
        strtab = SectionHeader.from_bytes(strtab_data)

        # Read section name
        section_name_offset = strtab.sh_offset + section.sh_name
        name_data = read_file_buffer(elf_file, section_name_offset, MAX_SECTION_NAME)
        section_name = name_data.split(b'\x00', 1)[0].decode('utf-8')

        if section_name == ".note.gnu.avr.deviceinfo":
            # Read section content
            section_size = section.sh_size
            section_offset = section.sh_offset
            read_size = min(section_size, MAX_CHIP_NAME)
            data = read_file_buffer(elf_file, section_offset, read_size)

            # Collect UTF-8-like strings, skipping isolated non-zero bytes
            for j in range(1, len(data) - 1):
                byte = data[j]
                if byte != 0 and (data[j - 1] != 0 or data[j + 1] != 0):
                    chip_name += chr(byte)

    write_text_file(chip_file_path, chip_name)

    start_address_hex = 0x00000000  # Starting address for .hex
    start_address_eep = 0x00000000  # Starting address for .eep

    # Reset global data sizes
    hex_usage = 0
    eep_usage = 0
    buffer_size = 0

    # Array for .hex sections
    hex_sections = [".text", ".rodata", ".data"]
    hex_data_chunks = []  # Batch collection for hex file data
    eep_data_chunks = []  # Batch collection for eep file data

    # First pass: Generate hex data for .text, .rodata, and .data sections
    for section_name in hex_sections:
        section_found = False
        for i in range(header.e_shnum):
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

            if current_section_name == section_name:
                section_found = True
                # Read the section data from the file
                read_amount = section.sh_size
                read_idx = section.sh_offset
                while read_amount > 0:

                    read_chunk = min(UPDI_BUFFER_SIZE, read_amount)
                    data_chunk = read_file_buffer(elf_file, read_idx, read_chunk)

                    read_amount -= read_chunk
                    read_idx += read_chunk
                    hex_usage += len(data_chunk)

                    # Collect hex data chunks
                    hex_data_chunks.append(data_chunk)

                break  # Move to the next section name after finding a match

        if not section_found:
            print(f"Warning: Section {section_name} not found in ELF file")

    # Write all collected hex data to storage in one go
    write_binary_file(hex_file_path, b''.join(hex_data_chunks))
    
    print(f"Generated .hex file with size: {hex_usage} bytes")

    # Second pass: Generate eep data for .eeprom section
    for i in range(header.e_shnum):
        # Read section header
        section_offset = header.e_shoff + i * SectionHeader.get_size()
        section_data = read_file_buffer(elf_file, section_offset, SectionHeader.get_size())
        section = SectionHeader.from_bytes(section_data)

        # Read the string table section header
        strtab_offset = header.e_shoff + header.e_shstrndx * SectionHeader.get_size()
        strtab_data = read_file_buffer(elf_file, strtab_offset, SectionHeader.get_size())
        strtab = SectionHeader.from_bytes(strtab_data)

        # Read the section name from the string table dynamically
        section_name_offset = strtab.sh_offset + section.sh_name
        name_data = read_file_buffer(elf_file, section_name_offset, MAX_SECTION_NAME)
        current_section_name = name_data.split(b'\x00', 1)[0].decode('utf-8')

        if current_section_name == ".eeprom":
            # Read the section data from the file
            read_amount = section.sh_size
            read_idx = section.sh_offset
            while read_amount > 0:
                read_chunk = min(UPDI_BUFFER_SIZE, read_amount)
                data_chunk = read_file_buffer(elf_file, read_idx, read_chunk)

                read_amount -= read_chunk
                read_idx += read_chunk
                eep_usage += len(data_chunk)

                # Collect eep data chunks
                eep_data_chunks.append(data_chunk)

            break  # Move to the next section name after finding a match

    # Write all collected eep data to storage in one go
    write_binary_file(eep_file_path, b''.join(eep_data_chunks))

    print(f"Generated .eep file with size: {eep_usage} bytes")
    elf_file.close()   
    os.remove(elf_file_path)

for root, dirs, files in os.walk(base_dir):
    for name in files:
        if name.lower().endswith('.elf'):
            basename, _ = os.path.splitext(name)
            print("Processing ELF file:", basename)
            compress_ELF(basename)