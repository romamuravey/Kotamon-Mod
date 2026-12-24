#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <string>

static DWORD FindProcessByName(const wchar_t* procName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, procName) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

static bool IsModuleLoaded(DWORD pid, const wchar_t* modName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;

    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    bool found = false;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, modName) == 0) {
                found = true;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

static std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH * 2]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    std::wstring s(buf, n);
    size_t pos = s.find_last_of(L"\\/");
    if (pos != std::wstring::npos) s.resize(pos);
    return s;
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    wprintf(L"=== Kotamon Autonomous Mod Launcher (x64) ===\n");

    std::wstring dir = GetExeDir();
    std::wstring dllPath = dir + L"\\KotamonMod.dll";
    if (argc >= 2 && argv[1] && argv[1][0]) {
        dllPath = argv[1];
    }

    if (GetFileAttributesW(dllPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wprintf(L"[ERROR] KotamonMod.dll not found at: %s\n", dllPath.c_str());
        return 1;
    }

    DWORD pid = FindProcessByName(L"Kotamon.exe");
    if (!pid) {
        wprintf(L"[INFO] Kotamon.exe is not running yet. Please launch the game first, then run KotamonLauncher.exe.\n");
        return 2;
    }
    wprintf(L"[INFO] Found Kotamon.exe (PID=%lu)\n", pid);

    if (IsModuleLoaded(pid, L"KotamonMod.dll")) {
        wprintf(L"[INFO] KotamonMod.dll is already loaded in Kotamon.exe! Press F6 or Insert in-game.\n");
        return 0;
    }

    if (!IsModuleLoaded(pid, L"GameAssembly.dll")) {
        wprintf(L"[WARN] GameAssembly.dll not loaded yet; waiting 2s...\n");
        Sleep(2000);
    }

    HANDLE hProc = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
        PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, pid);
    if (!hProc) {
        wprintf(L"[ERROR] OpenProcess failed (err=%lu). Try running as administrator if needed.\n", GetLastError());
        return 3;
    }

    size_t bytes = (dllPath.size() + 1) * sizeof(wchar_t);
    LPVOID remoteMem = VirtualAllocEx(hProc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remoteMem) {
        wprintf(L"[ERROR] VirtualAllocEx failed (err=%lu)\n", GetLastError());
        CloseHandle(hProc);
        return 4;
    }

    if (!WriteProcessMemory(hProc, remoteMem, dllPath.c_str(), bytes, nullptr)) {
        wprintf(L"[ERROR] WriteProcessMemory failed (err=%lu)\n", GetLastError());
        VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return 5;
    }

    HMODULE hK32 = GetModuleHandleW(L"kernel32.dll");
    LPTHREAD_START_ROUTINE pLoadLibraryW = (LPTHREAD_START_ROUTINE)GetProcAddress(hK32, "LoadLibraryW");
    HANDLE hThread = CreateRemoteThread(hProc, nullptr, 0, pLoadLibraryW, remoteMem, 0, nullptr);
    if (!hThread) {
        wprintf(L"[ERROR] CreateRemoteThread failed (err=%lu)\n", GetLastError());
        VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return 6;
    }

    WaitForSingleObject(hThread, 10000);
    DWORD exitCode = 0;
    GetExitCodeThread(hThread, &exitCode);
    CloseHandle(hThread);
    VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
    CloseHandle(hProc);

    if (exitCode == 0 && !IsModuleLoaded(pid, L"KotamonMod.dll")) {
        wprintf(L"[ERROR] LoadLibraryW returned NULL in target process. Check antivirus or DLL dependencies.\n");
        return 7;
    }

    wprintf(L"[OK] KotamonMod.dll injected successfully!\n");
    wprintf(L"[OK] Press F6 or Insert in-game to open/close the overlay.\n");
    wprintf(L"[OK] Log file: %s\\kotamon_mod.log\n", dir.c_str());
    return 0;
}
