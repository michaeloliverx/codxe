#include "pch.h"
#include "usermaps.h"

#include "common/usermaps.h"
#include "image/usermap_preview.h"

namespace t4
{
namespace mp
{
namespace
{
std::vector<usermaps::Entry> maps;
usermaps::TagFilter filter;
int highlightedTag = 0;
int selected = 0;
bool previewRefreshPending = false;
Detour StringTable_Lookup_Detour;
Detour UI_GetMapDisplayName_Detour;
Detour UI_GetMapLoadName_Detour;

const char *FindMapTitle(const char *mapName)
{
    if (mapName)
    {
        for (size_t i = 0; i < maps.size(); ++i)
        {
            if (_stricmp(maps[i].name.c_str(), mapName) == 0)
                return maps[i].displayName.c_str();
        }
    }
    return nullptr;
}

const char *UI_GetMapDisplayName_Hook(const char *mapName)
{
    const char *title = FindMapTitle(mapName);
    return title ? title : UI_GetMapDisplayName_Detour.GetOriginal<decltype(UI_GetMapDisplayName)>()(mapName);
}

const char *UI_GetMapLoadName_Hook(const char *mapName)
{
    // Stock maps have a separate loadname; custom maps use their arena longname.
    const char *title = FindMapTitle(mapName);
    return title ? title : UI_GetMapLoadName_Detour.GetOriginal<decltype(UI_GetMapLoadName)>()(mapName);
}

const char *StringTable_Lookup_Hook(const StringTable *table, int comparisonColumn, const char *value, int valueColumn)
{
    // The lobby caption reads mapsTable's name column directly, bypassing ui_mapname_text.
    // Keep the internal map identifier intact and supply its cached arena title here.
    if (table && table->name && value && comparisonColumn == 0 && valueColumn == 3 &&
        _stricmp(table->name, "mp/mapsTable.csv") == 0)
    {
        const char *title = FindMapTitle(value);
        if (title)
            return title;
    }
    return StringTable_Lookup_Detour.GetOriginal<decltype(StringTable_Lookup)>()(table, comparisonColumn, value,
                                                                                 valueColumn);
}

void UpdateSelection(bool uploadPreview = true)
{
    if (uploadPreview)
        previewRefreshPending = false;
    const usermaps::Entry *entry =
        selected >= 0 && selected < static_cast<int>(maps.size()) ? &maps[selected] : nullptr;
    Dvar_SetStringByName("ui_codxe_usermap_name", entry ? entry->displayName.c_str() : "");
    Dvar_SetStringByName("ui_codxe_usermap_description", entry ? entry->description.c_str() : "");
    Dvar_SetStringByName("ui_codxe_usermap_author", entry ? entry->credits.author.c_str() : "");
    Dvar_SetStringByName("ui_codxe_usermap_revision", entry ? entry->credits.revision.c_str() : "");
    Dvar_SetStringByName("ui_codxe_usermap_mapname", entry ? entry->name.c_str() : "");
    Dvar_SetIntByName("ui_codxe_usermap_count", filter.MapCount());

    // Reuse one zone-owned texture. No previews are retained for unselected maps.
    bool uploaded = false;
    if (uploadPreview && entry && !entry->previewPath.empty())
    {
        auto image =
            reinterpret_cast<GfxImage *>(DB_FindXAssetHeader(ASSET_TYPE_IMAGE, "codxe_usermap_preview", false, 0));
        const image::preview::DeviceFunctions backend = {gfxDevice, R_SyncRenderThread, D3D_BlockUntilIdle,
                                                         D3D_InvalidateCaches, nullptr};
        if (image && image->name && std::strcmp(image->name, "codxe_usermap_preview") == 0)
            uploaded = image::preview::UploadDDS(entry->previewPath, image->texture.basemap, image->pixels,
                                                 image->width, image->height, backend);
    }
    Dvar_SetIntByName("ui_codxe_usermap_has_preview", uploaded ? 1 : 0);
}

void UpdateFilterLabel()
{
    Dvar_SetStringByName("ui_codxe_usermap_has_tags", filter.HasTags() ? "1" : "0");
    Dvar_SetStringByName("ui_codxe_usermap_tag", filter.Prompt().c_str());
}

void Scan(int localClientNum)
{
    const std::string previous = selected >= 0 && selected < static_cast<int>(maps.size()) ? maps[selected].name : "";
    maps = usermaps::ScanMultiplayer();
    filter.Reset(maps);
    UpdateFilterLabel();
    selected = 0;
    for (size_t i = 0; i < maps.size(); ++i)
    {
        if (_stricmp(maps[i].name.c_str(), previous.c_str()) == 0)
            selected = static_cast<int>(i);
    }
    Menu_SetFeederSelection(UI_GetContext(localClientNum), nullptr, Usermaps::FEEDER_ID, selected, "settings");
    UpdateSelection();
    DbgPrint("[codxe][T4][Usermaps] Found %u MP map(s)\n", static_cast<unsigned int>(maps.size()));
}
} // namespace

void Usermaps::OnDvarInit()
{
    const char *strings[] = {"ui_codxe_usermap_name",     "ui_codxe_usermap_description", "ui_codxe_usermap_author",
                             "ui_codxe_usermap_revision", "ui_codxe_usermap_mapname",     "ui_codxe_usermap_has_tags",
                             "ui_codxe_usermap_tag"};
    for (size_t i = 0; i < ARRAYSIZE(strings); ++i)
        Dvar_RegisterString(strings[i], "", DVAR_FLAG_NONE, "Custom map metadata");
    Dvar_SetIntByName("ui_codxe_usermap_count", 0);
    Dvar_SetIntByName("ui_codxe_usermap_has_preview", 0);
    Dvar_SetIntByName("settings_usermaps_selected", 0);
}

void Usermaps::OnUIInit()
{
    if (maps.empty())
        return;

    const char *current = Dvar_GetString("ui_mapname");
    selected = -1;
    for (size_t i = 0; i < maps.size(); ++i)
    {
        if (_stricmp(maps[i].name.c_str(), current) == 0)
        {
            selected = static_cast<int>(i);
            break;
        }
    }

    // Menu registration runs inside UI_Init. Synchronizing the renderer here
    // can wait on frontend work which itself needs UI initialization to finish.
    // Publish metadata now and resolve the reloaded image on a later UI refresh.
    UpdateSelection(false);
    previewRefreshPending = selected >= 0;
    if (previewRefreshPending)
        DbgPrint("[codxe][T4][Usermaps] Queued preview refresh after UI initialization\n");
}

void Usermaps::OnUIRefresh()
{
    if (!previewRefreshPending)
        return;

    // Clear before uploading, including failures. Each frontend-zone reload
    // requires a fresh upload even if the image pool reused its old address.
    previewRefreshPending = false;
    DbgPrint("[codxe][T4][Usermaps] Refreshing preview after UI initialization\n");
    UpdateSelection();
    DbgPrint("[codxe][T4][Usermaps] Preview refresh completed\n");
}

int Usermaps::Count()
{
    return filter.MapCount();
}

const char *Usermaps::Text(int index)
{
    const int map = filter.MapIndex(index);
    return map >= 0 ? maps[map].displayName.c_str() : "";
}

void Usermaps::Select(int index)
{
    const int map = filter.MapIndex(index);
    if (map >= 0 && selected != map)
    {
        selected = map;
        UpdateSelection();
    }
}

int Usermaps::TagCount()
{
    return filter.TagCount();
}

const char *Usermaps::TagText(int index)
{
    return filter.TagText(index);
}

void Usermaps::SelectTag(int index)
{
    if (index >= 0 && index < TagCount())
        highlightedTag = index;
}

bool Usermaps::RunMenuScript(int localClientNum, const char *command)
{
    if (_stricmp(command, "LoadUsermaps") == 0)
        Scan(localClientNum);
    else if (_stricmp(command, "LoadUsermapFilters") == 0)
    {
        highlightedTag = filter.SelectedTag();
        Menu_SetFeederSelection(UI_GetContext(localClientNum), nullptr, TAGS_FEEDER_ID, highlightedTag,
                                "codxe_usermap_filter");
    }
    else if (_stricmp(command, "ApplyUsermapFilter") == 0)
    {
        filter.SelectTag(highlightedTag);
        const int row = (std::max)(0, filter.RowForMap(selected));
        selected = filter.MapIndex(row);
        UpdateFilterLabel();
        Menu_SetFeederSelection(UI_GetContext(localClientNum), nullptr, FEEDER_ID, row, "settings");
        UpdateSelection();
    }
    else if (_stricmp(command, "CloseUsermaps") == 0)
    {
        // Cancelling the browser restores the lobby's chosen map in the shared texture.
        const char *current = Dvar_GetString("ui_mapname");
        int active = -1;
        for (size_t i = 0; i < maps.size(); ++i)
        {
            if (_stricmp(maps[i].name.c_str(), current) == 0)
                active = static_cast<int>(i);
        }
        if (selected != active)
        {
            selected = active;
            UpdateSelection();
        }
    }
    else if (_stricmp(command, "ApplyUsermap") == 0)
    {
        if (filter.RowForMap(selected) >= 0)
        {
            const usermaps::Entry &entry = maps[selected];
            Dvar_SetStringByName("ui_mapname", entry.name.c_str());
            Dvar_SetStringByName("ui_mapname_text", entry.displayName.c_str());
            Dvar_SetStringByName("ui_preview", entry.name.c_str());
            Cbuf_AddText(localClientNum, "xupdatepartystate\n");
        }
    }
    else
        return false;
    return true;
}

Usermaps::Usermaps()
{
    StringTable_Lookup_Detour = Detour(StringTable_Lookup, StringTable_Lookup_Hook);
    StringTable_Lookup_Detour.Install();
    UI_GetMapDisplayName_Detour = Detour(UI_GetMapDisplayName, UI_GetMapDisplayName_Hook);
    UI_GetMapDisplayName_Detour.Install();
    UI_GetMapLoadName_Detour = Detour(UI_GetMapLoadName, UI_GetMapLoadName_Hook);
    UI_GetMapLoadName_Detour.Install();
}
} // namespace mp
} // namespace t4
