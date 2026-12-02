"""Rogue에서 쓰는 유니폰트 글리프의 비트맵을 생성한다."""
import sys
from pathlib import Path


TILE_SIZE = 16
TEXT_WIDTH = TILE_SIZE // 2
TEXT_CODES = range(32, 127)
HANGUL_CODES = range(0xAC00, 0xD7A4)


def fit_square(rows, width):
    height = len(rows)
    columns = [sum(((row >> (width - x - 1)) & 1) << (height - y - 1)
                   for y, row in enumerate(rows)) for x in range(width)]
    occupied_x = [x for x, column in enumerate(columns) if column]
    occupied_y = [y for y, row in enumerate(rows) if row]
    left, right = min(occupied_x, default=0), max(occupied_x, default=0)
    top, bottom = min(occupied_y, default=0), max(occupied_y, default=0)
    ink_width, ink_height = right - left + 1, bottom - top + 1
    pad_left, pad_right = min(1, left), min(1, width - right - 1)
    pad_top, pad_bottom = min(1, top), min(1, height - bottom - 1)
    pad_x, pad_y = pad_left + pad_right, pad_top + pad_bottom

    scale = min((TILE_SIZE - pad_x) / ink_width,
                (TILE_SIZE - pad_y) / ink_height,
                TILE_SIZE / min(width, height))
    draw_width = max(1, round(ink_width * scale), TILE_SIZE * (pad_x == 0))
    draw_height = max(1, round(ink_height * scale), TILE_SIZE * (pad_y == 0))
    draw_left = (TILE_SIZE - draw_width) * pad_left // max(1, pad_x)
    draw_top = (TILE_SIZE - draw_height) * pad_top // max(1, pad_y)

    # 경계와 그 안쪽의 획이 같으면 칸 좌표를 써서 이웃 획과 높이 및 두께를 맞춘다.
    edge_pairs = ((rows[0], rows[1]), (rows[-1], rows[-2]),
                  (columns[0], columns[1]), (columns[-1], columns[-2]))
    keep_cell = any(edge != 0 and edge == inside for edge, inside in edge_pairs)
    fit_ink = 1 - keep_cell
    source_left, source_top = left * fit_ink, top * fit_ink
    source_width = ink_width * fit_ink + width * keep_cell
    source_height = ink_height * fit_ink + height * keep_cell
    draw_width = draw_width * fit_ink + TILE_SIZE * keep_cell
    draw_height = draw_height * fit_ink + TILE_SIZE * keep_cell
    draw_left, draw_top = draw_left * fit_ink, draw_top * fit_ink

    output = [0] * TILE_SIZE
    for y in range(draw_height):
        src_y = source_top + (2 * y + 1) * source_height // (2 * draw_height)
        row = rows[src_y]
        for x in range(draw_width):
            src_x = source_left + (2 * x + 1) * source_width // (2 * draw_width)
            pixel = (row >> (width - src_x - 1)) & 1
            output[y + draw_top] |= pixel << (TILE_SIZE - x - draw_left - 1)
    return output


def format_rows(rows):
    return "{" + ", ".join(f"0x{row:04x}" for row in rows) + "}"


def tile_codepoints(mapping):
    for line in mapping.read_text(encoding="utf-8").splitlines():
        if line.startswith("TILE_GLYPH("):
            yield int(line.split(",")[1], 16)
        elif line.startswith("TILE_SYMBOL("):
            yield int(line.split(",")[2], 16)
        elif line.startswith("TILE_TAGGED_SYMBOL("):
            fields = line.removesuffix(")").split(",")
            yield int(fields[2], 16)
            yield int(fields[4], 16)


def generate(bdf, upper, mapping, output):
    needed = set(TEXT_CODES)
    needed.add(0x2014)
    needed.update(range(0x2190, 0x219A))
    needed.update(range(0x3131, 0x3164))
    needed.update(tile_codepoints(mapping))
    glyphs = {}
    text_glyphs = {}
    hangul_glyphs = {}
    upper_needed = {code for code in needed if code > 0xffff}
    with upper.open(encoding="ascii") as stream:
        for line in stream:
            code_text, pixels = line.strip().split(":", 1)
            code = int(code_text, 16)
            if code not in upper_needed:
                continue
            row_digits = len(pixels) // TILE_SIZE
            if row_digits not in (2, 4) or len(pixels) != row_digits * TILE_SIZE:
                raise ValueError(f"Unsupported Unifont Upper bitmap for U+{code:X}")
            rows = [int(pixels[i:i + row_digits], 16) for i in range(0, len(pixels), row_digits)]
            glyphs[code] = fit_square(rows, row_digits * 4)
    with bdf.open(encoding="ascii", errors="replace") as stream:
        for line in stream:
            if line.startswith("ENCODING "):
                code = int(line.split()[1])
            elif line.startswith("BBX "):
                width, height, dx, dy = map(int, line.split()[1:])
            elif line.strip() == "BITMAP" and (code in needed or code in HANGUL_CODES):
                if (height, dx, dy) != (TILE_SIZE, 0, -2) or width not in (TEXT_WIDTH, TILE_SIZE):
                    raise ValueError(f"Unsupported bitmap for U+{code:04X}")
                rows = [int(next(stream), 16) for _ in range(height)]
                if code in HANGUL_CODES:
                    if width != TILE_SIZE:
                        raise ValueError(f"Unsupported Hangul width for U+{code:04X}")
                    hangul_glyphs[code] = rows
                if code in needed:
                    glyphs[code] = fit_square(rows, width)
                if code in TEXT_CODES:
                    text_glyphs[code] = [sum(
                        ((row >> (width - x * width // TEXT_WIDTH - 1)) & 1)
                        << (TEXT_WIDTH - x - 1) for x in range(TEXT_WIDTH)
                    ) for row in rows]
    if missing_hangul := set(HANGUL_CODES) - hangul_glyphs.keys():
        raise ValueError(f"Missing Hangul glyphs: {sorted(missing_hangul)}")
    if missing := needed - glyphs.keys():
        raise ValueError(f"Missing Unifont glyphs: {sorted(missing)}")
    square_data = "".join(f"    {{0x{code:04x}, {format_rows(glyphs[code])}}},\n"
                          for code in sorted(glyphs))
    text_data = "".join(f"    {format_rows(text_glyphs[code])},\n" for code in TEXT_CODES)
    hangul_data = "".join(f"    {format_rows(hangul_glyphs[code])},\n" for code in HANGUL_CODES)
    data = ("static const struct bitmap font[] = {\n" + square_data + "};\n\n"
            "static const uint16_t text_font[][GLYPH_SIZE] = {\n" + text_data + "};\n\n"
            "static const uint16_t hangul_font[][GLYPH_SIZE] = {\n" + hangul_data + "};\n")
    output.parent.mkdir(exist_ok=True, parents=True)
    output.write_text(data, encoding="ascii")


if __name__ == "__main__":
    generate(*(Path(arg) for arg in sys.argv[1:]))
