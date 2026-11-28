"""Generate l_english.h from source literals that reach VGA text boxes.

Requires CodeQL CLI, its C/C++ query pack, and a C compiler.
Run: python tools/gen_english_text.py [--codeql PATH] [--cc PATH]
"""

import argparse
import csv
import hashlib
import json
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path


TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
SOURCES = ROOT / "src" / "DOOM"


def run(command, cwd):
    subprocess.run(command, cwd=cwd, check=True)


def extract_database(codeql, compiler, work):
    sources = sorted(SOURCES.glob("*.c"))
    # The bitmap tables contain glyph pixels and have no text-producing code.
    sources = [str(source) for source in sources if source.name != "v_font_data.c"]
    build = [compiler, "-std=gnu17", "-DDOOM_USE_VGA_SIZE", "-c", *sources]
    build_command = subprocess.list2cmdline(build) if os.name == "nt" else shlex.join(build)
    database = work / "database"
    run(
        [
            codeql, "database", "create", str(database), "--language=c-cpp",
            f"--source-root={ROOT}", f"--working-dir={work}",
            "--no-calculate-baseline", f"--command={build_command}",
        ],
        work,
    )
    return database


def query_literals(codeql, database, work):
    query_dir = work / "query"
    query_dir.mkdir()
    (query_dir / "qlpack.yml").write_text(
        'name: puredoom/english-text\ndependencies:\n  codeql/cpp-all: "12.4.2"\n', encoding="utf-8"
    )
    query = query_dir / "textbox_literals.ql"
    shutil.copyfile(TOOLS / query.name, query)
    run([codeql, "pack", "install"], query_dir)
    results = work / "literals.bqrs"
    run([codeql, "query", "run", str(query), f"--database={database}", f"--output={results}"], work)
    table = work / "literals.csv"
    run([codeql, "bqrs", "decode", str(results), "--format=csv", f"--output={table}"], work)

    literals = defaultdict(set)
    with table.open(encoding="utf-8-sig", newline="") as rows:
        for row in csv.DictReader(rows):
            literals[row["text"]].add((row["file"].replace("\\", "/"), int(row["line"])))
    return literals


def c_string(text):
    return "DOOM_TEXT(" + json.dumps(text, ensure_ascii=False) + ")"



def write_header(output, literals):
    lines = ['#ifndef L_ENGLISH_H', '#define L_ENGLISH_H', '#include "DOOM.h"', ""]
    for text, locations in sorted(literals.items(), key=lambda item: (min(item[1]), item[0])):
        key = hashlib.sha256(text.encode("utf-8")).hexdigest()[:16].upper()
        file, line = min(locations)
        lines.extend([f"/* {file}:{line} */", f"#define L_ENGLISH_{key} {c_string(text)}"])
    lines.extend(["", "#endif", ""])
    output.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--codeql", default="codeql", help="CodeQL CLI executable")
    parser.add_argument("--cc", default="gcc", help="C compiler executable")
    parser.add_argument("--output", type=Path, default=ROOT / "build-english-text" / "l_english.h")
    args = parser.parse_args()
    codeql = shutil.which(args.codeql)
    compiler = shutil.which(args.cc)
    if not codeql or not compiler:
        parser.error("CodeQL and the C compiler must be on PATH or passed explicitly")

    with tempfile.TemporaryDirectory(prefix="puredoom-text-", ignore_cleanup_errors=True) as directory:
        work = Path(directory)
        database = extract_database(codeql, compiler, work)
        literals = query_literals(codeql, database, work)
        if not literals:
            sys.exit("No literals reached the VGA text boxes. Check the extraction and query.")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_header(args.output, literals)
    print(f"Wrote {len(literals)} distinct literals to {args.output}")


if __name__ == "__main__":
    main()