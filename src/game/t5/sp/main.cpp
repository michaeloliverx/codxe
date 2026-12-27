#include "pch.h"
#include "components/branding.h"
#include "components/events.h"
#include "components/fastfiles.h"
#include "components/fov.h"
#include "components/scr_parser.h"
#include "components/usermaps.h"
#include "main.h"

namespace t5
{
namespace sp
{

T5_SP_Plugin::T5_SP_Plugin()
{
    DbgPrint("T5 SP: Registering modules\n");
    RegisterModule(new Config());
    RegisterModule(new Events());
    RegisterModule(new FastFiles());
    RegisterModule(new scr_parser());
    RegisterModule(new Fov());
    RegisterModule(new Usermaps());
    RegisterModule(new Branding());
}

} // namespace sp
} // namespace t5
