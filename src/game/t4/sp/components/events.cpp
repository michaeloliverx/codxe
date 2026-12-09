#include "pch.h"
#include "events.h"

#include "fov.h"
#include "gsc.h"
#include "splitscreen.h"

namespace t4
{
namespace sp
{
namespace
{
typedef void (*EventHandler)();

const EventHandler dvarInitHandlers[] = {
    SplitScreen::OnDvarInit,
    Fov::OnDvarInit,
};

const EventHandler vmShutdownHandlers[] = {
    GSC::OnVMShutdown,
};
} // namespace

void Events::Com_InitDvars_Hook()
{
    // Let the game initialize its dvars before registering plugin dvars.
    Com_InitDvars_Detour.GetOriginal<decltype(Com_InitDvars)>()();

    for (size_t i = 0; i < ARRAYSIZE(dvarInitHandlers); ++i)
    {
        dvarInitHandlers[i]();
    }
}

Detour Events::Com_InitDvars_Detour;

void *Events::Scr_ShutdownSystem_Hook(scriptInstance_t inst, scrSystem_t sys, int bComplete)
{
    // These handlers own server script state and run only on complete shutdowns.
    if (inst == SCRIPTINSTANCE_SERVER && bComplete)
    {
        for (size_t i = 0; i < ARRAYSIZE(vmShutdownHandlers); ++i)
        {
            vmShutdownHandlers[i]();
        }
    }

    return Scr_ShutdownSystem_Detour.GetOriginal<Scr_ShutdownSystem_t>()(inst, sys, bComplete);
}

Detour Events::Scr_ShutdownSystem_Detour;

Events::Events()
{
    Com_InitDvars_Detour = Detour(Com_InitDvars, Com_InitDvars_Hook);
    Com_InitDvars_Detour.Install();

    Scr_ShutdownSystem_Detour = Detour(Scr_ShutdownSystem, Scr_ShutdownSystem_Hook);
    Scr_ShutdownSystem_Detour.Install();
}
} // namespace sp
} // namespace t4
