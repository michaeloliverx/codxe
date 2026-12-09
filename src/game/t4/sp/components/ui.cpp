#include "pch.h"
#include "ui.h"
#include "common/usermaps.h"
#include "console.h"

#include "common/endian.h"
#include "image/xenos_texture.h"

#include <cstdlib>
#include <cstdio>

namespace t4
{
namespace sp
{
namespace
{
// TU7's Back/devgui binding permits scores in network games and split-screen only.
// Extend its final mode check to Zombies; retain native binding and menu handling.
const uintptr_t SOLO_SCORE_GATE = 0x82153F04;

__declspec(naked) void SoloZombieScoreGate()
{
    __asm
    {
        lis r11, 0x843C
        lwz r11, 0x68E0(r11)
        lbz r10, 16(r11)
        cmplwi cr6, r10, 0
        bne cr6, scoreModeReady
        lis r11, 0x843C
        lwz r11, -3204(r11)
        lbz r10, 16(r11)
        cmplwi cr6, r10, 0
    scoreModeReady:
        lis r0, 0x8215
        ori r0, r0, 0x3F14
        mtctr r0
        bctr
    }
}

const int CODXE_USERMAPS_FEEDER = 65;
const int CODXE_USERMAP_TAGS_FEEDER = 66;
const char *const CODXE_USERMAPS_DIRECTORY = "usermaps";
const char *const CODXE_PREVIEW_MATERIAL = "$codxe_usermap_preview";
const char *const CODXE_PREVIEW_IMAGE = "codxe_usermap_preview";
const char *const BLANK_PREVIEW_MATERIAL = "menu_black_line";

const uint32_t DDS_MAGIC = MAKEFOURCC('D', 'D', 'S', ' ');
const uint32_t DDS_HEADER_SIZE = 124;
const uint32_t DDS_PIXEL_FORMAT_SIZE = 32;
const uint32_t DDS_FOURCC = 0x4;
const uint32_t DXT1_FOURCC = MAKEFOURCC('D', 'X', 'T', '1');

struct DDSHeader
{
    uint32_t magic;
    uint32_t size;
    uint32_t flags;
    uint32_t height;
    uint32_t width;
    uint32_t pitchOrLinearSize;
    uint32_t depth;
    uint32_t mipMapCount;
    uint32_t reserved1[11];
    struct
    {
        uint32_t size;
        uint32_t flags;
        uint32_t fourCC;
        uint32_t rgbBitCount;
        uint32_t rBitMask;
        uint32_t gBitMask;
        uint32_t bBitMask;
        uint32_t aBitMask;
    } pixelFormat;
    uint32_t caps;
    uint32_t caps2;
    uint32_t caps3;
    uint32_t caps4;
    uint32_t reserved2;
};
static_assert(sizeof(DDSHeader) == 128, "");

struct LobbyPreview
{
    std::string mapName;
    std::string title;
    bool hasPreview;
    bool needsRefresh;
};

std::vector<usermaps::Entry> usermaps;
usermaps::TagFilter usermapFilter;
int highlightedTag = 0;
UiContext *filterContext = nullptr;
int selectedUsermap = 0;
bool usermapsScanned = false;
bool usermapDvarsRegistered = false;
LobbyPreview lobbyPreview = {};
GfxImage *previewImage = nullptr;
std::vector<unsigned char> defaultPreviewPixels;

Detour UI_FeederCount_Detour;
Detour UI_FeederItemText_Detour;
Detour UI_FeederSelection_Detour;
Detour StringTable_Lookup_Detour;

void EnsureUsermapDvarsRegistered()
{
    if (usermapDvarsRegistered)
        return;

    Dvar_RegisterBool("ui_codxe_usermap_activate", false, DVAR_FLAG_NONE, "Activate the selected custom map");
    Dvar_RegisterBool("ui_codxe_usermap_active", false, DVAR_FLAG_NONE, "A custom map is selected");
    Dvar_RegisterBool("ui_codxe_usermap_has_preview", false, DVAR_FLAG_NONE,
                      "The selected custom map has a preview image");
    Dvar_RegisterString("ui_codxe_usermap_mode", "", DVAR_FLAG_NONE, "Custom map launch mode");
    Dvar_RegisterString("ui_codxe_usermap_name", "", DVAR_FLAG_NONE, "Selected custom map display name");
    Dvar_RegisterString("ui_codxe_usermap_description", "", DVAR_FLAG_NONE, "Selected custom map description");
    Dvar_RegisterString("ui_codxe_usermap_author", "", DVAR_FLAG_NONE, "Selected custom map author");
    Dvar_RegisterString("ui_codxe_usermap_revision", "", DVAR_FLAG_NONE, "Selected custom map revision");
    Dvar_RegisterString("ui_codxe_usermap_count", "", DVAR_FLAG_NONE, "Selected custom map index");
    Dvar_RegisterBool("ui_codxe_usermap_has_tags", false, DVAR_FLAG_NONE, "Custom maps have filter tags");
    Dvar_RegisterString("ui_codxe_usermap_tag", "", DVAR_FLAG_NONE, "Selected custom map filter");
    Dvar_RegisterBool("ui_codxe_usermap_apply_filter", false, DVAR_FLAG_NONE, "Apply the selected custom map filter");

    usermapDvarsRegistered = true;
}

bool StartsWithIgnoreCase(const std::string &value, const char *prefix)
{
    const size_t prefixLength = std::strlen(prefix);
    return value.length() >= prefixLength && _strnicmp(value.c_str(), prefix, prefixLength) == 0;
}

bool IsSafeUsermapName(const char *name)
{
    if (!name || !*name || std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0)
        return false;

    for (const char *cursor = name; *cursor; ++cursor)
    {
        const unsigned char c = static_cast<unsigned char>(*cursor);
        if (c < ' ' || c == '/' || c == '\\' || c == ':')
            return false;
    }

    return true;
}

void SwapDDSHeader(DDSHeader &header)
{
    uint32_t *words = reinterpret_cast<uint32_t *>(&header);
    for (size_t i = 0; i < sizeof(header) / sizeof(uint32_t); ++i)
        words[i] = endian::ByteSwap(words[i]);
}

GfxImage *GetPreviewImage()
{
    const XAssetHeader header = DB_FindXAssetHeader(ASSET_TYPE_IMAGE, CODXE_PREVIEW_IMAGE, false, -1);
    GfxImage *image = header.image;
    if (image && (!image->name || std::strcmp(image->name, CODXE_PREVIEW_IMAGE) != 0))
        image = nullptr;
    if (image != previewImage)
    {
        previewImage = image;
        defaultPreviewPixels.clear();
    }
    return image;
}

bool GetPreviewStorage(GfxImage *image, unsigned char **destination, size_t *size)
{
    if (!image || image->mapType != MAPTYPE_2D || !image->texture.basemap || !image->pixels)
        return false;

    const GPUTEXTUREFORMAT format = static_cast<GPUTEXTUREFORMAT>(image->texture.basemap->Format.DataFormat);
    const uint32_t tiledSize = image::xenos_texture::CalculateTiledLevelSize(image->width, image->height, 0, format,
                                                                             image->texture.basemap->Format.Pitch);
    unsigned char *base = image::xenos_texture::GetTextureBase(image->texture.basemap, image->pixels);
    if (!base || tiledSize == 0)
        return false;

    *destination = base;
    *size = tiledSize;
    return true;
}

bool UploadPreviewPixels(unsigned char *destination, const unsigned char *source, size_t size)
{
    if (!*gfxDevice)
        return false;

    // The frontend and GPU can both still reference this resident texture.
    // Finish those reads before overwriting it, then invalidate the GPU cache.
    // R_SyncRenderThread takes device ownership; the normal frame submission
    // hands it back. Do not wake the backend midway through this UI frame.
    R_SyncRenderThread();
    D3DDevice_BlockUntilIdle_Native(*gfxDevice);
    XMemCpyStreaming(destination, source, size);
    __sync();
    D3D_InvalidateCaches(*gfxDevice, destination, static_cast<unsigned int>(size));
    return true;
}

void RestoreDefaultPreview()
{
    GfxImage *image = GetPreviewImage();
    unsigned char *destination = nullptr;
    size_t destinationSize = 0;
    if (!GetPreviewStorage(image, &destination, &destinationSize) || defaultPreviewPixels.size() != destinationSize)
        return;

    UploadPreviewPixels(destination, defaultPreviewPixels.data(), destinationSize);
}

bool ReplacePreview(const std::string &path)
{
    GfxImage *image = GetPreviewImage();
    unsigned char *destination = nullptr;
    size_t destinationSize = 0;
    if (!GetPreviewStorage(image, &destination, &destinationSize))
    {
        DbgPrint("[codxe][T4 SP][UI] Preview image asset is unavailable\n");
        return false;
    }

    if (defaultPreviewPixels.empty())
        defaultPreviewPixels.assign(destination, destination + destinationSize);

    const std::string file = filesystem::ReadFileToString(path);
    if (file.size() < sizeof(DDSHeader))
        return false;

    DDSHeader header;
    std::memcpy(&header, file.data(), sizeof(header));
    SwapDDSHeader(header);
    if (header.magic != DDS_MAGIC || header.size != DDS_HEADER_SIZE ||
        header.pixelFormat.size != DDS_PIXEL_FORMAT_SIZE || (header.pixelFormat.flags & DDS_FOURCC) == 0 ||
        header.pixelFormat.fourCC != DXT1_FOURCC || header.width != image->width || header.height != image->height)
    {
        DbgPrint("[codxe][T4 SP][UI] Preview must be %ux%u DXT1 DDS: %s\n", image->width, image->height, path.c_str());
        return false;
    }

    const GPUTEXTUREFORMAT format = static_cast<GPUTEXTUREFORMAT>(image->texture.basemap->Format.DataFormat);
    if (format != GPUTEXTUREFORMAT_DXT1)
        return false;

    const uint32_t linearSize = image::xenos_texture::CalculateLinearLevelSize(header.width, header.height, 0, format);
    const uint32_t rowPitch = image::xenos_texture::CalculateLinearRowPitch(header.width, 0, format);
    if (linearSize == 0 || rowPitch == 0 || file.size() < sizeof(DDSHeader) + linearSize)
        return false;

    std::vector<unsigned char> linear(linearSize);
    std::memcpy(linear.data(), file.data() + sizeof(DDSHeader), linearSize);
    image::xenos_texture::ApplyGpuEndian(linear.data(), linear.size(),
                                         static_cast<GPUENDIAN>(image->texture.basemap->Format.Endian));

    std::vector<unsigned char> tiled(destinationSize);
    if (!image::xenos_texture::TileTextureLevel(image->width, image->height, 0, format,
                                                image->texture.basemap->Format.Pitch, tiled.data(), tiled.size(),
                                                linear.data(), linear.size(), rowPitch))
    {
        return false;
    }

    return UploadPreviewPixels(destination, tiled.data(), tiled.size());
}

void SetMenuDvar(const char *name, const std::string &value)
{
    Dvar_SetFromStringByName(name, value.c_str());
}

void UpdateSelectedUsermap()
{
    // The browser and lobby share the texture. Reapply the lobby map when the browser closes.
    lobbyPreview.hasPreview = false;
    lobbyPreview.needsRefresh = true;

    if (selectedUsermap < 0 || selectedUsermap >= static_cast<int>(usermaps.size()))
    {
        SetMenuDvar("ui_codxe_usermap_name", "No custom maps found");
        SetMenuDvar("ui_codxe_usermap_description", "");
        SetMenuDvar("ui_codxe_usermap_author", "");
        SetMenuDvar("ui_codxe_usermap_revision", "");
        SetMenuDvar("ui_codxe_usermap_count", "0");
        SetMenuDvar("ui_codxe_usermap_has_preview", "0");
        RestoreDefaultPreview();
        return;
    }

    const usermaps::Entry &entry = usermaps[selectedUsermap];
    char count[32];
    _snprintf_s(count, ARRAYSIZE(count), _TRUNCATE, "%d / %d", usermapFilter.RowForMap(selectedUsermap) + 1,
                usermapFilter.MapCount());
    SetMenuDvar("ui_codxe_usermap_name", entry.displayName);
    SetMenuDvar("ui_codxe_usermap_description", entry.description);
    SetMenuDvar("ui_codxe_usermap_author", entry.credits.author);
    SetMenuDvar("ui_codxe_usermap_revision", entry.credits.revision);
    SetMenuDvar("ui_codxe_usermap_count", count);

    const bool replaced = !entry.previewPath.empty() && ReplacePreview(entry.previewPath);
    SetMenuDvar("ui_codxe_usermap_has_preview", replaced ? "1" : "0");
    if (!replaced)
        RestoreDefaultPreview();
}

void UpdateFilterLabel()
{
    SetMenuDvar("ui_codxe_usermap_has_tags", usermapFilter.HasTags() ? "1" : "0");
    SetMenuDvar("ui_codxe_usermap_tag", usermapFilter.Prompt());
}

void RestoreListSelection(UiContext *dc, const char *menuName, const char *itemName, int row, int count)
{
    itemDef_s *item = Menu_FindItemByName(Menus_FindByName(dc, menuName), itemName);
    if (!item || item->type != 6 || !item->typeData.listBox)
        return;

    // The stock feeder setter can leave the selected row below the visible list.
    const int localClientNum = dc->localClientNum;
    const int visibleRows = (std::max)(1, Item_ListBox_Viewmax(item));
    const int firstVisible = (std::max)(0, row - visibleRows + 1);
    const int lastVisible = (std::min)(row, (std::max)(0, count - visibleRows));
    int &start = item->typeData.listBox->startPos[localClientNum];
    start = (std::max)(firstVisible, (std::min)(start, lastVisible));
    item->cursorPos[localClientNum] = row;
}

void ScanUsermaps()
{
    std::string selectedName;
    if (selectedUsermap >= 0 && selectedUsermap < static_cast<int>(usermaps.size()))
        selectedName = usermaps[selectedUsermap].name;

    usermaps.clear();
    selectedUsermap = 0;
    usermapsScanned = true;

    const std::string root = filesystem::JoinPath(Config::GetDataRoot(), CODXE_USERMAPS_DIRECTORY);
    WIN32_FIND_DATAA findData;
    const std::string pattern = filesystem::JoinPath(root.c_str(), "*");
    HANDLE findHandle = FindFirstFileA(pattern.c_str(), &findData);
    if (findHandle == INVALID_HANDLE_VALUE)
    {
        DbgPrint("[codxe][T4 SP][UI] Usermap directory is unavailable: %s\n", root.c_str());
        usermapFilter.Reset(usermaps);
        UpdateFilterLabel();
        UpdateSelectedUsermap();
        return;
    }

    do
    {
        const std::string name = findData.cFileName;
        if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || !IsSafeUsermapName(name.c_str()) ||
            StartsWithIgnoreCase(name, "mp_"))
        {
            continue;
        }

        const std::string directory = filesystem::JoinPath(root.c_str(), name.c_str());
        const std::string fastfile = filesystem::JoinPath(directory.c_str(), (name + ".ff").c_str());
        if (!filesystem::FileExists(fastfile.c_str()))
            continue;

        usermaps::Entry entry;
        entry.name = name;
        arena::Fields fields;
        usermaps::ReadMetadata(directory, name, fields);
        entry.displayName = fields["longname"];
        entry.description = fields["description"];
        entry.credits = usermaps::ReadCredits(fields);
        entry.tags = usermaps::ReadTags(fields);
        if (entry.displayName.empty())
            entry.displayName = name;

        const std::string preview = filesystem::JoinPath(directory.c_str(), "preview.dds");
        if (filesystem::FileExists(preview.c_str()))
            entry.previewPath = preview;

        usermaps.push_back(entry);
    } while (FindNextFileA(findHandle, &findData));
    FindClose(findHandle);

    std::sort(usermaps.begin(), usermaps.end(), [](const usermaps::Entry &left, const usermaps::Entry &right)
              { return _stricmp(left.displayName.c_str(), right.displayName.c_str()) < 0; });
    usermapFilter.Reset(usermaps);
    UpdateFilterLabel();

    const char *currentMap = Dvar_GetVariantString("ui_mapname");
    if (selectedName.empty() && currentMap)
        selectedName = currentMap;

    for (size_t i = 0; i < usermaps.size(); ++i)
    {
        if (_stricmp(usermaps[i].name.c_str(), selectedName.c_str()) == 0)
        {
            selectedUsermap = static_cast<int>(i);
            break;
        }
    }

    UpdateSelectedUsermap();
}

void EnsureUsermapsScanned()
{
    if (!usermapsScanned)
        ScanUsermaps();
}

void ActivateSelectedUsermap()
{
    EnsureUsermapsScanned();
    if (usermapFilter.RowForMap(selectedUsermap) < 0)
        return;

    const usermaps::Entry &entry = usermaps[selectedUsermap];
    SetMenuDvar("ui_mapname", entry.name);
    SetMenuDvar("ui_preview_map", entry.name);
    SetMenuDvar("ui_codxe_usermap_active", "1");
    SetMenuDvar("credits", "0");
    SetMenuDvar("credits_active", "0");

    DbgPrint("[codxe][T4 SP][UI] Activated usermap: name=%s mode=%s ui_mapname=%s active=%s\n", entry.name.c_str(),
             Dvar_GetVariantString("ui_codxe_usermap_mode"), Dvar_GetVariantString("ui_mapname"),
             Dvar_GetVariantString("ui_codxe_usermap_active"));

    if (_stricmp(Dvar_GetVariantString("ui_codxe_usermap_mode"), "solo") == 0)
    {
        char command[MAX_PATH];
        _snprintf_s(command, ARRAYSIZE(command), _TRUNCATE, "devmap %s\n", entry.name.c_str());
        Cbuf_AddText(0, command);
    }
    else
    {
        SetMenuDvar("arcademode", "0");
        SetMenuDvar("zombiemode", "1");
        SetMenuDvar("ui_hostOptionsEnabled", "0");
        Cbuf_AddText(0, "xupdatepartystate\n");
    }
}

int UI_FeederCount_Hook(int localClientNum, float feederID)
{
    if (feederID == CODXE_USERMAP_TAGS_FEEDER)
        return usermapFilter.TagCount();
    if (feederID != CODXE_USERMAPS_FEEDER)
        return UI_FeederCount_Detour.GetOriginal<decltype(UI_FeederCount)>()(localClientNum, feederID);

    EnsureUsermapsScanned();
    return usermapFilter.MapCount();
}

const char *UI_FeederItemText_Hook(int localClientNum, itemDef_s *item, float feederID, int index, unsigned int column,
                                   Material **handle, float *outValue)
{
    if (feederID != CODXE_USERMAPS_FEEDER && feederID != CODXE_USERMAP_TAGS_FEEDER)
    {
        return UI_FeederItemText_Detour.GetOriginal<decltype(UI_FeederItemText)>()(localClientNum, item, feederID,
                                                                                   index, column, handle, outValue);
    }

    if (handle)
        *handle = nullptr;
    if (feederID == CODXE_USERMAP_TAGS_FEEDER)
        return usermapFilter.TagText(index);
    EnsureUsermapsScanned();
    const int map = usermapFilter.MapIndex(index);
    return map >= 0 ? usermaps[map].displayName.c_str() : "";
}

void UI_FeederSelection_Hook(int localClientNum, float feederID, int index)
{
    if (feederID == CODXE_USERMAP_TAGS_FEEDER)
    {
        if (index >= 0 && index < usermapFilter.TagCount())
            highlightedTag = index;
        return;
    }
    if (feederID != CODXE_USERMAPS_FEEDER)
    {
        UI_FeederSelection_Detour.GetOriginal<decltype(UI_FeederSelection)>()(localClientNum, feederID, index);
        return;
    }

    EnsureUsermapsScanned();
    const int map = usermapFilter.MapIndex(index);
    if (map < 0 || selectedUsermap == map)
        return;

    selectedUsermap = map;
    UpdateSelectedUsermap();
}

bool IsMapPreviewMenuVisible(int localClientNum)
{
    const char *const menus[] = {"settings", "menu_splitscreen_lobby", "menu_systemlink_lobby", "menu_xboxlive_lobby",
                                 "menu_xboxlive_privatelobby"};
    for (size_t i = 0; i < ARRAYSIZE(menus); ++i)
    {
        if (Menu_IsMenuOpenAndVisible(localClientNum, menus[i]))
            return true;
    }
    return false;
}

void UpdateLobbyPreview(int localClientNum)
{
    if (Menu_IsMenuOpenAndVisible(localClientNum, "codxe_usermaps"))
        return;

    if (!IsMapPreviewMenuVisible(localClientNum))
    {
        if (!lobbyPreview.mapName.empty())
            lobbyPreview = LobbyPreview();
        return;
    }

    // The stock party-state receiver updates ui_mapname on guests as well as on the host.
    const char *mapName = Dvar_GetVariantString("ui_mapname");
    if (!lobbyPreview.needsRefresh && _stricmp(lobbyPreview.mapName.c_str(), mapName) == 0)
        return;

    lobbyPreview.mapName = mapName;
    lobbyPreview.title.clear();
    lobbyPreview.hasPreview = false;
    lobbyPreview.needsRefresh = false;

    // Reuse entries enumerated locally. Guests can resolve an installed pack without opening the browser.
    for (size_t i = 0; i < usermaps.size(); ++i)
    {
        if (_stricmp(usermaps[i].name.c_str(), mapName) == 0)
        {
            lobbyPreview.title = usermaps[i].displayName;
            lobbyPreview.hasPreview = !usermaps[i].previewPath.empty() && ReplacePreview(usermaps[i].previewPath);
            return;
        }
    }

    if (!usermaps::IsSafeName(mapName) || usermaps::IsMultiplayerName(mapName))
        return;

    const std::string directory = filesystem::JoinPath(usermaps::GetDirectory(), mapName);
    const std::string fastfile = filesystem::JoinPath(directory.c_str(), (lobbyPreview.mapName + ".ff").c_str());
    if (!filesystem::FileExists(fastfile.c_str()))
        return;

    arena::Fields fields;
    usermaps::ReadMetadata(directory, lobbyPreview.mapName, fields);
    lobbyPreview.title = fields["longname"].empty() ? lobbyPreview.mapName : fields["longname"];
    const std::string path = filesystem::JoinPath(directory.c_str(), "preview.dds");
    lobbyPreview.hasPreview = filesystem::FileExists(path.c_str()) && ReplacePreview(path);
}

const char *StringTable_Lookup_Hook(const StringTable *table, int comparisonColumn, const char *value, int valueColumn)
{
    const auto original = StringTable_Lookup_Detour.GetOriginal<decltype(StringTable_Lookup)>();
    const char *stock = original(table, comparisonColumn, value, valueColumn);
    if (!table || !table->name || !value || comparisonColumn != 0 || (valueColumn != 3 && valueColumn != 4) ||
        _stricmp(table->name, "maps/mapsTable.csv") != 0 || lobbyPreview.mapName.empty() ||
        _stricmp(value, lobbyPreview.mapName.c_str()) != 0 || (lobbyPreview.title.empty() && stock && *stock))
    {
        return stock;
    }

    if (valueColumn == 3)
        return lobbyPreview.title.empty() ? value : lobbyPreview.title.c_str();
    return lobbyPreview.hasPreview ? CODXE_PREVIEW_MATERIAL : BLANK_PREVIEW_MATERIAL;
}

} // namespace

void DrawBranding(int localClientNum)
{
    static auto consoleFont = R_RegisterFont("fonts/consoleFont", -1);
    const char *text = branding::GetBrandingString();
    const float color_white_rgba[4] = {1.0f, 1.0f, 1.0f, 0.5f};
    UI_DrawText(scrPlaceFullUnsafe, text, 64, consoleFont, -100.f, 10.f, 0, 0, 0.2, color_white_rgba, 0);
}

Detour UI_Refresh_Detour;
Detour UI_Init_Detour;

dvar_s *UI_Init_Hook(int localClientNum)
{
    // The frontend can reuse the image pool address after its zones reload.
    lobbyPreview = LobbyPreview();
    filterContext = nullptr;
    previewImage = nullptr;
    defaultPreviewPixels.clear();
    return UI_Init_Detour.GetOriginal<decltype(UI_Init)>()(localClientNum);
}

void UI_Refresh_Hook(int localClientNum)
{
    if (localClientNum == 0)
        UpdateLobbyPreview(localClientNum);
    UI_Refresh_Detour.GetOriginal<decltype(UI_Refresh)>()(localClientNum);

    if (std::strcmp(Dvar_GetVariantString("ui_codxe_usermap_apply_filter"), "1") == 0)
    {
        SetMenuDvar("ui_codxe_usermap_apply_filter", "0");
        if (filterContext)
        {
            usermapFilter.SelectTag(highlightedTag);
            const int row = (std::max)(0, usermapFilter.RowForMap(selectedUsermap));
            selectedUsermap = usermapFilter.MapIndex(row);
            UpdateFilterLabel();
            RestoreListSelection(filterContext, "codxe_usermaps", "codxe_usermap_list", row, usermapFilter.MapCount());
            UpdateSelectedUsermap();
        }
    }

    // Menu files can request activation using stock setdvar handling, avoiding a custom UI script command.
    if (std::strcmp(Dvar_GetVariantString("ui_codxe_usermap_activate"), "1") == 0)
    {
        SetMenuDvar("ui_codxe_usermap_activate", "0");
        ActivateSelectedUsermap();
    }

    console::OnUIRefresh();
    DrawBranding(localClientNum);
}

void Campaign_UnlockAll()
{
    Cbuf_AddText(0, "set mis_01 50\n");
}

Detour Menus_OpenByName_Detour;
Detour Item_Slider_HandleKey_Detour;

// Stock sliders move by 5% of their range; FOV controls need finer, predictable steps.
int Item_Slider_HandleKey_Hook(UiContext *dc, itemDef_s *item, int key)
{
    const auto original = Item_Slider_HandleKey_Detour.GetOriginal<decltype(Item_Slider_HandleKey)>();

    int direction = 0;
    if (key == K_DPAD_LEFT || key == K_APAD_LEFT || key == K_LEFTARROW || key == K_PGUP)
        direction = -1;
    else if (key == K_DPAD_RIGHT || key == K_APAD_RIGHT || key == K_RIGHTARROW || key == K_PGDN)
        direction = 1;

    if (!item || !direction)
        return original(dc, item, key);

    const auto *dvarName = item->dvar;
    if (!dvarName)
        return original(dc, item, key);

    float step;
    if (std::strcmp(dvarName, "cg_fov_user") == 0)
        step = 1.0f;
    else if (std::strcmp(dvarName, "cg_fovscale_user") == 0)
        step = 0.05f;
    else
        return original(dc, item, key);

    const auto *limits = item->typeData.editField;
    if (!limits)
        return original(dc, item, key);

    const float before = static_cast<float>(std::atof(Dvar_GetVariantString(dvarName)));
    const int handled = original(dc, item, key);
    if (handled)
    {
        float after = before + static_cast<float>(direction) * step;
        if (after < limits->minVal)
            after = limits->minVal;
        else if (after > limits->maxVal)
            after = limits->maxVal;

        char value[32];
        sprintf_s(value, "%g", after);
        Dvar_SetFromStringByName(dvarName, value);
    }

    return handled;
}

int Menus_OpenByName_Hook(UiContext *dc, const char *menuName)
{
    EnsureUsermapDvarsRegistered();

    const bool openingUsermaps = std::strcmp(menuName, "codxe_usermaps") == 0;
    if (openingUsermaps)
        ScanUsermaps();

    if (std::strcmp(menuName, "main_solo") == 0 || std::strcmp(menuName, "main_online") == 0)
        Campaign_UnlockAll();

    const int opened = Menus_OpenByName_Detour.GetOriginal<decltype(Menus_OpenByName)>()(dc, menuName);
    if (!opened)
        return opened;

    if (openingUsermaps)
    {
        const int row = (std::max)(0, usermapFilter.RowForMap(selectedUsermap));
        RestoreListSelection(dc, "codxe_usermaps", "codxe_usermap_list", row, usermapFilter.MapCount());
    }
    else if (std::strcmp(menuName, "codxe_usermap_filter") == 0)
    {
        filterContext = dc;
        highlightedTag = usermapFilter.SelectedTag();
        RestoreListSelection(dc, "codxe_usermap_filter", "usermap_tags", highlightedTag, usermapFilter.TagCount());
    }
    return opened;
}

ui::ui()
{
    const auto soloScorePatchSize =
        Detour::WriteFarBranch(reinterpret_cast<void *>(SOLO_SCORE_GATE), SoloZombieScoreGate, false);
    KeFlushCacheRange(reinterpret_cast<void *>(SOLO_SCORE_GATE), soloScorePatchSize);

    UI_Refresh_Detour = Detour(UI_Refresh, UI_Refresh_Hook);
    UI_Refresh_Detour.Install();

    UI_Init_Detour = Detour(UI_Init, UI_Init_Hook);
    UI_Init_Detour.Install();

    Menus_OpenByName_Detour = Detour(Menus_OpenByName, Menus_OpenByName_Hook);
    Menus_OpenByName_Detour.Install();

    Item_Slider_HandleKey_Detour = Detour(Item_Slider_HandleKey, Item_Slider_HandleKey_Hook);
    Item_Slider_HandleKey_Detour.Install();

    UI_FeederCount_Detour = Detour(UI_FeederCount, UI_FeederCount_Hook);
    UI_FeederCount_Detour.Install();

    UI_FeederItemText_Detour = Detour(UI_FeederItemText, UI_FeederItemText_Hook);
    UI_FeederItemText_Detour.Install();

    UI_FeederSelection_Detour = Detour(UI_FeederSelection, UI_FeederSelection_Hook);
    UI_FeederSelection_Detour.Install();

    StringTable_Lookup_Detour = Detour(StringTable_Lookup, StringTable_Lookup_Hook);
    StringTable_Lookup_Detour.Install();
}
} // namespace sp
} // namespace t4
