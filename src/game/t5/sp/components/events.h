#pragma once

#include "pch.h"

namespace t5
{
namespace sp
{
class Events : public Module
{
  public:
    Events();

  private:
    static Detour UI_Refresh_Detour;
    static void UI_Refresh_Hook(int localClientNum);

    static Detour UI_KeyEvent_Detour;
    static void UI_KeyEvent_Hook(int localClientNum, int key, int down);
};
} // namespace sp
} // namespace t5
