#include "pch.h"
#include "gsc_fields.h"

namespace iw4
{
namespace mp_tu6
{
const unsigned short CLIENT_FIELD_MASK = 0x6000;

void ClientScr_SetEntityFlags(gclient_s *pSelf, const client_fields_s *pField)
{
    gentity_s *ent = &g_entities[pSelf - level->clients];
    ent->flags = Scr_GetInt(0);
}

void ClientScr_GetEntityFlags(gclient_s *pSelf, const client_fields_s *field)
{
    const gentity_s *ent = &g_entities[pSelf - level->clients];
    Scr_AddInt(ent->flags);
}

typedef void (*ClientFieldFunc)(gclient_s *, const client_fields_s *);

const client_fields_s fields_extended[] = {
    // Built-in fields
    {"name", 0, F_CSTRING, (ClientFieldFunc)0x8221B208, (ClientFieldFunc)0x8221B1A0},
    {"sessionteam", 0, F_STRING, (ClientFieldFunc)0x8221A8C0, (ClientFieldFunc)0x8221A9E0},
    {"sessionstate", 0, F_STRING, (ClientFieldFunc)0x8221AA48, (ClientFieldFunc)0x8221AB50},
    {"maxhealth", 12840, F_INT, (ClientFieldFunc)0x8221ABB8, NULL},
    {"score", 12696, F_INT, (ClientFieldFunc)0x8221AC50, NULL},
    {"deaths", 12700, F_INT, NULL, NULL},
    {"statusicon", 0, F_STRING, (ClientFieldFunc)0x8221ADA8, (ClientFieldFunc)0x8221ADE0},
    {"headicon", 0, F_STRING, (ClientFieldFunc)0x8221AE40, (ClientFieldFunc)0x8221AEA0},
    {"headiconteam", 0, F_STRING, (ClientFieldFunc)0x8221AF30, (ClientFieldFunc)0x8221B050},
    {"kills", 12704, F_INT, NULL, NULL},
    {"assists", 12708, F_INT, NULL, NULL},
    {"hasradar", 13028, F_INT, NULL, NULL},
    {"isradarblocked", 13032, F_INT, NULL, NULL},
    {"radarmode", 0, F_STRING, (ClientFieldFunc)0x8221A7D0, (ClientFieldFunc)0x8221A888},
    {"forcespectatorclient", 12676, F_INT, (ClientFieldFunc)0x8221AC88, NULL},
    {"killcamentity", 12680, F_INT, (ClientFieldFunc)0x8221ACE8, NULL},
    {"killcamentitylookat", 12684, F_INT, (ClientFieldFunc)0x8221AD48, NULL},
    {"archivetime", 12692, F_FLOAT, (ClientFieldFunc)0x8221B0D0, (ClientFieldFunc)0x8221B118},
    {"psoffsettime", 13024, F_INT, (ClientFieldFunc)0x8221B160, (ClientFieldFunc)0x8221B198},
    {"pers", 12712, F_OBJECT, (ClientFieldFunc)0x8221B208, NULL},

    // Added fields
    {"clientflags", offsetof(gclient_s, flags), F_INT, NULL, NULL},
    {"entityflags", NULL, F_INT, ClientScr_SetEntityFlags, ClientScr_GetEntityFlags},

    {NULL, 0, F_INT, NULL, NULL}};

Detour GScr_AddFieldsForClient_Detour;

void GScr_AddFieldsForClient_Hook()
{
    for (int i = 0; fields_extended[i].name != nullptr; i++)
    {
        Scr_AddClassField(CLASS_NUM_ENTITY, fields_extended[i].name,
                          static_cast<unsigned short>(i) | CLIENT_FIELD_MASK);
    }
}

Detour Scr_SetClientField_Detour;

void Scr_SetClientField_Hook(gclient_s *client, unsigned int offset)
{
    const auto field = &fields_extended[offset];
    if (field->setter)
        field->setter(client, field);
    else
        Scr_SetGenericField(reinterpret_cast<unsigned char *>(client), field->type, field->ofs);
}

// Reading an array held in a built-in field makes the engine copy the whole array, nested arrays
// and all, and hand script the copy: `self.pers` cost a full copy of everything a player has in
// pers every time script read anything from it, and scripts read it constantly. The only such
// field is pers.
//
// codxe patches the read to hand script the array itself (see GSCFields()). Script must still
// never see a later change through a value it took earlier, so the copy is made here instead, and
// only when it is needed: when pers is reached for while something still holds the array from an
// earlier read. The holder keeps the old array, and the client gets the copy.

void DetachHeldPers(gclient_s *client, const client_fields_s *field)
{
    unsigned short *slot = reinterpret_cast<unsigned short *>(reinterpret_cast<unsigned char *>(client) + field->ofs);
    const unsigned int id = *slot;
    if (!id)
        return;
    const unsigned short held = scrVarObjects[id].u.o.refCount;
    if (!held)
        return;
    const unsigned int copy = Scr_AllocArray();
    CopyArray(id, copy);
    *slot = static_cast<unsigned short>(copy);
    RemoveRefToObject(id);
}

void Scr_GetClientField(gclient_s *client, unsigned int offset)
{
    const auto field = &fields_extended[offset];
    if (field->type == F_OBJECT)
        DetachHeldPers(client, field);
    if (field->getter)
        field->getter(client, field);
    else
        Scr_GetGenericField(reinterpret_cast<unsigned char *>(client), field->type, field->ofs);
}

// Retail TU MP has Scr_GetClientField and Scr_GetEntityField inlined, so we need to hook further up Scr_GetObjectField
// to handle client fields.
Detour Scr_GetObjectField_Detour;

void Scr_GetObjectField_Hook(ClassNum classnum, int entnum, int offset)
{
    // Mimic the client field conditions
    if (classnum == CLASS_NUM_ENTITY && (offset & CLIENT_FIELD_MASK) == CLIENT_FIELD_MASK)
    {
        const auto ent = &g_entities[entnum];
        if (!ent->client)
        {
            return;
        }

        Scr_GetClientField(ent->client, offset & ~CLIENT_FIELD_MASK);
        return;
    }
    else
    {
        // Call the original function for non-client fields
        Scr_GetObjectField_Detour.GetOriginal<decltype(Scr_GetObjectField)>()(classnum, entnum, offset);
    }
}

GSCFields::GSCFields()
{
    GScr_AddFieldsForClient_Detour = Detour(GScr_AddFieldsForClient, GScr_AddFieldsForClient_Hook);
    GScr_AddFieldsForClient_Detour.Install();

    Scr_SetClientField_Detour = Detour(Scr_SetClientField, Scr_SetClientField_Hook);
    Scr_SetClientField_Detour.Install();

    Scr_GetObjectField_Detour = Detour(Scr_GetObjectField, Scr_GetObjectField_Hook);
    Scr_GetObjectField_Detour.Install();

    // In the engine's read of a built-in field (0x822AA428), the branch that skips the copy when
    // nothing else holds the array becomes unconditional; DetachHeldPers makes the copy instead.
    // .text:822AA528                 lhz       r11, 4(r11)
    // .text:822AA52C                 cmplwi    cr6, r11, 0
    // .text:822AA530                 beq       cr6, loc_822AA564
    ppc::Branch(0x822AA530, 0x822AA564);
}
} // namespace mp_tu6
} // namespace iw4
