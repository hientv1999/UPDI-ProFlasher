import sys, re

# Get the filename from the command line argument
filename = "input.txt"
save_this_line = False
# Open the file in read mode
output = ""
count_element = 0
count_line = 0
frame_size = 0

processed_file = ""
previous_line_is_nl = False

buffer_gif = []
buffer_frame = ""
frame_idx = []
width = 0
height = 0

gif_name = sys.argv[1]

with open(filename, 'r') as file:
    # preprocess file
    for index, line in enumerate(file):
        if line[:2] == "//" and index != 0:
            if not previous_line_is_nl:
                previous_line_is_nl = False
                processed_file += '\n'
        if line[0] == '\n':
            previous_line_is_nl = True
        processed_file += line

# Overwrite the file with the processed content
with open(filename, 'w') as file:
    file.write(processed_file)

# convert data
with open(filename, 'r') as file:
    for index, line in enumerate(file):
        # do something with the line
        if save_this_line and line[0] != "\n":
            buffer_frame += "\t\t"
            buffer_frame += line
            count_line += 1
        if (line[:2] == "//"):
            if index == 0:
                # get the image size
                match = re.search(r'(\d+)x(\d+)px', line)
                width = int(match.group(1))
                height = int(match.group(2))
            # get the frame index
            start = line.find("frame_") + len("frame_")
            end = line.find("_delay")
            index_str = line[start:end]
            frame_idx.append(int(index_str))
            count_element += 1
            save_this_line = True
            buffer_frame = ""
        elif (line[0] == "\n"):
            save_this_line = False
            if buffer_frame[-1] == '\n' and buffer_frame[-3] != ',':
                buffer_frame[-2] = ','
            buffer_gif.append(buffer_frame)
buffer_gif.append(buffer_frame)

# sorting frame
sorted_indices = sorted(range(len(frame_idx)), key=lambda i: frame_idx[i])
sorted_buffer_gif = [buffer_gif[i] for i in sorted_indices]

frame_size = int(count_line*16/count_element)
output = f"\t// Size: {width}x{height}px\n"
output += f"\tconst PROGMEM uint8_t {gif_name}[{count_element}][{frame_size}] = "
output += "{\n"

for frame in sorted_buffer_gif[:-1]:
    output += "\t\t{\n"
    output += frame
    output = output[:-3]
    output+= "},\n"
output += "{"
output += sorted_buffer_gif[-1][:-3]
output += "\n\t\t}\n\t};\n"
# output = output[:-2]
with open("output_merged_array.txt", "w") as f:
    f.write(output)
print("Number of frame: ", count_element)
print(f"Array size: [{count_element}][{int(count_line*16/count_element)}]")