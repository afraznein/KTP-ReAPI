// Host-side test of reapi/src/mapname.h: rh_set_mapname is undone with the real
// name whichever forward set it.
// Build: g++ -std=c++14 -I reapi/src tests/mapname_test.cpp -o mapname_test

#include <cstdio>
#include <cstring>
#include <string>

#include "mapname.h"

decltype(g_szMapName) g_szMapName = "";
bool g_bMapNameOverridden = false;

// sv.name and the engine steps that touch it, in the order a map loads.
static char sv_name[64];

static void SpawnServer(const char *map) { strncpy(sv_name, map, sizeof(sv_name) - 1); sv_name[sizeof(sv_name) - 1] = '\0'; }
static void ActivateServer() { MapName_OnActivate(sv_name); }
static void InactivateClients() { if (const char *n = MapName_TakeRestore()) SpawnServer(n); }
static void SetMapname(const char *fake) { MapName_BeforeOverride(sv_name); SpawnServer(fake); }

static const char *TrueName() { return MapName_True(sv_name); }
static void ResetMapname() { if (const char *n = MapName_TakeRestore()) SpawnServer(n); }

// restart re-spawns whatever sv.name holds after SV_InactivateClients.
static void Restart() { InactivateClients(); std::string n = sv_name; SpawnServer(n.c_str()); ActivateServer(); }

static int g_failures = 0;

static void Expect(bool ok, const char *name)
{
	std::printf("%s %s (sv.name=%s true=%s)\n", ok ? "PASS" : "FAIL", name, sv_name, g_szMapName);
	if (!ok) g_failures++;
}

static void Reset()
{
	g_szMapName[0] = '\0';
	g_bMapNameOverridden = false;
	sv_name[0] = '\0';
}

int main()
{
	// Control: no override, the true name follows the map.
	Reset();
	SpawnServer("dod_avalanche"); ActivateServer();
	InactivateClients(); SpawnServer("dod_anzio"); ActivateServer();
	Expect(!strcmp(g_szMapName, "dod_anzio") && !strcmp(sv_name, "dod_anzio"), "no override: true name follows the map");

	// Override from plugin_init, after activation captured the name.
	Reset();
	SpawnServer("dod_avalanche"); ActivateServer();
	SetMapname("Custom Name");
	Expect(!strcmp(g_szMapName, "dod_avalanche"), "plugin_init override: MNT_TRUE is the real name");
	Restart();
	Expect(!strcmp(sv_name, "dod_avalanche"), "plugin_init override: restart reloads the real map");

	// Override from plugin_precache of a later map, before activation.
	Reset();
	SpawnServer("dod_avalanche"); ActivateServer();
	InactivateClients(); SpawnServer("dod_anzio");
	SetMapname("Custom Name");
	ActivateServer();
	Expect(!strcmp(g_szMapName, "dod_anzio"), "plugin_precache override: MNT_TRUE is the real name");
	Restart();
	Expect(!strcmp(sv_name, "dod_anzio"), "plugin_precache override: restart reloads the real map");

	// Override from plugin_precache on the very first map.
	Reset();
	SpawnServer("dod_flash");
	SetMapname("Custom Name");
	ActivateServer();
	Restart();
	Expect(!strcmp(sv_name, "dod_flash"), "first-map precache override: restart reloads the real map");

	// A second override keeps the first real name.
	Reset();
	SpawnServer("dod_avalanche"); ActivateServer();
	SetMapname("One"); SetMapname("Two");
	Restart();
	Expect(!strcmp(sv_name, "dod_avalanche"), "two overrides: restart reloads the real map");

	// A real name longer than 31 characters restores whole.
	Reset();
	const char *longName = "dod_a_map_name_well_past_thirty_one_chars";
	SpawnServer(longName); ActivateServer();
	SetMapname("Custom Name");
	Restart();
	Expect(!strcmp(sv_name, longName), "long real name restores whole");

	// After a restore the override is gone and the next activation captures again.
	Expect(!g_bMapNameOverridden, "restore clears the override");

	// plugin_precache of a later map, no override: the saved name is still the old map's.
	Reset();
	SpawnServer("dod_avalanche"); ActivateServer();
	InactivateClients(); SpawnServer("dod_anzio");
	Expect(!strcmp(TrueName(), "dod_anzio"), "plugin_precache, no override: MNT_TRUE is the loading map");
	ResetMapname();
	Expect(!strcmp(sv_name, "dod_anzio"), "plugin_precache, no override: reset leaves the loading map alone");

	// With an override both still give the real name back.
	SetMapname("Custom Name");
	Expect(!strcmp(TrueName(), "dod_anzio"), "plugin_precache override: MNT_TRUE is not the fake");
	ResetMapname();
	Expect(!strcmp(sv_name, "dod_anzio") && !g_bMapNameOverridden, "plugin_precache override: reset restores the real map");

	std::printf("%s: %d failure(s)\n", g_failures ? "FAILED" : "OK", g_failures);
	return g_failures ? 1 : 0;
}
