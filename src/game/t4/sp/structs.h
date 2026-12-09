#pragma once

namespace t4
{
namespace sp
{
enum DvarFlags : unsigned __int16
{
    DVAR_FLAG_NONE = 0x0,
    DVAR_FLAG_EXTERNAL = 0x4000,
};

enum dvarType_t : __int8
{
    DVAR_TYPE_BOOL = 0x0,
    DVAR_TYPE_FLOAT = 0x1,
    DVAR_TYPE_FLOAT_2 = 0x2,
    DVAR_TYPE_FLOAT_3 = 0x3,
    DVAR_TYPE_FLOAT_4 = 0x4,
    DVAR_TYPE_INT = 0x5,
    DVAR_TYPE_ENUM = 0x6,
    DVAR_TYPE_STRING = 0x7,
    DVAR_TYPE_COLOR = 0x8,
    DVAR_TYPE_COUNT = 0x9,
};

union DvarValue
{
    bool enabled;
    int integer;
    unsigned int unsignedInt;
    float value;
    float vector[4];
    const char *string;
    char color[4];
};
static_assert(sizeof(DvarValue) == 0x10, "");

struct DvarLimits_enum
{
    int stringCount;
    const char **strings;
};
static_assert(sizeof(DvarLimits_enum) == 0x8, "");

struct DvarLimits_minmax
{
    int min;
    int max;
};
static_assert(sizeof(DvarLimits_minmax) == 0x8, "");

struct DvarLimits_float_minmax
{
    float min;
    float max;
};
static_assert(sizeof(DvarLimits_float_minmax) == 0x8, "");

union DvarLimits
{
    DvarLimits_enum enumeration;
    DvarLimits_minmax integer;
    DvarLimits_float_minmax value;
    DvarLimits_float_minmax vector;
};
static_assert(sizeof(DvarLimits) == 0x8, "");

struct dvar_s
{
    const char *name;
    const char *description;
    DvarFlags flags;
    dvarType_t type;
    char modified;
    char saveRestorable;
    DvarValue current;
    DvarValue latched;
    DvarValue reset;
    DvarValue saved;
    DvarLimits domain;
    dvar_s *hashNext;
};
static_assert(offsetof(dvar_s, name) == 0x0, "");
static_assert(offsetof(dvar_s, description) == 0x4, "");
static_assert(offsetof(dvar_s, flags) == 0x8, "");
static_assert(offsetof(dvar_s, type) == 0xA, "");
static_assert(offsetof(dvar_s, modified) == 0xB, "");
static_assert(offsetof(dvar_s, saveRestorable) == 0xC, "");
static_assert(offsetof(dvar_s, current) == 0x10, "");
static_assert(offsetof(dvar_s, latched) == 0x20, "");
static_assert(offsetof(dvar_s, reset) == 0x30, "");
static_assert(offsetof(dvar_s, saved) == 0x40, "");
static_assert(offsetof(dvar_s, domain) == 0x50, "");
static_assert(offsetof(dvar_s, hashNext) == 0x58, "");
static_assert(sizeof(dvar_s) == 0x5C, "");

struct ClientViewParams
{
    float x;
    float y;
    float width;
    float height;
};
static_assert(sizeof(ClientViewParams) == 0x10, "");
static_assert(offsetof(ClientViewParams, x) == 0x0, "");
static_assert(offsetof(ClientViewParams, y) == 0x4, "");
static_assert(offsetof(ClientViewParams, width) == 0x8, "");
static_assert(offsetof(ClientViewParams, height) == 0xC, "");

// Partial TU7 layout containing the split-screen mask selector used by RB_DrawView.
struct GfxBackEndData
{
    char pad_0[899216];
    uint32_t splitScreenOverlay;
};
static_assert(offsetof(GfxBackEndData, splitScreenOverlay) == 899216, "");

// usercmd_t->button bits
enum button_mask
{
    KEY_FIRE = 0x1,
    KEY_SPRINT = 0x2,
    KEY_MELEE = 0x4,
    KEY_USE = 0x8,
    KEY_RELOAD = 0x10,
    KEY_USERELOAD = 0x20,
    KEY_LEANLEFT = 0x40,
    KEY_LEANRIGHT = 0x80,
    KEY_PRONE = 0x100,
    KEY_CROUCH = 0x200,
    KEY_GOSTAND = 0x400,
    KEY_ADSMODE = 0x800,
    KEY_TEMP = 0x1000,
    KEY_HOLDBREATH = 0x2000,
    KEY_FRAG = 0x4000,
    KEY_SMOKE = 0x8000,
    KEY_SELECTING_LOCATION = 0x10000,
    KEY_CANCEL_LOCATION = 0x20000,
    KEY_NIGHTVISION = 0x40000,
    KEY_ADS = 0x80000,
    KEY_REVERSE = 0x100000,
    KEY_HANDBRAKE = 0x200000,
    KEY_THROW = 0x400000,
    KEY_INMENU = 0x800000,
};

enum entityType_t : __int32
{
    ET_GENERAL,
    ET_PLAYER,
    ET_PLAYER_CORPSE,
    ET_ITEM,
    ET_MISSILE,
    ET_INVISIBLE,
    ET_SCRIPTMOVER,
    ET_SOUND_BLEND,
    ET_FX,
    ET_LOOP_FX,
    ET_PRIMARY_LIGHT,
    ET_MG42,
    ET_PLANE,
    ET_VEHICLE,
    ET_VEHICLE_CORPSE,
    ET_VEHICLE_COLLMAP,
    ET_ACTOR,
    ET_ACTOR_SPAWNER,
    ET_ACTOR_CORPSE
};

struct gclient_s
{
    char pad_0[8780];
    int buttons; // Offset 8780
    int oldbuttons;
    int latched_buttons;       // Offset 8784
    int buttonsSinceLastFrame; // Offset 8792
    char pad_1[240];
};
static_assert(sizeof(gclient_s) == 9036, "");
static_assert(offsetof(gclient_s, buttons) == 8780, "");
static_assert(offsetof(gclient_s, buttonsSinceLastFrame) == 8792, "");

struct EntHandle
{
    unsigned __int16 number;
    unsigned __int16 infoIndex;
};

struct gentity_s
{
    struct entityState_s
    {
        int number;
        int eType;
        char pad_0[160];
        int index; // OFS: 168
        char pad_00[108];
    } s;

    struct entityShared_t
    {
        unsigned __int8 linked;
        unsigned __int8 bmodel;
        unsigned __int8 svFlags;
        int clientMask[2];
        unsigned __int8 inuse;
        int broadcastTime;
        float mins[3];
        float maxs[3];
        int contents;
        float absmin[3];
        float absmax[3];
        float currentOrigin[3];
        float currentAngles[3];
        EntHandle ownerNum;
        int eventTime;
    } r;

    gclient_s *client;           // OFS: 384 SIZE: 0x4
    char pad_0[28];              //
    unsigned __int16 classname;  // OFS: 416 SIZE: 0x2
    char pad_1[6];               //
    unsigned __int16 targetname; // OFS: 424 SIZE: 0x2
    char pad_2[10];              //
    int flags;                   // OFS: 436 SIZE: 0x4
    char pad_3[448];             //
};
static_assert(sizeof(gentity_s) == 888, "");
static_assert(offsetof(gentity_s, s.index) == 168, "");

static_assert(offsetof(gentity_s, r.bmodel) == 281, "");
static_assert(offsetof(gentity_s, r.contents) == 324, "");
static_assert(offsetof(gentity_s, client) == 384, "");
static_assert(offsetof(gentity_s, classname) == 416, "");
static_assert(offsetof(gentity_s, targetname) == 424, "");
static_assert(offsetof(gentity_s, flags) == 436, "");

struct usercmd_s
{
    int serverTime;   // 0x00
    int buttons;      // 0x04
    char pad[14];     //
    char forwardmove; // OFS: 0x16 SIZE: 0x1
    char rightmove;   // OFS: 0x17 SIZE: 0x1
    char pad2[32];    // 0x08
};
static_assert(sizeof(usercmd_s) == 56, "");
static_assert(offsetof(usercmd_s, serverTime) == 0x00, "");
static_assert(offsetof(usercmd_s, buttons) == 4, "");
static_assert(offsetof(usercmd_s, forwardmove) == 0x16, "");
static_assert(offsetof(usercmd_s, rightmove) == 0x17, "");

struct __declspec(align(4)) client_t
{
    char pad[69880];
    usercmd_s lastUsercmd;
    char pad2[283340];
};
static_assert(sizeof(client_t) == 353276, "");
static_assert(offsetof(client_t, lastUsercmd) == 69880, "");

enum scriptInstance_t : __int32
{
    SCRIPTINSTANCE_SERVER = 0x0,
    SCRIPTINSTANCE_CLIENT = 0x1,
    SCRIPT_INSTANCE_MAX = 0x2,
};

#pragma warning(disable : 4324)
struct __declspec(align(8)) scr_entref_t
{
    uint16_t entnum;
    uint16_t classnum;
    uint16_t localclientnum;
};
#pragma warning(default : 4324)
static_assert(sizeof(scr_entref_t) == 8, "");
static_assert(offsetof(scr_entref_t, entnum) == 0x0, "");
static_assert(offsetof(scr_entref_t, classnum) == 0x2, "");
static_assert(offsetof(scr_entref_t, localclientnum) == 0x4, "");

typedef void (*BuiltinFunction)();

enum scr_builtin_type_t : __int32
{
    BUILTIN_ANY = 0x0,
    BUILTIN_DEVELOPER_ONLY = 0x1,
};
static_assert(sizeof(scr_builtin_type_t) == 4, "");

struct BuiltinFunctionDef
{
    const char *actionString;   // OFS: 0x0 SIZE: 0x4
    BuiltinFunction actionFunc; // OFS: 0x4 SIZE: 0x4
    scr_builtin_type_t type;    // OFS: 0x8 SIZE: 0x4
};
static_assert(sizeof(BuiltinFunctionDef) == 0xC, "");
static_assert(offsetof(BuiltinFunctionDef, actionString) == 0x0, "");
static_assert(offsetof(BuiltinFunctionDef, actionFunc) == 0x4, "");
static_assert(offsetof(BuiltinFunctionDef, type) == 0x8, "");

typedef void (*BuiltinMethod)(scr_entref_t entref);

struct BuiltinMethodDef
{
    const char *actionString;
    void (*actionFunc)(scr_entref_t);
    scr_builtin_type_t type;
};

struct SpawnFuncEntry
{
    const char *classname;
    void (*callback)(gentity_s *);
};

enum fieldtype_t : __int32
{
    F_INT = 0x0,
    F_SHORT = 0x1,
    F_BYTE = 0x2,
    F_FLOAT = 0x3,
    F_LSTRING = 0x4,
    F_STRING = 0x5,
    F_VECTOR = 0x6,
    F_ENTITY = 0x7,
    F_ENTHANDLE = 0x8,
    F_ACTOR = 0x9,
    F_SENTIENT = 0xA,
    F_SENTIENTHANDLE = 0xB,
    F_CLIENT = 0xC,
    F_PATHNODE = 0xD,
    F_VECTORHACK = 0xE,
    F_MODEL = 0xF,
    F_OBJECT = 0x10,
    F_ACTORGROUP = 0x11,
    F_BITFLAG = 0x12,
};

struct client_fields_s
{
    const char *name;
    int ofs;
    fieldtype_t type;
    unsigned int whichbits;
    void (*setter)(gclient_s *pSelf, const client_fields_s *pField);
    void (*getter)(gclient_s *pSelf, const client_fields_s *pField);
};

struct level_locals_t
{
    gclient_s *clients;
    gentity_s *gentities;
    int num_entities;
};
static_assert(offsetof(level_locals_t, clients) == 0x0, "");
static_assert(offsetof(level_locals_t, gentities) == 0x4, "");

struct __declspec(align(4)) cLeaf_t
{
    unsigned __int16 firstCollAabbIndex;
    unsigned __int16 collAabbCount;
    int brushContents;
    int terrainContents;
    float mins[3];
    float maxs[3];
    int leafBrushNode;
    __int16 cluster;
};
static_assert(sizeof(cLeaf_t) == 44, "");

struct cmodel_t
{
    float mins[3];
    float maxs[3];
    float radius;
    cLeaf_t leaf;
};
static_assert(sizeof(cmodel_t) == 72, "");
static_assert(offsetof(cmodel_t, mins) == 0x0, "");
static_assert(offsetof(cmodel_t, maxs) == 12, "");
static_assert(offsetof(cmodel_t, radius) == 24, "");
static_assert(offsetof(cmodel_t, leaf) == 28, "");

struct MapEnts
{
    const char *name;   // OFS: 0x0 SIZE: 0x4
    char *entityString; // OFS: 0x4 SIZE: 0x4
    int numEntityChars; // OFS: 0x8 SIZE: 0x4
};
static_assert(sizeof(MapEnts) == 12, "");
static_assert(offsetof(MapEnts, name) == 0x0, "");
static_assert(offsetof(MapEnts, entityString) == 0x4, "");

struct clipMap_t
{
    const char *name;
    int isInUse;
    char pad[140];
    int numSubModels;
    cmodel_t *cmodels;
    char pad2[24];
    MapEnts *mapEnts; // OFS: 180 SIZE: 0xC
};
static_assert(offsetof(clipMap_t, numSubModels) == 148, "");
static_assert(offsetof(clipMap_t, cmodels) == 152, "");
static_assert(offsetof(clipMap_t, mapEnts) == 180, "");

enum XAssetType : uint32_t
{
    ASSET_TYPE_XMODELPIECES = 0x0,
    ASSET_TYPE_PHYSPRESET = 0x1,
    ASSET_TYPE_PHYSCONSTRAINTS = 0x2,
    ASSET_TYPE_DESTRUCTIBLEDEF = 0x3,
    ASSET_TYPE_XANIMPARTS = 0x4,
    ASSET_TYPE_XMODEL = 0x5,
    ASSET_TYPE_MATERIAL = 0x6,
    ASSET_TYPE_PIXELSHADER = 0x7,
    ASSET_TYPE_TECHNIQUE_SET = 0x8,
    ASSET_TYPE_IMAGE = 0x9,
    ASSET_TYPE_SOUND = 0xA,
    ASSET_TYPE_LOADED_SOUND = 0xB,
    ASSET_TYPE_CLIPMAP = 0xC,
    ASSET_TYPE_CLIPMAP_PVS = 0xD,
    ASSET_TYPE_COMWORLD = 0xE,
    ASSET_TYPE_GAMEWORLD_SP = 0xF,
    ASSET_TYPE_GAMEWORLD_MP = 0x10,
    ASSET_TYPE_MAP_ENTS = 0x11,
    ASSET_TYPE_GFXWORLD = 0x12,
    ASSET_TYPE_LIGHT_DEF = 0x13,
    ASSET_TYPE_UI_MAP = 0x14,
    ASSET_TYPE_FONT = 0x15,
    ASSET_TYPE_MENULIST = 0x16,
    ASSET_TYPE_MENU = 0x17,
    ASSET_TYPE_LOCALIZE_ENTRY = 0x18,
    ASSET_TYPE_WEAPON = 0x19,
    ASSET_TYPE_SNDDRIVER_GLOBALS = 0x1A,
    ASSET_TYPE_FX = 0x1B,
    ASSET_TYPE_IMPACT_FX = 0x1C,
    ASSET_TYPE_AITYPE = 0x1D,
    ASSET_TYPE_MPTYPE = 0x1E,
    ASSET_TYPE_CHARACTER = 0x1F,
    ASSET_TYPE_XMODELALIAS = 0x20,
    ASSET_TYPE_RAWFILE = 0x21,
    ASSET_TYPE_STRINGTABLE = 0x22,
    ASSET_TYPE_PACKINDEX = 0x23,

    ASSET_TYPE_COUNT
};

struct RawFile
{
    const char *name;
    int len;
    const char *buffer;
};
static_assert(sizeof(RawFile) == 0xC, "");

struct StringTable
{
    const char *name;
    int columnCount;
    int rowCount;
    const char **values;
};
static_assert(sizeof(StringTable) == 0x10, "");

enum MapType : __int32
{
    MAPTYPE_NONE = 0x0,
    MAPTYPE_INVALID1 = 0x1,
    MAPTYPE_INVALID2 = 0x2,
    MAPTYPE_2D = 0x3,
    MAPTYPE_3D = 0x4,
    MAPTYPE_CUBE = 0x5,
    MAPTYPE_COUNT = 0x6,
};

union GfxTexture
{
    D3DBaseTexture *basemap;
    D3DTexture *map;
    D3DVolumeTexture *volmap;
    D3DCubeTexture *cubemap;
    void *loadDef;
};

struct CardMemory
{
    int platform[1];
};

struct GfxImage
{
    MapType mapType;
    GfxTexture texture;
    unsigned __int8 semantic;
    CardMemory cardMemory;
    unsigned __int16 width;
    unsigned __int16 height;
    unsigned __int16 depth;
    unsigned __int8 category;
    bool delayLoadPixels;
    unsigned __int8 *pixels;
    unsigned int baseSize;
    unsigned __int16 streamSlot;
    bool streaming;
    const char *name;
};
static_assert(sizeof(GfxImage) == 0x28, "");

union XAssetHeader
{
    void *data;
    GfxImage *image;
    RawFile *rawfile;
};

struct XAsset
{
    XAssetType type;
    XAssetHeader header;
};
static_assert(sizeof(XAsset) == 0x8, "");

struct XAssetEntry
{
    XAsset asset;
    unsigned __int8 zoneIndex;
    bool inuse;
    unsigned __int16 nextHash;
    unsigned __int16 nextOverride;
    unsigned __int16 usageFrame;
};
static_assert(sizeof(XAssetEntry) == 0x10, "");

struct XZoneName
{
    char name[64];
    int flags;
};
static_assert(sizeof(XZoneName) == 0x44, "");

enum DBZoneFlags : __int32
{
    DB_ZONE_NONE = 0x0,
    DB_ZONE_COMMON = 0x1,
    DB_ZONE_GAME = 0x2,
    DB_ZONE_LOAD = 0x4,
    DB_ZONE_PATCH = 0x8,
    DB_ZONE_DEV = 0x10,
    DB_ZONE_MOD = 0x20,
};

struct XZoneInfo
{
    const char *name;
    int allocFlags;
    int freeFlags;
};
static_assert(sizeof(XZoneInfo) == 0xC, "");

struct UiContext
{
    int localClientNum;
};

struct Material;
struct menuDef_t;
struct snd_alias_list_t;
struct multiDef_s;
struct expressionEntry;

struct listBoxDef_s
{
    int startPos[4];
};

struct rectDef_s
{
    float x;
    float y;
    float w;
    float h;
    int horzAlign;
    int vertAlign;
};
static_assert(sizeof(rectDef_s) == 0x18, "");

struct windowDef_t
{
    const char *name;
    rectDef_s rect;
    rectDef_s rectClient;
    const char *group;
    int style;
    int border;
    int ownerDraw;
    int ownerDrawFlags;
    float borderSize;
    int staticFlags;
    int dynamicFlags[4];
    int nextTime;
    float foreColor[4];
    float backColor[4];
    float borderColor[4];
    float outlineColor[4];
    Material *background;
};
static_assert(sizeof(windowDef_t) == 0xA8, "");

struct statement_s
{
    int numEntries;
    expressionEntry **entries;
};
static_assert(sizeof(statement_s) == 0x8, "");

struct ItemKeyHandler
{
    int key;
    const char *action;
    ItemKeyHandler *next;
};

struct editFieldDef_s
{
    float minVal;
    float maxVal;
    float defVal;
    float range;
    int maxChars;
    int maxCharsGotoNext;
    int maxPaintChars;
    int paintOffset;
};
static_assert(sizeof(editFieldDef_s) == 0x20, "");

union itemDefData_t
{
    listBoxDef_s *listBox;
    editFieldDef_s *editField;
    multiDef_s *multi;
    const char *enumDvarName;
    void *data;
};

struct itemDef_s
{
    windowDef_t window;
    rectDef_s textRect[4];
    int type;
    int dataType;
    int alignment;
    int fontEnum;
    int textAlignMode;
    float textalignx;
    float textaligny;
    float textscale;
    int textStyle;
    int gameMsgWindowIndex;
    int gameMsgWindowMode;
    const char *text;
    int itemFlags;
    menuDef_t *parent;
    const char *mouseEnterText;
    const char *mouseExitText;
    const char *mouseEnter;
    const char *mouseExit;
    const char *action;
    const char *onAccept;
    const char *onFocus;
    const char *leaveFocus;
    const char *dvar;
    const char *dvarTest;
    const char *onListboxSelectionChange;
    ItemKeyHandler *onKey;
    const char *enableDvar;
    int dvarFlags;
    snd_alias_list_t *focusSound;
    float special;
    int cursorPos[4];
    itemDefData_t typeData;
    int imageTrack;
    statement_s visibleExp;
    statement_s textExp;
    statement_s materialExp;
    statement_s rectXExp;
    statement_s rectYExp;
    statement_s rectWExp;
    statement_s rectHExp;
    statement_s forecolorAExp;
};
static_assert(offsetof(itemDef_s, dvar) == 0x160, "");
static_assert(offsetof(itemDef_s, cursorPos) == 0x180, "");
static_assert(offsetof(itemDef_s, typeData) == 0x190, "");
static_assert(sizeof(itemDef_s) == 0x1D8, "");

struct ScreenPlacement
{
    float scaleVirtualToReal[2];
    float scaleVirtualToFull[2];
    float scaleRealToVirtual[2];
    float virtualViewableMin[2];
    float virtualViewableMax[2];
    float realViewportSize[2];
    float realViewableMin[2];
    float realViewableMax[2];
    float subScreen[2];
};
static_assert(sizeof(ScreenPlacement) == 0x48, "");

enum keyNum_t : __int32
{
    K_NONE = 0x0,
    K_TAB = 0x9,
    K_ENTER = 0xD,
    K_DPAD_LEFT = 0x16,
    K_DPAD_RIGHT = 0x17,
    K_ESCAPE = 0x1B,
    K_APAD_LEFT = 0x1E,
    K_APAD_RIGHT = 0x1F,
    K_SPACE = 0x20,
    K_BACKSPACE = 0x7F,
    K_CAPSLOCK = 0x97,
    K_PAUSE = 0x99,
    K_UPARROW = 0x9A,
    K_DOWNARROW = 0x9B,
    K_LEFTARROW = 0x9C,
    K_RIGHTARROW = 0x9D,
    K_ALT = 0x9E,
    K_CTRL = 0x9F,
    K_SHIFT = 0xA0,
    K_INS = 0xA1,
    K_DEL = 0xA2,
    K_PGDN = 0xA3,
    K_PGUP = 0xA4,
    K_HOME = 0xA5,
    K_END = 0xA6,
    K_F1 = 0xA7,
    K_F2 = 0xA8,
    K_F3 = 0xA9,
    K_F4 = 0xAA,
    K_F5 = 0xAB,
    K_F6 = 0xAC,
    K_F7 = 0xAD,
    K_F8 = 0xAE,
    K_F9 = 0xAF,
    K_F10 = 0xB0,
    K_F11 = 0xB1,
    K_F12 = 0xB2,
    K_KP_HOME = 0xB6,
    K_KP_UPARROW = 0xB7,
    K_KP_PGUP = 0xB8,
    K_KP_LEFTARROW = 0xB9,
    K_KP_5 = 0xBA,
    K_KP_RIGHTARROW = 0xBB,
    K_KP_END = 0xBC,
    K_KP_DOWNARROW = 0xBD,
    K_KP_PGDN = 0xBE,
    K_KP_ENTER = 0xBF,
    K_KP_INS = 0xC0,
    K_KP_DEL = 0xC1,
    K_KP_SLASH = 0xC2,
    K_KP_MINUS = 0xC3,
    K_KP_PLUS = 0xC4,
    K_KP_NUMLOCK = 0xC5,
    K_KP_STAR = 0xC6,
};

struct field_t
{
    int cursor;
    int scroll;
    int drawWidth;
    int widthInPixels;
    float charHeight;
    int fixedSize;
    char buffer[256];
};
static_assert(sizeof(field_t) == 0x118, "");

enum connstate_t
{
    CA_DISCONNECTED = 0x0,
    CA_CINEMATIC = 0x1,
    CA_LOGO = 0x2,
    CA_CONNECTING = 0x3,
    CA_CHALLENGING = 0x4,
    CA_CONNECTED = 0x5,
    CA_SENDINGSTATS = 0x6,
    CA_LOADING = 0x7,
    CA_PRIMED = 0x8,
    CA_MAP_RESTART = 0x9,
    CA_ACTIVE = 0xA,
};

enum scrSystem_t : __int32
{
    SCR_SYS_GAME = 0x1,
};

enum Vartype_t : __int32
{
    VAR_UNDEFINED = 0x0,
    VAR_POINTER = 0x1,
    VAR_STRING = 0x2,
    VAR_ISTRING = 0x3,
    VAR_VECTOR = 0x4,
    VAR_FLOAT = 0x5,
    VAR_INTEGER = 0x6,
    VAR_CODEPOS = 0x7,
    VAR_PRECODEPOS = 0x8,
    VAR_FUNCTION = 0x9,
};

struct VariableStackBuffer;

union VariableUnion
{
    int intValue;
    unsigned int uintValue;
    float floatValue;
    unsigned int stringValue;
    const float *vectorValue;
    const char *codePosValue;
    unsigned int pointerValue;
    VariableStackBuffer *stackValue;
    unsigned int entityOffset;
};

struct VariableValue
{
    VariableUnion u;
    Vartype_t type;
};

static_assert(sizeof(VariableValue) == 0x8, "");

struct function_stack_t
{
    const char *pos;
    unsigned int localId;
    unsigned int localVarCount;
    VariableValue *top;
    VariableValue *startTop;
};

struct function_frame_t
{
    function_stack_t fs;
    int topType;
};

struct scrVmPub_t
{
    unsigned int *localVars;
    VariableValue *maxstack;
    int function_count;
    function_frame_t *function_frame;
    VariableValue *top;
    bool debugCode;
    bool abort_on_error;
    bool terminal_error;
    unsigned int inparamcount;
    unsigned int outparamcount;
    function_frame_t function_frame_start[32];
    VariableValue stack[2048];
};

static_assert(sizeof(function_frame_t) == 0x18, "");
static_assert(offsetof(scrVmPub_t, top) == 0x10, "");
static_assert(offsetof(scrVmPub_t, outparamcount) == 0x1C, "");
static_assert(offsetof(scrVmPub_t, function_frame_start) == 0x20, "");
static_assert(offsetof(scrVmPub_t, stack) == 0x320, "");
static_assert(sizeof(scrVmPub_t) == 0x4320, "");
} // namespace sp
} // namespace t4
