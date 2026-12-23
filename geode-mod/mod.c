/* SPDX-License-Identifier: GPL-3.0-only
 * The network patch as a Geode 1.3.x mod for Geometry Dash 2.113 (binaryVersion 35).
 * Same translation code as the patcher (../src/net22.c), put in place in memory; the exe stays unchanged. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef THIS
#define MOD
#define RVA_new            0x2820a4
#define RVA_delete         0x2820a8
#define RVA_rand           0x28215c
#define RVA_filetime       0x282048
#define RVA_setUrl         0x282234
#define RVA_setRequestData 0x282230
#define RVA_gameManager    0x0c4a50
#define RVA_accountManager 0x107d50
#define RVA_responseString 0x025ea0
#define RVA_sendRequest    0x09f8e0
#include "../src/net22.c"

u8 *gameBase;
static void *requestHook = (void *)hookSetRequestData;

static struct site { DWORD rva; int kind; BYTE old[6], now[6]; } sites[] = {
    { 0x09f9f9, 0 }, { 0x107ea8, 0 }, { 0x1946e9, 0 },     /* call ds:[setRequestData] */
    { 0x09faf9, 1 }, { 0x107fa9, 1 }, { 0x1947e9, 1 },     /* call responseString */
    { 0x0af3a9, 2 },                                       /* call sendRequest */
};
#define SITES (sizeof sites / sizeof *sites)
static BOOL installed;

static BOOL readable(const BYTE *p) {
    MEMORY_BASIC_INFORMATION m;
    return VirtualQuery(p, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}
static BOOL write(BYTE *at, const BYTE *from, DWORD n) {
    DWORD old, i;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    for (i = 0; i < n; i++) at[i] = from[i];
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return TRUE;
}
/* 1 = installed, 0 = not the exe this was made for, or already patched: nothing changed */
static int install(void) {
    static void *const target[] = { &requestHook, (void *)hookResponse, (void *)hookScoreSend };
    DWORD i, j;
    gameBase = (u8 *)GetModuleHandleA(NULL);
    sendRequestPtr = gameBase + RVA_sendRequest;
    for (i = 0; i < SITES; i++) {
        struct site *s = &sites[i]; BYTE *at = gameBase + s->rva; BYTE want[6]; DWORD v, n = s->kind ? 5 : 6;
        if (!readable(at) || !readable(at + 5)) return 0;
        if (s->kind == 0) { want[0] = 0xff; want[1] = 0x15; v = (DWORD)(gameBase + RVA_setRequestData); CopyMemory(want + 2, &v, 4); }
        else { want[0] = 0xe8; v = (DWORD)(gameBase + (s->kind == 1 ? RVA_responseString : RVA_sendRequest)) - (DWORD)at - 5; CopyMemory(want + 1, &v, 4); }
        for (j = 0; j < n; j++) if (at[j] != want[j]) return 0;
        CopyMemory(s->old, want, 6); CopyMemory(s->now, want, 6);
        v = (DWORD)target[s->kind]; if (s->kind) v -= (DWORD)at + 5;
        CopyMemory(s->now + (s->kind ? 1 : 2), &v, 4);
    }
    for (i = 0; i < SITES; i++)
        if (!write(gameBase + sites[i].rva, sites[i].now, sites[i].kind ? 5 : 6)) {
            while (i--) write(gameBase + sites[i].rva, sites[i].old, sites[i].kind ? 5 : 6);
            return 0;
        }
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, void *reserved) {
    DWORD i, j;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        installed = install();
        OutputDebugStringA(installed ? "net-patch: installed\n" : "net-patch: this exe is not an unpatched 2.113, nothing changed\n");
    } else if (reason == DLL_PROCESS_DETACH && !reserved && installed) {    /* unloaded while the game runs */
        for (i = 0; i < SITES; i++) {
            BYTE *at = gameBase + sites[i].rva; DWORD n = sites[i].kind ? 5 : 6;
            for (j = 0; j < n && at[j] == sites[i].now[j]; j++) ;
            if (j == n) write(at, sites[i].old, n);
        }
    }
    return TRUE;
}
