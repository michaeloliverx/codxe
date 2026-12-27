#pragma once

#include "pch.h"

namespace t5
{
namespace sp
{
class FastFiles : public Module
{
  public:
    FastFiles();

    // usermaps\<map>\scripts\<filename> of the usermap being played, or empty when it has no such script.
    static std::string ResolveUsermapScript(const char *filename);
};
} // namespace sp
} // namespace t5
