#include "pch.h"
#include "events.h"

#include "fov.h"
#include "usermaps.h"

namespace t5
{
namespace sp
{
namespace
{
typedef void (*UIRefreshHandler)(int localClientNum);
typedef bool (*UIKeyEventHandler)(int localClientNum, int key, int down, UI_KeyEvent_t original);

const UIRefreshHandler beforeUIRefreshHandlers[] = {
    Fov::BeforeUIRefresh,
    Usermaps::BeforeUIRefresh,
};

const UIRefreshHandler afterUIRefreshHandlers[] = {
    Fov::AfterUIRefresh,
    Usermaps::AfterUIRefresh,
};

// Return true when the key was handled and the stock menu should not get it.
const UIKeyEventHandler uiKeyEventHandlers[] = {
    Fov::OnUIKeyEvent,
    Usermaps::OnUIKeyEvent,
};
} // namespace

Detour Events::UI_Refresh_Detour;

void Events::UI_Refresh_Hook(int localClientNum)
{
    for (size_t i = 0; i < ARRAYSIZE(beforeUIRefreshHandlers); ++i)
        beforeUIRefreshHandlers[i](localClientNum);

    UI_Refresh_Detour.GetOriginal<decltype(UI_Refresh)>()(localClientNum);

    for (size_t i = 0; i < ARRAYSIZE(afterUIRefreshHandlers); ++i)
        afterUIRefreshHandlers[i](localClientNum);
}

Detour Events::UI_KeyEvent_Detour;

void Events::UI_KeyEvent_Hook(int localClientNum, int key, int down)
{
    const auto original = UI_KeyEvent_Detour.GetOriginal<UI_KeyEvent_t>();
    for (size_t i = 0; i < ARRAYSIZE(uiKeyEventHandlers); ++i)
    {
        if (uiKeyEventHandlers[i](localClientNum, key, down, original))
            return;
    }

    original(localClientNum, key, down);
}

Events::Events()
{
    UI_Refresh_Detour = Detour(UI_Refresh, UI_Refresh_Hook);
    UI_Refresh_Detour.Install();

    UI_KeyEvent_Detour = Detour(UI_KeyEvent, UI_KeyEvent_Hook);
    UI_KeyEvent_Detour.Install();
}
} // namespace sp
} // namespace t5
