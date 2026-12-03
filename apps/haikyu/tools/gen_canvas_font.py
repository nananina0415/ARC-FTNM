"""Unifont BDF에서 Canvas에 필요한 비트맵 글꼴을 생성한다."""

import argparse
from pathlib import Path


def read_glyphs(path, wanted):
    glyphs = {}
    code = width = None
    with path.open(encoding="utf-8") as lines:
        for line in lines:
            if line.startswith("ENCODING "):
                code = int(line.split()[1])
            elif line.startswith("DWIDTH "):
                width = int(line.split()[1])
            elif line.strip() == "BITMAP" and code in wanted and width in (8, 16):
                rows = []
                for row in lines:
                    if row.strip() == "ENDCHAR":
                        break
                    rows.append(int(row, 16))
                if len(rows) == 16:
                    glyphs[code] = width, rows
    return glyphs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bdf", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    wanted = set(range(32, 128)) | set(range(0xAC00, 0xD7A4)) | set(range(0x3131, 0x318F))
    wanted.update(map(ord, "←↑→↓●○★☆×…—·✓"))
    glyphs = read_glyphs(args.bdf, wanted)
    with args.output.open("w", encoding="utf-8") as output:
        output.write("static const struct canvas_glyph { uint16_t code; uint8_t width; uint16_t rows[16]; } canvas_font[] = {\n")
        for code, (width, rows) in sorted(glyphs.items()):
            output.write(f"    {{{code}, {width}, {{{', '.join(hex(row) for row in rows)}}}}},\n")
        output.write("};\n")


if __name__ == "__main__":
    main()
