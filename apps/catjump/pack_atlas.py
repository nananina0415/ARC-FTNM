"""4×4 스프라이트 작업 시트를 게임 아틀라스에 배치한다."""

import argparse

from PIL import Image, ImageOps

from gen_atlas import ATLAS_SIZE, FRAMES, OPAQUE_ALPHA


SHEET_ROWS = (
    ("idle", "blink", "run_1", "run_2"),
    ("crash", "duck_1", "duck_2", "cloud"),
    ("plane_1", "plane_2", "box_low_1", "box_low_2"),
    ("box_low_3", "box_tall_1", "box_tall_2", "box_tall_3"),
)

INK = (48, 52, 59)


def silhouette(sprite):
    alpha = sprite.getchannel("A").point(lambda value: 255 if value >= OPAQUE_ALPHA else 0)
    result = Image.new("RGBA", sprite.size)
    result.paste(Image.new("RGB", sprite.size, INK), mask=alpha)
    return result


def assemble(sheet):
    atlas = Image.new("RGBA", ATLAS_SIZE)
    columns = len(SHEET_ROWS[0])
    rows = len(SHEET_ROWS)
    for row, names in enumerate(SHEET_ROWS):
        for column, name in enumerate(names):
            cell = sheet.crop((
                column * sheet.width // columns, row * sheet.height // rows,
                (column + 1) * sheet.width // columns, (row + 1) * sheet.height // rows,
            ))
            visible = cell.getchannel("A").point(lambda alpha: 255 if alpha >= OPAQUE_ALPHA else 0)
            bounds = visible.getbbox()
            if bounds is None:
                raise ValueError(f"작업 시트의 {name} 칸이 비어 있습니다.")

            x, y, width, height = FRAMES[name]
            cropped = cell.crop(bounds)
            if name in SHEET_ROWS[0] or name == "crash":
                sprite = ImageOps.contain(cropped, (width, 3 * height // 5), Image.Resampling.NEAREST)
            elif name in ("duck_1", "duck_2"):
                sprite = cropped.resize((3 * width // 4, 3 * height // 8), Image.Resampling.NEAREST)
            else:
                sprite = ImageOps.contain(cropped, (width, height), Image.Resampling.NEAREST)
            atlas.paste(silhouette(sprite), (x + (width - sprite.width) // 2, y + height - sprite.height))
    return atlas


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sheet")
    parser.add_argument("output")
    args = parser.parse_args()
    with Image.open(args.sheet) as sheet:
        assemble(sheet.convert("RGBA")).save(args.output, optimize=True)


if __name__ == "__main__":
    main()
