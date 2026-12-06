// Charlie Mike - Package Not Secured: Door Kickers 2 mod. Proxy dbghelp.dll that patches Scenario_Server::Evaluate in memory.
// Removes the "all enemies dead = win" shortcut for Hostage Rescue, Abduction and VIP missions.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *logf;
static void logmsg(const char *fmt, ...) {
    if (!logf) return;
    va_list ap; va_start(ap, fmt); vfprintf(logf, fmt, ap); va_end(ap);
    fputc('\n', logf); fflush(logf);
}

// pattern: -1 = wildcard
static BYTE *find_unique(BYTE *start, size_t len, const int *pat, size_t plen, int *count) {
    BYTE *hit = NULL; *count = 0;
    for (size_t i = 0; i + plen <= len; i++) {
        size_t j = 0;
        while (j < plen && (pat[j] < 0 || start[i + j] == (BYTE)pat[j])) j++;
        if (j == plen) { (*count)++; hit = start + i; }
    }
    return *count == 1 ? hit : NULL;
}

// find "xor r10d,r10d; jmp rel32" (the 'mission continues' path) closest before addr
static BYTE *find_ongoing(BYTE *addr) {
    for (BYTE *p = addr; p > addr - 0x800; p--)
        if (p[0] == 0x45 && p[1] == 0x33 && p[2] == 0xD2 && p[3] == 0xE9) return p;
    return NULL;
}

static int write_bytes(BYTE *dst, const BYTE *src, size_t n) {
    DWORD old;
    if (!VirtualProtect(dst, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(dst, src, n);
    VirtualProtect(dst, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), dst, n);
    return 1;
}

// Objective text. The game reads it from a table of localization keys (one per mission type) and
// shows a table entry as literal text when it isn't an "@key". Pointing the four entries at our own
// text makes the DLL self-contained, and also bypasses the companion Workshop mod's
// "DLL NOT LOADED" warning (which overrides the stock "@scenario_conditions_*" keys).
static const char *const obj_keys[4] = {
    "@scenario_conditions_hostage", "@scenario_conditions_abduction",
    "@scenario_conditions_vip_escort", "@scenario_conditions_vip_extract"};
static const char *const obj_text[4] = {
    "Escort every surviving hostage to the Rescue Zone\nEliminate all terrorists (optional)",
    "Capture the enemy HVT alive and bring them to the Rescue Zone\nEliminate all terrorists (optional)",
    "Escort the VIP to the Rescue Zone\nEliminate all terrorists (optional)",
    "Find the VIP and bring them to the Rescue Zone\nEliminate all terrorists (optional)"};

static void set_objective_texts(BYTE *base, IMAGE_NT_HEADERS *nt) {
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    BYTE *rd = NULL; size_t rlen = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (!memcmp(sec[i].Name, ".rdata", 6)) { rd = base + sec[i].VirtualAddress; rlen = sec[i].Misc.VirtualSize; }
    if (!rd) { logmsg("text: .rdata not found - stock objective text kept"); return; }
    int done = 0;
    for (int t = 0; t < 4; t++) {
        // 1) find the key string itself ("\0@scenario_conditions_x\0")
        int pat[64]; size_t n = strlen(obj_keys[t]), c;
        pat[0] = 0; for (size_t j = 0; j < n; j++) pat[j + 1] = (BYTE)obj_keys[t][j]; pat[n + 1] = 0;
        int cnt; BYTE *k = find_unique(rd, rlen, pat, n + 2, &cnt);
        if (!k) { logmsg("text: key %s found %d times - skipped", obj_keys[t], cnt); continue; }
        // 2) find the single table slot pointing at it (pointers are already relocated)
        ULONG_PTR want = (ULONG_PTR)(k + 1); BYTE *slot = NULL; c = 0;
        for (BYTE *p = rd; p + 8 <= rd + rlen; p += 8)
            if (*(ULONG_PTR *)p == want) { slot = p; c++; }
        if (c != 1) { logmsg("text: table slot for %s found %d times - skipped", obj_keys[t], (int)c); continue; }
        ULONG_PTR txt = (ULONG_PTR)obj_text[t];
        if (write_bytes(slot, (const BYTE *)&txt, sizeof txt)) done++;
    }
    logmsg("text: %d/4 objective texts set to Charlie Mike wording", done);
}

static void apply_patches(void) {
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    BYTE *text = NULL; size_t tlen = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (!memcmp(sec[i].Name, ".text", 5)) { text = base + sec[i].VirtualAddress; tlen = sec[i].Misc.VirtualSize; }
    if (!text) { logmsg("ERROR: .text not found"); return; }

    // Locate all three sites first; patch nothing unless all are found.
    static const int hostage[] = {0x8B,0x05,-1,-1,-1,-1, 0x85,0xC0, 0x75,0x09, 0x48,0x8B,0x05,-1,-1,-1,-1, 0xEB,-1, 0x3B,0x05,-1,-1,-1,-1, 0x75,-1};
    static const int abduct[]  = {0x8B,0x05,-1,-1,-1,-1, 0x41,0x83,0xFA,0x01, 0x0F,0x44,0x05,-1,-1,-1,-1, 0x39,0x05,-1,-1,-1,-1, 0x0F,0x85};
    static const int vip[]     = {0x39,0x15,-1,-1,-1,-1, 0x0F,0x85,-1,-1,-1,-1, 0x48,0x8B,0x05,-1,-1,-1,-1, 0x41,0xBA,0x01,0x00,0x00,0x00};
    int c1, c2, c3;
    BYTE *h = find_unique(text, tlen, hostage, sizeof hostage / sizeof *hostage, &c1);
    BYTE *a = find_unique(text, tlen, abduct,  sizeof abduct  / sizeof *abduct,  &c2);
    BYTE *v = find_unique(text, tlen, vip,     sizeof vip     / sizeof *vip,     &c3);
    logmsg("matches: hostage=%d abduction=%d vip=%d", c1, c2, c3);
    if (!h || !a || !v) { logmsg("ERROR: game code changed (update?) - no patches applied, vanilla rules active"); return; }

    BYTE *ongoing = find_ongoing(h);
    if (!ongoing) { logmsg("ERROR: 'mission continues' path not found - no patches applied"); return; }

    // 1) Hostage: jne <enemies-dead-win> -> jne <ongoing>
    BYTE *hj = h + 25; long r8 = (long)(ongoing - (hj + 2));
    // 3) VIP: jne rel32 -> ongoing
    BYTE *vj = v + 6;  long r32 = (long)(ongoing - (vj + 6));
    if (r8 < -128 || r8 > 127) { logmsg("ERROR: hostage jump out of range - no patches applied"); return; }

    BYTE hp[2] = {0x75, (BYTE)(signed char)r8};
    BYTE np[7] = {0x0F,0x1F,0x80,0x00,0x00,0x00,0x00};   // 7-byte NOP over cmove
    BYTE vp[6] = {0x0F,0x85}; memcpy(vp + 2, &r32, 4);

    int ok = write_bytes(hj, hp, 2) && write_bytes(a + 10, np, 7) && write_bytes(vj, vp, 6);
    logmsg(ok ? "OK: Hostage Rescue, Abduction and VIP missions now require the objective"
              : "ERROR: VirtualProtect failed");
    if (ok) set_objective_texts(base, nt);
}

// ---- dbghelp proxy ----
typedef BOOL (WINAPI *MDWD)(HANDLE, DWORD, HANDLE, int, void *, void *, void *);
__declspec(dllexport) BOOL WINAPI MiniDumpWriteDump(HANDLE p, DWORD pid, HANDLE f, int t, void *e, void *u, void *c) {
    char path[MAX_PATH];
    GetSystemDirectoryA(path, MAX_PATH); strcat(path, "\\dbghelp.dll");
    HMODULE real = LoadLibraryA(path);
    MDWD fn = real ? (MDWD)GetProcAddress(real, "MiniDumpWriteDump") : NULL;
    return fn ? fn(p, pid, f, t, e, u, c) : FALSE;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID r) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        char path[MAX_PATH]; GetModuleFileNameA(inst, path, MAX_PATH);
        char *s = strrchr(path, '\\'); if (s) strcpy(s + 1, "charlie_mike_log.txt");
        logf = fopen(path, "w");
        logmsg("Charlie Mike - Package Not Secured loaded");
        apply_patches();
    }
    return TRUE;
}
