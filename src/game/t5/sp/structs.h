#pragma once

namespace t5
{
namespace sp
{
enum scriptInstance_t : __int32
{
    SCRIPTINSTANCE_SERVER = 0x0,
    SCRIPTINSTANCE_CLIENT = 0x1,
};

enum XAssetType
{
    ASSET_TYPE_IMAGE = 0x9,
    ASSET_TYPE_WEAPON = 0x19,
};
const unsigned int IMAGE_ASSET_SIZE = 0x9C;
const unsigned int WEAPON_ASSET_SIZE = 0xE4;

struct Font_s;
struct UILocalVar;
struct UILocalVarContext;

struct GfxImage
{
    D3DBaseTexture texture;
    char pad_034[0x38 - 0x34];
    unsigned int size;
    unsigned short width;
    unsigned short height;
    unsigned short depth;
    unsigned char levelCount;
    char pad_043[0x48 - 0x43];
    unsigned char *pixels;
    char pad_04C[0x94 - 0x4C];
    const char *name;
    unsigned int hash;
};
static_assert(offsetof(GfxImage, pixels) == 0x48, "");
static_assert(offsetof(GfxImage, name) == 0x94, "");
static_assert(sizeof(GfxImage) == 0x9C, "");

struct MaterialTextureDef
{
    char pad_000[0xC];
    GfxImage *image;
};
static_assert(sizeof(MaterialTextureDef) == 0x10, "");

struct Material
{
    char pad_000[0x74];
    MaterialTextureDef *textureTable;
    char pad_078[0x80 - 0x78];
};
static_assert(offsetof(Material, textureTable) == 0x74, "");
static_assert(sizeof(Material) == 0x80, "");

struct StringTable
{
    const char *name;
    int columnCount;
    int rowCount;
};

const int WINDOW_VISIBLE = 0x4;

struct rectDef_s
{
    float x;
    float y;
    float w;
    float h;
    int horzAlign;
    int vertAlign;
};

struct windowDef_t
{
    const char *name;
    rectDef_s rect;
    rectDef_s rectClient;
    char pad_034[0x54 - 0x34];
    int dynamicFlags[4];
    char pad_064[0xB0 - 0x64];
};
static_assert(offsetof(windowDef_t, dynamicFlags) == 0x54, "");
static_assert(sizeof(windowDef_t) == 0xB0, "");

const int ITEM_TYPE_BUTTON = 3;
const int ITEM_TYPE_MULTI = 10; // a choice between values

struct itemDef_s
{
    windowDef_t window;
    int type;
};
static_assert(offsetof(itemDef_s, type) == 0xB0, "");

struct menuDef_t
{
    windowDef_t window;
    char pad_0B0[0xBC - 0xB0];
    int itemCount;
    int fontIndex;
    int cursorItem[4];
    char pad_0D4[0x1A0 - 0xD4];
    itemDef_s **items;
};
static_assert(offsetof(menuDef_t, itemCount) == 0xBC, "");
static_assert(offsetof(menuDef_t, cursorItem) == 0xC4, "");
static_assert(offsetof(menuDef_t, items) == 0x1A0, "");

enum DvarFlags : unsigned __int16
{
    DVAR_FLAG_NONE = 0x0,
    DVAR_ARCHIVE = 0x1,
};

struct dvar_s
{
    const char *name;
    char pad_004[0x18 - 0x4];
    float value; // current value of a float dvar
};
static_assert(offsetof(dvar_s, value) == 0x18, "");

struct UiContext
{
    int contextIndex;
};

struct ScreenPlacement
{
    float scaleVirtualToReal[2];
    char data[0x70];
};
static_assert(sizeof(ScreenPlacement) == 0x78, "");

enum keyNum_t
{
    K_BUTTON_A = 0x1,
    K_BUTTON_B = 0x2,
    K_BUTTON_X = 0x3,
    K_DPAD_UP = 0x14,
    K_DPAD_DOWN = 0x15,
    K_DPAD_LEFT = 0x16,
    K_DPAD_RIGHT = 0x17,
    K_APAD_UP = 0x1C,
    K_APAD_DOWN = 0x1D,
    K_APAD_LEFT = 0x1E,
    K_APAD_RIGHT = 0x1F,
};
} // namespace sp
} // namespace t5
