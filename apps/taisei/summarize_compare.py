"""compare_frames.py가 만든 report.csv들을 스테이지별로 모아 요약표(summary.md)를 만든다.

사용법: summarize_compare.py <비교 폴더(build/taisei-compare)>
- <이름>/report.csv: gl33(기준) 대 gles20
- <이름>_baseline/report.csv: gl33을 두 번 찍은 것끼리(같은 렌더러의 잡음)
"""

import csv
import math
import sys
from pathlib import Path


def load(path):
    if not path.is_file():
        return []
    with open(path, encoding="utf-8") as f:
        return [r for r in csv.DictReader(f) if r.get("psnr_db")]


def stats(rows):
    if not rows:
        return "-", "-", "-", "-"
    psnr = [math.inf if r["psnr_db"] == "inf" else float(r["psnr_db"]) for r in rows]
    finite = [p for p in psnr if not math.isinf(p)]
    ssim = [float(r["ssim"]) for r in rows]
    maxd = [int(r["max_diff"]) for r in rows]
    over = [float(r["over16_pct"]) for r in rows]
    min_psnr = f"{min(finite):.1f}" if finite else "inf"
    return min_psnr, f"{min(ssim):.4f}", str(max(maxd)), f"{max(over):.3f}"


root = Path(sys.argv[1])
names = sorted(p.name for p in root.iterdir() if (p / "report.csv").is_file() and not p.name.endswith("_baseline"))
lines = [
    "# gl33 대 gles20 프레임 비교 요약",
    "",
    "- 각 스테이지 데모 리플레이(현재 버전으로 다시 기록)의 스테이지 프레임 120·400·…·2200을 비교했다.",
    "- gles20은 데스크톱 ANGLE의 OpenGL ES 2.0 컨텍스트에서, vc4(라즈베리 파이 3)에 없는 GL 확장을 끄고 찍었다.",
    "- 기준 잡음은 gl33을 두 번 찍은 것끼리의 차이다.",
    "- 값은 프레임들 중 가장 나쁜 값이다(PSNR·SSIM은 최솟값, 최대 차이·차이>16 화소 비율은 최댓값).",
    "",
    "| 스테이지 | 프레임 수 | PSNR(dB) | SSIM | 최대 차이 | 차이>16 화소(%) | 기준 잡음 PSNR | 기준 잡음 SSIM | 기준 잡음 최대 차이 |",
    "|---|---|---|---|---|---|---|---|---|",
]
for n in names:
    rows = load(root / n / "report.csv")
    base = load(root / f"{n}_baseline" / "report.csv")
    s, b = stats(rows), stats(base)
    lines.append(f"| {n} | {len(rows)} | {s[0]} | {s[1]} | {s[2]} | {s[3]} | {b[0]} | {b[1]} | {b[2]} |")

(root / "summary.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
print("\n".join(lines))
