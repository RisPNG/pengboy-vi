#include "menu.hpp"

#include <bit>

namespace {
using namespace victory;
HMODULE module;
Runtime game;
Menu* active = nullptr;
int startsRemaining = 0;

void keyboard(DWORD vk, WORD, BYTE, BOOL, BOOL alt, BOOL previous, BOOL up) {
    if (active && vk < 256) active->key(vk, up != FALSE, previous != FALSE, alt != FALSE);
}

void unload() {
    if (active) active->unload();
    active = nullptr;
    if (game.suppressVignette) game.suppressVignette(false);
    game.moneyLimits.sync(false, 0);
    game.releaseAssists(true);
    game.updateDonors(true);
    for (int who = 0; who < Leads; ++who) {
        game.restoreFeatures(who, true);
        game.restoreTone(who);
    }
}

void service() {
    for (;;) {
        if (active) game.runJob();
        scriptWait(0);
    }
}

void cannonLoader() {
    for (;;) {
        if (active) {
            for (auto& shot : game.cannons) {
                if (!startsRemaining) break;
                if (shot.started >= shot.count) continue;
                --startsRemaining;
                shot.loadVehicle();
            }
        }
        scriptWait(0);
    }
}

void run() {
    wchar_t file[MAX_PATH * 2]{};
    const auto length = GetModuleFileNameW(module, file, static_cast<DWORD>(std::size(file)));
    if (!length || length == std::size(file)) {
        logLine("[PengBoy] Could not resolve the plugin location.");
        return;
    }
    const auto mods = std::filesystem::path(file).parent_path();
    game.path = mods / "PengBoy" / "profile.ini";
    game.profile = Profile::read(game.path);
    if (const auto renderer = GetModuleHandleW(L"hustler_game.dll"))
        game.suppressVignette = std::bit_cast<decltype(game.suppressVignette)>(GetProcAddress(renderer, "hustler_suppress_vignette_v1"));
    static Menu menu(game, module);
    active = &menu;
    logLine("[PengBoy] " PENG_BOY_VERSION " / F2 menu, F3 vehicle, F4 police / story mode");
    int loaders = 0;
    for (;;) {
        game.tick(GetTickCount64());
        startsRemaining = 2;
        int needed = 0;
        for (const auto& shot : game.cannons) needed += shot.count - shot.finished;
        while (loaders < needed) {
            scriptRegisterAdditionalThread(module, cannonLoader);
            ++loaders;
        }
        menu.frame();
        scriptWait(0);
    }
}
}

BOOL APIENTRY DllMain(HMODULE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        module = self;
        scriptRegister(self, run);
        scriptRegisterAdditionalThread(self, service);
        keyboardHandlerRegister(keyboard);
        unloadHandlerRegister(self, unload);
    } else if (reason == DLL_PROCESS_DETACH) {
        active = nullptr;
        keyboardHandlerUnregister(keyboard);
        scriptUnregister(self);
    }
    return TRUE;
}
