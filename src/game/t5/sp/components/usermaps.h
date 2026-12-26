#pragma once

#include "pch.h"

namespace t5
{
namespace sp
{
// Adds a Custom Maps button below the stock maps of the zombies map lists, solo and in lobbies.
class Usermaps : public Module
{
  public:
    Usermaps();
    static void BeforeUIRefresh(int localClientNum);
    static void AfterUIRefresh(int localClientNum);
    static bool OnUIKeyEvent(int localClientNum, int key, int down, UI_KeyEvent_t original);
};
} // namespace sp
} // namespace t5
