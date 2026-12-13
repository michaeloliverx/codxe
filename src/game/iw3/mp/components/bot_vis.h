#pragma once

#include "pch.h"

namespace iw3
{
namespace mp
{
// <bot> botIsClientVisible(<client>): true if the two players' eyes can see each other this server frame.
void Scr_BotIsClientVisible(scr_entref_t entref);
} // namespace mp
} // namespace iw3
