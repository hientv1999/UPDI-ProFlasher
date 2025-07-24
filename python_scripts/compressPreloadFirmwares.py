import struct, os
from dataclasses import dataclass
MAX_FIRMWARE_NAME = 32
MAX_CHIP_NAME = 128
MAX_SECTION_NAME = 64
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

def extractBinaryData(fw_name, output_name, selected_sections, header, elf_file, process_func=None):
    file_path = f"{base_dir}/{fw_name}/{output_name}.bin"
    output_data = []
    output_size = 0
    for section_name in selected_sections:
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
                data_chunk = read_file_buffer(elf_file, section.sh_offset, section.sh_size)
                output_size += len(data_chunk)
                output_data.append(data_chunk)
                break  # Move to the next section name after finding a match
        if not section_found:
            print(f"Warning: Section {section_name} not found")

    if (output_size > 0):
        if process_func != None:
            output_data = process_func(output_data)
            output_size = len(output_data)
        write_binary_file(file_path, b''.join(output_data))
        print(f"Generated {output_name}.bin file with size: {output_size} bytes")

def process_name(raw_name):
    blob = raw_name[0]
    processed_name = []
    for j in range(1, len(blob) - 1):
        if len(processed_name) >= MAX_CHIP_NAME:
            break
        byte = blob[j]
        if byte != 0 and (blob[j - 1] != 0 or blob[j + 1] != 0):
            processed_name.append(bytes([byte]))
    return processed_name

def decompress_ELF(fw_name):
    # Read the ELF header
    elf_file_path = f"{base_dir}/{fw_name}.elf"
    short_fw_name = fw_name[:min(len(fw_name), MAX_FIRMWARE_NAME)]

    elf_file = open(elf_file_path, "rb")
    header_data = read_file_buffer(elf_file, 0, ElfHeader.get_size())
    if header_data is None or len(header_data) != ElfHeader.get_size():
        return False

    header = ElfHeader.from_bytes(header_data)

    # Array for .hex sections
    extractBinaryData(short_fw_name, "chip", [".note.gnu.avr.deviceinfo"], header, elf_file, process_name)
    extractBinaryData(short_fw_name, "hex", [".text", ".rodata", ".data"], header, elf_file)
    extractBinaryData(short_fw_name, "eep", [".eeprom"], header, elf_file)
    extractBinaryData(short_fw_name, "usr", [".user_signatures"], header, elf_file)
    extractBinaryData(short_fw_name, "fuse", [".fuse"], header, elf_file)
    extractBinaryData(short_fw_name, "lock", [".lock"], header, elf_file)
    elf_file.close()   
    os.remove(elf_file_path)

for root, dirs, files in os.walk(base_dir):
    for name in files:
        if name.lower().endswith('.elf'):
            basename, _ = os.path.splitext(name)
            print("-" * 50)
            print("Processing ELF file:", basename)
            decompress_ELF(basename)