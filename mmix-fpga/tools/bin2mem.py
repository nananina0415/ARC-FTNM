"""Turn a binary image into a $readmemh file of 64-bit words for the BootRom builtin.

usage: python3 bin2mem.py <in.bin> <out.mem> <depth>

Each line is one octa: 8 bytes in address order as one hex number, so the lowest-address byte is the
most significant (the MMIX value). The image is padded with zero words to `depth` lines.
"""
import sys
from pathlib import Path


def main(argv):
    if len(argv) != 4:
        sys.exit(__doc__)
    data = Path(argv[1]).read_bytes()
    depth = int(argv[3], 0)
    if len(data) > depth * 8:
        sys.exit(f"{argv[1]}: {len(data)} bytes do not fit in {depth} octas")
    data += bytes(depth * 8 - len(data))
    lines = [data[i:i + 8].hex() for i in range(0, len(data), 8)]
    Path(argv[2]).parent.mkdir(parents=True, exist_ok=True)
    Path(argv[2]).write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main(sys.argv)
