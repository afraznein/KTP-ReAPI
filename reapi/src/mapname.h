#pragma once

#include <cstring>

// The real map name, kept apart from sv.name so rh_set_mapname can be undone.
// Sized like sv.name, so a long real name restores whole.
extern char g_szMapName[64];
extern bool g_bMapNameOverridden;

inline void MapName_Save(const char *name)
{
	strncpy(g_szMapName, name, sizeof(g_szMapName) - 1);
	g_szMapName[sizeof(g_szMapName) - 1] = '\0';
}

// rh_set_mapname, before sv.name is overwritten. A call from plugin_precache
// comes before activation has captured this map's name, so take it here.
inline void MapName_BeforeOverride(const char *current)
{
	if (!g_bMapNameOverridden && current && current[0])
		MapName_Save(current);

	g_bMapNameOverridden = true;
}

// SV_ActivateServer. While an override is in place sv.name holds the fake.
inline void MapName_OnActivate(const char *name)
{
	if (!g_bMapNameOverridden && name && name[0])
		MapName_Save(name);
}

// rh_get_mapname(MNT_TRUE). Without an override sv.name is the real name, and in
// plugin_precache the saved one is still the previous map's.
inline const char *MapName_True(const char *current)
{
	return (g_bMapNameOverridden || !current) ? g_szMapName : current;
}

// SV_InactivateClients and rh_reset_mapname: the name to put back into sv.name, or nullptr.
inline const char *MapName_TakeRestore()
{
	if (!g_bMapNameOverridden || !g_szMapName[0])
		return nullptr;

	g_bMapNameOverridden = false;
	return g_szMapName;
}
