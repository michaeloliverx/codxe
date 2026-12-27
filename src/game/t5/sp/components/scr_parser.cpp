#include "pch.h"
#include "common/gsc_loader.h"
#include "fastfiles.h"
#include "scr_parser.h"

namespace t5
{
namespace sp
{
Detour Scr_AddSourceBuffer_Detour;

char *Scr_AddSourceBuffer_Hook(scriptInstance_t inst, const char *filename, const char *extFilename,
                               const char *codePos, bool archive)
{
    auto callOriginal = [&]()
    {
        return Scr_AddSourceBuffer_Detour.GetOriginal<decltype(Scr_AddSourceBuffer)>()(inst, filename, extFilename,
                                                                                       codePos, archive);
    };

    char *contents = gsc_loader::TryLoadOverride(extFilename, Hunk_AllocateTempMemoryHighInternal);
    if (!contents)
    {
        // A usermap's own version of a script that common_zombie has: the database keeps the first one loaded.
        const std::string path = FastFiles::ResolveUsermapScript(extFilename);
        contents = gsc_loader::TryLoadOverride(extFilename, path.c_str(), Hunk_AllocateTempMemoryHighInternal);
    }
    return contents ? contents : callOriginal();
}

scr_parser::scr_parser()
{
    Scr_AddSourceBuffer_Detour = Detour(Scr_AddSourceBuffer, Scr_AddSourceBuffer_Hook);
    Scr_AddSourceBuffer_Detour.Install();
}
} // namespace sp
} // namespace t5
