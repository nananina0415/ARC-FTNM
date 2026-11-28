import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile

TESTS = Path(__file__).resolve().parent
ROOT = TESTS.parent.parent
WIDTH, HEIGHT = 640, 480
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
from gen_text_font import read_glyphs


def glyph_frame(glyphs, placements):
    frame = bytearray(WIDTH * HEIGHT)
    for letter, left, top in placements:
        bitmap = glyphs[ord(letter)]
        stride = len(bitmap) // 16
        for y in range(16):
            for x in range(stride * 8):
                if bitmap[y * stride + x // 8] & (0x80 >> (x % 8)):
                    frame[(top + y) * WIDTH + left + x] = 4
    return frame


def compare(name, expected, actual):
    if actual == expected:
        return True
    difference = bytes(255 if a != b else 0 for a, b in zip(expected, actual))
    for label, pixels in [("expected", expected), ("actual", actual), ("diff", difference)]:
        output = Path.cwd() / f"{name}-{label}.pgm"
        brightness = bytes(255 if pixel else 0 for pixel in pixels)
        output.write_bytes(f"P5\\n{WIDTH} {HEIGHT}\\n255\\n".encode() + brightness)
        print(output)
    return False


def main():
    _, glyphs = read_glyphs(ROOT / "res/unifont-17.0.05.bdf")
    expected = {
        "mixed": glyph_frame(glyphs, [("A", 0, 0), ("한", 8, 0), ("B", 24, 0)]),
        "wrapped": glyph_frame(glyphs, [("A", 0, 0), ("한", 0, 16)]),
        "clipped": glyph_frame(glyphs, [("A", 0, 0)]),
        "surrogate": glyph_frame(glyphs, [("A", 0, 0), ("B", 8, 0)]),
        "reveal": glyph_frame(glyphs, [("A", 20, 24), ("B", 28, 24)]),
    }
    with ZipFile(TESTS / "vga_reference.zip") as baseline:
        for name in ["hud", "menu", "ending", "chat", "saves"]:
            expected[name] = baseline.read(f"{name}.raw")
    with TemporaryDirectory() as work:
        (Path(work) / "doomsav0.dsg").write_bytes(b"ASCII SAVE".ljust(24, b"\0"))
        subprocess.run([sys.argv[1], "-iwad", str(ROOT / "doom1.wad")],
                       cwd=work, timeout=60, check=True)
        results = [compare(name, frame, (Path(work) / f"{name}.raw").read_bytes())
                   for name, frame in expected.items()]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
