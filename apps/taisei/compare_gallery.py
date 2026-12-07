"""compare_frames.py 결과를 한 화면에서 볼 수 있는 갤러리(index.html)로 모은다.

사용법: compare_gallery.py <비교 폴더(build/taisei-compare)>
스테이지마다 프레임별로 gl33(기준) | gles20 | 차이 이미지와 수치를 나란히 보이고,
기준 잡음(gl33을 두 번 찍은 것끼리)의 수치도 함께 적는다. 이미지를 누르면 원본 크기로 열린다.
"""

import csv
import html
import sys
from pathlib import Path


def load(path):
    if not path.is_file():
        return {}
    with open(path, encoding="utf-8") as f:
        return {r["frame"]: r for r in csv.DictReader(f)}


root = Path(sys.argv[1])
stages = sorted(p.name for p in root.iterdir() if (p / "report.csv").is_file() and not p.name.endswith("_baseline"))

out = [
    "<!doctype html><meta charset='utf-8'><title>gl33 대 gles20 비교</title>",
    "<style>body{font-family:sans-serif;background:#222;color:#ddd;margin:16px}"
    "table{border-collapse:collapse}td,th{padding:4px;vertical-align:top;border-bottom:1px solid #444}"
    "img{width:400px;display:block}a{color:#9cf}.num{font-size:13px;white-space:nowrap}"
    "nav a{margin-right:12px}</style>",
    "<h1>gl33(기준) 대 gles20(ANGLE ES 2.0, vc4에 없는 확장 끔)</h1>",
    "<p>차이 이미지는 채널별 차이를 4배 키운 것. 기준 잡음은 gl33을 두 번 찍은 것끼리의 차이.</p>",
    "<nav>" + "".join(f"<a href='#{s}'>{html.escape(s)}</a>" for s in stages) + "</nav>",
]

for s in stages:
    rows = load(root / s / "report.csv")
    base = load(root / f"{s}_baseline" / "report.csv")
    out.append(f"<h2 id='{s}'>{html.escape(s)}</h2><table>")
    out.append("<tr><th>프레임</th><th>gl33 (기준)</th><th>gles20</th><th>차이 ×4</th><th>수치</th></tr>")
    for frame, r in rows.items():
        b = base.get(frame, {})
        imgs = "".join(
            f"<td><a href='{s}/{sub}/{frame}'><img src='{s}/{sub}/{frame}' loading='lazy'></a></td>"
            for sub in ("ref", "test", "diff")
        )
        nums = (
            f"PSNR {r.get('psnr_db')} dB<br>SSIM {r.get('ssim')}<br>최대 차이 {r.get('max_diff')}<br>"
            f"평균 차이 {r.get('mean_diff')}<br>차이&gt;16 {r.get('over16_pct')}%<br><br>"
            f"기준 잡음<br>PSNR {b.get('psnr_db', '-')} dB<br>SSIM {b.get('ssim', '-')}<br>최대 차이 {b.get('max_diff', '-')}"
        )
        out.append(f"<tr><td>{html.escape(frame)}</td>{imgs}<td class='num'>{nums}</td></tr>")
    out.append("</table>")

(root / "index.html").write_text("\n".join(out), encoding="utf-8")
print(root / "index.html")
