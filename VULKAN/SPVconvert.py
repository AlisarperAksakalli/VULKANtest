# spv_to_cpp.py
import sys

input_file = sys.argv[1]
output_file = sys.argv[2]
var_name = sys.argv[3]

with open(input_file, "rb") as f:
    data = f.read()

with open(output_file, "w") as f:
    f.write(f"const uint32_t {var_name}[] = {{\n")
    for i in range(0, len(data), 4):
        chunk = data[i:i+4]
        # pad if less than 4 bytes
        while len(chunk) < 4:
            chunk += b'\x00'
        val = int.from_bytes(chunk, byteorder='little')
        f.write(f"0x{val:08x}, ")
        if (i // 4 + 1) % 4 == 0:
            f.write("\n")
    f.write(f"}};\n")
    f.write(f"const size_t {var_name}_size = sizeof({var_name});\n")