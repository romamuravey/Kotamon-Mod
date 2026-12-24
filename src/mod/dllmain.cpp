#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <string>

#include "../common/logger.h"
#include "../common/config.h"
#include "game_bridge.h"
#include "overlay.h"

namespace {

HMODULE g_hModule = nullptr;
std::atomic<bool> g_unloadRequested{ false };
HANDLE g_mainThread = nullptr;

DWORD WINAPI ModMainThread(LPVOID) {
    std::wstring modDir = km::GetModuleDirectory(g_hModule);
    std::wstring logPath = modDir + L"\\kotamon_mod.log";
    std::wstring cfgPath = modDir + L"\\kotamon_mod.ini";

    km::Logger::Instance().Init(logPath);
    KM_LOG_INFO("============================================================");
    KM_LOG_INFO("KotamonMod.dll v1.0 (x64) injected into PID=%lu", GetCurrentProcessId());
    KM_LOG_INFO("Module dir: %s", km::WideToUtf8(modDir).c_str());

    // Wait briefly for GameAssembly.dll if injected early
    for (int i = 0; i < 50; ++i) {
        if (GetModuleHandleW(L"GameAssembly.dll") != nullptr) break;
        Sleep(100);
    }

    auto& bridge = km::GameBridge::Instance();
    bridge.SetConfigPath(cfgPath);

    km::ModConfig cfg;
    if (cfg.Load(cfgPath)) {
        KM_LOG_INFO("Loaded saved config from kotamon_mod.ini");
    } else {
        KM_LOG_INFO("No existing kotamon_mod.ini; created default config");
        cfg.Save(cfgPath);
    }
    bridge.UpdateConfig(cfg, false);

    if (!bridge.Init()) {
        KM_LOG_ERROR("GameBridge::Init failed! Aborting mod initialization.");
        km::Logger::Instance().Shutdown();
        FreeLibraryAndExitThread(g_hModule, 1);
        return 1;
    }

    if (!km::OverlayWindow::Instance().Start(g_hModule, &g_unloadRequested)) {
        KM_LOG_ERROR("OverlayWindow::Start failed!");
    }

    // Wait until unload is requested via overlay button or process exit
    while (!g_unloadRequested.load()) {
        Sleep(100);
    }

    KM_LOG_INFO("Unload requested -> shutting down overlay and restoring hooks...");
    km::OverlayWindow::Instance().Stop();
    bridge.Shutdown();
    KM_LOG_INFO("KotamonMod.dll unloaded safely. Goodbye!");
    km::Logger::Instance().Shutdown();

    FreeLibraryAndExitThread(g_hModule, 0);
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hModule = hModule;
        DisableThreadLibraryCalls(hModule);
        g_mainThread = CreateThread(nullptr, 0, &ModMainThread, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_unloadRequested.store(true);
    }
    return TRUE;
}
