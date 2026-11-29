"""언어 팩에서 빌드에 포함할 문자열 테이블을 생성한다."""

import argparse
import re
from pathlib import Path


C_STRING = r'"(?:[^"\\]|\\.)*"'
TEXT_PART = re.compile(rf'DOOM_TEXT\(({C_STRING})\)|([A-Z_][A-Z0-9_]*)')


def read_pack(path):
    source = path.read_text(encoding="utf-8").replace("\\\n", " ")
    values = {}
    for match in re.finditer(r"(?m)^#define[ \t]+(\w+)[ \t]+(DOOM_TEXT\([^\n]+)$", source):
        key, value = match.groups()
        parts = []
        remaining = value.strip()
        while remaining:
            part = TEXT_PART.match(remaining)
            if not part:
                raise ValueError(f"{path.name}: {key}: {remaining}")
            parts.append(part[1] or part[2])
            remaining = remaining[part.end():].strip()
        if key in values:
            raise ValueError(f"{path.name}: {key} 중복")
        values[key] = parts
    if "LANGUAGE_NAME" not in values:
        raise ValueError(f"{path.name}: LANGUAGE_NAME 누락")
    return values


def read_controls(path):
    controls = {}
    for lang, key, value in re.findall(
        rf"(?m)^DOOM_CONTROL\((\w+), (\w+), ({C_STRING})\)$",
        path.read_text(encoding="utf-8"),
    ):
        entries = controls.setdefault(lang, {})
        if key in entries:
            raise ValueError(f"{path.name}: {lang}/{key} 중복")
        entries[key] = [value]
    return controls


def expand(values, key, parent=()):
    if key in parent:
        raise ValueError(f"순환 문자열 참조: {' -> '.join((*parent, key))}")
    tokens = []
    for part in values[key]:
        if part.startswith('"'):
            tokens.append(part)
        else:
            tokens.extend(expand(values, part, (*parent, key)))
    return tokens


def format_entry(key, value):
    if key.startswith("SCOREBOARD_"):
        return f"    DOOM_SCOREBOARD_TEXT({value})"
    return f"    {value},"


def generate_language_data(source_dir, control_path, languages):
    packs = {path.stem[2:]: path for path in sorted(source_dir.glob("l_*.h"))}
    if languages == "all":
        selected = sorted(packs, key=lambda name: (name != "english", name))
    else:
        selected = [name.strip() for name in languages.split(",")]
    if not selected or any(name not in packs for name in selected):
        raise ValueError(f"알 수 없는 언어 목록: {languages}. 사용 가능: {', '.join(packs)}")
    if len(set(selected)) != len(selected):
        raise ValueError(f"언어가 중복되었습니다: {languages}")

    controls = read_controls(control_path)
    schema = read_pack(packs.get("english", packs[selected[0]]))
    keys = sorted((schema.keys() | controls["english"].keys()) - {"LANGUAGE_NAME"})
    output = [
        "#ifndef DOOM_LANGUAGE_DATA_H",
        "#define DOOM_LANGUAGE_DATA_H",
        "",
        f"#define DOOM_LANGUAGE_COUNT {len(selected)}",
        "",
        "#ifdef DOOM_SCOREBOARD",
        "#define DOOM_SCOREBOARD_TEXT(value) value,",
        "#else",
        "#define DOOM_SCOREBOARD_TEXT(value)",
        "#endif",
        "",
        "typedef enum",
        "{",
        "    TXT_NONE,",
        *[format_entry(key, f"TXT_{key}") for key in keys],
        "    TXT_COUNT",
        "} doom_text_id_t;",
        "",
    ]

    needs_vga = False
    tables = []
    for index, lang in enumerate(selected):
        values = read_pack(packs[lang])
        pack_controls = controls.get(lang, {})
        values.update(pack_controls)
        name = expand(values, "LANGUAGE_NAME")
        entries = {}
        missing = []
        for key in keys:
            try:
                entries[key] = expand(values, key)
            except KeyError:
                missing.append(key)
        # 슬롯 이름 앞뒤의 문구는 같은 언어에서 가져온다.
        for prefix in ("QSPROMPT", "QLPROMPT"):
            pair = (f"{prefix}_1", f"{prefix}_2")
            if any(key in missing for key in pair):
                for key in pair:
                    entries.pop(key, None)
        if index == 0 and missing:
            raise ValueError(f"{packs[lang].name}: 기본 언어 문구 누락: {', '.join(missing)}")
        unknown = set(values) - set(keys) - {"LANGUAGE_NAME"}
        if unknown:
            raise ValueError(f"{packs[lang].name}: 알 수 없는 문구: {', '.join(sorted(unknown))}")

        needs_vga |= any(not token.isascii() or re.search(r"\\[uU][0-9A-Fa-f]", token) for token in name)
        name_expr = " ".join(f"DOOM_TEXT({token})" for token in name)
        table_name = f"DOOM_LANGUAGE_VALUES_{index}"
        tables.append(f'    {{ "{lang}", {name_expr}, {{ {table_name} }} }}')
        output.append(f"#define {table_name} \\")
        rows = ["    0,"]
        for key in keys:
            tokens = entries.get(key, ())
            needs_vga |= any(not token.isascii() or re.search(r"\\[uU][0-9A-Fa-f]", token) for token in tokens)
            value = " ".join(f"DOOM_TEXT({token})" for token in tokens) if tokens else "0"
            rows.append(f"{format_entry(key, value)} /* {key} */")
        output.extend(row + (" \\" if n + 1 < len(rows) else "") for n, row in enumerate(rows))
        output.append("")

    if needs_vga:
        output.extend([
            "#ifndef DOOM_USE_VGA_SIZE",
            '#error "The selected languages require DOOM_USE_VGA_SIZE"',
            "#endif",
            "",
        ])
    output.append("#define DOOM_LANGUAGE_TABLE \\")
    output.append(", \\\n".join(tables))
    output.extend(["", "#endif", ""])
    return "\n".join(output)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("--source-dir", type=Path, default=Path(__file__).resolve().parents[1] / "src" / "DOOM")
    parser.add_argument("--controls", type=Path)
    parser.add_argument("--languages", default="english")
    args = parser.parse_args()
    try:
        data = generate_language_data(
            args.source_dir, args.controls or args.source_dir / "control_text.h", args.languages
        )
    except (ValueError, KeyError) as error:
        parser.error(str(error))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(data, encoding="utf-8")


if __name__ == "__main__":
    main()
