#include "pch.h"
#include "events.h"

#include "clipmap.h"
#include "console.h"
#include "debug_draw.h"
#include "gsc.h"
#include "mr.h"
#include "pm.h"
#include "stats.h"
#include "mods.h"
#include "usermaps.h"
#include "sv_bots.h"

namespace
{
typedef void (*EventHandler)();
typedef void (*CGDrawActiveHandler)(int localClientNum);

const EventHandler dvarInitHandlers[] = {
    iw4::mp_tu6::pm::OnDvarInit,
    iw4::mp_tu6::ModList::OnDvarInit,
    iw4::mp_tu6::Usermaps::OnDvarInit,
    iw4::mp_tu6::SVBots::OnDvarInit,
};

const CGDrawActiveHandler cgDrawActiveHandlers[] = {
    iw4::mp_tu6::DebugDraw::OnCGDrawActive,
    clipmap::OnCGDrawActive,
    iw4::mp_tu6::MovementRecorder::OnCGDrawActive,
};

const EventHandler cmdInitHandlers[] = {
    console::OnCmdInit,
    iw4::mp_tu6::MovementRecorder::OnCmdInit,
    iw4::mp_tu6::stats::OnCmdInit,
};

const EventHandler vmShutdownHandlers[] = {
    iw4::mp_tu6::GSC::OnVMShutdown,
    iw4::mp_tu6::SVBots::OnVMShutdown,
};
} // namespace

Detour Events::Com_InitDvars_Detour;

void Events::Com_InitDvars_Hook()
{
    Com_InitDvars_Detour.GetOriginal<decltype(iw4::mp_tu6::Com_InitDvars)>()();

    for (size_t i = 0; i < ARRAYSIZE(dvarInitHandlers); ++i)
    {
        dvarInitHandlers[i]();
    }
}

void Events::CG_DrawActive_Hook(int localClientNum)
{
    // Call original function first
    CG_DrawActive_Detour.GetOriginal<decltype(&CG_DrawActive_Hook)>()(localClientNum);

    for (size_t i = 0; i < ARRAYSIZE(cgDrawActiveHandlers); ++i)
    {
        cgDrawActiveHandlers[i](localClientNum);
    }
}

Detour Events::CG_DrawActive_Detour;

void Events::Cmd_Init_Hook()
{
    // Call original function first so the command subsystem is ready.
    Cmd_Init_Detour.GetOriginal<decltype(iw4::mp_tu6::Cmd_Init)>()();

    for (size_t i = 0; i < ARRAYSIZE(cmdInitHandlers); ++i)
    {
        cmdInitHandlers[i]();
    }
}

Detour Events::Cmd_Init_Detour;

void Events::SL_ShutdownSystem_Hook(unsigned __int8 user)
{
    // Only the game user marks the end of a game's script VM. The other users are released on every script
    // load (TEMP), fastfile unload (XZONE_TEMP) and save game (SAVEGAME), while the game is still running.
    if (user == iw4::mp_tu6::SL_USER_GAME)
    {
        for (size_t i = 0; i < ARRAYSIZE(vmShutdownHandlers); ++i)
        {
            vmShutdownHandlers[i]();
        }
    }

    SL_ShutdownSystem_Detour.GetOriginal<iw4::mp_tu6::SL_ShutdownSystem_t>()(user);
}

Detour Events::SL_ShutdownSystem_Detour;

Events::Events()
{
    Com_InitDvars_Detour = Detour(iw4::mp_tu6::Com_InitDvars, Com_InitDvars_Hook);
    Com_InitDvars_Detour.Install();

    CG_DrawActive_Detour = Detour(iw4::mp_tu6::CG_DrawActive, CG_DrawActive_Hook);
    CG_DrawActive_Detour.Install();

    Cmd_Init_Detour = Detour(iw4::mp_tu6::Cmd_Init, Cmd_Init_Hook);
    Cmd_Init_Detour.Install();

    SL_ShutdownSystem_Detour = Detour(iw4::mp_tu6::SL_ShutdownSystem, SL_ShutdownSystem_Hook);
    SL_ShutdownSystem_Detour.Install();
}
