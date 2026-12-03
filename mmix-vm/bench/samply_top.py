"""samply가 저장한 프로필(--save-only)에서 스레드별 함수 self 시간 비율을 낸다.
사용법: samply_top.py <프로필.json.gz> <실행 파일> [함수 수] [addr2line]
windows-gnu 빌드는 디버그 정보가 PDB가 아니라 실행 파일의 DWARF라, samply가 붙이지 못한 이름을 addr2line으로 찾는다.
주소는 실행 파일 기준 RVA이고 이미지 기준 주소(objdump -p의 ImageBase)를 더해 addr2line에 넘긴다."""
import gzip
import json
import os
import subprocess
import sys
from collections import Counter

path, exe = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 25
addr2line = sys.argv[4] if len(sys.argv) > 4 else "addr2line"
IMAGE_BASE = 0x140000000
exe_name = os.path.basename(exe)

prof = json.load(gzip.open(path) if path.endswith(".gz") else open(path))
libs = prof["libs"]
shared = prof.get("shared", {})

per_thread = []
addresses = set()
for th in prof["threads"]:
    stacks = [s for s in th["samples"]["stack"] if s is not None]
    if len(stacks) < 50:
        continue
    st, ft, fn, rt = th["stackTable"], th["frameTable"], th["funcTable"], th["resourceTable"]
    sa = th.get("stringArray") or shared.get("stringArray")
    keys = Counter()
    for s in stacks:
        frame = st["frame"][s]
        func = ft["func"][frame]
        res = fn["resource"][func]
        addr = ft["address"][frame]
        lib = libs[rt["lib"][res]]["name"] if res is not None and res >= 0 else None
        if lib == exe_name and addr is not None and addr >= 0:
            keys[("exe", addr)] += 1
            addresses.add(addr)
        else:
            keys[("other", lib or (sa[fn["name"][func]] if sa else "?"))] += 1
    per_thread.append((th.get("name"), len(stacks), keys))

# 주소 → 함수 이름(인라인된 경우 가장 바깥 함수)
names = {}
ordered = sorted(addresses)
for i in range(0, len(ordered), 500):
    chunk = ordered[i:i + 500]
    out = subprocess.run([addr2line, "-f", "-C", "-e", exe] + [hex(IMAGE_BASE + a) for a in chunk],
                         capture_output=True, text=True).stdout.splitlines()
    for a, j in zip(chunk, range(0, len(out), 2)):
        names[a] = out[j]

for name, n, keys in per_thread:
    agg = Counter()
    for (kind, k), c in keys.items():
        agg[names.get(k, hex(k)) if kind == "exe" else f"[{k}]"] += c
    print(f"== {name} 표본 {n}")
    for f, c in agg.most_common(top):
        print(f"  {100 * c / n:6.2f}%  {f[:120]}")
