#pragma once

#include "structs.h"

namespace t5
{
namespace sp
{
static auto Hunk_AllocateTempMemoryHighInternal = reinterpret_cast<void *(*)(int size)>(0x823733E8);

// Asset pools by type. Each is a free list pointer followed by its entries, set up on the first zone load.
static auto g_poolSize = reinterpret_cast<int *>(0x8262DB58);
static auto DB_XAssetPool = reinterpret_cast<void **>(0x8262DE38);
static auto g_assetPoolsInitialized = reinterpret_cast<bool *>(0x82B980C8);

static auto DB_GetImageIndex = reinterpret_cast<int (*)(const char *image)>(0x821EDEF8);
static auto DB_GetImageAtIndex = reinterpret_cast<char *(*)(int index)>(0x821EDF18);
static auto DB_GetImageCount = reinterpret_cast<void *>(0x821EDF30);
// Checks the signature of the zone whose read just finished.
static auto DB_VerifySignature = reinterpret_cast<int (*)()>(0x821D8960);

// The game's CreateFileA. Zones, packs and load movies are all opened through it.
typedef HANDLE (*CreateFileA_t)(const char *filename, DWORD desiredAccess, DWORD shareMode,
                                LPSECURITY_ATTRIBUTES securityAttributes, DWORD creationDisposition,
                                DWORD flagsAndAttributes, HANDLE templateFile);
static auto Game_CreateFileA = reinterpret_cast<CreateFileA_t>(0x824BDB78);

// Opens the pack of a streaming request and starts to read it. When it returns false the request fails quietly.
static auto Stream_StartRequest = reinterpret_cast<bool (*)(char *request)>(0x8231DBD0);

static auto BG_AddWeapon = reinterpret_cast<int (*)(const char **variant, void *registerItem)>(0x82144FC0);
static auto bg_lastWeaponIndex = reinterpret_cast<int *>(0x827956B0);

static auto R_StreamSetBufferSize = reinterpret_cast<void (*)(int size)>(0x82588828);
static auto R_StreamAddExtraBuffer = reinterpret_cast<void (*)()>(0x8258CE70);
static auto R_StreamLock = reinterpret_cast<void (*)()>(0x825A6118);
static auto R_StreamUnlock = reinterpret_cast<void (*)()>(0x825A6130);
// How much of the pictures needed to start the map is in, from 0 to 1.
static auto R_StreamInitialProgress = reinterpret_cast<float (*)()>(0x82588940);
static auto r_streamBufferSize = reinterpret_cast<int *>(0x83F7E904);
static auto r_streamFullCount = reinterpret_cast<volatile int *>(0x83FB2318);
static auto R_BeginRemoteScreenUpdate = reinterpret_cast<void (*)()>(0x82588130);
static auto R_EndRemoteScreenUpdate = reinterpret_cast<void (*)()>(0x825881D8);
static auto R_IsRemoteScreenUpdateActive = reinterpret_cast<int (*)()>(0x825884B8);
static auto NET_Sleep = reinterpret_cast<void (*)(int msec)>(0x823ACFD0);

static auto Dvar_RegisterFloat =
    reinterpret_cast<dvar_s *(*)(const char *name, float value, float minimum, float maximum, DvarFlags flags,
                                 const char *description)>(0x8237AEC8);
static auto Dvar_SetFromStringByName = reinterpret_cast<dvar_s *(*)(const char *name, const char *value)>(0x8237BC90);

static auto Scr_AddSourceBuffer =
    reinterpret_cast<char *(*)(scriptInstance_t inst, const char *filename, const char *extFilename,
                               const char *codePos, bool archive)>(0x824267F0);

static auto StringTable_Lookup = reinterpret_cast<const char *(*)(const StringTable *table, int comparisonColumn,
                                                                  const char *value, int valueColumn)>(0x82374088);

// The text of a localized string, or null.
static auto SEH_FindLocalizedText = reinterpret_cast<const char *(*)(const char *key)>(0x8232CB20);

static auto Cbuf_AddText = reinterpret_cast<void (*)(int localClientNum, const char *text)>(0x8230FD58);

static auto UI_Refresh = reinterpret_cast<void (*)(int localClientNum)>(0x8233BB10);
// Draws one player's screen: the game itself, loading screens and menus.
static auto SCR_DrawScreenField = reinterpret_cast<void (*)(int localClientNum, int refreshedUI)>(0x821D3C68);
typedef void (*UI_KeyEvent_t)(int localClientNum, int key, int down);
static auto UI_KeyEvent = reinterpret_cast<UI_KeyEvent_t>(0x8233A578);
static auto UI_GetContext = reinterpret_cast<UiContext *(*)(int localClientNum)>(0x823355D8);
static auto Menu_GetFocused = reinterpret_cast<menuDef_t *(*)(UiContext * dc)>(0x8234A560);

static auto Item_IsVisible =
    reinterpret_cast<int (*)(int localClientNum, int contextIndex, itemDef_s *item)>(0x82353340);

inline UILocalVarContext *UI_GetLocalVars(UiContext *context)
{
    return reinterpret_cast<UILocalVarContext *>(reinterpret_cast<char *>(context) + 0xAC0);
}
static auto UILocalVar_FindOrCreate =
    reinterpret_cast<UILocalVar *(*)(UILocalVarContext * context, const char *name)>(0x823351C8);
static auto UILocalVar_SetInt = reinterpret_cast<void (*)(UILocalVar *var, int value)>(0x823354A8);

static auto UI_TextWidth =
    reinterpret_cast<int (*)(const char *text, int maxChars, Font_s *font, float scale)>(0x823367A0);
static auto UI_GetFontHandle =
    reinterpret_cast<Font_s *(*)(const ScreenPlacement *scrPlace, int fontEnum, float scale)>(0x82336D48);
static auto UI_DrawText =
    reinterpret_cast<void (*)(const ScreenPlacement *scrPlace, const char *text, int maxChars, Font_s *font, float x,
                              float y, int horzAlign, int vertAlign, float scale, const float *color, int style)>(
        0x82336898);
// Places text by screen pixels, so it can go outside the safe area that the UI functions keep to.
static auto CL_DrawTextPhysical =
    reinterpret_cast<void (*)(const char *text, int maxChars, Font_s *font, float x, float y, float w, float xScale,
                              float yScale, const float *color, int style)>(0x823D7648);
static auto R_NormalizedTextScale = reinterpret_cast<float (*)(Font_s *font, float scale)>(0x82584A60);
static auto UI_DrawHandlePic =
    reinterpret_cast<void (*)(const ScreenPlacement *scrPlace, float x, float y, float w, float h, int horzAlign,
                              int vertAlign, const float *color, Material *material)>(0x8232D830);

// Works out the field of view of a player from cg_fov, cg_fovScale and their gun, unless one is given.
static auto CG_CalcFov = reinterpret_cast<void (*)(int localClientNum, float fov)>(0x82151540);
static auto cg_fov = reinterpret_cast<dvar_s **>(0x836DD010);
static auto cg_fovScale = reinterpret_cast<dvar_s **>(0x836DCE10);

static auto scrPlaceView = reinterpret_cast<ScreenPlacement *>(0x828398F8);
static auto Material_RegisterHandle = reinterpret_cast<Material *(*)(const char *name, int imageTrack)>(0x82585308);
static auto whiteMaterial = reinterpret_cast<Material **>(0x8361969C);

// Starts the map named in UI_LaunchMapName with spmap, or spdevmap in developer mode.
static auto UI_LaunchMap = reinterpret_cast<void (*)()>(0x822684F8);
static auto UI_LaunchMapName = reinterpret_cast<char *>(0x82DBA708);
const size_t UI_LAUNCH_MAP_NAME_SIZE = 32;
} // namespace sp
} // namespace t5
