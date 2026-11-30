"""러너의 스프라이트 시트를 RGB 그리기 데이터로 변환한다."""

import sys
from itertools import groupby
from pathlib import Path


ATLAS_SIZE = (1233, 100)
HIGH_RES_DENSITY = 2
HIGH_RES_SIZE = tuple(length * HIGH_RES_DENSITY for length in ATLAS_SIZE)
OPAQUE_ALPHA = 128
WHITE_LEVEL = 248


def row_frames(names, x, y, width, height):
    return {name: (x + index * width, y, width, height) for index, name in enumerate(names)}


def box_frames(size, x, width, height):
    frames = {}
    for count in range(1, 4):
        frames[f"box_{size}_{count}"] = (x, 2, width * count, height)
        x += width * count
    return frames


FRAMES = {
    **row_frames(("idle", "blink", "run_1", "run_2"), 848, 2, 44, 47),
    "crash": (1068, 2, 44, 47),
    **row_frames(("duck_1", "duck_2"), 1112, 2, 59, 47),
    **row_frames(("plane_1", "plane_2"), 134, 2, 46, 40),
    **box_frames("low", 228, 17, 35),
    **box_frames("tall", 332, 25, 50),
    "cloud": (86, 2, 46, 14),
}

SHARED_BOUNDS = (
    ("idle", "blink", "run_1", "run_2", "crash"),
    ("duck_1", "duck_2"),
    ("plane_1", "plane_2"),
)


def remove_outer_white(frame):
    width, height = frame.size
    pixels = frame.load()
    pending = [(x, y) for x in range(width) for y in (0, height - 1)]
    pending.extend((x, y) for y in range(1, height - 1) for x in (0, width - 1))
    visited = set()
    # 프레임 바깥과 이어지는 흰색만 지우고 눈이나 하이라이트를 남긴다.
    while pending:
        x, y = pending.pop()
        if (x, y) in visited:
            continue
        visited.add((x, y))
        red, green, blue, alpha = pixels[x, y]
        if alpha >= OPAQUE_ALPHA and min(red, green, blue) < WHITE_LEVEL:
            continue
        pixels[x, y] = (0, 0, 0, 0)
        pending.extend(
            (nx, ny)
            for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))
            if 0 <= nx < width and 0 <= ny < height
        )


def write_night_lights(output, frame):
    from PIL import ImageDraw, ImageOps

    opaque = frame.getchannel("A").point(lambda alpha: 255 if alpha >= OPAQUE_ALPHA else 0)
    # 바깥과 이어진 여백을 제외하면 눈과 창문에 해당하는 투명 픽셀만 0으로 남는다.
    mask = ImageOps.expand(opaque, border=1, fill=0)
    ImageDraw.floodfill(mask, (0, 0), 128)
    for y in range(frame.height):
        for value, run in groupby(range(frame.width), key=lambda x: mask.getpixel((x + 1, y + 1))):
            if value == 0:
                columns = list(run)
                output.append(f"    {{ {columns[0]}, {y}, {len(columns)}, 1, SPRITE_NIGHT_LIGHT }},")


def write_frame(output, name, frame, density, has_lights):
    width, height = frame.size
    output.append(f"static const sprite_block_t atlas_{name}_blocks[] = {{")
    for y in range(height):
        x = 0
        while x < width:
            start = x
            color = frame.getpixel((x, y))
            x += 1
            while x < width and frame.getpixel((x, y)) == color:
                x += 1
            red, green, blue, alpha = color
            if alpha >= OPAQUE_ALPHA:
                rgb = f"{red:02x}{green:02x}{blue:02x}"
                output.append(f"    {{ {start}, {y}, {x - start}, 1, 0x{rgb} }},")
    if has_lights:
        write_night_lights(output, frame)
    output.extend([
        "};",
        f"static const sprite_t atlas_{name} = "
        f"DENSE_SPRITE(atlas_{name}_blocks, {width // density}, {height // density}, {density});",
        "",
    ])


def generate(image, target):
    if image.format != "PNG" or image.size not in (ATLAS_SIZE, HIGH_RES_SIZE):
        raise ValueError(
            f"러너 스프라이트 시트는 {ATLAS_SIZE[0]}×{ATLAS_SIZE[1]} 또는 "
            f"{HIGH_RES_SIZE[0]}×{HIGH_RES_SIZE[1]} PNG여야 합니다."
        )

    density = HIGH_RES_DENSITY if image.size == HIGH_RES_SIZE else 1
    rgba = image.convert("RGBA")
    frames = {}
    bounds = {}
    for name, dimensions in FRAMES.items():
        x, y, width, height = (length * density for length in dimensions)
        frame = rgba.crop((x, y, x + width, y + height))
        if name != "cloud":
            remove_outer_white(frame)
        bbox = frame.getchannel("A").point(lambda alpha: 255 if alpha >= OPAQUE_ALPHA else 0).getbbox()
        if bbox is None:
            raise ValueError(f"{name} 칸이 비어 있습니다. 위치 ({x}, {y}), 크기 {width}×{height}")
        frames[name] = frame
        bounds[name] = bbox

    for group in SHARED_BOUNDS:
        boxes = [bounds[name] for name in group]
        left, top = (min(box[edge] for box in boxes) for edge in (0, 1))
        right, bottom = (max(box[edge] for box in boxes) for edge in (2, 3))
        for name in group:
            bounds[name] = (left, top, right, bottom)

    output = []
    for name, frame in frames.items():
        left, top, right, bottom = bounds[name]
        # 투명 여백의 경계가 논리 픽셀의 중간에서 끊기면 발 위치가 어긋난다.
        aligned_bounds = (
            left - left % density, top - top % density,
            right + (-right % density), bottom + (-bottom % density),
        )
        building = Path(image.filename).name == "city.png" and name.startswith("box_")
        cat = name in SHARED_BOUNDS[0] or name in SHARED_BOUNDS[1]
        write_frame(output, name, frame.crop(aligned_bounds), density, building or cat)
    target.write_text("\n".join(output), encoding="ascii")


def main(source, target):
    try:
        from PIL import Image
    except ModuleNotFoundError as error:
        raise SystemExit(f'스프라이트 시트를 변환하려면 "{sys.executable}" -m pip install Pillow를 실행하세요.') from error

    try:
        with Image.open(source) as image:
            generate(image, target)
    except (OSError, ValueError) as error:
        raise SystemExit(f"{source}: {error}") from error


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
