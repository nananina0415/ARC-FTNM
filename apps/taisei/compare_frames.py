"""두 렌더러가 저장한 같은 프레임 이미지를 비교해 오차를 계산하고, 기준·새 결과·차이 이미지와 표를 한 폴더에 모은다.

사용법: compare_frames.py <기준 폴더> <새 결과 폴더> <출력 폴더> [--name 이름]
- 두 폴더에서 파일 이름이 같은 PNG끼리 비교한다(TAISEI_CAPTURE_FRAMES가 만드는 00000123.png 형식).
- 오차: PSNR(dB), SSIM(밝기, 8×8 상자 창), 화소 차이 최댓값·평균(0~255), 차이가 16을 넘는 화소 비율.
- 차이 이미지는 채널별 절댓값 차이를 4배 키운 것이다.
결과: <출력>/ref/, <출력>/test/, <출력>/diff/, <출력>/report.csv, <출력>/report.md
"""

import argparse
import csv
import math
import shutil
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "build" / "taisei-compare-tools"
sys.path.insert(0, str(TOOLS))

import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402


def load_rgb(path):
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float64)


def box_mean(img, size):
    # 적분 영상으로 size×size 상자 평균(유효 영역만)
    c = img.cumsum(0).cumsum(1)
    c = np.pad(c, ((1, 0), (1, 0)))
    s = c[size:, size:] - c[:-size, size:] - c[size:, :-size] + c[:-size, :-size]
    return s / (size * size)


def ssim(a, b, size=8):
    # 밝기(BT.601)로 계산한다
    w = np.array([0.299, 0.587, 0.114])
    x, y = a @ w, b @ w
    c1, c2 = (0.01 * 255) ** 2, (0.03 * 255) ** 2
    mx, my = box_mean(x, size), box_mean(y, size)
    vx = box_mean(x * x, size) - mx * mx
    vy = box_mean(y * y, size) - my * my
    cxy = box_mean(x * y, size) - mx * my
    s = ((2 * mx * my + c1) * (2 * cxy + c2)) / ((mx * mx + my * my + c1) * (vx + vy + c2))
    return float(s.mean())


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ref", type=Path)
    ap.add_argument("test", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--name", default="")
    args = ap.parse_args()

    for sub in ("ref", "test", "diff"):
        (args.out / sub).mkdir(parents=True, exist_ok=True)

    names = sorted(p.name for p in args.ref.glob("*.png") if (args.test / p.name).is_file())
    missing = sorted(p.name for p in args.ref.glob("*.png") if not (args.test / p.name).is_file())
    rows = []

    for name in names:
        a, b = load_rgb(args.ref / name), load_rgb(args.test / name)

        if a.shape != b.shape:
            rows.append({"frame": name, "note": f"size {a.shape[1]}x{a.shape[0]} vs {b.shape[1]}x{b.shape[0]}"})
            continue

        d = np.abs(a - b)
        mse = float((d ** 2).mean())
        psnr = math.inf if mse == 0 else 10 * math.log10(255 ** 2 / mse)
        rows.append({
            "frame": name,
            "psnr_db": "inf" if math.isinf(psnr) else f"{psnr:.2f}",
            "ssim": f"{ssim(a, b):.4f}",
            "max_diff": int(d.max()),
            "mean_diff": f"{d.mean():.3f}",
            "over16_pct": f"{100 * float((d.max(axis=2) > 16).mean()):.3f}",
            "note": "",
        })

        shutil.copy2(args.ref / name, args.out / "ref" / name)
        shutil.copy2(args.test / name, args.out / "test" / name)
        Image.fromarray(np.clip(d * 4, 0, 255).astype(np.uint8)).save(args.out / "diff" / name)

    fields = ["frame", "psnr_db", "ssim", "max_diff", "mean_diff", "over16_pct", "note"]

    with open(args.out / "report.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=fields)
        w.writeheader()
        w.writerows(rows)

    with open(args.out / "report.md", "w", encoding="utf-8") as f:
        f.write(f"# 프레임 비교 {args.name}\n\n")
        f.write(f"- 기준: `{args.ref}`\n- 새 결과: `{args.test}`\n")
        if missing:
            f.write(f"- 새 결과에 없는 프레임: {', '.join(missing)}\n")
        f.write("\n| 프레임 | PSNR(dB) | SSIM | 최대 차이 | 평균 차이 | 차이>16 화소(%) | 비고 |\n")
        f.write("|---|---|---|---|---|---|---|\n")
        for r in rows:
            f.write("| " + " | ".join(str(r.get(k, "")) for k in fields) + " |\n")

    print(f"compared {len(rows)} frames, missing {len(missing)} -> {args.out / 'report.md'}")


if __name__ == "__main__":
    main()
