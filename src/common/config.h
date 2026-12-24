#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <string>
#include <algorithm>
#include <cstdio>

namespace km {

enum SmartTrashStrategy : int {
    SMART_RANDOM_UNDER_THRESHOLD = 0,
    SMART_LOWEST_COUNT_FIRST = 1,
};

struct ModConfig {
    // 1. Garbage collection speed multiplier (1.0 .. 10.0, NEVER 0)
    float gatherSpeedMult = 1.0f;

    // 2. Guaranteed minimum 1 per pile
    bool guaranteeFigure = false;
    bool guaranteeCosplay = false;
    bool guaranteeCardBox = false;

    // 3. Safe "infinite" trash bag capacity
    bool infiniteBag = false;
    int bagSafeLimit = 99999;

    // 4. Shredder (TrashCan) magnet pickup radius multiplier (1.0 .. 10.0)
    float shredderRadiusMult = 1.0f;

    // 5. Player pickup radius multiplier (1.0 .. 10.0)
    float playerRadiusMult = 1.0f;

    // 6. Drink beer directly from vending machine on interact
    bool drinkBeerDirectlyFromVending = false;

    // 7. Smart trash spawner (< threshold each type) & specific trash pin
    bool smartTrashEnabled = false;
    int smartTrashThreshold = 1000;
    int smartTrashStrategy = SMART_RANDOM_UNDER_THRESHOLD;
    bool pinTrashEnabled = false;
    int32_t pinnedTrashId = 0;

    // 8. Infinite stamina (keeps Energy at 100% max)
    bool infiniteStamina = false;

    // 10. Smart card drop (only drop cards that don't have Foil yet) & Auto-upgrade cards (3x -> next tier -> Foil)
    bool smartCardDrop = false;
    bool autoUpgradeCards = false;

    // 11. World item spawner
    int32_t spawnItemType = 0; // 0 = CardBox (Nyanchi Crunchy)
    int32_t spawnItemCount = 20;

    // Overlay window position
    int overlayX = 24;
    int overlayY = 24;

    void Clamp() {
        gatherSpeedMult = std::clamp(gatherSpeedMult, 1.0f, 10.0f);
        bagSafeLimit = std::clamp(bagSafeLimit, 100, 999999);
        shredderRadiusMult = std::clamp(shredderRadiusMult, 1.0f, 10.0f);
        playerRadiusMult = std::clamp(playerRadiusMult, 1.0f, 10.0f);
        smartTrashThreshold = std::clamp(smartTrashThreshold, 10, 100000);
        if (smartTrashStrategy != SMART_RANDOM_UNDER_THRESHOLD &&
            smartTrashStrategy != SMART_LOWEST_COUNT_FIRST) {
            smartTrashStrategy = SMART_RANDOM_UNDER_THRESHOLD;
        }
        spawnItemType = std::clamp(spawnItemType, 0, 5);
        spawnItemCount = std::clamp(spawnItemCount, 1, 50);
    }

    void ResetDefaults() {
        int x = overlayX;
        int y = overlayY;
        *this = ModConfig{};
        overlayX = x;
        overlayY = y;
    }

    static float ReadFloat(const wchar_t* sec, const wchar_t* key, float def, const std::wstring& path) {
        wchar_t buf[64]{};
        swprintf_s(buf, L"%.3f", def);
        wchar_t out[64]{};
        GetPrivateProfileStringW(sec, key, buf, out, 64, path.c_str());
        return (float)_wtof(out);
    }

    static int32_t ReadInt32(const wchar_t* sec, const wchar_t* key, int32_t def, const std::wstring& path) {
        wchar_t buf[64]{};
        swprintf_s(buf, L"%d", def);
        wchar_t out[64]{};
        GetPrivateProfileStringW(sec, key, buf, out, 64, path.c_str());
        return (int32_t)_wtoi(out);
    }

    static void WriteFloat(const wchar_t* sec, const wchar_t* key, float val, const std::wstring& path) {
        wchar_t buf[64]{};
        swprintf_s(buf, L"%.3f", val);
        WritePrivateProfileStringW(sec, key, buf, path.c_str());
    }

    static void WriteInt(const wchar_t* sec, const wchar_t* key, int val, const std::wstring& path) {
        wchar_t buf[64]{};
        swprintf_s(buf, L"%d", val);
        WritePrivateProfileStringW(sec, key, buf, path.c_str());
    }

    bool Load(const std::wstring& path) {
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            return false;
        }
        const wchar_t* S = L"Settings";
        gatherSpeedMult = ReadFloat(S, L"GatherSpeedMult", 1.0f, path);
        guaranteeFigure = GetPrivateProfileIntW(S, L"GuaranteeFigure", 0, path.c_str()) != 0;
        guaranteeCosplay = GetPrivateProfileIntW(S, L"GuaranteeCosplay", 0, path.c_str()) != 0;
        guaranteeCardBox = GetPrivateProfileIntW(S, L"GuaranteeCardBox", 0, path.c_str()) != 0;
        infiniteBag = GetPrivateProfileIntW(S, L"InfiniteBag", 0, path.c_str()) != 0;
        bagSafeLimit = GetPrivateProfileIntW(S, L"BagSafeLimit", 99999, path.c_str());
        shredderRadiusMult = ReadFloat(S, L"ShredderRadiusMult", 1.0f, path);
        playerRadiusMult = ReadFloat(S, L"PlayerRadiusMult", 1.0f, path);
        drinkBeerDirectlyFromVending = GetPrivateProfileIntW(S, L"DrinkBeerDirectlyFromVending", 0, path.c_str()) != 0;
        smartTrashEnabled = GetPrivateProfileIntW(S, L"SmartTrashEnabled", 0, path.c_str()) != 0;
        smartTrashThreshold = GetPrivateProfileIntW(S, L"SmartTrashThreshold", 1000, path.c_str());
        smartTrashStrategy = GetPrivateProfileIntW(S, L"SmartTrashStrategy", 0, path.c_str());
        pinTrashEnabled = GetPrivateProfileIntW(S, L"PinTrashEnabled", 0, path.c_str()) != 0;
        pinnedTrashId = ReadInt32(S, L"PinnedTrashId", 0, path);
        infiniteStamina = GetPrivateProfileIntW(S, L"InfiniteStamina", 0, path.c_str()) != 0;
        smartCardDrop = GetPrivateProfileIntW(S, L"SmartCardDrop", 0, path.c_str()) != 0;
        autoUpgradeCards = GetPrivateProfileIntW(S, L"AutoUpgradeCards", 0, path.c_str()) != 0;
        spawnItemType = ReadInt32(S, L"SpawnItemType", 0, path);
        spawnItemCount = ReadInt32(S, L"SpawnItemCount", 20, path);
        overlayX = GetPrivateProfileIntW(L"Overlay", L"PosX", 24, path.c_str());
        overlayY = GetPrivateProfileIntW(L"Overlay", L"PosY", 24, path.c_str());
        Clamp();
        return true;
    }

    void Save(const std::wstring& path) const {
        ModConfig copy = *this;
        copy.Clamp();
        const wchar_t* S = L"Settings";
        WriteFloat(S, L"GatherSpeedMult", copy.gatherSpeedMult, path);
        WriteInt(S, L"GuaranteeFigure", copy.guaranteeFigure ? 1 : 0, path);
        WriteInt(S, L"GuaranteeCosplay", copy.guaranteeCosplay ? 1 : 0, path);
        WriteInt(S, L"GuaranteeCardBox", copy.guaranteeCardBox ? 1 : 0, path);
        WriteInt(S, L"InfiniteBag", copy.infiniteBag ? 1 : 0, path);
        WriteInt(S, L"BagSafeLimit", copy.bagSafeLimit, path);
        WriteFloat(S, L"ShredderRadiusMult", copy.shredderRadiusMult, path);
        WriteFloat(S, L"PlayerRadiusMult", copy.playerRadiusMult, path);
        WriteInt(S, L"DrinkBeerDirectlyFromVending", copy.drinkBeerDirectlyFromVending ? 1 : 0, path);
        WriteInt(S, L"SmartTrashEnabled", copy.smartTrashEnabled ? 1 : 0, path);
        WriteInt(S, L"SmartTrashThreshold", copy.smartTrashThreshold, path);
        WriteInt(S, L"SmartTrashStrategy", copy.smartTrashStrategy, path);
        WriteInt(S, L"PinTrashEnabled", copy.pinTrashEnabled ? 1 : 0, path);
        WriteInt(S, L"PinnedTrashId", copy.pinnedTrashId, path);
        WriteInt(S, L"InfiniteStamina", copy.infiniteStamina ? 1 : 0, path);
        WriteInt(S, L"SmartCardDrop", copy.smartCardDrop ? 1 : 0, path);
        WriteInt(S, L"AutoUpgradeCards", copy.autoUpgradeCards ? 1 : 0, path);
        WriteInt(S, L"SpawnItemType", copy.spawnItemType, path);
        WriteInt(S, L"SpawnItemCount", copy.spawnItemCount, path);
        WriteInt(L"Overlay", L"PosX", copy.overlayX, path);
        WriteInt(L"Overlay", L"PosY", copy.overlayY, path);
    }
};

} // namespace km
