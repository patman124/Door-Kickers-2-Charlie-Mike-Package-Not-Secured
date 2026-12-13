// Charlie Mike - Package Not Secured: Door Kickers 2 mod, Modloader (dk2ml) plugin version.
// Removes the "all enemies dead = win" shortcut for Hostage Rescue, Stop Execution, Abduction and VIP missions.
//
// The game decides win/lose in Scenario_Server::Evaluate, which returns the mission state. Its only caller ignores
// every output when the state is STATE_INITIAL ("mission continues"). A safe post-hook turns a win back into
// STATE_INITIAL while the objective isn't done, so the game's code is never patched.
//
// Other plugins can ask whether the objective is met through the dk2ml interface "patman124.CharlieMike.Objective"
// (see CharlieMike_Objective below). No Man Left Behind uses it, so the two mods agree in either load order.
#include <windows.h>
#include <stdint.h>

#include "dk2ml/dk2ml.h"

DK2ML_PLUGIN_MANIFEST(1, "Charlie Mike - Package Not Secured", "1.2.0", "patman124",
                      "https://github.com/patman124/Door-Kickers-2-Charlie-Mike-Package-Not-Secured", 114);

static const DK2ML_API *g_api;

static void   *g_evaluate;    // Scenario_Server::Evaluate
static BYTE  **g_gameServer;  // &g_pGameServer
static BYTE   *g_counts;      // s_counts: HumanCounts[], filled by Evaluate before it decides
static int32_t g_offMap, g_offScenario, g_offType, g_offAlive, g_offEvaced;
static uint32_t g_countsSize;
static int64_t g_win, g_ongoing;

// One row per mission type we change: its sScenario::eType value and the s_counts row of the people to extract.
// The row numbers have no name in the PDB (the game picks the row in code), so they are the only fixed numbers here:
// 3 = hostages, 6 = the abduction HVT, 2 = the VIP. Evaluate compares exactly these rows' alive/evaced counts
// (Stop Execution hostages use row 3 too; its stock win also needs every enemy dead, which stays).
static struct {
    const char *typeName;
    int row;
    const char *text;   // objective text matching the new rules
    int64_t type;
} g_missions[] = {
    {"TYPE_HOSTAGE_RESCUE", 3,
     "Escort every surviving hostage to the Rescue Zone\nEliminate all terrorists (optional)", 0},
    {"TYPE_STOP_EXECUTION", 3,
     "Escort every surviving hostage to the Rescue Zone\nStop the executioners and eliminate all terrorists", 0},
    {"TYPE_ABDUCTION", 6,
     "Capture the enemy HVT alive and bring them to the Rescue Zone\nEliminate all terrorists (optional)", 0},
    {"TYPE_ESCORT_VIP", 2, "Escort the VIP to the Rescue Zone\nEliminate all terrorists (optional)", 0},
    {"TYPE_EXTRACT_VIP", 2, "Find the VIP and bring them to the Rescue Zone\nEliminate all terrorists (optional)", 0},
};
#define NUM_MISSIONS (sizeof g_missions / sizeof *g_missions)

// 1 if the current mission's objective is met (or it isn't a mission type we change), 0 if the package isn't secured.
// Reads the counts Scenario_Server::Evaluate just filled, so call it from (or right after) that function.
static int ObjectiveMet(void) {
    BYTE *server = *g_gameServer;
    if (!server) return 1;
    BYTE *map = *(BYTE **)(server + g_offMap);
    if (!map) return 1;
    int32_t type = *(int32_t *)(map + g_offScenario + g_offType);
    for (size_t i = 0; i < NUM_MISSIONS; i++) {
        if (type != g_missions[i].type) continue;
        BYTE *row = g_counts + (size_t)g_missions[i].row * g_countsSize;
        return *(int *)(row + g_offAlive) == *(int *)(row + g_offEvaced);
    }
    return 1;
}

// Published interface: lets another plugin ask whether Charlie Mike would let a win through right now, whatever order
// the plugins' hooks run in.
typedef struct CharlieMike_Objective {
    uint32_t structSize;
    int (*ObjectiveMet)(void);   // see ObjectiveMet above
} CharlieMike_Objective;
static const CharlieMike_Objective g_objectiveInterface = { sizeof(CharlieMike_Objective), ObjectiveMet };

static void EvaluatePost(DK2ML_Regs *regs, void *user) {
    (void)user;
    if ((int32_t)regs->rax != (int32_t)g_win) return;
    if (!ObjectiveMet()) DK2ML_SetResult(regs, (uint64_t)g_ongoing);   // package not secured: Charlie Mike
}

// Point the four objective texts at wording that matches the new rules. The table entries are the game's own
// (sScenario::szScenarioTypeConditions, indexed by mission type), so this needs no localization files. The Workshop
// mod's localization shows a "Modloader required" warning for these keys, which this replaces when the plugin runs.
static void SetObjectiveTexts(void) {
    const char **table = (const char **)g_api->ResolveSymbol("sScenario::szScenarioTypeConditions");
    if (!table) { g_api->Log("objective text table not found - text unchanged"); return; }
    int done = 0;
    for (size_t i = 0; i < NUM_MISSIONS; i++) {
        const char **slot = &table[g_missions[i].type];
        DWORD old;
        if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old)) continue;
        *slot = g_missions[i].text;
        VirtualProtect(slot, sizeof *slot, old, &old);
        done++;
    }
    g_api->Log("%d/%d objective texts set", done, (int)NUM_MISSIONS);
}

static int Fail(const char *what) {
    g_api->Log("not found: %s - Charlie Mike is off, stock rules apply", what);
    return 1;
}

DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *api, const DK2ML_PluginInfo *info) {
    (void)info;
    g_api = api;

    if (!(g_evaluate = api->ResolveSymbol("Scenario_Server::Evaluate"))) return Fail("Scenario_Server::Evaluate");
    if (!(g_gameServer = (BYTE **)api->ResolveSymbol("g_pGameServer"))) return Fail("g_pGameServer");
    if (!(g_counts = (BYTE *)api->ResolveSymbol("s_counts"))) return Fail("s_counts");

    if ((g_offMap = api->GetFieldOffset("GameCommon", "m_pMap")) < 0) return Fail("GameCommon::m_pMap");
    if ((g_offScenario = api->GetFieldOffset("Map", "m_scenario")) < 0) return Fail("Map::m_scenario");
    if ((g_offType = api->GetFieldOffset("sScenario", "type")) < 0) return Fail("sScenario::type");
    if ((g_offAlive = api->GetFieldOffset("HumanCounts", "alive")) < 0) return Fail("HumanCounts::alive");
    if ((g_offEvaced = api->GetFieldOffset("HumanCounts", "evaced")) < 0) return Fail("HumanCounts::evaced");
    if (!(g_countsSize = api->GetTypeSize("HumanCounts"))) return Fail("HumanCounts");

    if (api->GetEnumValue("sScenario::eState", "STATE_COMPLETED_WIN", &g_win) != DK2ML_OK)
        return Fail("sScenario::eState::STATE_COMPLETED_WIN");
    if (api->GetEnumValue("sScenario::eState", "STATE_INITIAL", &g_ongoing) != DK2ML_OK)
        return Fail("sScenario::eState::STATE_INITIAL");
    for (size_t i = 0; i < NUM_MISSIONS; i++)
        if (api->GetEnumValue("sScenario::eType", g_missions[i].typeName, &g_missions[i].type) != DK2ML_OK)
            return Fail(g_missions[i].typeName);

    if (api->CreateSafeHook(g_evaluate, NULL, EvaluatePost, NULL) != DK2ML_OK) return Fail("hook on Evaluate");
    if (api->EnableHook(g_evaluate) != DK2ML_OK) return Fail("hook on Evaluate (enable)");

    SetObjectiveTexts();
    if (api->PublishInterface("patman124.CharlieMike.Objective", 1, &g_objectiveInterface) != DK2ML_OK)
        api->Log("could not publish the objective interface (other mods can't ask Charlie Mike)");
    api->Log("OK: Hostage Rescue, Stop Execution, Abduction and VIP missions now require the objective");
    return 0;
}
