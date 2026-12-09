# PureDOOM.h 생성 스크립트.
# m_swap.h 직후에 MMIX 엔디언 패치(src/patch_puredoom.h)를 삽입한다.
# doom/ 디렉토리에서 실행. 출력 경로는 첫 번째 인자로 지정 (기본: src/PureDOOM.h).


import argparse
import glob
import re
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "PureDOOM" / "tools"))
from gen_languages import generate_language_data


DOOM_SRC   = "PureDOOM/src/DOOM"
OUR_SRC    = "src"               # 우리 수정본 우선 탐색 경로
PATCH_FILE = "src/patch_puredoom.h"
parser = argparse.ArgumentParser()
parser.add_argument("output", nargs="?", default="src/PureDOOM.h")
parser.add_argument("--panel", action="store_true")
parser.add_argument("--languages", default="korean,english")
args = parser.parse_args()
DOOM_OUT = args.output

files = []
code_files = []
done_files = []
final:str = ""


def resolve(filename):
    """src/ 에 동명 파일이 있으면 그것을, 없으면 원본 경로를 반환."""
    override = os.path.join(OUR_SRC, os.path.basename(filename))
    if os.path.basename(filename) == "control_text.h" and not args.panel:
        return filename
    if os.path.exists(override):
        print("Override: " + os.path.basename(filename))
        return override
    return filename


def replace_once(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f"PureDOOM 패치 위치를 찾을 수 없습니다: {old.strip()}")
    return source.replace(old, new, 1)


def patch_panel(source, name):
    if name == "m_misc.c":
        anchor = "default_t defaults[] =\n{\n"
        return replace_once(
            source, anchor,
            "int doom_panel_stick_strafe;\n\n" + anchor +
            '    {"panel_stick_strafe", &doom_panel_stick_strafe, 0},\n',
        )
    if name != "m_menu.c":
        return source
    with open(os.path.join(OUR_SRC, "patch_panel_menu.h"), encoding="utf-8") as file:
        patch = file.read()
    hangul = Path(OUR_SRC, "panel_hangul.h").read_text(encoding="utf-8")
    textentry = Path(OUR_SRC, "panel_textentry.h").read_text(encoding="utf-8")
    source = replace_once(source, "menuitem_t* OptionsMenu;",
                          patch + "\n#ifdef DOOM_USE_VGA_SIZE\n" + hangul + "\n" + textentry +
                          "#endif\n\nmenuitem_t* OptionsMenu;")
    for suffix, menu in (
        ("", "Full"), ("_no_mouse", "NoMouse"),
        ("_no_sound", "NoSound"), ("_no_sound_no_mouse", "NoSoundNoMouse"),
    ):
        anchor = f"    messages{suffix},\n"
        source = replace_once(source, anchor, f"    panel_stick{suffix},\n" + anchor)
        anchor = f"menuitem_t OptionsMenu{menu}[] =\n{{\n"
        source = replace_once(source, anchor, anchor + '    {2,"TXT_JSTK",M_PanelStick,0},\n')
    anchor = "static void M_DrawMenuLabel(char* name, int x, int y)\n{\n"
    source = replace_once(source, anchor, anchor + """    if (doom_strcmp(name, "TXT_JSTK") == 0)
    {
        M_DrawPanelStick(x, y);
        return;
    }
""")
    anchor = "    saveCharIndex = (int)D_TextUnits(savegamestrings[choice]);\n"
    source = replace_once(source, anchor, anchor + """#ifdef DOOM_USE_VGA_SIZE
    PanelTextEntry_Begin();
#endif
""")
    anchor = "    if (saveStringEnter)\n    {\n        switch (ch)"
    source = replace_once(source, anchor, """    if (saveStringEnter)
    {
#ifdef DOOM_USE_VGA_SIZE
        ch = PanelTextEntry_Key(ch, savegamestrings[saveSlot], SAVESTRINGSIZE, M_SetSaveName);
        if (!ch)
            return true;
#endif
        switch (ch)""")
    source = replace_once(source, "    if (SB_EnteringName())\n        return SB_NameKey(ch);",
                          """    if (SB_EnteringName())
    {
#ifdef DOOM_USE_VGA_SIZE
        ch = PanelTextEntry_Key(ch, SB_Name(), SCORE_NAME_CAPACITY, SB_SetName);
        if (!ch)
            return true;
#endif
        return SB_NameKey(ch);
    }""")
    source = replace_once(source, "    ch = -1;\n", """#ifdef DOOM_SCOREBOARD
    if (D_ShowingScoreboard())
    {
        if (ev->type == ev_keydown)
        {
            if (ev->data1 == DOOM_KEY_M || ev->data1 == DOOM_KEY_A)
            {
                M_StartControlPanel();
                S_StartSound(0, sfx_swtchn);
            }
            else
                SB_BoardKey(ev->data1);
        }
        return true;
    }
#endif

    ch = -1;
""")
    source = replace_once(source, "\n    if (D_ShowingScoreboard() && SB_BoardKey(ch))\n        return true;\n", "")
    anchor = "    // Keys usable within menu\n"
    source = replace_once(source, anchor, """    if (ch == DOOM_KEY_M ||
        (currentMenu == &MainDef && MainDef.menuitems == TitleMenu &&
         (ch == KEY_BACKSPACE || ch == DOOM_KEY_B)))
        ch = KEY_ESCAPE;

""" + anchor)
    anchor = "    // DRAW SKULL\n"
    source = replace_once(source, anchor, """    const doom_char_t* menu_hint = D_Text(TXT_CONTROL_ROW_22);
    M_WriteText((SCREENWIDTH - M_StringWidth(menu_hint)) / 2, SCREENHEIGHT - 13, menu_hint);

""" + anchor)
    source = replace_once(source, "        SB_DrawName();\n", """#ifdef DOOM_USE_VGA_SIZE
        PanelTextEntry_Draw(SB_Name(), D_Text(TXT_SCOREBOARD_NEW));
        SB_DrawError();
#else
        SB_DrawName();
#endif
""")
    anchor = "    inhelpscreens = false;\n"
    return replace_once(source, anchor, anchor + """
#ifdef DOOM_USE_VGA_SIZE
    if (menuactive && saveStringEnter)
    {
        inhelpscreens = true;
        V_ClearTextBoxes();
        doom_memset(screens[0], 0, SCREENWIDTH * SCREENHEIGHT);
        PanelTextEntry_Draw(savegamestrings[saveSlot], D_Text(TXT_TEXTENTRY_SAVE_TITLE));
        return;
    }
#endif
""")


class File:
    def __init__(self, filename) -> None:
        filename = resolve(filename)
        if Path(filename).name == "doom_language_data.h":
            self.content = generate_language_data(
                Path(DOOM_SRC), Path(resolve(DOOM_SRC + "/control_text.h")), args.languages
            )
        else:
            with open(filename, "r", encoding="utf-8") as file:
                self.content = file.read()
        if args.panel:
            self.content = patch_panel(self.content, os.path.basename(filename))

        # 이 파일이 의존하는 헤더 목록 추출
        self.headers = re.findall(r'#include \"(\w+\.h)\"', self.content)

        # #include를 주석 처리 (단일 헤더로 합치므로 중복 include 방지)
        # DOOM.c는 시스템 헤더(<...>)를 포함하므로 따옴표 include만 주석 처리,
        # 나머지 파일은 모든 #include를 주석 처리.
        if os.path.basename(filename) == "DOOM.c":
            self.content = re.sub(r'#include[ \t]+\"', '//#include "', self.content)
        else:
            self.content = re.sub(r'#include', '//#include', self.content)

        # 파일 상단의 저작권 블록 제거 (PureDOOM.h 상단에 통합 저작권 포함)
        # // 로 시작하지 않는 첫 번째 비빈 줄을 찾아 그 앞까지 잘라냄.
        # `:=` 문법: https://docs.python.org/3/whatsnew/3.8.html#assignment-expressions
        if (match := re.search(r'(^|\n)(?!//|\n)', self.content)) is not None:
            # 매치 위치 이전(저작권 블록)을 제거. 매치는 실제 코드 직전 문자를 가리킴.
            self.content = self.content[match.end():]

        # 파일 끝의 $Log:$ 블록 제거
        self.content = re.sub(r'\/\/-----------------------------------------------------------------------------\n\/\/\n\/\/ \$Log\:\$\n\/\/\n\/\/-----------------------------------------------------------------------------', '', self.content)

        self.name = os.path.basename(filename)

    def __repr__(self) -> str:
        return self.name + " -> " + str(self.headers)


# 헤더 파일 수집 (DOOM.h, d_french.h는 별도 처리)
headers = glob.glob(DOOM_SRC + "/*.h")
headers.sort()
for header in headers:
    if Path(header).name in {"DOOM.h", "d_french.h"} or Path(header).name.startswith("l_"):
        continue
    files.append(File(header))

# 구현 파일 수집
codes = glob.glob(DOOM_SRC + "/*.c")
codes.sort() # 결정론적 순서 보장
for code in codes:
    code_files.append(File(code))

# DOOM.h를 맨 앞에 배치 (공개 API 헤더)
with open(resolve(DOOM_SRC + "/DOOM.h"), "r", encoding="utf-8") as header:
    final += header.read()
print("Concat: DOOM.h")
done_files.append("DOOM.h")

# 의존성이 모두 처리된 헤더부터 순서대로 concat
while len(files) > 0:
    # 아직 처리되지 않은 의존 헤더가 없는 파일을 찾음
    found = False
    for file in files:
        has_dependencies = False
        for header in file.headers:
            if header not in done_files:
                has_dependencies = True
                break
        if has_dependencies:
            continue # 의존성 미충족, 다음 파일 시도
        found = True
        print("Concat: " + file.name)
        final += file.content
        done_files.append(file.name)
        files.remove(file)
        # m_swap.h 직후에 MMIX 엔디언 패치 삽입
        if file.name == "m_swap.h":
            with open(PATCH_FILE, "r", encoding="utf-8") as pf:
                final += "\n" + pf.read()
            print("Inserted: " + PATCH_FILE)
        break
    if not found:
        print("순환 의존성 발생: " + str(files))
        exit(1)

final += "\n#if defined(DOOM_IMPLEMENTATION)\n"

# 구현 파일들을 DOOM_IMPLEMENTATION 블록 안에 추가
for file in code_files:
    print("Concat: " + file.name)
    final += file.content

final += "\n#endif // DOOM_IMPLEMENTATION\n"

# 단일 헤더 출력
with open(DOOM_OUT, "w", encoding="utf-8") as file:
    file.write(final)
print("Written: " + DOOM_OUT)
