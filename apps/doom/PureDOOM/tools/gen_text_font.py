"""Convert a 16-pixel GNU Unifont BDF to the VGA text box glyph tables."""

import argparse
from pathlib import Path


def read_glyphs(source):
    glyphs = {}
    with source.open(encoding="utf-8") as lines:
        for line in lines:
            if line.startswith("COPYRIGHT "):
                copyright_notice = line.split('"')[1].split(" License:")[0]
            elif line.startswith("ENCODING "):
                codepoint = int(line.split()[1])
            elif line.startswith("BBX "):
                width, height, left, bottom = map(int, line.split()[1:])
            elif line.strip() == "BITMAP":
                rows = [bytes.fromhex(next(lines)) for _ in range(height)]
                if 0 <= codepoint <= 0xffff and not 0xd800 <= codepoint <= 0xdfff:
                    if (width not in (8, 16) or (height, left, bottom) != (16, 0, -2)
                            or any(len(row) != width // 8 for row in rows)):
                        raise ValueError(f"Unsupported glyph dimensions for U+{codepoint:04X}")
                    glyphs[codepoint] = b"".join(rows)
    return copyright_notice, glyphs


def write_tables(source, output, license_file):
    notice, glyphs = read_glyphs(source)
    if 0xfffd not in glyphs:
        raise ValueError("The replacement character U+FFFD is required")
    ranges = []
    bitmaps = {1: [], 2: []}
    for codepoint, glyph in sorted(glyphs.items()):
        cells = len(glyph) // 16
        if ranges and ranges[-1][1] + 1 == codepoint and ranges[-1][3] == cells:
            ranges[-1][1] = codepoint
        else:
            ranges.append([codepoint, codepoint, len(bitmaps[cells]), cells])
        bitmaps[cells].append(glyph)

    with output.open("w", encoding="utf-8", newline="\n") as out:
        out.write('#include "v_font.h"\n\n#ifdef DOOM_USE_VGA_SIZE\n')
        out.write(f"/* GNU Unifont glyph data\n{notice}\n\n")
        out.write(license_file.read_text(encoding="utf-8").strip() + "\n*/\n")
        for cells, name in [(1, "half"), (2, "full")]:
            out.write(f"\nconst char v_{name}_glyphs[][{16 * cells + 1}] = {{\n")
            for glyph in bitmaps[cells]:
                encoded = "".join(f"\\{byte:03o}" for byte in glyph)
                out.write(f'    "{encoded}",\n')
            out.write("};\n")
        out.write("\nconst font_range_t v_font_ranges[] = {\n")
        for first, last, index, cells in ranges:
            out.write(f"    {{0x{first:04x}, 0x{last:04x}, {index}, {cells}}},\n")
        out.write("};\nconst int v_font_range_count = sizeof(v_font_ranges) / sizeof(v_font_ranges[0]);\n#endif\n")


if __name__ == "__main__":
    root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bdf", nargs="?", type=Path, default=root / "res/unifont-17.0.05.bdf")
    args = parser.parse_args()
    write_tables(args.bdf, root / "src/DOOM/v_font_data.c", root / "licenses/Unifont-OFL.txt")
