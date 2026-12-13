#include "pch.h"
#include "bot_vis.h"

namespace iw3
{
namespace mp
{
namespace
{
const int ENTITYNUM_NONE = 0x3FF;
const int SIGHT_MASK = 0x801803; // sighttracepassed( start, end, false, ... ): player bodies don't block

// Per server frame: bit t of s_visible[o] means o's eyes can see t's eyes; bit t of s_traced[o]
// means that pair has been traced this frame. Eye to eye with player bodies not blocking is the
// same both ways, so a trace fills in both directions.
unsigned int s_visible[MAX_CLIENTS];
unsigned int s_traced[MAX_CLIENTS];
unsigned int s_active; // clients connected and playing this frame
float s_eyes[MAX_CLIENTS][3];
int s_frameTime = -1; // svsHeader->time the state above is for

// The first call of a server frame takes every playing client's eye position. Pairs are traced
// the first time they are asked about, so pairs nobody asks about cost nothing.
void BeginFrame()
{
    if (s_frameTime == svsHeader->time)
        return;

    s_frameTime = svsHeader->time;
    memset(s_visible, 0, sizeof(s_visible));
    memset(s_traced, 0, sizeof(s_traced));
    s_active = 0;

    // Splitscreen allocates fewer client slots, so stop at sv_maxclients.
    static const dvar_s *sv_maxclients = Dvar_FindMalleableVar("sv_maxclients");

    for (int i = 0; i < sv_maxclients->current.integer && i < MAX_CLIENTS; ++i)
    {
        const client_t *cl = &svsHeader->clients[i];
        if (cl->header.state != CS_ACTIVE || !cl->gentity || !cl->gentity->client ||
            cl->gentity->client->sess.sessionState != SESS_STATE_PLAYING)
            continue;

        G_GetPlayerViewOrigin(&cl->gentity->client->ps, s_eyes[i]);
        s_active |= 1u << i;
    }
}

bool IsVisible(int observer, int target)
{
    const unsigned int observerBit = 1u << observer;
    const unsigned int targetBit = 1u << target;
    if (observer == target || !(s_active & observerBit) || !(s_active & targetBit))
        return false;

    if (!(s_traced[observer] & targetBit))
    {
        s_traced[observer] |= targetBit;
        s_traced[target] |= observerBit;

        const float zero[3] = {0.0f, 0.0f, 0.0f};
        int hit = 0;
        SV_SightTrace(&hit, s_eyes[observer], zero, zero, s_eyes[target], observer, ENTITYNUM_NONE, SIGHT_MASK);

        if (!hit)
        {
            s_visible[observer] |= targetBit;
            s_visible[target] |= observerBit;
        }
    }

    return (s_visible[observer] & targetBit) != 0;
}
} // namespace

void Scr_BotIsClientVisible(scr_entref_t entref)
{
    if (Scr_GetNumParam() != 1)
        Scr_Error("Usage: <bot> botIsClientVisible(<client>);");

    GetPlayerEntity(entref);
    if (entref.entnum >= MAX_CLIENTS)
        Scr_ObjectError("Not a client.");

    const gentity_s *target = Scr_GetEntity(0);
    const int targetNum = static_cast<int>(target - g_entities);
    if (!target->client || targetNum < 0 || targetNum >= MAX_CLIENTS)
        Scr_ParamError(0, "Not a client.");

    BeginFrame();
    Scr_AddInt(IsVisible(entref.entnum, targetNum));
}
} // namespace mp
} // namespace iw3
