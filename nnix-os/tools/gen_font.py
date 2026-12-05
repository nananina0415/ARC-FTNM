#!/usr/bin/env python3
"""Unifont BDF에서 ASCII와 앱에서 사용하는 전각 글리프를 생성한다."""

import argparse
import pathlib
import re
import sys

BDF  = pathlib.Path(__file__).parent.parent / 'res/unifont-17.0.05.bdf'
OUT  = pathlib.Path(__file__).parent.parent / 'src/unifont.h'

def parse(path, extra):
    glyphs = {}
    enc = None
    in_bm = False
    rows = []
    dwidth = None
    with path.open(encoding='utf-8') as source:
        for line in source:
            line = line.rstrip()
            if line.startswith('ENCODING'):
                enc = int(line.split()[1])
                rows = []
                dwidth = None
                in_bm = False
            elif line.startswith('DWIDTH'):
                dwidth = int(line.split()[1])
            elif line == 'BITMAP':
                in_bm = True
            elif line == 'ENDCHAR':
                if enc is not None and ((32 <= enc < 128 and dwidth == 8) or (enc in extra and dwidth == 16)):
                    glyphs[enc] = rows[:16]
                in_bm = False
            elif in_bm and line:
                rows.append(int(line, 16))
    return glyphs

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', nargs='?', type=pathlib.Path, default=OUT)
    parser.add_argument('--text-source', type=pathlib.Path)
    parser.add_argument('--hangul', action='store_true', help='한글 이름 입력용 음절과 자모를 추가한다.')
    args = parser.parse_args()

    extra = []
    if args.text_source:
        source = args.text_source.read_text(encoding='utf-8')
        literals = re.findall(r'\bu"([^"\\]*)"', source)
        extra = sorted({ord(ch) for text in literals for ch in text if ord(ch) >= 128})
    syllables = range(0xAC00, 0xD7A4) if args.hangul else ()
    if args.hangul:
        extra = sorted((set(extra) | set(range(0x3131, 0x3164))) - set(syllables))
    glyphs = parse(BDF, set(extra) | set(syllables))
    missing_extra = [f'U+{cp:04X}' for cp in (*extra, *syllables) if cp not in glyphs]
    if missing_extra:
        parser.error(f'전각 글리프를 찾을 수 없음: {", ".join(missing_extra)}')
    missing = [cp for cp in range(32, 127) if cp not in glyphs]
    if missing:
        print(f'Warning: missing codepoints: {missing}', file=sys.stderr)

    lines = [
        '/* tools/gen_font.py가 Unifont 17.0.05에서 자동 생성 */',
        '/* ASCII 32-127, 8x16 반각 글리프                   */',
        '#pragma once',
        '#include <stdint.h>',
        '',
        'static const uint8_t _font[96][16] = {',
    ]
    for cp in range(32, 128):
        data = glyphs.get(cp, [0]*16)
        row_str = ','.join(f'0x{b:02X}' for b in data)
        lines.append(f'/*{cp:3d}*/ {{{row_str}}},')
    lines += ['};', '']

    if extra:
        lines += [
            'static const struct { uint16_t codepoint; uint16_t rows[16]; } _font_wide[] = {',
        ]
        for cp in extra:
            row_str = ','.join(f'0x{row:04X}' for row in glyphs[cp])
            lines.append(f'    {{0x{cp:04X}, {{{row_str}}}}},')
        lines += ['};', '']

    if syllables:
        lines.append('static const uint16_t _font_hangul[][16] = {')
        for cp in syllables:
            row_str = ', '.join(f'0x{row:04X}' for row in glyphs[cp])
            lines.append(f'    {{{row_str}}},')
        lines += ['};', '']

    args.output.write_text('\n'.join(lines), encoding='utf-8')
    print(f'Written {args.output} ({96 + len(extra) + len(syllables)} glyphs)')

if __name__ == '__main__':
    main()
