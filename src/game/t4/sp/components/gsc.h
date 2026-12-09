#pragma once

#include "pch.h"
#include <unordered_map>

namespace t4
{
namespace sp
{
// Keep the assembly bridge distinct from the other games' C-linkage GetReplacedPos symbols.
extern "C" const char *T4SP_GetReplacedPos(const char *pos, scriptInstance_t inst);

class GSC : public Module
{
  public:
    GSC();

    static void OnVMShutdown();
    static void GScr_ReplaceFunc();

  private:
    friend const char *T4SP_GetReplacedPos(const char *pos, scriptInstance_t inst);

    static std::unordered_map<const char *, const char *> ReplacedFunctions;

    static const char *GetCodePosForParam(int index);
    static const char *GetReplacedPos(const char *pos, scriptInstance_t inst);

    static Detour VM_Execute_Detour;
    static void VM_Execute_Hook();
};
} // namespace sp
} // namespace t4
