#include "pch.h"
#include "fastfiles.h"
#include "common/usermaps.h"

namespace t5
{
namespace sp
{
namespace
{
const char *const USERMAPS_DIRECTORY = "usermaps";

Detour CreateFileA_Detour;

bool EndsWithIgnoreCase(const std::string &value, const char *suffix)
{
    const size_t suffixLength = std::strlen(suffix);
    return value.length() >= suffixLength && _stricmp(value.c_str() + value.length() - suffixLength, suffix) == 0;
}

// Resolves a zone, pack or load movie to usermaps\<map>\<file>, or empty if the map does not have it.
// <map> is the file name up to the first dot, without _load, _patch or _snd.
std::string ResolveUsermapFile(const char *filename)
{
    if (!filename || !*filename)
        return std::string();

    const char *basename = filename;
    for (const char *cursor = filename; *cursor; ++cursor)
    {
        if (*cursor == '\\' || *cursor == '/' || *cursor == ':')
            basename = cursor + 1;
    }

    const std::string file = basename;
    if (!usermaps::IsSafeName(file.c_str()) ||
        !(EndsWithIgnoreCase(file, ".ff") || EndsWithIgnoreCase(file, ".pak") || EndsWithIgnoreCase(file, ".bik")))
        return std::string();

    std::string map = file.substr(0, file.find('.'));
    const char *const suffixes[] = {"_load", "_patch", "_snd"};
    for (size_t i = 0; i < ARRAYSIZE(suffixes); ++i)
    {
        if (EndsWithIgnoreCase(map, suffixes[i]))
        {
            map.erase(map.length() - std::strlen(suffixes[i]));
            break;
        }
    }
    if (!usermaps::IsSafeName(map.c_str()))
        return std::string();

    const std::string directory = filesystem::JoinPath(USERMAPS_DIRECTORY, map.c_str());
    return Config::ResolveDataPath(filesystem::JoinPath(directory.c_str(), file.c_str()).c_str());
}

// Zones load one at a time, so this describes the zone whose signature is checked next.
bool g_usermapZoneOpen = false;

// Empty when a stock map is loaded.
char g_currentUsermap[64] = "";

void TrackCurrentUsermap(const char *filename, bool fromUsermaps)
{
    const std::string path = filename;
    const size_t slash = path.find_last_of("\\/:");
    std::string zone = slash == std::string::npos ? path : path.substr(slash + 1);
    zone.erase(zone.length() - 3);
    if (EndsWithIgnoreCase(zone, "_patch") || EndsWithIgnoreCase(zone, "_load"))
        return;
    if (!fromUsermaps || zone.length() >= sizeof(g_currentUsermap))
        zone.clear();
    strcpy_s(g_currentUsermap, sizeof(g_currentUsermap), zone.c_str());
}

HANDLE CreateFileA_Hook(const char *filename, DWORD desiredAccess, DWORD shareMode,
                        LPSECURITY_ATTRIBUTES securityAttributes, DWORD creationDisposition, DWORD flagsAndAttributes,
                        HANDLE templateFile)
{
    const std::string redirected = ResolveUsermapFile(filename);
    if (filename && EndsWithIgnoreCase(filename, ".ff"))
    {
        g_usermapZoneOpen = !redirected.empty();
        TrackCurrentUsermap(filename, g_usermapZoneOpen);
    }
    if (!redirected.empty())
    {
        DbgPrint("[codxe][T5 SP][FastFiles] %s -> %s\n", filename, redirected.c_str());
        filename = redirected.c_str();
    }

    return CreateFileA_Detour.GetOriginal<CreateFileA_t>()(filename, desiredAccess, shareMode, securityAttributes,
                                                           creationDisposition, flagsAndAttributes, templateFile);
}

// Usermaps are unsigned. A failed check raises no error, but the game hangs or crashes later.
Detour DB_VerifySignature_Detour;
int DB_VerifySignature_Hook()
{
    if (!g_usermapZoneOpen)
        return DB_VerifySignature_Detour.GetOriginal<decltype(DB_VerifySignature)>()();
    // The original can hang on an all-zero signature, so mark the zone verified without calling it.
    char *const state = reinterpret_cast<char *>(0x82839FE8);          // database read state
    const int zone = *reinterpret_cast<int *>(state + 0x1A60);         // index of the zone being read
    *reinterpret_cast<DWORD *>(state + 0x1108 + zone * 0x12C) |= 0x80; // its flags: signature verified
    return 1;
}

// Unloading a zone closes its packs with requests still queued. The next queued request then raises an error on the
// streaming thread, which freezes the return to the menu. Drop those requests.
struct StreamPack
{
    HANDLE file;
    char path[0x100]; // empty once closed
};

Detour Stream_StartRequest_Detour;
bool Stream_StartRequest_Hook(char *request)
{
    const StreamPack *pack = *reinterpret_cast<StreamPack **>(request + 0x144);
    if (pack && pack->file == INVALID_HANDLE_VALUE && !pack->path[0])
        return false;
    return Stream_StartRequest_Detour.GetOriginal<decltype(Stream_StartRequest)>()(request);
}

bool ExpandAssetPool(XAssetType type, unsigned int entrySize, unsigned int newSize)
{
    if (*g_assetPoolsInitialized || newSize <= static_cast<unsigned int>(g_poolSize[type]))
        return false;
    void *pool = malloc(sizeof(void *) + newSize * entrySize);
    if (!pool)
    {
        DbgPrint("[codxe][T5 SP][FastFiles] No memory for a larger pool of asset type %d\n", type);
        return false;
    }
    DB_XAssetPool[type] = pool;
    g_poolSize[type] = newSize;
    return true;
}

// These functions have the address and size of the stock image pool built in.
// The renderer's own per-image tables have room for 4096.
const unsigned int IMAGE_POOL_SIZE = 4096;

int DB_GetImageIndex_Hook(const char *image)
{
    const char *first = static_cast<const char *>(DB_XAssetPool[ASSET_TYPE_IMAGE]) + sizeof(void *);
    return (image - first) / static_cast<int>(IMAGE_ASSET_SIZE);
}

char *DB_GetImageAtIndex_Hook(int index)
{
    return static_cast<char *>(DB_XAssetPool[ASSET_TYPE_IMAGE]) + sizeof(void *) + index * IMAGE_ASSET_SIZE;
}

// The game does not check for more than 128 weapons. The next one overwrites the name lookup table and hangs.
const int MAX_GUNS = 128;
Detour BG_AddWeapon_Detour;
int BG_AddWeapon_Hook(const char **variant, void *registerItem)
{
    if (*bg_lastWeaponIndex + 1 < MAX_GUNS)
        return BG_AddWeapon_Detour.GetOriginal<decltype(BG_AddWeapon)>()(variant, registerItem);
    DbgPrint("[codxe][T5 SP][FastFiles] Gun '%s' left out: the map uses more than %d\n", *variant, MAX_GUNS);
    return 0;
}

Detour DB_GetImageIndex_Detour;
Detour DB_GetImageAtIndex_Detour;
} // namespace

std::string FastFiles::ResolveUsermapScript(const char *filename)
{
    if (!*g_currentUsermap || !filename || !*filename || std::strstr(filename, "..") || std::strchr(filename, ':'))
        return std::string();
    std::string script = filename;
    std::replace(script.begin(), script.end(), '/', '\\');
    const std::string relative = std::string(USERMAPS_DIRECTORY) + "\\" + g_currentUsermap + "\\scripts\\" + script;
    return Config::ResolveDataPath(relative.c_str());
}

// The game reserves 100 MB for texture streaming, which leaves 137 MB for a map. Memory left after loading becomes a
// second streaming buffer, so a smaller first buffer allows maps of up to 189 MB.
const int STREAM_BUFFER_SIZE = 48 << 20;
Detour R_StreamSetBufferSize_Detour;
void R_StreamSetBufferSize_Hook(int size)
{
    *r_streamBufferSize = size < STREAM_BUFFER_SIZE ? size : STREAM_BUFFER_SIZE;
}

// The game stops waiting for streamed images once the first buffer is full, so usermaps started with missing textures
// and no viewmodel. Wait again when the second buffer is added.
const DWORD STREAM_WAIT_LIMIT = 20000;
Detour R_StreamAddExtraBuffer_Detour;
void R_StreamAddExtraBuffer_Hook()
{
    R_StreamAddExtraBuffer_Detour.GetOriginal<decltype(R_StreamAddExtraBuffer)>()();
    if (!*g_currentUsermap)
        return;
    const DWORD start = GetTickCount();
    float progress = 0.0f;
    R_BeginRemoteScreenUpdate();
    while (R_IsRemoteScreenUpdateActive() && *r_streamFullCount <= 0 && GetTickCount() - start < STREAM_WAIT_LIMIT)
    {
        R_StreamLock();
        progress = R_StreamInitialProgress();
        R_StreamUnlock();
        if (progress >= 1.0f)
            break;
        NET_Sleep(10);
    }
    R_EndRemoteScreenUpdate();
    DbgPrint("[codxe][T5 SP][FastFiles] Waited %u ms for pictures: %d%%%s\n",
             static_cast<unsigned>(GetTickCount() - start), static_cast<int>(progress * 100.0f),
             *r_streamFullCount > 0 ? ", memory full" : "");
}

FastFiles::FastFiles()
{
    // Stock: 128, of which common_zombie takes 80.
    ExpandAssetPool(ASSET_TYPE_WEAPON, WEAPON_ASSET_SIZE, 256);

    // Stock: 3200, of which the shared files take 966.
    if (ExpandAssetPool(ASSET_TYPE_IMAGE, IMAGE_ASSET_SIZE, IMAGE_POOL_SIZE))
    {
        DB_GetImageIndex_Detour = Detour(DB_GetImageIndex, DB_GetImageIndex_Hook);
        DB_GetImageIndex_Detour.Install();
        DB_GetImageAtIndex_Detour = Detour(DB_GetImageAtIndex, DB_GetImageAtIndex_Hook);
        DB_GetImageAtIndex_Detour.Install();
        // DB_GetImageCount: too short for a detour.
        *reinterpret_cast<volatile uint32_t *>(DB_GetImageCount) = POWERPC_LI(3, IMAGE_POOL_SIZE);
        KeFlushCacheRange(DB_GetImageCount, sizeof(uint32_t));
    }

    BG_AddWeapon_Detour = Detour(BG_AddWeapon, BG_AddWeapon_Hook);
    BG_AddWeapon_Detour.Install();

    R_StreamSetBufferSize_Detour = Detour(R_StreamSetBufferSize, R_StreamSetBufferSize_Hook);
    R_StreamSetBufferSize_Detour.Install();

    R_StreamAddExtraBuffer_Detour = Detour(R_StreamAddExtraBuffer, R_StreamAddExtraBuffer_Hook);
    R_StreamAddExtraBuffer_Detour.Install();

    CreateFileA_Detour = Detour(Game_CreateFileA, CreateFileA_Hook);
    CreateFileA_Detour.Install();

    DB_VerifySignature_Detour = Detour(DB_VerifySignature, DB_VerifySignature_Hook);
    DB_VerifySignature_Detour.Install();

    Stream_StartRequest_Detour = Detour(Stream_StartRequest, Stream_StartRequest_Hook);
    Stream_StartRequest_Detour.Install();
}
} // namespace sp
} // namespace t5
