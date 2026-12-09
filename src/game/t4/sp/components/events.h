#pragma once

#include "pch.h"

namespace t4
{
namespace sp
{
class Events : public Module
{
  public:
    Events();

  private:
    static Detour Com_InitDvars_Detour;
    static void Com_InitDvars_Hook();

    static Detour Scr_ShutdownSystem_Detour;
    static void *Scr_ShutdownSystem_Hook(scriptInstance_t inst, scrSystem_t sys, int bComplete);
};
} // namespace sp
} // namespace t4
