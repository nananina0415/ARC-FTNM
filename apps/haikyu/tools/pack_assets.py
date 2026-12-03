"""원본 이미지를 RGBA8로, 음원을 NNIX용 big-endian PCM으로 변환한다."""

import argparse
import io
import re
import struct
import subprocess
from pathlib import Path

from PIL import Image
from resvg_py import svg_to_bytes


IMAGE = 1
AUDIO = 2
PATH_BYTES = 96
RECORD = struct.Struct(f">{PATH_BYTES}sIIIHH")


def audio_parameters(header):
    source = header.read_text(encoding="utf-8")
    return [int(re.search(rf"^#define\s+{name}\s+(\d+)", source, re.M)[1])
            for name in ("AUDIO_SAMPLE_RATE", "AUDIO_CHANNELS")]


def convert(source, ffmpeg, rate, channels, view_size):
    suffix = source.suffix.lower()
    if suffix in (".png", ".svg"):
        image_source = io.BytesIO(svg_to_bytes(svg_path=str(source), skip_system_fonts=True)) if suffix == ".svg" else source
        with Image.open(image_source) as original:
            image = original.convert("RGBA")
            if source.name in ("background.png", "start.png"):
                image = image.resize(view_size, Image.Resampling.LANCZOS)
            return IMAGE, *image.size, image.tobytes()
    if suffix in (".mp3", ".wav"):
        pcm = subprocess.run([
            ffmpeg, "-nostdin", "-v", "error", "-i", source, "-map", "0:a:0",
            "-ar", str(rate), "-ac", str(channels), "-f", "s16be", "-",
        ], check=True, stdout=subprocess.PIPE).stdout
        if not pcm or len(pcm) % (2 * channels):
            raise ValueError(f"PCM 프레임을 읽지 못했습니다. {source}")
        return AUDIO, 0, 0, pcm
    raise ValueError(f"지원하지 않는 에셋 형식입니다. {source}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("assets", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("audio_header", type=Path)
    parser.add_argument("engine_header", type=Path)
    parser.add_argument("--ffmpeg", required=True)
    args = parser.parse_args()
    rate, channels = audio_parameters(args.audio_header)
    engine = args.engine_header.read_text(encoding="utf-8")
    view_size = tuple(int(re.search(rf"{name}\s*=\s*(\d+)", engine)[1])
                      for name in ("HAIKYU_VIEW_WIDTH", "HAIKYU_VIEW_HEIGHT"))
    sources = sorted(path for path in args.assets.rglob("*") if path.is_file())
    temporary = args.output.with_suffix(".tmp")
    try:
        with temporary.open("wb") as bundle:
            bundle.write(struct.pack(">4sI", b"HKP1", len(sources)))
            bundle.seek(RECORD.size * len(sources), io.SEEK_CUR)
            table = []
            for source in sources:
                kind, width, height, payload = convert(source, args.ffmpeg, rate, channels, view_size)
                name = ("asset/" + source.relative_to(args.assets).as_posix()).encode("utf-8")
                if len(name) >= PATH_BYTES:
                    raise ValueError(f"에셋 경로가 너무 깁니다. {source}")
                table.append(RECORD.pack(name, kind, bundle.tell(), len(payload), width, height))
                bundle.write(payload)
            bundle.seek(8)
            bundle.writelines(table)
        temporary.replace(args.output)
    finally:
        temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
