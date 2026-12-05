#include "controls.h"
#include "panel_buttons.h"

#include <stdio.h>

#include <cdogs/campaigns.h>
#include <cdogs/draw/drawtools.h>
#include <cdogs/font.h>
#include <cdogs/text.h>

typedef struct
{
    char text[512];
    size_t length;
    bool korean;
} ControlsLine;

static PortControlsScreen currentScreen;

void PortControlsSet(const PortControlsScreen screen)
{
    currentScreen = screen;
}

static void AddLabel(ControlsLine *line, const char *key, const char *label)
{
    if (!*key || line->length >= sizeof line->text - 1)
    {
        return;
    }
    const int added = snprintf(
        line->text + line->length, sizeof line->text - line->length,
        "%s%s %s", line->length ? "  " : "", key, label);
    if (added > 0)
    {
        line->length = MIN(sizeof line->text - 1, line->length + (size_t)added);
    }
}

static void AddHint(ControlsLine *line, const char *key, const char *en, const char *ko)
{
    AddLabel(line, key, line->korean ? ko : en);
}

static void BuildControlsLine(ControlsLine *line)
{
    const char *direction = "↑↓←→";
    const char *vertical = "↑↓";
    const char *horizontal = "←→";
    const char *confirm = CdogsPanelButtonName(CMD_BUTTON1);
    const char *back = CdogsPanelButtonName(CMD_BUTTON2);
    const char *grenade = CdogsPanelButtonName(CMD_GRENADE);
    const char *map = CdogsPanelButtonName(CMD_MAP);
    const char *pause = CdogsPanelButtonName(CMD_ESC);
    const char *backLabel = line->korean ? "뒤로" : "Back";
    const char *confirmLabel = line->korean ? "확인" : "OK";
    const char *selectLabel = line->korean ? "선택" : "Select";
    const char *pauseLabel = line->korean ? "일시정지" : "Pause";
    switch (currentScreen)
    {
    case PORT_CONTROLS_MENU:
    case PORT_CONTROLS_OPTIONS:
    case PORT_CONTROLS_PAUSE:
    case PORT_CONTROLS_CHARACTER:
        AddLabel(line, vertical, selectLabel);
        if (currentScreen == PORT_CONTROLS_OPTIONS)
        {
            AddHint(line, horizontal, "Adjust", "변경");
        }
        else if (currentScreen == PORT_CONTROLS_CHARACTER)
        {
            AddHint(line, horizontal, "Rotate", "회전");
        }
        AddLabel(line, confirm, confirmLabel);
        AddLabel(line, back, backLabel);
        if (currentScreen == PORT_CONTROLS_PAUSE)
        {
            AddHint(line, pause, "Resume", "재개");
        }
        break;
    case PORT_CONTROLS_NAME:
        AddHint(line, direction, "Letter", "글자 선택");
        AddHint(line, confirm, "Type", "입력");
        AddHint(line, back, "Delete", "삭제");
        break;
    case PORT_CONTROLS_EQUIP:
    case PORT_CONTROLS_EQUIP_REMOVE:
    case PORT_CONTROLS_EQUIP_START:
    case PORT_CONTROLS_EQUIP_SLOT:
        AddLabel(line, direction, selectLabel);
        if (currentScreen == PORT_CONTROLS_EQUIP_START)
            AddHint(line, confirm, "Start", "임무 시작");
        else
            AddLabel(line, confirm, confirmLabel);
        if (currentScreen == PORT_CONTROLS_EQUIP_REMOVE)
        {
            AddHint(line, back, "Remove", "해제");
        }
        AddLabel(line, currentScreen == PORT_CONTROLS_EQUIP ? back : pause, backLabel);
        break;
    case PORT_CONTROLS_SKIP_TEXT:
        AddHint(line, confirm, "Show text", "내용 펼치기");
        AddLabel(line, pause, backLabel);
        break;
    case PORT_CONTROLS_CONTINUE:
        AddHint(line, confirm, "Continue", "계속");
        AddLabel(line, pause, backLabel);
        break;
    case PORT_CONTROLS_GAME:
        AddHint(line, direction, "Move", "이동");
        AddHint(line, confirm, "Fire", "공격");
        AddHint(line, back, "Swap/Pick up", "교체·줍기");
        AddHint(line, grenade, "Grenade", "수류탄");
        AddHint(line, CdogsPanelButtonName(CMD_STRAFE), "Strafe", "방향고정");
        if (IsAutoMapEnabled(gCampaign.Entry.Mode))
        {
            AddHint(line, map, "Map", "지도");
        }
        AddLabel(line, pause, pauseLabel);
        break;
    case PORT_CONTROLS_DIALOG:
        AddLabel(line, vertical, selectLabel);
        AddLabel(line, confirm, confirmLabel);
        break;
    case PORT_CONTROLS_MAP:
        AddHint(line, map, "Close map", "지도 닫기");
        break;
    case PORT_CONTROLS_SPECTATE:
        AddHint(line, direction, "Free look", "자유 시점");
        AddHint(line, confirm, "Next", "다음 대상");
        AddHint(line, back, "Previous", "이전 대상");
        AddLabel(line, pause, pauseLabel);
        break;
    default:
        break;
    }
}

void PortControlsDraw(void)
{
    if (currentScreen == PORT_CONTROLS_NONE)
    {
        return;
    }
    ControlsLine line = {
        .korean = ConfigGetEnum(&gConfig, "Interface.Language") == TEXT_KOREAN};
    BuildControlsLine(&line);
    if (!*line.text)
    {
        return;
    }
    const struct vec2i res = gGraphicsDevice.cachedConfig.Res;
    const int height = FontH() + 4;
    const struct vec2i origin = svec2i(0, res.y - height);
    const color_t background = {16, 18, 22, 240};
    DrawRectangle(&gGraphicsDevice, origin, svec2i(res.x, height), background, true);
    FontOpts opts = FontOptsNew();
    opts.HAlign = ALIGN_CENTER;
    opts.VAlign = ALIGN_CENTER;
    opts.Area = svec2i(res.x, height);
    opts.Pad.x = 3;
    FontStrEllipsis(line.text, origin, opts);
}
