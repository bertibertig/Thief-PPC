// Thief PPC: r:\prj\cam\src\init.cpp (CoreEngineCreateObjects,
// CoreEngineAppInit and the engine's config handling). Reconstructed so
// far: the config part of the startup and its shutdown, and the loop's
// part of CoreEngineAppInit/CoreEngineAppExit.

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "cfgtool.h"
#include "dispatch.h"
#include "gen_bind.h"
#include "init.h"
#include "loopmsg.h"
#include "pickgame.h"

int g_argc;
const char **g_argv;

// Dromed.exe 0x0041C9E0: cam.cfg is read with the high priority 6, so
// the files loaded after it (0xFFFFFFFE) still override it.
static uint app_read_cfg(char *var)
{
    return CONFIG_DFT_HI_PRI;
}

// Dromed.exe 0x0041CB00: the "game" variable picks the game ("dark");
// then prog.cfg and "<game>.cfg" (dark.cfg) from include_path.
static void pick_game(void)
{
    char game[80], cfg[128], path[256];
    int i;

    AppSelectGame(config_get_raw("game", game, sizeof(game)) ? game : NULL);
    config_load("prog.cfg");
    config_get_raw("game", cfg, sizeof(cfg));
    for (i = (int)strlen(cfg) - 1; i >= 0 && isspace((unsigned char)cfg[i]); --i)
        cfg[i] = 0;
    strcat(cfg, ".cfg");
    find_file_in_config_path(path, cfg, "include_path");
    config_load(path);
}

// Dromed.exe 0x0041CD30: cam.cfg keeps its own variables and gets the
// ones set while running (no file of origin); others only through the
// writable table.
static bool write_func(char *filename, char *var)
{
    char origin[2];

    if (config_write_to_same_file(filename, var))
        return TRUE;
    config_get_origin(var, origin, sizeof(origin));
    if (origin[0] == 0)
        return TRUE;
    return config_default_writable(filename, var);
}

// Dromed.exe 0x007B4AD0 (empty: every variable from another file gets
// config_default_writability, FALSE).
static config_write_spec ConfigWritableTable[] = {
    { NULL, FALSE },
};

// Dromed.exe 0x0041CD00 (atexit)
void AppShutdownConfig(void)
{
    config_set_writable_table(ConfigWritableTable);
    config_write_file("cam.cfg", write_func);
    config_shutdown();
}

// Dromed.exe 0x0041C5A0: cam.cfg, the game's config files, the
// "include_" files (user.cfg, install.cfg via "dark_include_..."), then
// the command line. DromEd also loads "editor_include_" files; the game
// does not (editor build only).
//
// Not reconstructed yet (Phase 2): the start checks (disk space,
// LoadDirectX, CD) unless skip_starting_checks, the FPU exception mask
// (fp_fault_*), and every aggregate member from GenericApplicationCreate
// on.
long CoreEngineCreateObjects(int argc, const char *argv[])
{
    g_argv = argv;
    g_argc = argc;
    config_init();
    config_read_file("cam.cfg", app_read_cfg);
    pick_game();
    process_config_includes("include_");
    config_parse_commandline(g_argc, g_argv, NULL);
    atexit(AppShutdownConfig);
    return 0;
}

// Dromed.exe 0x0041CBE0: kMsgAppInit to every client (forward), then the
// input binder's variables (the game's from dark_init_game).
// Not reconstructed yet: the game shell pointer, breakkey, heapcheck, the
// timer's init, the default screen mode (ScrnModeGetConfig/
// ScrnModeSetDefault) and DxWarnDlg.
long CoreEngineAppInit(void)
{
    DispatchInit();
    DispatchMsgAllClients(kMsgAppInit, NULL, kDispatchForward);
    g_pInputBinder->Init(NULL, NULL);
    InitIBVars();
    return 0;
}

// Dromed.exe 0x0041CCB0: kMsgAppTerm to every client (reverse). Not
// reconstructed yet: MovieOnExit and the binder's Term.
long CoreEngineAppExit(void)
{
    DispatchMsgAllClients(kMsgAppTerm, NULL, kDispatchReverse);
    DispatchShutdown();
    return 0;
}
