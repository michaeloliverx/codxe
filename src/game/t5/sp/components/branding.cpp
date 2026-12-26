#include "pch.h"
#include "branding.h"
#include "common/branding.h"

namespace t5
{
namespace sp
{
namespace
{
const int FONT_BRANDING = 1;

Detour SCR_DrawScreenField_Detour;

// UI_DrawText keeps to the safe area, so this draws in screen pixels to reach the corner.
void DrawBranding()
{
    const float color[4] = {1.0f, 1.0f, 1.0f, 0.5f};
    const float scale = 0.2f;
    const float pixels = scrPlaceView->scaleVirtualToReal[1];
    Font_s *font = UI_GetFontHandle(scrPlaceView, FONT_BRANDING, scale);
    if (!font || pixels <= 0.0f)
        return;

    const float size = R_NormalizedTextScale(font, scale) * pixels;
    CL_DrawTextPhysical(branding::GetBrandingString(), 64, font, 4.0f * pixels, 10.0f * pixels, 1.0f, size, size, color,
                        0);
}

// UI_Refresh does not run while playing. This draws in menus, loading screens and the game.
void SCR_DrawScreenField_Hook(int localClientNum, int refreshedUI)
{
    SCR_DrawScreenField_Detour.GetOriginal<decltype(SCR_DrawScreenField)>()(localClientNum, refreshedUI);
    if (localClientNum == 0)
        DrawBranding();
}
} // namespace

Branding::Branding()
{
    SCR_DrawScreenField_Detour = Detour(SCR_DrawScreenField, SCR_DrawScreenField_Hook);
    SCR_DrawScreenField_Detour.Install();
}
} // namespace sp
} // namespace t5
