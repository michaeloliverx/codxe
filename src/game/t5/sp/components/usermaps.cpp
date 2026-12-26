#include "pch.h"
#include "usermaps.h"
#include "common/usermaps.h"
#include "image/preview_dds.h"
#include "image/usermap_preview.h"

namespace t5
{
namespace sp
{
namespace
{
// Solo and lobby map lists. Both use the same layout.
const char *const LEVEL_SELECT_MENU = "levels_zombie";
const char *const LOBBY_LEVEL_SELECT_MENU = "settings";

// Layout of ui/levels.menu, relative to the center of a 640x480 screen.
const int ALIGN_CENTER = 2;
const float LIST_X = -270.0f;
const float ROW_W = 200.0f;
const float ROW_H = 17.0f;
const float ROW_PITCH = 19.0f;
const float FIRST_ROW_Y = -125.0f;
const float LIST_BOTTOM = 184.0f;
const float ROW_TEXT_X = LIST_X + 18.0f;
const float ROW_TEXT_Y = 14.0f;
const float DETAILS_X = -20.0f;
const float DETAILS_W = 278.0f;
const float DETAILS_Y = -125.0f;
const float PREVIEW_X = DETAILS_X + 6.0f;
const float PREVIEW_Y = DETAILS_Y + 33.0f;
const float PREVIEW_W = 266.0f;
const float PREVIEW_H = 194.0f;
const int FONT_ROW = 1;
const int FONT_TITLE = 6;

const float COLOR_ROW[4] = {0.0f, 0.0f, 0.0f, 0.3f};
const float COLOR_PREVIEW[4] = {0.0f, 0.0f, 0.0f, 0.5f};
const float COLOR_WHITE[4] = {1.0f, 1.0f, 1.0f, 1.0f};
const float COLOR_BLACK[4] = {0.0f, 0.0f, 0.0f, 1.0f};
const float COLOR_DIM[4] = {0.7f, 0.7f, 0.7f, 1.0f};

std::vector<usermaps::Entry> maps;
enum Focus
{
    FOCUS_STOCK,
    FOCUS_BUTTON,
    FOCUS_LIST,
};
Focus focus = FOCUS_STOCK;
int selected = 0; // the row of the custom map list with the cursor
int firstVisible = 0;
float buttonY = 0.0f;

// Stock items hidden while the custom list is open.
const menuDef_t *hiddenMenu = nullptr;
std::vector<int> hiddenItems;
bool menuWasFocused = false;

// Double buffered, as the GPU may still be drawing the previous preview.
struct Preview
{
    GfxImage image;
    MaterialTextureDef textureDef;
    Material material;
};
Preview previews[2];
int currentPreview = 0;

// Lobby preview, requested by the stock menu as preview_<map>.
Preview lobbyPreviews[2];
int currentLobbyPreview = 0;
std::string lobbyPreviewMap;
Detour Material_RegisterHandle_Detour;
bool hasPreview = false;

Detour StringTable_Lookup_Detour;

const int MAP_TABLE_NAME_COLUMN = 3;

// mapsTable.csv holds localized string keys. Usermaps get a generated one.
const char *const MAP_NAME_KEY = "CODXE_USERMAP_";
Detour SEH_FindLocalizedText_Detour;

bool IsLobbyLevelSelect(const menuDef_t *menu)
{
    return _stricmp(menu->window.name, LOBBY_LEVEL_SELECT_MENU) == 0;
}

menuDef_t *GetLevelSelect(int localClientNum)
{
    menuDef_t *menu = Menu_GetFocused(UI_GetContext(localClientNum));
    if (!menu || !menu->window.name)
        return nullptr;
    return _stricmp(menu->window.name, LEVEL_SELECT_MENU) == 0 || IsLobbyLevelSelect(menu) ? menu : nullptr;
}

void ScanMaps()
{
    maps.clear();

    WIN32_FIND_DATAA data;
    const std::string pattern = filesystem::JoinPath(usermaps::GetDirectory(), "*");
    const HANDLE search = FindFirstFileA(pattern.c_str(), &data);
    if (search == INVALID_HANDLE_VALUE)
        return;
    do
    {
        const std::string map = data.cFileName;
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !usermaps::IsSafeName(map.c_str()) ||
            usermaps::IsMultiplayerName(map.c_str()) || map.length() >= UI_LAUNCH_MAP_NAME_SIZE)
            continue;
        const std::string directory = filesystem::JoinPath(usermaps::GetDirectory(), map.c_str());
        if (!filesystem::FileExists(filesystem::JoinPath(directory.c_str(), (map + ".ff").c_str()).c_str()))
            continue;

        usermaps::Entry entry;
        entry.name = map;
        arena::Fields fields;
        usermaps::ReadMetadata(directory, map, fields);
        entry.displayName = arena::ReadPlainLine(fields, "longname", 48);
        entry.description = arena::ReadPlainLine(fields, "description", 80);
        entry.credits = usermaps::ReadCredits(fields);
        const std::string preview = filesystem::JoinPath(directory.c_str(), "preview.dds");
        if (filesystem::FileExists(preview.c_str()))
            entry.previewPath = preview;
        if (entry.displayName.empty())
            entry.displayName = map;
        maps.push_back(entry);
    } while (FindNextFileA(search, &data));
    FindClose(search);

    std::sort(maps.begin(), maps.end(), [](const usermaps::Entry &a, const usermaps::Entry &b)
              { return _stricmp(a.displayName.c_str(), b.displayName.c_str()) < 0; });
}

// Visible rows depend on unlocks and installed map packs.
float LastStockRowY(int localClientNum, const menuDef_t *menu)
{
    const int context = UI_GetContext(localClientNum)->contextIndex;
    float last = FIRST_ROW_Y;
    for (int i = 0; i < menu->itemCount; ++i)
    {
        itemDef_s *item = menu->items[i];
        const rectDef_s &rect = item->window.rect;
        if (item->type == ITEM_TYPE_BUTTON && rect.x == LIST_X && rect.y > last &&
            Item_IsVisible(localClientNum, context, item))
            last = rect.y;
    }
    return last;
}

float StockCursorY(int localClientNum, const menuDef_t *menu)
{
    const int cursor = menu->cursorItem[UI_GetContext(localClientNum)->contextIndex];
    return cursor >= 0 && cursor < menu->itemCount ? menu->items[cursor]->window.rect.y : FIRST_ROW_Y;
}

int VisibleRows(float headerY)
{
    const int room = static_cast<int>((LIST_BOTTOM - headerY - ROW_PITCH) / ROW_PITCH);
    return (std::max)(1, (std::min)(room, static_cast<int>(maps.size())));
}

void RestoreStockItems(int context, menuDef_t *menu)
{
    for (size_t i = 0; menu == hiddenMenu && i < hiddenItems.size(); ++i)
    {
        if (hiddenItems[i] < menu->itemCount)
            menu->items[hiddenItems[i]]->window.dynamicFlags[context] |= WINDOW_VISIBLE;
    }
    hiddenItems.clear();
    hiddenMenu = nullptr;
}

// ui_highlight is the row number of the stock highlight.
void ShowStockItems(int localClientNum, menuDef_t *menu)
{
    UiContext *context = UI_GetContext(localClientNum);
    const int row = static_cast<int>((StockCursorY(localClientNum, menu) - FIRST_ROW_Y) / ROW_PITCH + 0.5f) + 1;
    UILocalVar *highlight = UILocalVar_FindOrCreate(UI_GetLocalVars(context), "ui_highlight");
    if (highlight)
        UILocalVar_SetInt(highlight, focus == FOCUS_STOCK ? row : 0);

    RestoreStockItems(context->contextIndex, menu);
    if (focus == FOCUS_STOCK)
        return;
    hiddenMenu = menu;
    for (int i = 0; i < menu->itemCount; ++i)
    {
        windowDef_t &window = menu->items[i]->window;
        const bool details = window.rect.x >= DETAILS_X && window.rect.w >= DETAILS_W - 10.0f;
        const bool stockRow = window.rect.x >= LIST_X && window.rect.x < LIST_X + ROW_W && window.rect.w <= ROW_W &&
                              window.rect.y >= FIRST_ROW_Y && window.rect.y < buttonY;
        int &flags = window.dynamicFlags[context->contextIndex];
        if ((details || (stockRow && focus == FOCUS_LIST)) && (flags & WINDOW_VISIBLE))
        {
            flags &= ~WINDOW_VISIBLE;
            hiddenItems.push_back(i);
        }
    }
}

void NoSync()
{
}

void NoWait(D3DDevice *)
{
}

void NoInvalidate(D3DDevice *, void *, unsigned int)
{
}

bool CreatePreview(Preview &preview)
{
    if (preview.image.pixels)
        return true;
    const Material *white = *whiteMaterial;
    if (!white || !white->textureTable || !white->textureTable->image)
        return false;
    unsigned char *pixels = static_cast<unsigned char *>(
        XPhysicalAlloc(image::preview::PIXEL_SIZE, MAXULONG_PTR, 4096, PAGE_READWRITE | PAGE_WRITECOMBINE));
    if (!pixels)
        return false;

    const unsigned int address = reinterpret_cast<unsigned int>(pixels);
    preview.image = *white->textureTable->image;
    preview.image.size = image::preview::PIXEL_SIZE;
    preview.image.width = image::preview::WIDTH;
    preview.image.height = image::preview::HEIGHT;
    preview.image.levelCount = 1;
    GPUTEXTURE_FETCH_CONSTANT &format = preview.image.texture.Format;
    format.Tiled = TRUE;
    format.Pitch = image::preview::WIDTH / 32;
    format.DataFormat = GPUTEXTUREFORMAT_DXT1;
    format.Endian = GPUENDIAN_8IN16;
    format.BaseAddress = ((((address >> 20) + 512) & 0x1000) + (address & 0x1FFFFFFF)) >> 12;
    format.Size.TwoD.Width = image::preview::WIDTH - 1;
    format.Size.TwoD.Height = image::preview::HEIGHT - 1;
    format.SwizzleX = GPUSWIZZLE_X;
    format.SwizzleY = GPUSWIZZLE_Y;
    format.SwizzleZ = GPUSWIZZLE_Z;
    format.SwizzleW = GPUSWIZZLE_W;
    format.MinMipLevel = 0;
    format.MaxMipLevel = 0;
    format.PackedMips = FALSE;
    format.MipAddress = 0;

    preview.textureDef = *white->textureTable;
    preview.textureDef.image = &preview.image;
    preview.material = *white;
    preview.material.textureTable = &preview.textureDef;
    preview.image.pixels = pixels;
    return true;
}

bool LoadPreview(Preview &next, const std::string &path)
{
    if (path.empty() || !CreatePreview(next))
        return false;
    // The back buffer is not in use, so there is nothing to sync with.
    static D3DDevice *device = reinterpret_cast<D3DDevice *>(&previews);
    const image::preview::DeviceFunctions backend = {&device, NoSync, NoWait, NoInvalidate, nullptr};
    if (!image::preview::UploadDDS(path, &next.image.texture, next.image.pixels, next.image.width, next.image.height,
                                   backend))
    {
        DbgPrint("[codxe][T5 SP][Usermaps] Not a preview picture: %s\n", path.c_str());
        return false;
    }
    return true;
}

void ShowPreview(const std::string &path)
{
    hasPreview = LoadPreview(previews[1 - currentPreview], path);
    if (hasPreview)
        currentPreview = 1 - currentPreview;
}

const usermaps::Entry *FindMap(const char *name)
{
    if (maps.empty())
        ScanMaps();
    for (size_t i = 0; i < maps.size(); ++i)
    {
        if (_stricmp(maps[i].name.c_str(), name) == 0)
            return &maps[i];
    }
    return nullptr;
}

Material *Material_RegisterHandle_Hook(const char *name, int imageTrack)
{
    // Lobbies use preview_<map>, and loadscreen_<map> while loading.
    const char *const loadingPrefix = "loadscreen_";
    const bool loading = name && _strnicmp(name, loadingPrefix, std::strlen(loadingPrefix)) == 0;
    const char *const prefix = loading ? loadingPrefix : "preview_";
    const size_t prefixLength = std::strlen(prefix);
    const usermaps::Entry *map =
        name && _strnicmp(name, prefix, prefixLength) == 0 ? FindMap(name + prefixLength) : nullptr;
    const auto original = Material_RegisterHandle_Detour.GetOriginal<decltype(Material_RegisterHandle)>();
    if (!map)
        return original(name, imageTrack);
    if (map->previewPath.empty())
    {
        // Keep the stock image when a usermap replaces a stock map.
        Material *stock = original(name, imageTrack);
        const char *stockName = stock ? *reinterpret_cast<const char *const *>(stock) : nullptr;
        if (stockName && _stricmp(stockName, name) == 0)
            return stock;
    }
    if (lobbyPreviewMap != map->name)
    {
        Preview &next = lobbyPreviews[1 - currentLobbyPreview];
        if (!LoadPreview(next, map->previewPath))
        {
            if (!CreatePreview(next))
                return *whiteMaterial;
            std::memset(next.image.pixels, 0, image::preview::PIXEL_SIZE); // black
        }
        currentLobbyPreview = 1 - currentLobbyPreview;
        lobbyPreviewMap = map->name;
    }
    return &lobbyPreviews[currentLobbyPreview].material;
}

void SetFocus(int localClientNum, menuDef_t *menu, Focus next, int row)
{
    focus = next;
    selected = row;
    ShowPreview(focus == FOCUS_LIST ? maps[selected].previewPath : std::string());
    ShowStockItems(localClientNum, menu);
}

void Launch(const std::string &map)
{
    DbgPrint("[codxe][T5 SP][Usermaps] Launching %s\n", map.c_str());
    // Same as the stock level buttons.
    Cbuf_AddText(0, ("set ui_mapname " + map + "; set arcademode_lives 2; set arcademode_combined_score 0\n").c_str());
    strcpy_s(UI_LaunchMapName, UI_LAUNCH_MAP_NAME_SIZE, map.c_str());
    UI_LaunchMap();
}

// Same as the stock lobby rows.
void ChooseForLobby(const std::string &map)
{
    DbgPrint("[codxe][T5 SP][Usermaps] Lobby map %s\n", map.c_str());
    Cbuf_AddText(0, ("set ui_load_level " + map + "; set ui_mapname " + map + "; xupdatepartystate\n").c_str());
}

void DrawBox(const ScreenPlacement *place, float x, float y, float w, float h, const float *color)
{
    if (*whiteMaterial)
        UI_DrawHandlePic(place, x, y, w, h, ALIGN_CENTER, ALIGN_CENTER, color, *whiteMaterial);
}

void DrawLine(const ScreenPlacement *place, const std::string &text, float x, float y, int font, float scale,
              const float *color)
{
    UI_DrawText(place, text.c_str(), 128, UI_GetFontHandle(place, font, scale), x, y, ALIGN_CENTER, ALIGN_CENTER, scale,
                color, 0);
}

// Draws centered, wrapped text. Returns the y of the next line.
float DrawDetails(const ScreenPlacement *place, const std::string &text, float y, int font, float scale,
                  float lineHeight, const float *color)
{
    Font_s *handle = UI_GetFontHandle(place, font, scale);
    size_t start = 0;
    while (start < text.size())
    {
        size_t end = text.size();
        while (UI_TextWidth(text.substr(start, end - start).c_str(), 128, handle, scale) > DETAILS_W)
        {
            const size_t space = text.rfind(' ', end - 1);
            if (space == std::string::npos || space <= start)
                break;
            end = space;
        }
        const std::string line = text.substr(start, end - start);
        const float width = static_cast<float>(UI_TextWidth(line.c_str(), 128, handle, scale));
        DrawLine(place, line, DETAILS_X + (DETAILS_W - width) * 0.5f, y, font, scale, color);
        y += lineHeight;
        start = end + 1;
    }
    return y;
}

std::string UpperCase(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](char c) { return static_cast<char>(toupper(static_cast<unsigned char>(c))); });
    return text;
}

void DrawRow(const ScreenPlacement *place, const std::string &text, float y, bool focused)
{
    DrawBox(place, LIST_X, y, ROW_W, ROW_H, focused ? COLOR_WHITE : COLOR_ROW);
    if (focused)
        DrawLine(place, "\x01", LIST_X, y + ROW_TEXT_Y, FONT_ROW, 0.33f, COLOR_WHITE);
    DrawLine(place, UpperCase(text), ROW_TEXT_X, y + ROW_TEXT_Y, FONT_ROW, 0.315f, focused ? COLOR_BLACK : COLOR_WHITE);
}

void DrawButton(const ScreenPlacement *place)
{
    DrawRow(place, "Custom Maps", buttonY, focus == FOCUS_BUTTON);
    if (focus != FOCUS_BUTTON)
        return;
    char count[32];
    _snprintf_s(count, ARRAYSIZE(count), _TRUNCATE, maps.size() == 1 ? "%d map installed" : "%d maps installed",
                static_cast<int>(maps.size()));
    DrawDetails(place, "CUSTOM MAPS", DETAILS_Y + 22.0f, FONT_TITLE, 0.5f, 24.0f, COLOR_WHITE);
    DrawDetails(place, count, DETAILS_Y + 48.0f, FONT_ROW, 0.275f, 13.0f, COLOR_WHITE);
}

void DrawList(const ScreenPlacement *place)
{
    const int count = static_cast<int>(maps.size());
    const float headerY = FIRST_ROW_Y;
    DrawLine(place, "CUSTOM MAPS", LIST_X, headerY + ROW_TEXT_Y, FONT_ROW, 0.315f, COLOR_DIM);

    const int rows = VisibleRows(headerY);
    firstVisible = (std::max)(selected - rows + 1, (std::min)(firstVisible, selected));
    firstVisible = (std::max)(0, (std::min)(firstVisible, count - rows));
    if (count > rows)
    {
        char position[32];
        _snprintf_s(position, ARRAYSIZE(position), _TRUNCATE, "%d-%d / %d", firstVisible + 1, firstVisible + rows,
                    count);
        DrawLine(place, position, LIST_X + ROW_W - 50.0f, headerY + ROW_TEXT_Y, FONT_ROW, 0.275f, COLOR_DIM);
    }
    for (int i = firstVisible; i < firstVisible + rows; ++i)
        DrawRow(place, maps[i].displayName, headerY + ROW_PITCH * static_cast<float>(i - firstVisible + 1),
                i == selected);

    const usermaps::Entry &entry = maps[selected];
    DrawDetails(place, UpperCase(entry.displayName), DETAILS_Y + 22.0f, FONT_TITLE, 0.5f, 24.0f, COLOR_WHITE);
    if (hasPreview)
        UI_DrawHandlePic(place, PREVIEW_X, PREVIEW_Y, PREVIEW_W, PREVIEW_H, ALIGN_CENTER, ALIGN_CENTER, COLOR_WHITE,
                         &previews[currentPreview].material);
    else
        DrawBox(place, PREVIEW_X, PREVIEW_Y, PREVIEW_W, PREVIEW_H, COLOR_PREVIEW);
    float y = DETAILS_Y + 248.0f;
    y = DrawDetails(place, entry.description, y, FONT_ROW, 0.275f, 13.0f, COLOR_WHITE);
    if (!entry.credits.author.empty())
        DrawDetails(place, "By " + entry.credits.author, y + 4.0f, FONT_ROW, 0.275f, 13.0f, COLOR_DIM);
}

// Used by lobbies on both host and clients.
const char *StringTable_Lookup_Hook(const StringTable *table, int comparisonColumn, const char *value, int valueColumn)
{
    const auto original = StringTable_Lookup_Detour.GetOriginal<decltype(StringTable_Lookup)>();
    const char *stock = original(table, comparisonColumn, value, valueColumn);
    if (comparisonColumn != 0 || valueColumn != MAP_TABLE_NAME_COLUMN || !value || !*value || (stock && *stock) ||
        !table || !table->name || _stricmp(table->name, "maps/mapsTable.csv") != 0)
        return stock;
    const usermaps::Entry *map = FindMap(value);
    if (!map)
        return stock;
    static char key[96];
    _snprintf_s(key, sizeof(key), _TRUNCATE, "%s%s", MAP_NAME_KEY, map->name.c_str());
    return key;
}

const char *SEH_FindLocalizedText_Hook(const char *key)
{
    const size_t prefixLength = std::strlen(MAP_NAME_KEY);
    if (key && std::strncmp(key, MAP_NAME_KEY, prefixLength) == 0)
    {
        const usermaps::Entry *map = FindMap(key + prefixLength);
        if (map)
        {
            static char name[128];
            _snprintf_s(name, sizeof(name), _TRUNCATE, "%s", UpperCase(map->displayName).c_str());
            return name;
        }
    }
    return SEH_FindLocalizedText_Detour.GetOriginal<decltype(SEH_FindLocalizedText)>()(key);
}
} // namespace

void Usermaps::BeforeUIRefresh(int localClientNum)
{
    if (localClientNum != 0)
        return;
    menuDef_t *menu = GetLevelSelect(localClientNum);
    if (menu && !menuWasFocused)
    {
        ScanMaps();
        SetFocus(localClientNum, menu, FOCUS_STOCK, 0);
        firstVisible = 0;
    }
    menuWasFocused = menu != nullptr;
}

void Usermaps::AfterUIRefresh(int localClientNum)
{
    if (localClientNum != 0 || maps.empty())
        return;
    const menuDef_t *menu = GetLevelSelect(localClientNum);
    if (!menu)
        return;
    const ScreenPlacement *place = &scrPlaceView[UI_GetContext(localClientNum)->contextIndex];
    if (focus == FOCUS_LIST)
    {
        DrawList(place);
        return;
    }
    buttonY = LastStockRowY(localClientNum, menu) + ROW_PITCH;
    DrawButton(place);
}

bool Usermaps::OnUIKeyEvent(int localClientNum, int key, int down, UI_KeyEvent_t original)
{
    menuDef_t *menu = localClientNum == 0 && !maps.empty() ? GetLevelSelect(localClientNum) : nullptr;
    if (!menu)
        return false;

    const bool up = key == K_DPAD_UP || key == K_APAD_UP;
    const bool next = key == K_DPAD_DOWN || key == K_APAD_DOWN;
    const bool onFirstStock = StockCursorY(localClientNum, menu) <= FIRST_ROW_Y;

    if (focus == FOCUS_LIST)
    {
        if (!down)
            return true;
        const int count = static_cast<int>(maps.size());
        if (key == K_BUTTON_B)
            SetFocus(localClientNum, menu, FOCUS_BUTTON, 0);
        else if (up || next)
            SetFocus(localClientNum, menu, FOCUS_LIST, (selected + (next ? 1 : count - 1)) % count);
        else if (key == K_BUTTON_A)
        {
            const std::string map = maps[selected].name;
            SetFocus(localClientNum, menu, FOCUS_STOCK, 0);
            if (IsLobbyLevelSelect(menu))
            {
                ChooseForLobby(map);
                original(localClientNum, K_BUTTON_B, down); // closes the menu
            }
            else
                Launch(map);
        }
        return true;
    }

    // The button comes after the last stock map.
    const bool onLastStock = StockCursorY(localClientNum, menu) >= LastStockRowY(localClientNum, menu);
    if (focus == FOCUS_STOCK)
    {
        if (down && ((next && onLastStock) || (up && onFirstStock)))
            SetFocus(localClientNum, menu, FOCUS_BUTTON, 0);
        else
            original(localClientNum, key, down);
        return true;
    }

    if (key == K_BUTTON_B)
    {
        SetFocus(localClientNum, menu, FOCUS_STOCK, 0);
        original(localClientNum, key, down);
    }
    else if (down && key == K_BUTTON_A)
        SetFocus(localClientNum, menu, FOCUS_LIST, 0);
    else if (down && (up || next))
    {
        // The stock cursor did not move, so it may need to wrap.
        SetFocus(localClientNum, menu, FOCUS_STOCK, 0);
        if (up ? !onLastStock : !onFirstStock)
            original(localClientNum, key, down);
    }
    return true;
}

Usermaps::Usermaps()
{
    StringTable_Lookup_Detour = Detour(StringTable_Lookup, StringTable_Lookup_Hook);
    StringTable_Lookup_Detour.Install();

    SEH_FindLocalizedText_Detour = Detour(SEH_FindLocalizedText, SEH_FindLocalizedText_Hook);
    SEH_FindLocalizedText_Detour.Install();

    Material_RegisterHandle_Detour = Detour(Material_RegisterHandle, Material_RegisterHandle_Hook);
    Material_RegisterHandle_Detour.Install();
}
} // namespace sp
} // namespace t5
