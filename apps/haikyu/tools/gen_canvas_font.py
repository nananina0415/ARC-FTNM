"""기존 NNIX Unifont 파서로 Canvas에 필요한 비트맵 글꼴을 생성한다."""

import argparse
import runpy
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("parser_path", type=Path)
    parser.add_argument("bdf", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    parse_bdf = runpy.run_path(str(args.parser_path))["parse"]
    wide = set(range(0xAC00, 0xD7A4)) | set(range(0x3131, 0x318F))
    wide.update(map(ord, "←↑→↓●○★☆×…—·✓"))
    glyphs = parse_bdf(args.bdf, wide)
    with args.output.open("w", encoding="utf-8") as output:
        output.write("static const struct { uint16_t code; uint16_t rows[16]; } canvas_font[] = {\n")
        for code, rows in sorted(glyphs.items()):
            output.write(f"    {{{code}, {{{', '.join(hex(row) for row in rows)}}}}},\n")
        output.write("};\n")


if __name__ == "__main__":
    main()
