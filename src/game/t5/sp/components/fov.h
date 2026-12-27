#pragma once

#include "pch.h"

namespace t5
{
namespace sp
{
// cg_fov_user and cg_fovscale_user, with rows of their own below the stock options menu.
class Fov : public Module
{
  public:
    Fov();
    static void BeforeUIRefresh(int localClientNum);
    static void AfterUIRefresh(int localClientNum);
    static bool OnUIKeyEvent(int localClientNum, int key, int down, UI_KeyEvent_t original);
};
} // namespace sp
} // namespace t5
