#include "pch.h"
#include "fov.h"

namespace t5
{
namespace sp
{
namespace
{
// com_useConfig is off on Xbox, so archived dvars are never written.
const char *const PREFERENCES_PATH = "codxe:\\t5_sp_fov.txt";
const char *const OPTIONS_MENU = "ingameoptions";

const float STOCK_FOV = 65.0f;
const float MAX_FOV = 150.0f; // with both settings. The view stretches a lot by then, and breaks at 180.

struct Preference
{
    const char *dvarName;
    const char *label;
    const char *format;
    float minimum;
    float maximum;
    float step;
    const dvar_s *dvar;
};

enum
{
    PREFERENCE_FOV,
    PREFERENCE_SCALE,
    PREFERENCE_COUNT,
};

// Ranges and steps of the menu rows. cg_fov_user does not affect ADS, cg_fovscale_user does.
Preference preferences[PREFERENCE_COUNT] = {
    {"cg_fov_user", "FIELD OF VIEW", "%.0f", 65.0f, 120.0f, 5.0f, nullptr},
    {"cg_fovscale_user", "FOV SCALE", "%.2f", 0.5f, 2.0f, 0.05f, nullptr},
};

bool unsaved = false;

void SetPreference(const Preference &preference, float value)
{
    char text[32];
    _snprintf_s(text, ARRAYSIZE(text), _TRUNCATE, "%g", value);
    Dvar_SetFromStringByName(preference.dvarName, text);
}

void LoadPreferences()
{
    FILE *file = nullptr;
    if (fopen_s(&file, PREFERENCES_PATH, "r") != 0 || !file)
        return;
    float values[PREFERENCE_COUNT];
    const bool complete = fscanf_s(file, "%f %f", &values[0], &values[1]) == PREFERENCE_COUNT;
    fclose(file);
    for (int i = 0; complete && i < PREFERENCE_COUNT; ++i)
        SetPreference(preferences[i],
                      (std::max)(preferences[i].minimum, (std::min)(values[i], preferences[i].maximum)));
}

void SavePreferences()
{
    unsaved = false;
    FILE *file = nullptr;
    if (fopen_s(&file, PREFERENCES_PATH, "w") != 0 || !file)
    {
        DbgPrint("[codxe][T5 SP][Fov] Could not write %s\n", PREFERENCES_PATH);
        return;
    }
    fprintf(file, "%.0f %.2f\n", preferences[PREFERENCE_FOV].dvar->value, preferences[PREFERENCE_SCALE].dvar->value);
    fclose(file);
}

// The game registers its dvars before this module is loaded, so there is no dvar init to hook.
void EnsurePreferencesRegistered()
{
    if (preferences[PREFERENCE_FOV].dvar)
        return;
    preferences[PREFERENCE_FOV].dvar =
        Dvar_RegisterFloat("cg_fov_user", STOCK_FOV, 1.0f, 160.0f, DVAR_ARCHIVE, "Preferred base field of view");
    preferences[PREFERENCE_SCALE].dvar =
        Dvar_RegisterFloat("cg_fovscale_user", 1.0f, 0.2f, 2.0f, DVAR_ARCHIVE, "Preferred field of view scale");
    LoadPreferences();
}

// Scripts keep changing cg_fov and cg_fovScale, so scale them only while the view is calculated.
Detour CG_CalcFov_Detour;

void CG_CalcFov_Hook(int localClientNum, float fov)
{
    const auto original = CG_CalcFov_Detour.GetOriginal<decltype(CG_CalcFov)>();
    dvar_s *base = *cg_fov;
    dvar_s *scale = *cg_fovScale;
    const dvar_s *userFov = preferences[PREFERENCE_FOV].dvar;
    const dvar_s *userScale = preferences[PREFERENCE_SCALE].dvar;
    if (fov > 0.0f || !base || !scale || !userFov || !userScale)
    {
        original(localClientNum, fov);
        return;
    }
    const float stockBase = base->value;
    const float stockScale = scale->value;
    base->value = (std::min)(stockBase * userFov->value / STOCK_FOV, MAX_FOV);
    scale->value = (std::min)(stockScale * userScale->value, MAX_FOV / base->value);
    original(localClientNum, fov);
    base->value = stockBase;
    scale->value = stockScale;
}

// Layout of the stock menu (ui/ingame_options.menu): from the left edge and the middle of a 640x480 screen.
const int ALIGN_LEFT = 1;
const int ALIGN_CENTER = 2;
const float ROW_X = 30.0f;
const float ROW_W = 375.0f;
const float ROW_H = 17.0f;
const float ROW_PITCH = 19.0f;
const float FIRST_ROW_Y = -110.0f;
const float LABEL_X = ROW_X + 22.0f;
const float VALUE_X = ROW_X + 215.5f;
const float TEXT_Y = 16.3f;
const float TEXT_SCALE = 0.315f;
const int FONT_ROW = 1;

const float COLOR_ROW[4] = {0.0f, 0.0f, 0.0f, 0.3f};
const float COLOR_WHITE[4] = {1.0f, 1.0f, 1.0f, 1.0f};
const float COLOR_BLACK[4] = {0.0f, 0.0f, 0.0f, 1.0f};

const int NO_ROW = -1;
int row = NO_ROW; // the one of these rows with the cursor

menuDef_t *GetOptionsMenu(int localClientNum)
{
    if (localClientNum != 0)
        return nullptr;
    menuDef_t *menu = Menu_GetFocused(UI_GetContext(localClientNum));
    return menu && menu->window.name && _stricmp(menu->window.name, OPTIONS_MENU) == 0 ? menu : nullptr;
}

// Visible rows depend on the game mode.
float LastStockRowY(int localClientNum, const menuDef_t *menu)
{
    const int context = UI_GetContext(localClientNum)->contextIndex;
    float last = FIRST_ROW_Y;
    for (int i = 0; i < menu->itemCount; ++i)
    {
        itemDef_s *item = menu->items[i];
        if ((item->type == ITEM_TYPE_BUTTON || item->type == ITEM_TYPE_MULTI) && item->window.rect.y > last &&
            Item_IsVisible(localClientNum, context, item))
            last = item->window.rect.y;
    }
    return last;
}

float StockCursorY(int localClientNum, const menuDef_t *menu)
{
    const int cursor = menu->cursorItem[UI_GetContext(localClientNum)->contextIndex];
    return cursor >= 0 && cursor < menu->itemCount ? menu->items[cursor]->window.rect.y : FIRST_ROW_Y;
}

void DrawRow(const ScreenPlacement *place, const Preference &preference, float y, bool focused)
{
    const float *color = focused ? COLOR_BLACK : COLOR_WHITE;
    Font_s *font = UI_GetFontHandle(place, FONT_ROW, TEXT_SCALE);
    if (*whiteMaterial)
        UI_DrawHandlePic(place, ROW_X, y, ROW_W, ROW_H, ALIGN_LEFT, ALIGN_CENTER, focused ? COLOR_WHITE : COLOR_ROW,
                         *whiteMaterial);
    UI_DrawText(place, preference.label, 64, font, LABEL_X, y + TEXT_Y, ALIGN_LEFT, ALIGN_CENTER, TEXT_SCALE, color, 0);

    char value[16];
    _snprintf_s(value, ARRAYSIZE(value), _TRUNCATE, preference.format, preference.dvar->value);
    UI_DrawText(place, value, 16, font, VALUE_X, y + TEXT_Y, ALIGN_LEFT, ALIGN_CENTER, TEXT_SCALE, color, 0);
}

void Change(const Preference &preference, int direction)
{
    // Avoid float drift.
    const int steps = static_cast<int>((preference.maximum - preference.minimum) / preference.step + 0.5f);
    const int step =
        static_cast<int>((preference.dvar->value - preference.minimum) / preference.step + 0.5f) + direction;
    SetPreference(preference,
                  preference.minimum + preference.step * static_cast<float>((std::max)(0, (std::min)(step, steps))));
    unsaved = true;
}
} // namespace

void Fov::BeforeUIRefresh(int localClientNum)
{
    EnsurePreferencesRegistered();
    if (localClientNum != 0)
        return;
    if (!GetOptionsMenu(localClientNum))
    {
        row = NO_ROW;
        if (unsaved)
            SavePreferences();
        return;
    }
    if (row == NO_ROW)
        return;

    // Hide the stock highlight.
    UILocalVar *highlight = UILocalVar_FindOrCreate(UI_GetLocalVars(UI_GetContext(localClientNum)), "ui_highlight");
    if (highlight)
        UILocalVar_SetInt(highlight, 0);
}

void Fov::AfterUIRefresh(int localClientNum)
{
    const menuDef_t *menu = GetOptionsMenu(localClientNum);
    if (!menu)
        return;
    const ScreenPlacement *place = &scrPlaceView[UI_GetContext(localClientNum)->contextIndex];
    const float last = LastStockRowY(localClientNum, menu);
    for (int i = 0; i < PREFERENCE_COUNT; ++i)
        DrawRow(place, preferences[i], last + ROW_PITCH * static_cast<float>(i + 1), i == row);
}

bool Fov::OnUIKeyEvent(int localClientNum, int key, int down, UI_KeyEvent_t original)
{
    const menuDef_t *menu = GetOptionsMenu(localClientNum);
    if (!menu || !down)
        return false;
    const bool up = key == K_DPAD_UP || key == K_APAD_UP;
    const bool next = key == K_DPAD_DOWN || key == K_APAD_DOWN;
    const bool left = key == K_DPAD_LEFT || key == K_APAD_LEFT;
    const bool right = key == K_DPAD_RIGHT || key == K_APAD_RIGHT;

    if (row == NO_ROW)
    {
        if (!up && !next)
            return false;
        // The stock cursor skips disabled rows, so move it to find out whether it wraps.
        const float before = StockCursorY(localClientNum, menu);
        original(localClientNum, key, down);
        const float after = StockCursorY(localClientNum, menu);
        if (next ? after < before : after > before)
        {
            row = next ? 0 : PREFERENCE_COUNT - 1;
            if (next)
                original(localClientNum, K_DPAD_UP, down);
        }
        return true;
    }
    if (key == K_BUTTON_B)
    {
        row = NO_ROW;
        if (unsaved)
            SavePreferences();
        return false;
    }
    if (up || next)
    {
        row += next ? 1 : -1;
        if (row >= 0 && row < PREFERENCE_COUNT)
            return true;
        row = NO_ROW;
        original(localClientNum, key, down);
        // Move off the last stock row and back to highlight it again.
        if (up)
            original(localClientNum, K_DPAD_DOWN, down);
        return true;
    }
    if (left || right || key == K_BUTTON_A)
        Change(preferences[row], left ? -1 : 1);
    return true;
}

Fov::Fov()
{
    CG_CalcFov_Detour = Detour(CG_CalcFov, CG_CalcFov_Hook);
    // The displaced prologue saves f30 at -0x30(r1), where a preserving trampoline would spill r0. r0 is dead here.
    CG_CalcFov_Detour.Install(false);
}
} // namespace sp
} // namespace t5
