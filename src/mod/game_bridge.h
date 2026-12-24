#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../common/logger.h"
#include "../common/config.h"
#include "il2cpp_api.h"
#include "hooker.h"

namespace km {

enum ParameterType : int32_t {
    PT_Money = 0,
    PT_Energy = 1,
    PT_EnergyBottle = 2,
    PT_DirtyCardsCount = 3,
    PT_DirtyPartsCount = 4,
    PT_EnergyLevel = 5,
    PT_BagLevel = 6,
    PT_StockLevel = 7,
    PT_RadiusLevel = 8,
    PT_BagCount = 9,
    PT_DrinkLevel = 10,
    PT_PowerLevel = 11,
    PT_BagSold = 12,
    PT_ItemSold = 13,
    PT_CardsTaken = 14,
    PT_DrinkUsed = 15,
    PT_BagReward = 16,
    PT_MagnetLevel = 17,
    PT_BagFullReward = 18,
    PT_MagnetPower = 19,
};

enum ContentMode : int32_t {
    CM_Original = 0,
    CM_BlueEdition = 1,
    CM_RedEdition = 2,
};

enum EJunkType : int32_t {
    JT_Common = 0,
    JT_Collectible = 1,
    JT_Card = 2,
    JT_CardBox = 3,
    JT_Case = 4,
    JT_Part = 5,
    JT_Cassette = 6,
};

enum ECleanTableType : int32_t {
    CTT_None = 0,
    CTT_ConnectParts = 1,
    CTT_CleanCard = 2,
    CTT_GetCard = 3,
};

enum AutoCardMode : int32_t {
    AUTO_CARD_NONE = 0,
    AUTO_CARD_CLEAN = 1,
    AUTO_CARD_CONNECT = 2,
};

enum SpawnItemKind : int32_t {
    SPAWN_CARDBOX = 0,
    SPAWN_DIRTY_CARD = 1,
    SPAWN_CARD_PART = 2,
    SPAWN_COSPLAY_CASE = 3,
    SPAWN_FIGURE = 4,
    SPAWN_PINNED_TRASH = 5,
};

struct TrashCatalogEntry {
    int32_t id = 0;
    int32_t galleryId = 0;
    int32_t count = 0;
    int32_t pileSize = 0; // 0=Small, 1=Big
    std::string displayName;
};

struct LiveStatsSnapshot {
    bool inSession = false;
    int32_t contentMode = 0; // 0=Original, 1=BlueEdition, 2=RedEdition
    bool hasDlcInstalled = false;
    int blueFiguresCount = -1; // -1 = null/unavailable
    int hooksInstalled = 0;

    // Trash < threshold stats (text/IDs only)
    int totalCommonTypes = 0;
    int underThresholdCount = 0;
    int minCount = -1;
    int minTypeId = -1;
    std::string minTypeName;

    // Beer / Bag / Radii / Stamina / Cards telemetry
    int money = 0;
    int bagCount = 0;
    int bagCapacity = 0;
    int beerAchCount = -1;
    int dirtyCards = 0;
    int dirtyParts = 0;
    float energyCur = 0.0f;
    float energyMax = 0.0f;
    float shredderRadius = 0.0f;
    float playerRadius = 0.0f;
    int autoCardMode = AUTO_CARD_NONE;
    int autoCardProcessed = 0;

    // Card Foil & Auto-Upgrade telemetry
    int totalStandardCards = 0;
    int nonFoilCardsCount = 0;
    int pendingCardSwaps = 0;
    std::string lastStatusMsg;
};

// POD-only SEH helpers (MSVC C2712-safe)
namespace seh {

template <typename T>
inline bool SafeRead(const void* addr, T& outVal) {
    __try {
        outVal = *(const T*)addr;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

template <typename T>
inline bool SafeWrite(void* addr, T val) {
    __try {
        *(T*)addr = val;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool SafeCallBool0(bool (*fn)(), bool& out) {
    __try { out = fn(); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallPtr0(void* (*fn)(), void*& out) {
    __try { out = fn(); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallBool1(bool (*fn)(void*), void* a, bool& out) {
    __try { out = fn(a); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallBool2(bool (*fn)(void*, void*), void* a, void* b, bool& out) {
    __try { out = fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallBoolPtrInt(bool (*fn)(void*, int32_t), void* a, int32_t b, bool& out) {
    __try { out = fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeReplaceRefList(void* listObj, void* const* items, int32_t newCount) {
    __try {
        if (!Il2CppApi::IsValidPtr(listObj) || !items || newCount <= 0) return false;
        auto& api = Il2CppApi::Instance();
        auto* obj = (Il2CppObject*)listObj;
        if (!Il2CppApi::IsValidPtr(obj->klass)) return false;
        size_t offItems = api.GetFieldOffset(obj->klass, "_items");
        size_t offSize = api.GetFieldOffset(obj->klass, "_size");
        size_t offVer = api.GetFieldOffset(obj->klass, "_version");
        if (offItems == (size_t)-1 || offSize == (size_t)-1) return false;
        auto* arr = *(Il2CppArray**)((uint8_t*)listObj + offItems);
        if (!Il2CppApi::IsValidPtr(arr)) return false;
        uint32_t cap = api.array_length(arr);
        if ((uint32_t)newCount > cap) newCount = (int32_t)cap;
        void** dst = (void**)((uint8_t*)arr + 0x20);
        for (int32_t i = 0; i < newCount; ++i) dst[i] = items[i];
        *(int32_t*)((uint8_t*)listObj + offSize) = newCount;
        if (offVer != (size_t)-1) (*(int32_t*)((uint8_t*)listObj + offVer))++;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool SafeCallInt1(int32_t (*fn)(void*), void* a, int32_t& out) {
    __try { out = fn(a); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallInt2(int32_t (*fn)(void*, void*), void* a, void* b, int32_t& out) {
    __try { out = fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallFloat1(float (*fn)(void*), void* a, float& out) {
    __try { out = fn(a); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallPtr1(void* (*fn)(void*), void* a, void*& out) {
    __try { out = fn(a); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallVoid1(void (*fn)(void*), void* a) {
    __try { fn(a); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallVoidThisInt(void (*fn)(void*, int32_t), void* a, int32_t b) {
    __try { fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallVoidThisBool(void (*fn)(void*, bool), void* a, bool b) {
    __try { fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallPtrThisInt(void* (*fn)(void*, int32_t), void* a, int32_t b, void*& out) {
    __try { out = fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

inline bool SafeInvokeGetVec3(const MethodInfo* mi, void* obj, Vec3& out) {
    __try {
        auto& api = Il2CppApi::Instance();
        if (!mi || !Il2CppApi::IsValidPtr(obj) || !api.runtime_invoke || !api.object_unbox) return false;
        Il2CppException* exc = nullptr;
        Il2CppObject* boxed = api.runtime_invoke(mi, obj, nullptr, &exc);
        if (exc || !Il2CppApi::IsValidPtr(boxed)) return false;
        void* raw = api.object_unbox(boxed);
        if (!Il2CppApi::IsValidPtr(raw)) return false;
        out = *(const Vec3*)raw;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool SafeInvokeInstantiatePosRot(const MethodInfo* mi, void* prefab, Vec3 pos, Quat rot, void*& outObj) {
    outObj = nullptr;
    __try {
        auto& api = Il2CppApi::Instance();
        if (!mi || !Il2CppApi::IsValidPtr(prefab) || !api.runtime_invoke) return false;
        void* params[3] = { prefab, &pos, &rot };
        Il2CppException* exc = nullptr;
        Il2CppObject* res = api.runtime_invoke(mi, nullptr, params, &exc);
        if (exc || !Il2CppApi::IsValidPtr(res)) return false;
        outObj = res;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool SafeCallIntThisInt(int32_t (*fn)(void*, int32_t), void* a, int32_t b, int32_t& out) {
    __try { out = fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallFloatThisInt(float (*fn)(void*, int32_t), void* a, int32_t b, float& out) {
    __try { out = fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallVoid2Ptr(void (*fn)(void*, void*), void* a, void* b) {
    __try { fn(a, b); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallVoid3Ptr(void (*fn)(void*, void*, void*), void* a, void* b, void* c) {
    __try { fn(a, b, c); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SafeCallPtr3(void* (*fn)(void*, void*, void*), void* a, void* b, void* c, void*& out) {
    __try { out = fn(a, b, c); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline void* SafeAllocObject(Il2CppClass* klass) {
    __try {
        auto& api = Il2CppApi::Instance();
        if (!klass || !api.object_new) return nullptr;
        return api.object_new(klass);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

inline bool SafeRemoveRefFromList(void* listObj, void* itemToRemove) {
    __try {
        if (!Il2CppApi::IsValidPtr(listObj) || !itemToRemove) return false;
        auto& api = Il2CppApi::Instance();
        auto* obj = (Il2CppObject*)listObj;
        if (!Il2CppApi::IsValidPtr(obj->klass)) return false;
        size_t offItems = api.GetFieldOffset(obj->klass, "_items");
        size_t offSize = api.GetFieldOffset(obj->klass, "_size");
        size_t offVer = api.GetFieldOffset(obj->klass, "_version");
        if (offItems == (size_t)-1 || offSize == (size_t)-1) return false;
        auto* arr = *(Il2CppArray**)((uint8_t*)listObj + offItems);
        int32_t& sz = *(int32_t*)((uint8_t*)listObj + offSize);
        if (!Il2CppApi::IsValidPtr(arr) || sz <= 0) return false;
        uint32_t cap = api.array_length(arr);
        if ((uint32_t)sz > cap) sz = (int32_t)cap;
        void** elems = (void**)((uint8_t*)arr + 0x20);
        for (int32_t i = 0; i < sz; ++i) {
            if (elems[i] == itemToRemove) {
                for (int32_t j = i; j < sz - 1; ++j) elems[j] = elems[j + 1];
                elems[sz - 1] = nullptr;
                --sz;
                if (offVer != (size_t)-1) (*(int32_t*)((uint8_t*)listObj + offVer))++;
                return true;
            }
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool SafeCallSumParam(void (*fn)(void*, int32_t, float), void* a, int32_t b, float c) {
    __try { fn(a, b, c); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

struct DictLayout {
    uint8_t* entriesBase = nullptr;
    int32_t count = 0;
    int32_t elemSize = 0;
    size_t offHash = 0;
    size_t offKey = 0;
    size_t offVal = 0;
};

inline bool SafeGetDictLayout(void* dictObj, DictLayout& out) {
    __try {
        if (!Il2CppApi::IsValidPtr(dictObj)) return false;
        auto& api = Il2CppApi::Instance();
        auto* obj = (Il2CppObject*)dictObj;
        if (!Il2CppApi::IsValidPtr(obj->klass)) return false;

        size_t offEntries = api.GetFieldOffset(obj->klass, "_entries");
        if (offEntries == (size_t)-1) offEntries = api.GetFieldOffset(obj->klass, "entries");
        size_t offCount = api.GetFieldOffset(obj->klass, "_count");
        if (offCount == (size_t)-1) offCount = api.GetFieldOffset(obj->klass, "count");
        if (offEntries == (size_t)-1 || offCount == (size_t)-1) return false;

        auto* entriesArr = *(Il2CppArray**)((uint8_t*)dictObj + offEntries);
        int32_t count = *(int32_t*)((uint8_t*)dictObj + offCount);
        out.count = 0;
        out.entriesBase = nullptr;
        if (!Il2CppApi::IsValidPtr(entriesArr) || count <= 0) return true; // valid empty

        uint32_t arrLen = api.array_length(entriesArr);
        if ((uint32_t)count > arrLen) count = (int32_t)arrLen;

        Il2CppClass* arrCls = entriesArr->obj.klass;
        Il2CppClass* elemCls = api.class_get_element_class ? api.class_get_element_class(arrCls) : nullptr;
        int32_t elemSize = 0;
        if (api.array_element_size) elemSize = api.array_element_size(arrCls);
        else if (api.class_array_element_size && elemCls) elemSize = api.class_array_element_size(elemCls);
        if (!elemCls || elemSize <= 0) return false;

        size_t offHash = api.GetFieldOffset(elemCls, "hashCode");
        size_t offKey = api.GetFieldOffset(elemCls, "key");
        size_t offVal = api.GetFieldOffset(elemCls, "value");
        if (offHash == (size_t)-1 || offKey == (size_t)-1 || offVal == (size_t)-1) return false;
        if (offHash >= 0x10) offHash -= 0x10;
        if (offKey >= 0x10) offKey -= 0x10;
        if (offVal >= 0x10) offVal -= 0x10;

        out.entriesBase = (uint8_t*)entriesArr + 0x20;
        out.count = count;
        out.elemSize = elemSize;
        out.offHash = offHash;
        out.offKey = offKey;
        out.offVal = offVal;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool SafeGetRefArrayView(void* colObj, void**& outElems, int32_t& outCount) {
    outElems = nullptr;
    outCount = 0;
    __try {
        if (!Il2CppApi::IsValidPtr(colObj)) return false;
        auto& api = Il2CppApi::Instance();
        auto* obj = (Il2CppObject*)colObj;
        if (!Il2CppApi::IsValidPtr(obj->klass)) return false;

        size_t offItems = api.GetFieldOffset(obj->klass, "_items");
        size_t offSize = api.GetFieldOffset(obj->klass, "_size");
        if (offItems != (size_t)-1 && offSize != (size_t)-1) {
            auto* arr = *(Il2CppArray**)((uint8_t*)colObj + offItems);
            int32_t sz = *(int32_t*)((uint8_t*)colObj + offSize);
            if (!Il2CppApi::IsValidPtr(arr) || sz <= 0) return true;
            uint32_t cap = api.array_length(arr);
            if ((uint32_t)sz > cap) sz = (int32_t)cap;
            outElems = (void**)((uint8_t*)arr + 0x20);
            outCount = sz;
            return true;
        }
        if (api.class_get_element_class && api.class_get_element_class(obj->klass)) {
            auto* arr = (Il2CppArray*)colObj;
            uint32_t len = api.array_length(arr);
            outElems = (void**)((uint8_t*)arr + 0x20);
            outCount = (int32_t)len;
            return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool SafeFieldStaticGet(FieldInfo* fld, void* outBuf) {
    __try {
        Il2CppApi::Instance().field_static_get_value(fld, outBuf);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline void SafeRemoveFromIntListOrClear(void* listObj, int32_t valToRemove, int32_t maxKeep) {
    __try {
        if (!Il2CppApi::IsValidPtr(listObj)) return;
        auto& api = Il2CppApi::Instance();
        auto* obj = (Il2CppObject*)listObj;
        size_t offItems = api.GetFieldOffset(obj->klass, "_items");
        size_t offSize = api.GetFieldOffset(obj->klass, "_size");
        if (offItems == (size_t)-1 || offSize == (size_t)-1) return;
        auto* arr = *(Il2CppArray**)((uint8_t*)listObj + offItems);
        int32_t& sz = *(int32_t*)((uint8_t*)listObj + offSize);
        if (!Il2CppApi::IsValidPtr(arr) || sz <= 0) return;
        int32_t* elems = (int32_t*)((uint8_t*)arr + 0x20);
        int32_t w = 0;
        for (int32_t r = 0; r < sz; ++r) {
            if (elems[r] != valToRemove) elems[w++] = elems[r];
        }
        sz = w;
        if (sz >= maxKeep) sz = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

inline bool SafeInvokeIntListAdd(void* listObj, int32_t val) {
    __try {
        if (!Il2CppApi::IsValidPtr(listObj)) return false;
        auto& api = Il2CppApi::Instance();
        auto* obj = (Il2CppObject*)listObj;
        const MethodInfo* addMi = api.class_get_method_from_name(obj->klass, "Add", 1);
        if (!addMi) return false;
        void* params[1] = { &val };
        Il2CppException* exc = nullptr;
        api.runtime_invoke(addMi, listObj, params, &exc);
        return exc == nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

} // namespace seh

class GameBridge {
public:
    static GameBridge& Instance() {
        static GameBridge inst;
        return inst;
    }

    ModConfig GetConfig() const {
        std::lock_guard<std::mutex> lk(cfgMtx_);
        return cfg_;
    }

    void UpdateConfig(const ModConfig& newCfg, bool saveNow = true) {
        ModConfig prev;
        {
            std::lock_guard<std::mutex> lk(cfgMtx_);
            prev = cfg_;
            cfg_ = newCfg;
            cfg_.Clamp();
        }
        if (std::fabs(prev.shredderRadiusMult - newCfg.shredderRadiusMult) > 0.001f) {
            dirtyShredderRadius_.store(true);
            KM_LOG_INFO("Config ShredderRadiusMult: %.2fx -> %.2fx", prev.shredderRadiusMult, newCfg.shredderRadiusMult);
        }
        if (std::fabs(prev.playerRadiusMult - newCfg.playerRadiusMult) > 0.001f) {
            dirtyPlayerRadius_.store(true);
            KM_LOG_INFO("Config PlayerRadiusMult: %.2fx -> %.2fx", prev.playerRadiusMult, newCfg.playerRadiusMult);
        }
        if (std::fabs(prev.gatherSpeedMult - newCfg.gatherSpeedMult) > 0.001f) {
            KM_LOG_INFO("Config GatherSpeedMult: %.2fx -> %.2fx", prev.gatherSpeedMult, newCfg.gatherSpeedMult);
        }
        if (prev.infiniteBag != newCfg.infiniteBag) {
            KM_LOG_INFO("Config InfiniteBag: %d -> %d (safeLimit=%d)", (int)prev.infiniteBag, (int)newCfg.infiniteBag, newCfg.bagSafeLimit);
            forceStatsRefresh_.store(true);
        }
        if (prev.guaranteeFigure != newCfg.guaranteeFigure ||
            prev.guaranteeCosplay != newCfg.guaranteeCosplay ||
            prev.guaranteeCardBox != newCfg.guaranteeCardBox) {
            KM_LOG_INFO("Config Guarantees: figure=%d cosplay=%d cardBox=%d",
                (int)newCfg.guaranteeFigure, (int)newCfg.guaranteeCosplay, (int)newCfg.guaranteeCardBox);
        }
        if (prev.drinkBeerDirectlyFromVending != newCfg.drinkBeerDirectlyFromVending) {
            KM_LOG_INFO("Config DrinkBeerDirectlyFromVending: %d -> %d",
                (int)prev.drinkBeerDirectlyFromVending, (int)newCfg.drinkBeerDirectlyFromVending);
        }
        if (prev.smartTrashEnabled != newCfg.smartTrashEnabled ||
            prev.smartTrashThreshold != newCfg.smartTrashThreshold ||
            prev.smartTrashStrategy != newCfg.smartTrashStrategy) {
            KM_LOG_INFO("Config SmartTrash: enabled=%d threshold=%d strategy=%d",
                (int)newCfg.smartTrashEnabled, newCfg.smartTrashThreshold, newCfg.smartTrashStrategy);
            forceStatsRefresh_.store(true);
        }
        if (prev.pinTrashEnabled != newCfg.pinTrashEnabled ||
            prev.pinnedTrashId != newCfg.pinnedTrashId) {
            KM_LOG_INFO("Config PinTrash: enabled=%d pinnedTrashId=%d",
                (int)newCfg.pinTrashEnabled, newCfg.pinnedTrashId);
            forceStatsRefresh_.store(true);
        }
        if (prev.infiniteStamina != newCfg.infiniteStamina) {
            KM_LOG_INFO("Config InfiniteStamina: %d -> %d", (int)prev.infiniteStamina, (int)newCfg.infiniteStamina);
            if (newCfg.infiniteStamina) dirtyStaminaFill_.store(true);
            forceStatsRefresh_.store(true);
        }
        if (prev.smartCardDrop != newCfg.smartCardDrop) {
            KM_LOG_INFO("Config SmartCardDrop: %d -> %d", (int)prev.smartCardDrop, (int)newCfg.smartCardDrop);
            forceStatsRefresh_.store(true);
        }
        if (prev.autoUpgradeCards != newCfg.autoUpgradeCards) {
            KM_LOG_INFO("Config AutoUpgradeCards: %d -> %d", (int)prev.autoUpgradeCards, (int)newCfg.autoUpgradeCards);
            if (newCfg.autoUpgradeCards) pendingUpgradeCards_.store(true);
            forceStatsRefresh_.store(true);
        }
        if (saveNow && !configPath_.empty()) {
            GetConfig().Save(configPath_);
        }
    }

    void ResetToDefaults() {
        autoCardMode_.store(AUTO_CARD_NONE);
        ModConfig c = GetConfig();
        c.ResetDefaults();
        UpdateConfig(c, true);
        dirtyShredderRadius_.store(true);
        dirtyPlayerRadius_.store(true);
        forceStatsRefresh_.store(true);
        SetLastStatus("Сброшено к настройкам по умолчанию");
        KM_LOG_INFO("All settings reset to default values");
    }

    void ToggleAutoClean() {
        int cur = autoCardMode_.load();
        if (cur == AUTO_CARD_CLEAN) {
            StopAutoCard("User toggled F7 off", "Авто-очистка (F7): остановлена (" + std::to_string(autoCardProcessed_.load()) + ")");
        } else {
            autoCardProcessed_.store(0);
            autoCardNextActionTick_ = 0;
            autoCardMode_.store(AUTO_CARD_CLEAN);
            SetLastStatus("Авто-очистка (F7): ЗАПУЩЕНА...");
            KM_LOG_INFO("AutoCard[Clean]: STARTED via F7/UI");
            forceStatsRefresh_.store(true);
        }
    }

    void ToggleAutoConnect() {
        int cur = autoCardMode_.load();
        if (cur == AUTO_CARD_CONNECT) {
            StopAutoCard("User toggled F8 off", "Авто-склейка (F8): остановлена (" + std::to_string(autoCardProcessed_.load()) + ")");
        } else {
            autoCardProcessed_.store(0);
            autoCardNextActionTick_ = 0;
            autoCardMode_.store(AUTO_CARD_CONNECT);
            SetLastStatus("Авто-склейка (F8): ЗАПУЩЕНА...");
            KM_LOG_INFO("AutoCard[Connect]: STARTED via F8/UI");
            forceStatsRefresh_.store(true);
        }
    }

    void StopAutoCard(const char* reason, const std::string& uiStatus) {
        int prev = autoCardMode_.exchange(AUTO_CARD_NONE);
        if (prev != AUTO_CARD_NONE) {
            KM_LOG_INFO("AutoCard[%s]: STOPPED (%s) | processed=%d",
                prev == AUTO_CARD_CLEAN ? "Clean" : "Connect", reason, autoCardProcessed_.load());
            if (!uiStatus.empty()) SetLastStatus(uiStatus);
            forceStatsRefresh_.store(true);
        }
    }

    int GetAutoCardMode() const { return autoCardMode_.load(); }
    int GetAutoCardProcessed() const { return autoCardProcessed_.load(); }

    void RequestDrinkBeerNow() {
        pendingDrinkBeer_.store(true);
        KM_LOG_INFO("Queued manual DrinkBeerNow action for Unity main thread");
    }

    void RequestUpgradeAllCardsNow() {
        pendingUpgradeCardsManual_.store(true);
        KM_LOG_INFO("Queued manual UpgradeAllCardsNow action (F9/UI) for Unity main thread");
    }

    void RequestSpawnItems(int32_t kind, int32_t count) {
        count = std::clamp(count, 1, 50);
        kind = std::clamp(kind, 0, 5);
        pendingSpawnKind_.store(kind);
        pendingSpawnCount_.store(count);
        pendingSpawnRequest_.store(true);
        KM_LOG_INFO("Queued world item spawn: kind=%d count=%d", kind, count);
    }

    std::vector<TrashCatalogEntry> GetTrashCatalog() const {
        std::lock_guard<std::mutex> lk(catalogMtx_);
        return trashCatalog_;
    }

    void RequestRefreshStats() {
        forceStatsRefresh_.store(true);
    }

    LiveStatsSnapshot GetLiveStats() const {
        std::lock_guard<std::mutex> lk(statsMtx_);
        return stats_;
    }

    void SetLastStatus(const std::string& msg) {
        std::lock_guard<std::mutex> lk(statsMtx_);
        stats_.lastStatusMsg = msg;
    }

    void SetConfigPath(const std::wstring& path) { configPath_ = path; }
    const std::wstring& ConfigPath() const { return configPath_; }

    bool Init() {
        auto& api = Il2CppApi::Instance();
        if (!api.Init()) return false;

        Il2CppDomain* dom = api.domain_get();
        if (!dom) {
            KM_LOG_ERROR("il2cpp_domain_get returned null");
            return false;
        }
        Il2CppThread* attached = api.thread_attach(dom);

        projectImg_ = api.FindImage("Project.dll");
        if (!projectImg_) {
            KM_LOG_ERROR("Could not find Project.dll IL2CPP image!");
            if (attached) api.thread_detach(attached);
            return false;
        }
        KM_LOG_INFO("Found Project.dll image at 0x%llX", (unsigned long long)(uintptr_t)projectImg_);

        physicsImg_ = api.FindImage("UnityEngine.PhysicsModule.dll");
        coreImg_ = api.FindImage("UnityEngine.CoreModule.dll");

        ResolveClasses();
        ResolveFieldsAndMethods();
        LogDlcAndEnvironmentState();

        if (!X64Hooker::Instance().InitNear(api.gaBase)) {
            if (attached) api.thread_detach(attached);
            return false;
        }

        InstallAllHooks();

        {
            std::lock_guard<std::mutex> lk(statsMtx_);
            stats_.hooksInstalled = (int)X64Hooker::Instance().Count();
        }

        if (attached) api.thread_detach(attached);
        initialized_.store(true);
        return true;
    }

    void RestoreGameValuesOnMainThread() {
        autoCardMode_.store(AUTO_CARD_NONE);
        {
            std::lock_guard<std::mutex> lk(cfgMtx_);
            cfg_.ResetDefaults();
        }
        dirtyShredderRadius_.store(true);
        dirtyPlayerRadius_.store(true);
        for (int i = 0; i < 25; ++i) {
            if (!dirtyShredderRadius_.load() && !dirtyPlayerRadius_.load()) break;
            Sleep(20);
        }
    }

    void Shutdown() {
        if (!initialized_.exchange(false)) return;
        KM_LOG_INFO("GameBridge::Shutdown starting...");
        RestoreGameValuesOnMainThread();
        X64Hooker::Instance().UninstallAll();
        Sleep(150);
        X64Hooker::Instance().FreeTrampolines();
        KM_LOG_INFO("GameBridge::Shutdown completed cleanly.");
    }

private:
    GameBridge() = default;

    const Il2CppImage* projectImg_ = nullptr;
    const Il2CppImage* physicsImg_ = nullptr;
    const Il2CppImage* coreImg_ = nullptr;

    Il2CppClass* clsAllServices_ = nullptr;
    Il2CppClass* clsParametersService_ = nullptr;
    Il2CppClass* clsSaveService_ = nullptr;
    Il2CppClass* clsSessionSave_ = nullptr;
    Il2CppClass* clsGlobalSave_ = nullptr;
    Il2CppClass* clsConfigsService_ = nullptr;
    Il2CppClass* clsGameConfig_ = nullptr;
    Il2CppClass* clsGameObjectsService_ = nullptr;
    Il2CppClass* clsAchievementsService_ = nullptr;
    Il2CppClass* clsJunkZonesProgressService_ = nullptr;
    Il2CppClass* clsJunkZoneController_ = nullptr;
    Il2CppClass* clsPileItemSelector_ = nullptr;
    Il2CppClass* clsPickupData_ = nullptr;
    Il2CppClass* clsPlayerPickupController_ = nullptr;
    Il2CppClass* clsPlayerRaycastController_ = nullptr;
    Il2CppClass* clsTrashCan_ = nullptr;
    Il2CppClass* clsVending_ = nullptr;
    Il2CppClass* clsCollectibleSettings_ = nullptr;
    Il2CppClass* clsCaseSettings_ = nullptr;
    Il2CppClass* clsEditionArtwork_ = nullptr;
    Il2CppClass* clsHasDLC_ = nullptr;
    Il2CppClass* clsJunkSave_ = nullptr;
    Il2CppClass* clsCleanTable_ = nullptr;
    Il2CppClass* clsCleanCard_ = nullptr;
    Il2CppClass* clsConnectParts_ = nullptr;
    Il2CppClass* clsCardParts_ = nullptr;
    Il2CppClass* clsCleanTableView_ = nullptr;
    Il2CppClass* clsCleanTableConfig_ = nullptr;
    Il2CppClass* clsShowingCardView_ = nullptr;
    Il2CppClass* clsPlayerCollectionController_ = nullptr;
    Il2CppClass* clsCardsSettings_ = nullptr;
    Il2CppClass* clsCardData_ = nullptr;
    Il2CppClass* clsCardInfo_ = nullptr;
    Il2CppClass* clsGameEventsService_ = nullptr;
    Il2CppClass* clsCardBoxSettings_ = nullptr;
    Il2CppClass* clsPickup_ = nullptr;
    Il2CppClass* clsJunkPickup_ = nullptr;
    Il2CppClass* clsSphereCollider_ = nullptr;
    Il2CppClass* clsUnityObject_ = nullptr;
    Il2CppClass* clsBehaviour_ = nullptr;
    Il2CppClass* clsComponent_ = nullptr;
    Il2CppClass* clsTransform_ = nullptr;

    FieldInfo* fldAllServicesDict_ = nullptr;
    size_t offSaveSession_ = (size_t)-1;
    size_t offSaveGlobal_ = (size_t)-1;
    size_t offSaveMode_ = (size_t)-1;
    size_t offGlobalBeerCount_ = (size_t)-1;
    size_t offConfigsGame_ = (size_t)-1;
    size_t offGameCfgCommonsData_ = (size_t)-1;
    size_t offGameCfgCollectibleSettings_ = (size_t)-1;
    size_t offGameCfgCardsSettings_ = (size_t)-1;
    size_t offGameCfgCardBoxSettings_ = (size_t)-1;
    size_t offGameCfgCaseSettings_ = (size_t)-1;
    size_t offCardsSettingsCards_ = (size_t)-1;
    size_t offCardsSettingsDirtyPart_ = (size_t)-1;
    size_t offCardsSettingsJunkCard_ = (size_t)-1;
    size_t offCardBoxSettingsData_ = (size_t)-1;
    size_t offCaseSettingsPickupData_ = (size_t)-1;
    size_t offPickupCardData_ = (size_t)-1;
    size_t offCardDataRarity_ = (size_t)-1;
    size_t offCardDataSetType_ = (size_t)-1;
    size_t offCardInfoSet_ = (size_t)-1;
    size_t offCardInfoQuality_ = (size_t)-1;
    size_t offCardInfoId_ = (size_t)-1;
    size_t offCardInfoCount_ = (size_t)-1;
    size_t offPccCardsSettings_ = (size_t)-1;
    size_t offPccCardInfos_ = (size_t)-1;
    size_t offPccIsOpen_ = (size_t)-1;

    size_t offSessCatalogVer_ = (size_t)-1;
    size_t offSessGalleryCounts_ = (size_t)-1;
    size_t offSessCardBoxTargetOrder_ = (size_t)-1;
    size_t offSessCardBoxGoalCount_ = (size_t)-1;
    size_t offSessCardBoxSpawnedOrders_ = (size_t)-1;
    size_t offSessCardBoxAssignedZone_ = (size_t)-1;
    size_t offSessCardBoxBlocked_ = (size_t)-1;
    size_t offSessCaseSpawnedCount_ = (size_t)-1;
    size_t offSessCaseDeliveredCount_ = (size_t)-1;
    size_t offSessCaseTargetOrder_ = (size_t)-1;
    size_t offSessCaseAssignedZone_ = (size_t)-1;
    size_t offSessCaseBlocked_ = (size_t)-1;
    size_t offSessCollTargetOrder_ = (size_t)-1;
    size_t offSessCollGoalCount_ = (size_t)-1;
    size_t offSessCollSpawnedOrders_ = (size_t)-1;
    size_t offSessCollAssignedZone_ = (size_t)-1;
    size_t offSessCollBlocked_ = (size_t)-1;

    size_t offZoneIsOpen_ = (size_t)-1;
    size_t offZoneId_ = (size_t)-1;

    size_t offPickupId_ = (size_t)-1;
    size_t offPickupName_ = (size_t)-1;
    size_t offPickupJunkType_ = (size_t)-1;
    size_t offPickupPrefab_ = (size_t)-1;
    size_t offPickupSpawnPercent_ = (size_t)-1;
    size_t offPickupCatalogVer_ = (size_t)-1;
    size_t offPickupPileSize_ = (size_t)-1;

    size_t offPpcParamsService_ = (size_t)-1;
    size_t offPpcStoredDrinkLevels_ = (size_t)-1;
    size_t offPpcCantDrink_ = (size_t)-1;
    size_t offPpcDropPoint_ = (size_t)-1;

    size_t offPrcJunkDistance_ = (size_t)-1;
    size_t offPrcRadius_ = (size_t)-1;

    size_t offTrashMagnetCollider_ = (size_t)-1;
    size_t offJunkSavePickupData_ = (size_t)-1;

    size_t offCleanTableCleanCard_ = (size_t)-1;
    size_t offCleanTableConnectParts_ = (size_t)-1;
    size_t offCleanTableView_ = (size_t)-1;
    size_t offCleanTableActiveType_ = (size_t)-1;
    size_t offCleanTableIsInteractActive_ = (size_t)-1;
    size_t offCleanTableViewAutoCleanUsed_ = (size_t)-1;
    size_t offCleanTableViewAutoConnectUsed_ = (size_t)-1;
    size_t offConnectPartsActiveParts_ = (size_t)-1;
    size_t offCardPartsIsAutoConnecting_ = (size_t)-1;
    size_t offShowingCardInputBlocked_ = (size_t)-1;

    using fn_ParamsGetVal = int32_t (*)(void*, int32_t);
    using fn_ParamsGetValFloat = float (*)(void*, int32_t);
    using fn_ParamsSum = void (*)(void*, int32_t, float);
    using fn_ParamsGetUpg1 = float (*)(void*, int32_t);
    using fn_ParamsGetUpgInt1 = int32_t (*)(void*, int32_t);
    using fn_VoidThis = void (*)(void*);
    using fn_VoidThisBool = void (*)(void*, bool);
    using fn_VoidThisPtr = void (*)(void*, void*);
    using fn_VoidThis2Ptr = void (*)(void*, void*, void*);
    using fn_BoolThis = bool (*)(void*);
    using fn_BoolThisPtr = bool (*)(void*, void*);
    using fn_PtrThis2Ptr = void* (*)(void*, void*, void*);
    using fn_IntThis = int32_t (*)(void*);
    using fn_FloatThis = float (*)(void*);
    using fn_PtrThis = void* (*)(void*);
    using fn_PtrThisInt = void* (*)(void*, int32_t);
    using fn_BuildComposition = void* (*)(void*, int32_t, float, void*);
    using fn_StaticPtr0 = void* (*)();
    using fn_StaticBool0 = bool (*)();
    using fn_StaticBool1 = bool (*)(void*);
    using fn_StaticInt1 = int32_t (*)(void*);
    using fn_StaticInt2 = int32_t (*)(void*, void*);
    using fn_StaticBool2 = bool (*)(void*, void*);
    using fn_StaticBoolPtrInt = bool (*)(void*, int32_t);
    using fn_HandleParamChanged = void (*)(void*, int32_t);
    using fn_ShouldSpawnCardBox = bool (*)(void*, void*);
    using fn_ShouldSpawnCase = bool (*)(void*, void*, void*);
    using fn_ShouldSpawnColl = bool (*)(void*, void*, void*, void**);
    using fn_SelectPalette = void* (*)(void*, int32_t, void*, void*, void*);
    using fn_ResolveCommon = void* (*)(void*, void*);
    using fn_OnBehStart = void (*)(void*, void*);

    fn_ParamsGetVal mParamsGetValue_ = nullptr;
    fn_ParamsGetValFloat mParamsGetValueFloat_ = nullptr;
    fn_ParamsSum mParamsSumParameter_ = nullptr;
    fn_VoidThis mPpcDrinkEnergy0_ = nullptr;
    fn_FloatThis mVendingGetCost_ = nullptr;
    fn_PtrThis mGameObjsGetTrashCan_ = nullptr;
    fn_PtrThis mGameObjsGetVending_ = nullptr;
    fn_PtrThis mGameObjsGetCleanTable_ = nullptr;
    fn_PtrThis mGameObjsGetPickupCtrl_ = nullptr;
    fn_BoolThis mSaveCanSpawnCases_ = nullptr;
    fn_BoolThis mSaveCanSpawnPileColl_ = nullptr;
    fn_PtrThis mGameCfgBuildAvailCommons_ = nullptr;
    fn_PtrThis mGameCfgGetCleanTable_ = nullptr;
    fn_IntThis mCleanTableCfgGetAutoCleanPrice_ = nullptr;
    fn_VoidThis mCleanTableClean_ = nullptr;
    fn_VoidThis mCleanTableConnect_ = nullptr;
    fn_VoidThis mCleanTableAutoClean_ = nullptr;
    fn_VoidThis mCleanTableAutoConnect_ = nullptr;
    fn_VoidThis mCleanTableStopActiveActivity_ = nullptr;
    fn_BoolThis mCleanTableHasBlockingView_ = nullptr;
    fn_StaticBool0 mCleanTableHasOpenedTutorView_ = nullptr;
    fn_BoolThis mCleanCardCanStart_ = nullptr;
    fn_BoolThis mCleanCardCanAutoClean_ = nullptr;
    fn_BoolThis mConnectPartsCanStart_ = nullptr;
    fn_IntThis mConnectPartsAutoConnectPrice_ = nullptr;
    fn_VoidThis mShowingCardHandleToCollection_ = nullptr;
    fn_VoidThisPtr mPccOpenCleanTable_ = nullptr;
    fn_BoolThisPtr mPccIsSwapAvailable_ = nullptr;
    fn_BoolThis mPccHasAnySwapAvailable_ = nullptr;
    fn_BoolThis mPccGetIsCardDetailActive_ = nullptr;
    fn_VoidThis mPccRefreshSwapAvail_ = nullptr;
    fn_VoidThis2Ptr mPccReplaceActiveCardItem_ = nullptr;
    fn_VoidThis mPccSave_ = nullptr;
    fn_VoidThisPtr mGameEventsTakeCard_ = nullptr;
    fn_StaticBool2 mAchIsGalleryExcluded_ = nullptr;
    fn_IntThis mPickupGetGalleryCountId_ = nullptr;
    fn_StaticInt1 mJzpsGetOpenOrder_ = nullptr;
    fn_StaticPtr0 mJzpsGetSessionSave_ = nullptr;
    fn_StaticBool0 mHasDlcIsInstalled_ = nullptr;
    fn_StaticPtr0 mEditionGetBlueFigures_ = nullptr;
    fn_VoidThis mJzpsResetCardBoxSel_ = nullptr;
    fn_VoidThis mJzpsResetCollSel_ = nullptr;
    fn_VoidThis mJzpsResetCaseSel_ = nullptr;
    fn_StaticBool1 mJzpsHasCaseAssign_ = nullptr;
    fn_StaticBool1 mJzpsHasCollAssign_ = nullptr;
    fn_StaticBoolPtrInt mJzpsIsCollReserved_ = nullptr;
    fn_StaticInt1 mJzpsGetCollPileLimit_ = nullptr;
    fn_StaticInt2 mJzpsGetCollPileSpawned_ = nullptr;
    fn_BoolThis mCaseIsConfigured_ = nullptr;
    fn_IntThis mCaseGetMaxSpawnCount_ = nullptr;
    fn_BoolThis mCollHasCollectibles_ = nullptr;
    fn_PtrThis mCollGetCollectibles_ = nullptr;
    fn_FloatThis mSphereColGetRadius_ = nullptr;
    fn_StaticBool1 mUnityObjAlive_ = nullptr;
    fn_BoolThis mBehaviourIsActiveAndEnabled_ = nullptr;
    fn_PtrThis mComponentGetTransform_ = nullptr;
    fn_VoidThisPtr mPickupSetData_ = nullptr;
    fn_VoidThis mJunkPickupShowRenders_ = nullptr;
    fn_VoidThisBool mJunkPickupInteractableEnable_ = nullptr;
    fn_VoidThisPtr mJunkPickupSetTexture_ = nullptr;
    fn_VoidThisPtr mPpcTrackPersistentPickup_ = nullptr;
    fn_PtrThisInt mCaseGetSpawnTexture_ = nullptr;
    const MethodInfo* miObjectInstantiatePosRot_ = nullptr;
    const MethodInfo* miTransformGetPos_ = nullptr;
    const MethodInfo* miTransformGetForward_ = nullptr;
    const MethodInfo* miTransformGetRight_ = nullptr;

    static inline fn_ParamsGetUpg1 origGetUpgradeValue1_ = nullptr;
    static inline fn_ParamsGetUpgInt1 origGetUpgradeValueInt1_ = nullptr;
    static inline fn_ParamsSum origParamsSumParameter_ = nullptr;
    static inline fn_ParamsSum origParamsSumParameterNoEvent_ = nullptr;
    static inline fn_ParamsSum origParamsSetParameter_ = nullptr;
    static inline fn_VoidThis origPpcUpdate_ = nullptr;
    static inline fn_VoidThis origPccUpdate_ = nullptr;
    static inline fn_OnBehStart origPrcOnBehStart_ = nullptr;
    static inline fn_VoidThis origPrcCheckInteractables_ = nullptr;
    static inline fn_HandleParamChanged origPrcHandleParam_ = nullptr;
    static inline fn_VoidThis origTrashCanStart_ = nullptr;
    static inline fn_HandleParamChanged origTrashCanHandleParam_ = nullptr;
    static inline fn_VoidThis origVendingInteract_ = nullptr;
    static inline fn_VoidThis origCleanTableClose_ = nullptr;
    static inline fn_VoidThis origShowingCardOnActivate_ = nullptr;
    static inline fn_VoidThis origShowingCardOnDeactivate_ = nullptr;
    static inline fn_ShouldSpawnCardBox origShouldSpawnCardBox_ = nullptr;
    static inline fn_ShouldSpawnCase origShouldSpawnCase_ = nullptr;
    static inline fn_ShouldSpawnColl origShouldSpawnColl_ = nullptr;
    static inline fn_SelectPalette origSelectPalette_ = nullptr;
    static inline fn_BuildComposition origBuildComposition_ = nullptr;
    static inline fn_ResolveCommon origResolveCommon_ = nullptr;
    static inline fn_PtrThis origGetCommonDatasForSpawner_ = nullptr;
    static inline fn_PtrThis2Ptr origGetWeightedCard_ = nullptr;

    std::atomic<void*> liveParamsService_{ nullptr };
    std::atomic<void*> livePpc_{ nullptr };
    std::atomic<void*> livePcc_{ nullptr };
    std::atomic<void*> livePrc_{ nullptr };
    std::atomic<void*> liveTrashCan_{ nullptr };
    std::atomic<void*> liveVending_{ nullptr };
    std::atomic<void*> liveCleanTable_{ nullptr };
    std::atomic<void*> liveShowingCardView_{ nullptr };
    std::atomic<DWORD> showingCardActivatedTick_{ 0 };

    float origPrcJunkDistance_ = -1.0f;
    int lastForcedCardBoxZone_ = -9999;
    int lastForcedCaseZone_ = -9999;
    int lastForcedCollZone_ = -9999;

    mutable std::mutex cfgMtx_;
    ModConfig cfg_;
    std::wstring configPath_;

    mutable std::mutex statsMtx_;
    LiveStatsSnapshot stats_;
    mutable std::mutex catalogMtx_;
    std::vector<TrashCatalogEntry> trashCatalog_;

    std::atomic<bool> initialized_{ false };
    std::atomic<bool> dirtyShredderRadius_{ false };
    std::atomic<bool> dirtyPlayerRadius_{ false };
    std::atomic<bool> dirtyStaminaFill_{ false };
    std::atomic<bool> pendingDrinkBeer_{ false };
    std::atomic<bool> pendingUpgradeCards_{ false };
    std::atomic<bool> pendingUpgradeCardsManual_{ false };
    std::atomic<bool> pendingSpawnRequest_{ false };
    std::atomic<int32_t> pendingSpawnKind_{ SPAWN_CARDBOX };
    std::atomic<int32_t> pendingSpawnCount_{ 20 };
    std::atomic<bool> forceStatsRefresh_{ true };
    std::atomic<int> autoCardMode_{ AUTO_CARD_NONE };
    std::atomic<int> autoCardProcessed_{ 0 };
    DWORD lastStatsTick_ = 0;
    DWORD lastAutoCardTick_ = 0;
    DWORD lastAutoUpgradeTick_ = 0;
    DWORD autoCardNextActionTick_ = 0;
    DWORD lastTutorWarnTick_ = 0;
    void* lastDiagSession_ = nullptr;
    int32_t lastDiagMode_ = -1;
    bool loggedCardCatalogDiag_ = false;

    void ResolveClasses() {
        auto& api = Il2CppApi::Instance();
        auto fc = [&](const Il2CppImage* img, const char* ns, const char* name) -> Il2CppClass* {
            Il2CppClass* c = api.FindClass(img, ns, name);
            if (c) KM_LOG_INFO("Resolved class: %s.%s @ 0x%llX", ns, name, (unsigned long long)(uintptr_t)c);
            else   KM_LOG_WARN("Class NOT found: %s.%s", ns, name);
            return c;
        };

        clsAllServices_ = fc(projectImg_, "Project.Code.Core.Services", "AllServices");
        clsParametersService_ = fc(projectImg_, "Project.Code.Core.Services", "ParametersService");
        clsSaveService_ = fc(projectImg_, "Project.Code.Core.Saves", "SaveService");
        clsSessionSave_ = fc(projectImg_, "Project.Code.Core.Saves", "SessionSave");
        clsGlobalSave_ = fc(projectImg_, "Project.Code.Core.Saves", "GlobalSave");
        clsConfigsService_ = fc(projectImg_, "Project.Code.Core.Services", "ConfigsService");
        clsGameConfig_ = fc(projectImg_, "Project.Code.Gameplay.Configs", "GameConfig");
        clsGameObjectsService_ = fc(projectImg_, "Project.Code.Gameplay.Services", "GameObjectsService");
        clsAchievementsService_ = fc(projectImg_, "Project.Code.Gameplay.Services", "AchievementsService");
        clsJunkZonesProgressService_ = fc(projectImg_, "Project.Code.Gameplay.Services", "JunkZonesProgressService");
        clsJunkZoneController_ = fc(projectImg_, "Project.Code.Gameplay.Controllers", "JunkZoneController");
        clsPileItemSelector_ = fc(projectImg_, "Project.Code.Gameplay.Controllers", "PileItemSelector");
        clsPickupData_ = fc(projectImg_, "Project.Code.Gameplay.Data", "PickupData");
        clsPlayerPickupController_ = fc(projectImg_, "Project.Code.Gameplay.Player", "PlayerPickupController");
        clsPlayerRaycastController_ = fc(projectImg_, "Project.Code.Core.Player.Controllers", "PlayerRaycastController");
        clsTrashCan_ = fc(projectImg_, "Project.Code.Gameplay.Interactions", "TrashCan");
        clsVending_ = fc(projectImg_, "Project.Code.Gameplay.Interactions", "Vending");
        clsCollectibleSettings_ = fc(projectImg_, "Project.Code.Gameplay.Configs", "CollectibleSettings");
        clsCaseSettings_ = fc(projectImg_, "Project.Code.Gameplay.Configs", "CaseSettings");
        clsEditionArtwork_ = fc(projectImg_, "Project.Code.Gameplay.Configs", "EditionArtwork");
        clsHasDLC_ = fc(projectImg_, "Project.Code.Core.Conditions.Impl", "HasDLC");
        clsJunkSave_ = fc(projectImg_, "Project.Code.Gameplay.Controllers", "JunkSave");
        clsCleanTable_ = fc(projectImg_, "Project.Code.Gameplay.Interactions", "CleanTable");
        clsCleanCard_ = fc(projectImg_, "Project.Code.Gameplay.Interactions", "CleanCard");
        clsConnectParts_ = fc(projectImg_, "Project.Code.Gameplay.Interactions", "ConnectParts");
        clsCardParts_ = fc(projectImg_, "Project.Code.Gameplay.Interactions", "CardParts");
        clsCleanTableView_ = fc(projectImg_, "Project.Code.Gameplay.UI.CleanTable", "CleanTableView");
        clsCleanTableConfig_ = fc(projectImg_, "Project.Code.Gameplay.Configs", "CleanTableConfig");
        clsShowingCardView_ = fc(projectImg_, "Project.Code.Gameplay.UI.Card", "ShowingCardView");
        clsPlayerCollectionController_ = fc(projectImg_, "Project.Code.Gameplay.Player.Controllers", "PlayerCollectionController");
        clsCardsSettings_ = fc(projectImg_, "Project.Code.Gameplay.Configs", "CardsSettings");
        clsCardData_ = fc(projectImg_, "Project.Code.Gameplay.Data", "CardData");
        clsCardInfo_ = fc(projectImg_, "Project.Code.Gameplay.Interactions", "CardInfo");
        clsGameEventsService_ = fc(projectImg_, "Project.Code.Gameplay.Services", "GameEventsService");
        clsCardBoxSettings_ = fc(projectImg_, "Project.Code.Gameplay.Configs", "CardBoxSettings");
        clsPickup_ = fc(projectImg_, "Project.Code.Gameplay.Interactions.Pickups", "Pickup");
        clsJunkPickup_ = fc(projectImg_, "Project.Code.Gameplay.Interactions.Pickups", "JunkPickup");

        if (physicsImg_) clsSphereCollider_ = fc(physicsImg_, "UnityEngine", "SphereCollider");
        if (coreImg_) {
            clsUnityObject_ = fc(coreImg_, "UnityEngine", "Object");
            clsBehaviour_ = fc(coreImg_, "UnityEngine", "Behaviour");
            clsComponent_ = fc(coreImg_, "UnityEngine", "Component");
            clsTransform_ = fc(coreImg_, "UnityEngine", "Transform");
        }
    }

    void ResolveFieldsAndMethods() {
        auto& api = Il2CppApi::Instance();
        auto foff = [&](Il2CppClass* c, const char* name) -> size_t {
            if (!c) return (size_t)-1;
            size_t o = api.GetFieldOffset(c, name);
            if (o == (size_t)-1) KM_LOG_WARN("Field NOT found: %s.%s", api.class_get_name(c), name);
            return o;
        };
        auto mptr = [&](Il2CppClass* c, const char* name, int args) -> void* {
            if (!c) return nullptr;
            void* p = api.GetMethodPtr(c, name, args);
            if (!p) KM_LOG_WARN("Method NOT found: %s.%s/%d", api.class_get_name(c), name, args);
            else KM_LOG_INFO("Resolved method: %s.%s/%d RVA=0x%llX",
                api.class_get_name(c), name, args, (unsigned long long)((uintptr_t)p - api.gaBase));
            return p;
        };

        if (clsAllServices_) fldAllServicesDict_ = api.FindFieldRecursive(clsAllServices_, "Services");

        offSaveSession_ = foff(clsSaveService_, "sessionSave");
        offSaveGlobal_ = foff(clsSaveService_, "globalSave");
        offSaveMode_ = foff(clsSaveService_, "<Mode>k__BackingField");
        offGlobalBeerCount_ = foff(clsGlobalSave_, "beerAchievementCount");
        offConfigsGame_ = foff(clsConfigsService_, "<Game>k__BackingField");
        offGameCfgCommonsData_ = foff(clsGameConfig_, "_commonsData");
        offGameCfgCollectibleSettings_ = foff(clsGameConfig_, "_collectibleSettings");
        offGameCfgCardsSettings_ = foff(clsGameConfig_, "_cardsSettings");
        offGameCfgCardBoxSettings_ = foff(clsGameConfig_, "_cardBoxSettings");
        offGameCfgCaseSettings_ = foff(clsGameConfig_, "_caseSettings");
        offCardsSettingsCards_ = foff(clsCardsSettings_, "_cards");
        offCardsSettingsDirtyPart_ = foff(clsCardsSettings_, "_dirtyPartSettings");
        offCardsSettingsJunkCard_ = foff(clsCardsSettings_, "_junkZoneCardSettings");
        offCardBoxSettingsData_ = foff(clsCardBoxSettings_, "_cardBoxData");
        offCaseSettingsPickupData_ = foff(clsCaseSettings_, "_pickupData");
        offPickupCardData_ = foff(clsPickupData_, "_cardData");
        offCardDataRarity_ = foff(clsCardData_, "Rarity");
        offCardDataSetType_ = foff(clsCardData_, "SetType");
        offCardInfoSet_ = foff(clsCardInfo_, "Set");
        offCardInfoQuality_ = foff(clsCardInfo_, "Quality");
        offCardInfoId_ = foff(clsCardInfo_, "Id");
        offCardInfoCount_ = foff(clsCardInfo_, "Count");
        offPccCardsSettings_ = foff(clsPlayerCollectionController_, "_cardsSettings");
        offPccCardInfos_ = foff(clsPlayerCollectionController_, "_cardInfos");
        offPccIsOpen_ = foff(clsPlayerCollectionController_, "_isOpen");

        offSessCatalogVer_ = foff(clsSessionSave_, "trashAchievementCatalogVersion");
        offSessGalleryCounts_ = foff(clsSessionSave_, "galleryPickupCounts");
        offSessCardBoxTargetOrder_ = foff(clsSessionSave_, "cardBoxTargetOpenOrder");
        offSessCardBoxGoalCount_ = foff(clsSessionSave_, "cardBoxSpawnGoalCount");
        offSessCardBoxSpawnedOrders_ = foff(clsSessionSave_, "cardBoxSpawnedOpenOrdersSinceReset");
        offSessCardBoxAssignedZone_ = foff(clsSessionSave_, "cardBoxAssignedZoneId");
        offSessCardBoxBlocked_ = foff(clsSessionSave_, "cardBoxSpawnBlockedUntilZoneReset");

        offSessCaseSpawnedCount_ = foff(clsSessionSave_, "caseSpawnedCount");
        offSessCaseDeliveredCount_ = foff(clsSessionSave_, "caseDeliveredCount");
        offSessCaseTargetOrder_ = foff(clsSessionSave_, "caseTargetOpenOrder");
        offSessCaseAssignedZone_ = foff(clsSessionSave_, "caseAssignedZoneId");
        offSessCaseBlocked_ = foff(clsSessionSave_, "casePileSpawnBlockedUntilZoneReset");

        offSessCollTargetOrder_ = foff(clsSessionSave_, "collectibleTargetOpenOrder");
        offSessCollGoalCount_ = foff(clsSessionSave_, "collectibleSpawnGoalCount");
        offSessCollSpawnedOrders_ = foff(clsSessionSave_, "collectibleSpawnedOpenOrdersSinceReset");
        offSessCollAssignedZone_ = foff(clsSessionSave_, "collectibleAssignedZoneId");
        offSessCollBlocked_ = foff(clsSessionSave_, "collectiblePileSpawnBlockedUntilZoneReset");

        offZoneIsOpen_ = foff(clsJunkZoneController_, "_isOpen");
        offZoneId_ = foff(clsJunkZoneController_, "_id");

        offPickupId_ = foff(clsPickupData_, "_id");
        offPickupName_ = foff(clsPickupData_, "_name");
        offPickupJunkType_ = foff(clsPickupData_, "_junkType");
        offPickupPrefab_ = foff(clsPickupData_, "_prefab");
        offPickupSpawnPercent_ = foff(clsPickupData_, "_junkZoneSpawnPercent");
        offPickupCatalogVer_ = foff(clsPickupData_, "_trashAchievementCatalogVersion");
        offPickupPileSize_ = foff(clsPickupData_, "_pileSize");

        offPpcParamsService_ = foff(clsPlayerPickupController_, "_parametersService");
        offPpcStoredDrinkLevels_ = foff(clsPlayerPickupController_, "_storedDrinkLevels");
        offPpcCantDrink_ = foff(clsPlayerPickupController_, "_cantDrink");
        offPpcDropPoint_ = foff(clsPlayerPickupController_, "_dropPoint");

        offPrcJunkDistance_ = foff(clsPlayerRaycastController_, "_junkDistance");
        offPrcRadius_ = foff(clsPlayerRaycastController_, "_radius");

        offTrashMagnetCollider_ = foff(clsTrashCan_, "_magnetCollider");
        offJunkSavePickupData_ = foff(clsJunkSave_, "PickupData");

        offCleanTableCleanCard_ = foff(clsCleanTable_, "_cleanCard");
        offCleanTableConnectParts_ = foff(clsCleanTable_, "_connectParts");
        offCleanTableView_ = foff(clsCleanTable_, "_view");
        offCleanTableActiveType_ = foff(clsCleanTable_, "_activeType");
        offCleanTableIsInteractActive_ = foff(clsCleanTable_, "_isInteractionActive");
        offCleanTableViewAutoCleanUsed_ = foff(clsCleanTableView_, "_autoCleanUsed");
        offCleanTableViewAutoConnectUsed_ = foff(clsCleanTableView_, "_autoConnectUsed");
        offConnectPartsActiveParts_ = foff(clsConnectParts_, "_activeParts");
        offCardPartsIsAutoConnecting_ = foff(clsCardParts_, "_isAutoConnecting");
        offShowingCardInputBlocked_ = foff(clsShowingCardView_, "_inputBlocked");

        mParamsGetValue_ = (fn_ParamsGetVal)mptr(clsParametersService_, "GetValue", 1);
        mParamsGetValueFloat_ = (fn_ParamsGetValFloat)mptr(clsParametersService_, "GetValueFloat", 1);
        mParamsSumParameter_ = (fn_ParamsSum)mptr(clsParametersService_, "SumParameter", 2);
        mPpcDrinkEnergy0_ = (fn_VoidThis)mptr(clsPlayerPickupController_, "DrinkEnergy", 0);
        mVendingGetCost_ = (fn_FloatThis)mptr(clsVending_, "GetCost", 0);
        mGameObjsGetTrashCan_ = (fn_PtrThis)mptr(clsGameObjectsService_, "TrashCan", 0);
        mGameObjsGetVending_ = (fn_PtrThis)mptr(clsGameObjectsService_, "get_Vending", 0);
        mGameObjsGetCleanTable_ = (fn_PtrThis)mptr(clsGameObjectsService_, "get_CleanTable", 0);
        mGameObjsGetPickupCtrl_ = (fn_PtrThis)mptr(clsGameObjectsService_, "get_PickupController", 0);
        mSaveCanSpawnCases_ = (fn_BoolThis)mptr(clsSaveService_, "get_CanSpawnCases", 0);
        mSaveCanSpawnPileColl_ = (fn_BoolThis)mptr(clsSaveService_, "get_CanSpawnPileCollectibles", 0);
        mGameCfgBuildAvailCommons_ = (fn_PtrThis)mptr(clsGameConfig_, "BuildAvailableCommonDatas", 0);
        mGameCfgGetCleanTable_ = (fn_PtrThis)mptr(clsGameConfig_, "get_CleanTable", 0);
        mCleanTableCfgGetAutoCleanPrice_ = (fn_IntThis)mptr(clsCleanTableConfig_, "get_AutoCleanPrice", 0);
        mCleanTableClean_ = (fn_VoidThis)mptr(clsCleanTable_, "Clean", 0);
        mCleanTableConnect_ = (fn_VoidThis)mptr(clsCleanTable_, "Connect", 0);
        mCleanTableAutoClean_ = (fn_VoidThis)mptr(clsCleanTable_, "AutoClean", 0);
        mCleanTableAutoConnect_ = (fn_VoidThis)mptr(clsCleanTable_, "AutoConnect", 0);
        mCleanTableStopActiveActivity_ = (fn_VoidThis)mptr(clsCleanTable_, "StopActiveActivity", 0);
        mCleanTableHasBlockingView_ = (fn_BoolThis)mptr(clsCleanTable_, "HasBlockingView", 0);
        mCleanTableHasOpenedTutorView_ = (fn_StaticBool0)mptr(clsCleanTable_, "HasOpenedTutorView", 0);
        mCleanCardCanStart_ = (fn_BoolThis)mptr(clsCleanCard_, "CanStartActivity", 0);
        mCleanCardCanAutoClean_ = (fn_BoolThis)mptr(clsCleanCard_, "get_CanAutoClean", 0);
        mConnectPartsCanStart_ = (fn_BoolThis)mptr(clsConnectParts_, "CanStartActivity", 0);
        mConnectPartsAutoConnectPrice_ = (fn_IntThis)mptr(clsConnectParts_, "get_AutoConnectPrice", 0);
        mShowingCardHandleToCollection_ = (fn_VoidThis)mptr(clsShowingCardView_, "HandleToCollectionPressed", 0);
        mPccOpenCleanTable_ = (fn_VoidThisPtr)mptr(clsPlayerCollectionController_, "OpenCleanTable", 1);
        mPccIsSwapAvailable_ = (fn_BoolThisPtr)mptr(clsPlayerCollectionController_, "IsSwapAvailable", 1);
        mPccHasAnySwapAvailable_ = (fn_BoolThis)mptr(clsPlayerCollectionController_, "HasAnySwapAvailable", 0);
        mPccGetIsCardDetailActive_ = (fn_BoolThis)mptr(clsPlayerCollectionController_, "get_IsCardDetailActive", 0);
        mPccRefreshSwapAvail_ = (fn_VoidThis)mptr(clsPlayerCollectionController_, "RefreshSwapAvailability", 0);
        mPccReplaceActiveCardItem_ = (fn_VoidThis2Ptr)mptr(clsPlayerCollectionController_, "ReplaceActiveCardItem", 2);
        mPccSave_ = (fn_VoidThis)mptr(clsPlayerCollectionController_, "Save", 0);
        mGameEventsTakeCard_ = (fn_VoidThisPtr)mptr(clsGameEventsService_, "TakeCard", 1);
        mAchIsGalleryExcluded_ = (fn_StaticBool2)mptr(clsAchievementsService_, "IsGalleryExcluded", 2);
        mPickupGetGalleryCountId_ = (fn_IntThis)mptr(clsPickupData_, "get_GalleryCountId", 0);
        mJzpsGetOpenOrder_ = (fn_StaticInt1)mptr(clsJunkZonesProgressService_, "GetJunkZoneOpenOrder", 1);
        mJzpsGetSessionSave_ = (fn_StaticPtr0)mptr(clsJunkZonesProgressService_, "GetSessionSave", 0);
        mJzpsResetCardBoxSel_ = (fn_VoidThis)mptr(clsJunkZonesProgressService_, "ResetCardBoxSelection", 0);
        mJzpsResetCollSel_ = (fn_VoidThis)mptr(clsJunkZonesProgressService_, "ResetCollectibleSelection", 0);
        mJzpsResetCaseSel_ = (fn_VoidThis)mptr(clsJunkZonesProgressService_, "ResetCaseSelection", 0);
        mJzpsHasCaseAssign_ = (fn_StaticBool1)mptr(clsJunkZonesProgressService_, "HasCaseAssignment", 1);
        mJzpsHasCollAssign_ = (fn_StaticBool1)mptr(clsJunkZonesProgressService_, "HasCollectibleAssignment", 1);
        mJzpsIsCollReserved_ = (fn_StaticBoolPtrInt)mptr(clsJunkZonesProgressService_, "IsCollectibleReserved", 2);
        mJzpsGetCollPileLimit_ = (fn_StaticInt1)mptr(clsJunkZonesProgressService_, "GetCollectiblePileSpawnLimit", 1);
        mJzpsGetCollPileSpawned_ = (fn_StaticInt2)mptr(clsJunkZonesProgressService_, "GetCollectiblePileSpawnedCount", 2);
        mCaseIsConfigured_ = (fn_BoolThis)mptr(clsCaseSettings_, "get_IsConfigured", 0);
        mCaseGetMaxSpawnCount_ = (fn_IntThis)mptr(clsCaseSettings_, "get_MaxSpawnCount", 0);
        mCollHasCollectibles_ = (fn_BoolThis)mptr(clsCollectibleSettings_, "get_HasCollectibles", 0);
        mCollGetCollectibles_ = (fn_PtrThis)mptr(clsCollectibleSettings_, "get_Collectibles", 0);
        mHasDlcIsInstalled_ = (fn_StaticBool0)mptr(clsHasDLC_, "get_IsInstalled", 0);
        mEditionGetBlueFigures_ = (fn_StaticPtr0)mptr(clsEditionArtwork_, "get_BlueFigures", 0);
        mSphereColGetRadius_ = (fn_FloatThis)mptr(clsSphereCollider_, "get_radius", 0);
        mUnityObjAlive_ = (fn_StaticBool1)mptr(clsUnityObject_, "op_Implicit", 1);
        mBehaviourIsActiveAndEnabled_ = (fn_BoolThis)mptr(clsBehaviour_, "get_isActiveAndEnabled", 0);
        mComponentGetTransform_ = (fn_PtrThis)mptr(clsComponent_, "get_transform", 0);
        mPickupSetData_ = (fn_VoidThisPtr)mptr(clsPickup_, "SetData", 1);
        mJunkPickupShowRenders_ = (fn_VoidThis)mptr(clsJunkPickup_, "ShowRenders", 0);
        mJunkPickupInteractableEnable_ = (fn_VoidThisBool)mptr(clsJunkPickup_, "InteractableEnable", 1);
        mJunkPickupSetTexture_ = (fn_VoidThisPtr)mptr(clsJunkPickup_, "SetTexture", 1);
        mPpcTrackPersistentPickup_ = (fn_VoidThisPtr)mptr(clsPlayerPickupController_, "TrackPersistentWorldPickup", 1);
        mCaseGetSpawnTexture_ = (fn_PtrThisInt)mptr(clsCaseSettings_, "GetSpawnTexture", 1);

        if (clsTransform_) {
            miTransformGetPos_ = api.class_get_method_from_name(clsTransform_, "get_position", 0);
            miTransformGetForward_ = api.class_get_method_from_name(clsTransform_, "get_forward", 0);
            miTransformGetRight_ = api.class_get_method_from_name(clsTransform_, "get_right", 0);
            KM_LOG_INFO("Resolved Transform methods: pos=%d fwd=%d right=%d",
                miTransformGetPos_ != nullptr, miTransformGetForward_ != nullptr, miTransformGetRight_ != nullptr);
        }

        // Find exact non-generic UnityEngine.Object.Instantiate(Object, Vector3, Quaternion)
        if (clsUnityObject_ && api.class_get_methods && api.method_get_name && api.method_get_param_count &&
            api.method_get_param && api.class_from_il2cpp_type) {
            void* iter = nullptr;
            while (const MethodInfo* mi = api.class_get_methods(clsUnityObject_, &iter)) {
                const char* mn = api.method_get_name(mi);
                if (!mn || strcmp(mn, "Instantiate") != 0) continue;
                if (api.method_is_generic && api.method_is_generic(mi)) continue;
                if (api.method_get_param_count(mi) != 3) continue;
                const Il2CppType* t1 = api.method_get_param(mi, 1);
                const Il2CppType* t2 = api.method_get_param(mi, 2);
                Il2CppClass* c1 = t1 ? api.class_from_il2cpp_type(t1) : nullptr;
                Il2CppClass* c2 = t2 ? api.class_from_il2cpp_type(t2) : nullptr;
                const char* n1 = c1 ? api.class_get_name(c1) : nullptr;
                const char* n2 = c2 ? api.class_get_name(c2) : nullptr;
                if (n1 && n2 && strcmp(n1, "Vector3") == 0 && strcmp(n2, "Quaternion") == 0) {
                    miObjectInstantiatePosRot_ = mi;
                    KM_LOG_INFO("Resolved exact Object.Instantiate(Object, Vector3, Quaternion) @ RVA=0x%llX",
                        (unsigned long long)((uintptr_t)mi->methodPointer - api.gaBase));
                    break;
                }
            }
            if (!miObjectInstantiatePosRot_) {
                KM_LOG_WARN("Method NOT found: UnityEngine.Object.Instantiate(Object, Vector3, Quaternion)");
            }
        }
    }

    void InstallAllHooks() {
        auto& api = Il2CppApi::Instance();
        auto& hk = X64Hooker::Instance();

        auto hookMethod = [&](const char* label, Il2CppClass* c, const char* m, int args, void* detour, auto* outOrig) {
            if (!c) { KM_LOG_WARN("Skip hook %s (class missing)", label); return; }
            void* target = api.GetMethodPtr(c, m, args);
            if (!target) { KM_LOG_WARN("Skip hook %s (method missing)", label); return; }
            hk.Install(label, target, detour, outOrig);
        };

        hookMethod("ParametersService.GetUpgradeValue/1", clsParametersService_, "GetUpgradeValue", 1,
            (void*)&Hook_GetUpgradeValue1, &origGetUpgradeValue1_);
        hookMethod("ParametersService.GetUpgradeValueInt/1", clsParametersService_, "GetUpgradeValueInt", 1,
            (void*)&Hook_GetUpgradeValueInt1, &origGetUpgradeValueInt1_);
        hookMethod("ParametersService.SumParameter/2", clsParametersService_, "SumParameter", 2,
            (void*)&Hook_ParamsSumParameter, &origParamsSumParameter_);
        hookMethod("ParametersService.SumParameterNoEvent/2", clsParametersService_, "SumParameterNoEvent", 2,
            (void*)&Hook_ParamsSumParameterNoEvent, &origParamsSumParameterNoEvent_);
        hookMethod("ParametersService.SetParameter/2", clsParametersService_, "SetParameter", 2,
            (void*)&Hook_ParamsSetParameter, &origParamsSetParameter_);
        hookMethod("PlayerPickupController.Update/0", clsPlayerPickupController_, "Update", 0,
            (void*)&Hook_PpcUpdate, &origPpcUpdate_);
        hookMethod("PlayerCollectionController.Update/0", clsPlayerCollectionController_, "Update", 0,
            (void*)&Hook_PccUpdate, &origPccUpdate_);
        hookMethod("PlayerRaycastController.OnBehaviourStart/1", clsPlayerRaycastController_, "OnBehaviourStart", 1,
            (void*)&Hook_PrcOnBehaviourStart, &origPrcOnBehStart_);
        hookMethod("PlayerRaycastController.CheckInteractables/0", clsPlayerRaycastController_, "CheckInteractables", 0,
            (void*)&Hook_PrcCheckInteractables, &origPrcCheckInteractables_);
        hookMethod("PlayerRaycastController.HandleParameterChanged/1", clsPlayerRaycastController_, "HandleParameterChanged", 1,
            (void*)&Hook_PrcHandleParamChanged, &origPrcHandleParam_);
        hookMethod("TrashCan.Start/0", clsTrashCan_, "Start", 0,
            (void*)&Hook_TrashCanStart, &origTrashCanStart_);
        hookMethod("TrashCan.HandleParameterChanged/1", clsTrashCan_, "HandleParameterChanged", 1,
            (void*)&Hook_TrashCanHandleParamChanged, &origTrashCanHandleParam_);
        hookMethod("Vending.Interact/0", clsVending_, "Interact", 0,
            (void*)&Hook_VendingInteract, &origVendingInteract_);
        hookMethod("CleanTable.Close/0", clsCleanTable_, "Close", 0,
            (void*)&Hook_CleanTableClose, &origCleanTableClose_);
        hookMethod("ShowingCardView.OnActivateView/0", clsShowingCardView_, "OnActivateView", 0,
            (void*)&Hook_ShowingCardOnActivate, &origShowingCardOnActivate_);
        hookMethod("ShowingCardView.OnDeactivateView/0", clsShowingCardView_, "OnDeactivateView", 0,
            (void*)&Hook_ShowingCardOnDeactivate, &origShowingCardOnDeactivate_);
        hookMethod("JunkZonesProgressService.ShouldSpawnCardBoxInZone/1", clsJunkZonesProgressService_, "ShouldSpawnCardBoxInZone", 1,
            (void*)&Hook_ShouldSpawnCardBox, &origShouldSpawnCardBox_);
        hookMethod("JunkZonesProgressService.ShouldSpawnCaseInZone/2", clsJunkZonesProgressService_, "ShouldSpawnCaseInZone", 2,
            (void*)&Hook_ShouldSpawnCase, &origShouldSpawnCase_);
        hookMethod("JunkZonesProgressService.ShouldSpawnCollectiblesInZone/3", clsJunkZonesProgressService_, "ShouldSpawnCollectiblesInZone", 3,
            (void*)&Hook_ShouldSpawnCollectibles, &origShouldSpawnColl_);
        hookMethod("PileItemSelector.SelectPalette/5", clsPileItemSelector_, "SelectPalette", 5,
            (void*)&Hook_SelectPalette, &origSelectPalette_);
        hookMethod("PileItemSelector.BuildComposition/4", clsPileItemSelector_, "BuildComposition", 4,
            (void*)&Hook_BuildComposition, &origBuildComposition_);
        hookMethod("JunkZoneController.ResolveCommonDataForNewSpawn/2", clsJunkZoneController_, "ResolveCommonDataForNewSpawn", 2,
            (void*)&Hook_ResolveCommonDataForNewSpawn, &origResolveCommon_);
        hookMethod("GameConfig.GetCommonDatasForSpawner/0", clsGameConfig_, "GetCommonDatasForSpawner", 0,
            (void*)&Hook_GetCommonDatasForSpawner, &origGetCommonDatasForSpawner_);
        hookMethod("CardsSettings.GetWeightedCard/2", clsCardsSettings_, "GetWeightedCard", 2,
            (void*)&Hook_GetWeightedCard, &origGetWeightedCard_);
    }

    bool IsUnityObjectAlive(void* obj) const {
        if (!Il2CppApi::IsValidPtr(obj)) return false;
        if (mUnityObjAlive_) {
            bool alive = false;
            if (seh::SafeCallBool1(mUnityObjAlive_, obj, alive)) return alive;
            return false;
        }
        return true;
    }

    bool ReadIntIntDict(void* dictObj, std::unordered_map<int32_t, int32_t>& outMap) const {
        outMap.clear();
        seh::DictLayout dl{};
        if (!seh::SafeGetDictLayout(dictObj, dl)) return false;
        if (!dl.entriesBase || dl.count <= 0) return true;
        for (int32_t i = 0; i < dl.count; ++i) {
            uint8_t* elem = dl.entriesBase + (size_t)i * (size_t)dl.elemSize;
            int32_t hc = -1;
            if (!seh::SafeRead(elem + dl.offHash, hc) || hc < 0) continue;
            int32_t k = 0, v = 0;
            if (seh::SafeRead(elem + dl.offKey, k) && seh::SafeRead(elem + dl.offVal, v)) {
                outMap[k] = v;
            }
        }
        return true;
    }

    void* FindServiceByClassName(const char* targetName) const {
        if (!fldAllServicesDict_) return nullptr;
        void* dictObj = nullptr;
        if (!seh::SafeFieldStaticGet(fldAllServicesDict_, &dictObj) || !Il2CppApi::IsValidPtr(dictObj)) {
            return nullptr;
        }
        seh::DictLayout dl{};
        if (!seh::SafeGetDictLayout(dictObj, dl) || !dl.entriesBase || dl.count <= 0) return nullptr;
        auto& api = Il2CppApi::Instance();
        for (int32_t i = 0; i < dl.count; ++i) {
            uint8_t* elem = dl.entriesBase + (size_t)i * (size_t)dl.elemSize;
            int32_t hc = -1;
            if (!seh::SafeRead(elem + dl.offHash, hc) || hc < 0) continue;
            Il2CppObject* valObj = nullptr;
            if (!seh::SafeRead(elem + dl.offVal, valObj)) continue;
            if (!Il2CppApi::IsValidPtr(valObj)) continue;
            Il2CppClass* klass = nullptr;
            if (!seh::SafeRead(&valObj->klass, klass) || !Il2CppApi::IsValidPtr(klass)) continue;
            const char* cname = api.class_get_name(klass);
            if (cname && strcmp(cname, targetName) == 0) {
                return valObj;
            }
        }
        return nullptr;
    }

    bool ReadRefListOrArray(void* colObj, std::vector<void*>& outItems) const {
        outItems.clear();
        void** elems = nullptr;
        int32_t count = 0;
        if (!seh::SafeGetRefArrayView(colObj, elems, count)) return false;
        if (!elems || count <= 0) return true;
        outItems.reserve((size_t)count);
        for (int32_t i = 0; i < count; ++i) {
            void* p = nullptr;
            if (seh::SafeRead(elems + i, p)) outItems.push_back(p);
        }
        return true;
    }

    bool TryGetPickupGalleryCountId(void* pickupData, int32_t& outGid) const {
        if (!Il2CppApi::IsValidPtr(pickupData)) return false;
        if (mPickupGetGalleryCountId_) {
            int32_t gid = 0;
            if (seh::SafeCallInt1(mPickupGetGalleryCountId_, pickupData, gid)) {
                outGid = gid;
                return true;
            }
        }
        if (offPickupId_ != (size_t)-1) {
            int32_t id = 0;
            if (seh::SafeRead((uint8_t*)pickupData + offPickupId_, id)) {
                outGid = id;
                return true;
            }
        }
        return false;
    }

    int32_t GetPickupGalleryCountId(void* pickupData) const {
        int32_t gid = 0;
        TryGetPickupGalleryCountId(pickupData, gid);
        return gid;
    }

    int32_t GetPickupPileSize(void* pickupData) const {
        int32_t sz = 0;
        if (Il2CppApi::IsValidPtr(pickupData) && offPickupPileSize_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)pickupData + offPickupPileSize_, sz);
        }
        return (sz == 1) ? 1 : 0; // 0=Small, 1=Big
    }

    std::string GetPickupName(void* pickupData) const {
        if (!Il2CppApi::IsValidPtr(pickupData) || offPickupName_ == (size_t)-1) return "?";
        Il2CppString* str = nullptr;
        if (!seh::SafeRead((uint8_t*)pickupData + offPickupName_, str) || !Il2CppApi::IsValidPtr(str)) return "?";
        std::string s = Il2CppApi::Instance().ReadIl2CppString(str);
        return s.empty() ? "?" : s;
    }

    static const char* ContentModeName(int32_t m) {
        switch (m) {
        case CM_Original: return "Original";
        case CM_BlueEdition: return "BlueEdition (DLC)";
        case CM_RedEdition: return "RedEdition (DLC)";
        default: return "Unknown";
        }
    }

    void LogDlcAndEnvironmentState() {
        bool hasDlc = false;
        int blueFigCnt = -1;
        int32_t mode = 0;

        if (mHasDlcIsInstalled_) {
            if (!seh::SafeCallBool0(mHasDlcIsInstalled_, hasDlc)) {
                KM_LOG_WARN("HasDLC.get_IsInstalled threw exception (safe degradation)");
            }
        }
        if (mEditionGetBlueFigures_) {
            void* arr = nullptr;
            if (seh::SafeCallPtr0(mEditionGetBlueFigures_, arr) && Il2CppApi::IsValidPtr(arr)) {
                blueFigCnt = (int)Il2CppApi::Instance().array_length((Il2CppArray*)arr);
            }
        }
        void* saveSvc = FindServiceByClassName("SaveService");
        if (saveSvc && offSaveMode_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)saveSvc + offSaveMode_, mode);
        }

        KM_LOG_INFO("DLC State: ContentMode=%d (%s) | HasDLC.IsInstalled=%d | EditionArtwork.BlueFigures=%d",
            mode, ContentModeName(mode), (int)hasDlc, blueFigCnt);

        std::lock_guard<std::mutex> lk(statsMtx_);
        stats_.contentMode = mode;
        stats_.hasDlcInstalled = hasDlc;
        stats_.blueFiguresCount = blueFigCnt;
    }

    void OnMainThreadTick(void* ppc) {
        livePpc_.store(ppc);

        if (!liveParamsService_.load() && offPpcParamsService_ != (size_t)-1) {
            void* ps = nullptr;
            if (seh::SafeRead((uint8_t*)ppc + offPpcParamsService_, ps) && Il2CppApi::IsValidPtr(ps)) {
                liveParamsService_.store(ps);
            }
        }

        if (dirtyShredderRadius_.exchange(false)) {
            ApplyShredderRadiusLive();
        }
        if (dirtyPlayerRadius_.exchange(false)) {
            ApplyPlayerRadiusLive();
        }
        if (pendingDrinkBeer_.exchange(false)) {
            ExecuteLegitimateVendingDrink(nullptr, "OverlayButton");
        }

        // Feature 8: Keep stamina topped up when infiniteStamina is enabled
        if (GetConfig().infiniteStamina || dirtyStaminaFill_.exchange(false)) {
            EnsureFullStaminaOnMainThread();
        }

        DWORD now = GetTickCount();

        // Features 9A/9B: Auto-Clean (F7) & Auto-Connect (F8) state machine
        StepAutoCleanTable(now);

        // Feature 10B: Auto-Upgrade Cards (3x -> Foil)
        StepAutoUpgradeCards(now);

        // Feature 11: World Item Spawner (e.g. 20x Nyanchi Crunchy CardBox in front of player)
        if (pendingSpawnRequest_.exchange(false)) {
            ExecuteSpawnItemsOnMainThread(pendingSpawnKind_.load(), pendingSpawnCount_.load());
        }

        if (forceStatsRefresh_.exchange(false) || (now - lastStatsTick_ >= 1000)) {
            lastStatsTick_ = now;
            RefreshLiveStats();
        }
    }

    void EnsureFullStaminaOnMainThread() {
        if (!GetConfig().infiniteStamina) return;
        void* ps = liveParamsService_.load();
        if (!Il2CppApi::IsValidPtr(ps)) ps = FindServiceByClassName("ParametersService");
        if (!Il2CppApi::IsValidPtr(ps) || !origGetUpgradeValue1_ || !mParamsGetValueFloat_ || !origParamsSetParameter_) return;

        float maxE = 0.0f, curE = 0.0f;
        if (!seh::SafeCallFloatThisInt(origGetUpgradeValue1_, ps, PT_EnergyLevel, maxE) || maxE <= 0.0f) return;
        if (!seh::SafeCallFloatThisInt(mParamsGetValueFloat_, ps, PT_Energy, curE)) return;
        if (curE < maxE - 0.05f) {
            seh::SafeCallSumParam(origParamsSetParameter_, ps, PT_Energy, maxE);
        }
    }

    void* ResolveLiveCleanTable() {
        void* ct = liveCleanTable_.load();
        if (IsUnityObjectAlive(ct)) return ct;
        void* gos = FindServiceByClassName("GameObjectsService");
        if (gos && mGameObjsGetCleanTable_) {
            if (seh::SafeCallPtr1(mGameObjsGetCleanTable_, gos, ct) && IsUnityObjectAlive(ct)) {
                liveCleanTable_.store(ct);
                return ct;
            }
        }
        return nullptr;
    }

    int32_t ReadAutoCleanPrice() const {
        void* cfgSvc = FindServiceByClassName("ConfigsService");
        void* gameCfg = nullptr;
        if (cfgSvc && offConfigsGame_ != (size_t)-1) seh::SafeRead((uint8_t*)cfgSvc + offConfigsGame_, gameCfg);
        if (Il2CppApi::IsValidPtr(gameCfg) && mGameCfgGetCleanTable_ && mCleanTableCfgGetAutoCleanPrice_) {
            void* ctCfg = nullptr;
            if (seh::SafeCallPtr1(mGameCfgGetCleanTable_, gameCfg, ctCfg) && Il2CppApi::IsValidPtr(ctCfg)) {
                int32_t p = 0;
                if (seh::SafeCallInt1(mCleanTableCfgGetAutoCleanPrice_, ctCfg, p) && p > 0) return p;
            }
        }
        return 100;
    }

    void StepAutoCleanTable(DWORD now) {
        int mode = autoCardMode_.load();
        if (mode == AUTO_CARD_NONE) return;
        if (now - lastAutoCardTick_ < 100) return;
        lastAutoCardTick_ = now;
        if (now < autoCardNextActionTick_) return;

        const char* tag = (mode == AUTO_CARD_CLEAN) ? "Clean" : "Connect";

        void* ct = ResolveLiveCleanTable();
        if (!ct) {
            StopAutoCard("CleanTable not found", "Стол карт не найден в сцене");
            return;
        }
        void* ps = liveParamsService_.load();
        if (!Il2CppApi::IsValidPtr(ps)) ps = FindServiceByClassName("ParametersService");
        if (!Il2CppApi::IsValidPtr(ps) || !mParamsGetValue_) {
            StopAutoCard("ParametersService unavailable", "Нет доступа к параметрам");
            return;
        }

        int32_t money = 0, dirtyCards = 0, dirtyParts = 0;
        seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_Money, money);
        seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_DirtyCardsCount, dirtyCards);
        seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_DirtyPartsCount, dirtyParts);

        uint8_t isInteractActive = 0;
        int32_t activeType = CTT_None;
        void* cleanCard = nullptr;
        void* connectParts = nullptr;
        void* view = nullptr;
        if (offCleanTableIsInteractActive_ != (size_t)-1) seh::SafeRead((uint8_t*)ct + offCleanTableIsInteractActive_, isInteractActive);
        if (offCleanTableActiveType_ != (size_t)-1) seh::SafeRead((uint8_t*)ct + offCleanTableActiveType_, activeType);
        if (offCleanTableCleanCard_ != (size_t)-1) seh::SafeRead((uint8_t*)ct + offCleanTableCleanCard_, cleanCard);
        if (offCleanTableConnectParts_ != (size_t)-1) seh::SafeRead((uint8_t*)ct + offCleanTableConnectParts_, connectParts);
        if (offCleanTableView_ != (size_t)-1) seh::SafeRead((uint8_t*)ct + offCleanTableView_, view);

        auto canStartClean = [&]() -> bool {
            if (!IsUnityObjectAlive(cleanCard) || !mCleanCardCanStart_) return dirtyCards > 0;
            bool ok = false;
            return seh::SafeCallBool1(mCleanCardCanStart_, cleanCard, ok) && ok;
        };
        auto canStartConnect = [&]() -> bool {
            if (!IsUnityObjectAlive(connectParts) || !mConnectPartsCanStart_) return false;
            bool ok = false;
            return seh::SafeCallBool1(mConnectPartsCanStart_, connectParts, ok) && ok;
        };

        // Case 0: Player not currently sitting at CleanTable -> enter it automatically if cards are available
        if (!isInteractActive) {
            if (mode == AUTO_CARD_CLEAN && !canStartClean()) {
                StopAutoCard("No dirty cards left", "Авто-очистка: нет грязных карт (0)");
                return;
            }
            if (mode == AUTO_CARD_CONNECT && !canStartConnect()) {
                StopAutoCard("Not enough card parts", "Авто-склейка: недостаточно частей (" + std::to_string(dirtyParts) + ")");
                return;
            }
            void* pcc = livePcc_.load();
            if (IsUnityObjectAlive(pcc) && mPccOpenCleanTable_) {
                KM_LOG_INFO("AutoCard[%s]: entering CleanTable automatically (dirtyCards=%d, dirtyParts=%d, money=%d)",
                    tag, dirtyCards, dirtyParts, money);
                seh::SafeCallVoid2Ptr(mPccOpenCleanTable_, pcc, ct);
                autoCardNextActionTick_ = now + 400;
            } else {
                SetLastStatus("Подойдите и откройте стол карт (E)");
                autoCardNextActionTick_ = now + 500;
            }
            return;
        }

        // Case 1: Reward card preview (ShowingCardView) is currently active & visible -> press "В коллекцию"
        // Note: CleanTable._activeType stays CTT_CleanCard/CTT_ConnectParts during card preview, so check
        // ShowingCardView's live isActiveAndEnabled state (clears stale/pooled references automatically).
        void* scv = liveShowingCardView_.load();
        bool scvActive = false;
        if (IsUnityObjectAlive(scv)) {
            if (mBehaviourIsActiveAndEnabled_) {
                seh::SafeCallBool1(mBehaviourIsActiveAndEnabled_, scv, scvActive);
            } else {
                scvActive = true;
            }
            if (!scvActive) {
                liveShowingCardView_.compare_exchange_strong(scv, nullptr);
            }
        } else if (scv != nullptr) {
            liveShowingCardView_.compare_exchange_strong(scv, nullptr);
        }

        if (scvActive && mShowingCardHandleToCollection_) {
            if (mCleanTableHasOpenedTutorView_) {
                bool tutorOpen = false;
                if (seh::SafeCallBool0(mCleanTableHasOpenedTutorView_, tutorOpen) && tutorOpen) {
                    if (now - lastTutorWarnTick_ > 2000) {
                        lastTutorWarnTick_ = now;
                        KM_LOG_INFO("AutoCard[%s]: waiting for tutorial popup to close", tag);
                        SetLastStatus("Закройте всплывающую подсказку для продолжения");
                    }
                    return;
                }
            }
            DWORD actTick = showingCardActivatedTick_.load();
            if (now - actTick < 220) return; // let entry animation settle
            uint8_t blocked = 0;
            if (offShowingCardInputBlocked_ != (size_t)-1) {
                seh::SafeRead((uint8_t*)scv + offShowingCardInputBlocked_, blocked);
            }
            if (blocked != 0) return;

            bool ok = seh::SafeCallVoid1(mShowingCardHandleToCollection_, scv);
            int done = autoCardProcessed_.fetch_add(1) + 1;
            KM_LOG_INFO("AutoCard[%s]: HandleToCollectionPressed ok=%d (#%d | activeType=%d dirtyCards=%d dirtyParts=%d money=%d)",
                tag, (int)ok, done, activeType, dirtyCards, dirtyParts, money);
            SetLastStatus(std::string(mode == AUTO_CARD_CLEAN ? "Авто-очистка (F7): карт " : "Авто-склейка (F8): карт ") + std::to_string(done));
            autoCardNextActionTick_ = now + 280;
            forceStatsRefresh_.store(true);
            return;
        }

        // Case 2: CleanTable menu is shown (activeType == None) -> start next card or finish!
        if (activeType == CTT_None) {
            if (mode == AUTO_CARD_CLEAN) {
                if (!canStartClean()) {
                    StopAutoCard("All dirty cards cleaned",
                        "Авто-очистка завершена! Карт: " + std::to_string(autoCardProcessed_.load()));
                    return;
                }
                int32_t price = ReadAutoCleanPrice();
                if (money < price) {
                    StopAutoCard("Not enough money for AutoClean",
                        "Авто-очистка: мало денег (" + std::to_string(money) + " < " + std::to_string(price) + ")");
                    return;
                }
                if (mCleanTableClean_) {
                    seh::SafeCallVoid1(mCleanTableClean_, ct);
                    KM_LOG_INFO("AutoCard[Clean]: CleanTable.Clean() started (dirtyCards=%d money=%d)", dirtyCards, money);
                    autoCardNextActionTick_ = now + 250;
                }
            } else if (mode == AUTO_CARD_CONNECT) {
                if (!canStartConnect()) {
                    StopAutoCard("All torn cards connected",
                        "Авто-склейка завершена! Карт: " + std::to_string(autoCardProcessed_.load()));
                    return;
                }
                if (mCleanTableConnect_) {
                    seh::SafeCallVoid1(mCleanTableConnect_, ct);
                    KM_LOG_INFO("AutoCard[Connect]: CleanTable.Connect() started (dirtyParts=%d money=%d)", dirtyParts, money);
                    autoCardNextActionTick_ = now + 250;
                }
            }
            return;
        }

        // Check blocking views (pause menu, tutorials, etc.) before triggering auto action
        if (mCleanTableHasBlockingView_) {
            bool blocking = false;
            if (seh::SafeCallBool1(mCleanTableHasBlockingView_, ct, blocking) && blocking) return;
        }

        // Case 3: Dirty card is on table (activeType == CleanCard)
        if (activeType == CTT_CleanCard) {
            if (mode == AUTO_CARD_CONNECT) {
                if (mCleanTableStopActiveActivity_) seh::SafeCallVoid1(mCleanTableStopActiveActivity_, ct);
                if (mCleanTableConnect_) seh::SafeCallVoid1(mCleanTableConnect_, ct);
                autoCardNextActionTick_ = now + 300;
                return;
            }
            bool canAuto = false;
            if (IsUnityObjectAlive(cleanCard) && mCleanCardCanAutoClean_) {
                seh::SafeCallBool1(mCleanCardCanAutoClean_, cleanCard, canAuto);
            }
            if (!canAuto) return; // animation in progress or card still arriving

            int32_t price = ReadAutoCleanPrice();
            if (money < price) {
                StopAutoCard("Not enough money for AutoClean",
                    "Авто-очистка: не хватает денег (" + std::to_string(money) + " < " + std::to_string(price) + ")");
                return;
            }
            if (mCleanTableAutoClean_) {
                seh::SafeCallVoid1(mCleanTableAutoClean_, ct);
                KM_LOG_INFO("AutoCard[Clean]: CleanTable.AutoClean() triggered (price=%d money=%d)", price, money);
                autoCardNextActionTick_ = now + 350;
                forceStatsRefresh_.store(true);
            }
            return;
        }

        // Case 4: Torn card parts are on table (activeType == ConnectParts)
        if (activeType == CTT_ConnectParts) {
            if (mode == AUTO_CARD_CLEAN) {
                if (mCleanTableStopActiveActivity_) seh::SafeCallVoid1(mCleanTableStopActiveActivity_, ct);
                if (mCleanTableClean_) seh::SafeCallVoid1(mCleanTableClean_, ct);
                autoCardNextActionTick_ = now + 300;
                return;
            }
            if (!IsUnityObjectAlive(connectParts)) return;

            // Avoid re-triggering while auto-connect tween is already running
            if (IsUnityObjectAlive(view) && offCleanTableViewAutoConnectUsed_ != (size_t)-1) {
                uint8_t used = 0;
                if (seh::SafeRead((uint8_t*)view + offCleanTableViewAutoConnectUsed_, used) && used != 0) return;
            }
            if (offConnectPartsActiveParts_ != (size_t)-1) {
                void* parts = nullptr;
                if (!seh::SafeRead((uint8_t*)connectParts + offConnectPartsActiveParts_, parts) || !IsUnityObjectAlive(parts)) {
                    return; // parts still spawning
                }
                if (offCardPartsIsAutoConnecting_ != (size_t)-1) {
                    uint8_t autoConn = 0;
                    if (seh::SafeRead((uint8_t*)parts + offCardPartsIsAutoConnecting_, autoConn) && autoConn != 0) return;
                }
            }

            int32_t price = 0;
            if (mConnectPartsAutoConnectPrice_) {
                seh::SafeCallInt1(mConnectPartsAutoConnectPrice_, connectParts, price);
            }
            if (price < 0) price = 0;
            if (money < price) {
                StopAutoCard("Not enough money for AutoConnect",
                    "Авто-склейка: не хватает денег (" + std::to_string(money) + " < " + std::to_string(price) + ")");
                return;
            }
            if (mCleanTableAutoConnect_) {
                seh::SafeCallVoid1(mCleanTableAutoConnect_, ct);
                KM_LOG_INFO("AutoCard[Connect]: CleanTable.AutoConnect() triggered (price=%d money=%d)", price, money);
                autoCardNextActionTick_ = now + 350;
                forceStatsRefresh_.store(true);
            }
            return;
        }
    }

    void* ResolveLiveTrashCan() {
        void* tc = liveTrashCan_.load();
        if (IsUnityObjectAlive(tc)) return tc;
        void* gos = FindServiceByClassName("GameObjectsService");
        if (gos && mGameObjsGetTrashCan_) {
            if (seh::SafeCallPtr1(mGameObjsGetTrashCan_, gos, tc) && IsUnityObjectAlive(tc)) {
                liveTrashCan_.store(tc);
                return tc;
            }
        }
        return nullptr;
    }

    void* ResolveLiveVending() {
        void* v = liveVending_.load();
        if (IsUnityObjectAlive(v)) return v;
        void* gos = FindServiceByClassName("GameObjectsService");
        if (gos && mGameObjsGetVending_) {
            if (seh::SafeCallPtr1(mGameObjsGetVending_, gos, v) && IsUnityObjectAlive(v)) {
                liveVending_.store(v);
                return v;
            }
        }
        return nullptr;
    }

    void ApplyShredderRadiusLive() {
        void* tc = ResolveLiveTrashCan();
        if (!tc || !origTrashCanHandleParam_) {
            KM_LOG_WARN("ApplyShredderRadiusLive: TrashCan not found yet (will apply once loaded)");
            return;
        }
        float beforeR = -1.0f, afterR = -1.0f;
        void* col = nullptr;
        if (offTrashMagnetCollider_ != (size_t)-1 && mSphereColGetRadius_) {
            if (seh::SafeRead((uint8_t*)tc + offTrashMagnetCollider_, col) && IsUnityObjectAlive(col)) {
                seh::SafeCallFloat1(mSphereColGetRadius_, col, beforeR);
            }
        }
        seh::SafeCallVoidThisInt(origTrashCanHandleParam_, tc, PT_MagnetLevel);
        if (offTrashMagnetCollider_ != (size_t)-1 && mSphereColGetRadius_) {
            if (seh::SafeRead((uint8_t*)tc + offTrashMagnetCollider_, col) && IsUnityObjectAlive(col)) {
                seh::SafeCallFloat1(mSphereColGetRadius_, col, afterR);
            }
        }
        KM_LOG_INFO("TrashCan._magnetCollider.radius updated: %.3f -> %.3f (mult=%.2fx)",
            beforeR, afterR, GetConfig().shredderRadiusMult);
    }

    void ApplyPlayerRadiusLive() {
        void* prc = livePrc_.load();
        if (!IsUnityObjectAlive(prc)) {
            KM_LOG_WARN("ApplyPlayerRadiusLive: PlayerRaycastController not captured yet");
            return;
        }
        ModConfig c = GetConfig();
        float beforeRad = -1.0f, afterRad = -1.0f;
        float beforeDist = -1.0f, afterDist = -1.0f;
        if (offPrcRadius_ != (size_t)-1) seh::SafeRead((uint8_t*)prc + offPrcRadius_, beforeRad);
        if (offPrcJunkDistance_ != (size_t)-1) seh::SafeRead((uint8_t*)prc + offPrcJunkDistance_, beforeDist);

        if (origPrcHandleParam_) {
            seh::SafeCallVoidThisInt(origPrcHandleParam_, prc, PT_RadiusLevel);
        }
        if (offPrcJunkDistance_ != (size_t)-1) {
            if (origPrcJunkDistance_ <= 0.0f && beforeDist > 0.0f) {
                origPrcJunkDistance_ = beforeDist;
            }
            if (origPrcJunkDistance_ > 0.0f) {
                float newDist = (c.playerRadiusMult > 1.001f)
                    ? origPrcJunkDistance_ * (1.0f + (c.playerRadiusMult - 1.0f) * 0.5f)
                    : origPrcJunkDistance_;
                seh::SafeWrite((uint8_t*)prc + offPrcJunkDistance_, newDist);
            }
        }
        if (offPrcRadius_ != (size_t)-1) seh::SafeRead((uint8_t*)prc + offPrcRadius_, afterRad);
        if (offPrcJunkDistance_ != (size_t)-1) seh::SafeRead((uint8_t*)prc + offPrcJunkDistance_, afterDist);
        KM_LOG_INFO("PlayerRaycastController updated: _radius %.3f -> %.3f | _junkDistance %.3f -> %.3f (mult=%.2fx)",
            beforeRad, afterRad, beforeDist, afterDist, c.playerRadiusMult);
    }

    int32_t ReadBeerAchievementCount() const {
        void* saveSvc = FindServiceByClassName("SaveService");
        if (!saveSvc || offSaveGlobal_ == (size_t)-1 || offGlobalBeerCount_ == (size_t)-1) return -1;
        void* gs = nullptr;
        if (!seh::SafeRead((uint8_t*)saveSvc + offSaveGlobal_, gs) || !Il2CppApi::IsValidPtr(gs)) return -1;
        int32_t v = -1;
        seh::SafeRead((uint8_t*)gs + offGlobalBeerCount_, v);
        return v;
    }

    bool ExecuteLegitimateVendingDrink(void* explicitVending, const char* source) {
        void* ppc = livePpc_.load();
        if (!IsUnityObjectAlive(ppc)) {
            KM_LOG_WARN("BeerDrink[%s]: PlayerPickupController not ready", source);
            SetLastStatus("Пиво: игрок ещё не загружен");
            return true;
        }
        void* ps = liveParamsService_.load();
        if (!Il2CppApi::IsValidPtr(ps)) ps = FindServiceByClassName("ParametersService");
        void* vend = explicitVending ? explicitVending : ResolveLiveVending();
        if (!Il2CppApi::IsValidPtr(ps) || !IsUnityObjectAlive(vend)) {
            KM_LOG_WARN("BeerDrink[%s]: Vending or ParametersService unavailable", source);
            SetLastStatus("Пиво: автомат не найден в сцене");
            return true;
        }
        if (!mParamsGetValue_ || !mParamsSumParameter_ || !mVendingGetCost_ || !mPpcDrinkEnergy0_) {
            KM_LOG_ERROR("BeerDrink[%s]: Required methods missing", source);
            return true;
        }

        if (offPpcCantDrink_ != (size_t)-1) {
            uint8_t cant = 0;
            if (seh::SafeRead((uint8_t*)ppc + offPpcCantDrink_, cant) && cant != 0) {
                KM_LOG_INFO("BeerDrink[%s]: Skipped (_cantDrink=true, animation in progress)", source);
                SetLastStatus("Пиво: дождитесь окончания анимации");
                return true;
            }
        }

        int32_t moneyBefore = 0;
        float cost = 0.0f;
        if (!seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_Money, moneyBefore) ||
            !seh::SafeCallFloat1(mVendingGetCost_, vend, cost)) {
            KM_LOG_ERROR("BeerDrink[%s]: Failed reading money/cost", source);
            return true;
        }
        if ((float)moneyBefore < cost) {
            KM_LOG_INFO("BeerDrink[%s]: Not enough money (%d < %.1f)", source, moneyBefore, cost);
            SetLastStatus("Пиво: не хватает денег (" + std::to_string(moneyBefore) + " < " + std::to_string((int)cost) + ")");
            return false;
        }

        int32_t bottlesBefore = 0, drinkLevel = 0;
        seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_EnergyBottle, bottlesBefore);
        seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_DrinkLevel, drinkLevel);
        int32_t beerCountBefore = ReadBeerAchievementCount();

        // 1. Deduct legitimate vending price
        seh::SafeCallSumParam(mParamsSumParameter_, ps, PT_Money, -cost);

        // 2. Push drinkLevel into _storedDrinkLevels
        if (offPpcStoredDrinkLevels_ != (size_t)-1) {
            void* levelsList = nullptr;
            if (seh::SafeRead((uint8_t*)ppc + offPpcStoredDrinkLevels_, levelsList) && Il2CppApi::IsValidPtr(levelsList)) {
                seh::SafeInvokeIntListAdd(levelsList, drinkLevel);
            }
        }

        // 3. Add 1 EnergyBottle and call legitimate PlayerPickupController.DrinkEnergy()
        seh::SafeCallSumParam(mParamsSumParameter_, ps, PT_EnergyBottle, 1.0f);
        bool ok = seh::SafeCallVoid1(mPpcDrinkEnergy0_, ppc);

        int32_t moneyAfter = 0, bottlesAfter = 0;
        seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_Money, moneyAfter);
        seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_EnergyBottle, bottlesAfter);
        int32_t beerCountAfter = ReadBeerAchievementCount();

        KM_LOG_INFO("BeerDrink[%s] %s: cost=%.1f money %d->%d | bottles %d->%d | drinkLvl=%d | beerAchCount %d->%d",
            source, ok ? "SUCCESS" : "FAILED", cost, moneyBefore, moneyAfter, bottlesBefore, bottlesAfter, drinkLevel, beerCountBefore, beerCountAfter);
        SetLastStatus("Пиво выпито! Ачивка: " + std::to_string(beerCountAfter));
        forceStatsRefresh_.store(true);
        return true;
    }

    void RefreshLiveStats() {
        LiveStatsSnapshot snap;
        {
            std::lock_guard<std::mutex> lk(statsMtx_);
            snap = stats_;
        }
        ModConfig cfg = GetConfig();

        if (mHasDlcIsInstalled_) seh::SafeCallBool0(mHasDlcIsInstalled_, snap.hasDlcInstalled);
        if (mEditionGetBlueFigures_) {
            void* arr = nullptr;
            if (seh::SafeCallPtr0(mEditionGetBlueFigures_, arr) && Il2CppApi::IsValidPtr(arr)) {
                snap.blueFiguresCount = (int)Il2CppApi::Instance().array_length((Il2CppArray*)arr);
            } else {
                snap.blueFiguresCount = -1;
            }
        }

        void* saveSvc = FindServiceByClassName("SaveService");
        void* session = nullptr;
        if (saveSvc) {
            if (offSaveMode_ != (size_t)-1) seh::SafeRead((uint8_t*)saveSvc + offSaveMode_, snap.contentMode);
            if (offSaveSession_ != (size_t)-1) seh::SafeRead((uint8_t*)saveSvc + offSaveSession_, session);
            snap.beerAchCount = ReadBeerAchievementCount();
        }
        snap.inSession = Il2CppApi::IsValidPtr(session);

        void* ps = liveParamsService_.load();
        if (!Il2CppApi::IsValidPtr(ps)) ps = FindServiceByClassName("ParametersService");
        if (Il2CppApi::IsValidPtr(ps) && mParamsGetValue_) {
            seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_Money, snap.money);
            seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_BagCount, snap.bagCount);
            seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_DirtyCardsCount, snap.dirtyCards);
            seh::SafeCallIntThisInt(mParamsGetValue_, ps, PT_DirtyPartsCount, snap.dirtyParts);
            if (mParamsGetValueFloat_) {
                seh::SafeCallFloatThisInt(mParamsGetValueFloat_, ps, PT_Energy, snap.energyCur);
            }
            if (origGetUpgradeValue1_) {
                seh::SafeCallFloatThisInt(origGetUpgradeValue1_, ps, PT_EnergyLevel, snap.energyMax);
            }
            if (origGetUpgradeValueInt1_) {
                if (cfg.infiniteBag) snap.bagCapacity = cfg.bagSafeLimit;
                else seh::SafeCallIntThisInt(origGetUpgradeValueInt1_, ps, PT_BagLevel, snap.bagCapacity);
            }
        }
        snap.autoCardMode = autoCardMode_.load();
        snap.autoCardProcessed = autoCardProcessed_.load();

        void* tc = ResolveLiveTrashCan();
        if (tc && offTrashMagnetCollider_ != (size_t)-1 && mSphereColGetRadius_) {
            void* col = nullptr;
            if (seh::SafeRead((uint8_t*)tc + offTrashMagnetCollider_, col) && IsUnityObjectAlive(col)) {
                seh::SafeCallFloat1(mSphereColGetRadius_, col, snap.shredderRadius);
            }
        }
        void* prc = livePrc_.load();
        if (IsUnityObjectAlive(prc) && offPrcRadius_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)prc + offPrcRadius_, snap.playerRadius);
        }

        void* cfgSvc = FindServiceByClassName("ConfigsService");
        void* gameCfg = nullptr;
        if (cfgSvc && offConfigsGame_ != (size_t)-1) seh::SafeRead((uint8_t*)cfgSvc + offConfigsGame_, gameCfg);

        if (Il2CppApi::IsValidPtr(session) && Il2CppApi::IsValidPtr(gameCfg) && mGameCfgBuildAvailCommons_ && offSessGalleryCounts_ != (size_t)-1) {
            void* dictObj = nullptr;
            seh::SafeRead((uint8_t*)session + offSessGalleryCounts_, dictObj);
            std::unordered_map<int32_t, int32_t> counts;
            if (ReadIntIntDict(dictObj, counts)) {
                void* availList = nullptr;
                if (seh::SafeCallPtr1(mGameCfgBuildAvailCommons_, gameCfg, availList)) {
                    std::vector<void*> items;
                    if (ReadRefListOrArray(availList, items)) {
                        int32_t sessVer = 999999;
                        if (offSessCatalogVer_ != (size_t)-1) seh::SafeRead((uint8_t*)session + offSessCatalogVer_, sessVer);

                        int total = 0, under = 0, underInVer = 0, overVer = 0, minC = INT32_MAX, minId = -1;
                        std::string minName;
                        std::unordered_map<void*, bool> availSet;
                        std::vector<TrashCatalogEntry> newCatalog;
                        std::unordered_set<int32_t> seenCatalogIds;
                        for (void* pd : items) {
                            if (!IsUnityObjectAlive(pd)) continue;
                            availSet[pd] = true;
                            int32_t rawId = 0, gid = 0;
                            bool hasRaw = (offPickupId_ != (size_t)-1) && seh::SafeRead((uint8_t*)pd + offPickupId_, rawId);
                            if (!TryGetPickupGalleryCountId(pd, gid)) {
                                if (!hasRaw) continue;
                                gid = rawId;
                            }
                            int32_t cnt = counts.count(gid) ? counts[gid] : ((hasRaw && counts.count(rawId)) ? counts[rawId] : 0);

                            // Add every valid common item (with prefab) to selector catalog (text/IDs only)
                            bool hasPref = true;
                            if (offPickupPrefab_ != (size_t)-1) {
                                void* pref = nullptr;
                                hasPref = seh::SafeRead((uint8_t*)pd + offPickupPrefab_, pref) && IsUnityObjectAlive(pref);
                            }
                            int32_t jt = JT_Common;
                            if (offPickupJunkType_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupJunkType_, jt);
                            if (hasPref && jt == JT_Common && seenCatalogIds.insert(hasRaw ? rawId : gid).second) {
                                std::string disp = GetPickupName(pd);
                                const std::string pfx = "Trash/trash_name_";
                                if (disp.rfind(pfx, 0) == 0) disp = disp.substr(pfx.size());
                                newCatalog.push_back({ hasRaw ? rawId : gid, gid, cnt, GetPickupPileSize(pd), disp });
                            }

                            bool excl = false;
                            if (mAchIsGalleryExcluded_ && seh::SafeCallBool2(mAchIsGalleryExcluded_, gameCfg, pd, excl) && excl) continue;
                            int32_t pver = 0;
                            if (offPickupCatalogVer_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupCatalogVer_, pver);
                            if (pver > sessVer) ++overVer;

                            ++total;
                            if (cnt < cfg.smartTrashThreshold) {
                                ++under;
                                if (pver <= sessVer) ++underInVer;
                            }
                            if (cnt < minC) {
                                minC = cnt;
                                minId = gid;
                                minName = GetPickupName(pd);
                            }
                        }
                        std::sort(newCatalog.begin(), newCatalog.end(), [](const TrashCatalogEntry& a, const TrashCatalogEntry& b) {
                            return _stricmp(a.displayName.c_str(), b.displayName.c_str()) < 0;
                        });
                        {
                            std::lock_guard<std::mutex> lk(catalogMtx_);
                            trashCatalog_ = std::move(newCatalog);
                        }
                        snap.totalCommonTypes = total;
                        snap.underThresholdCount = under;
                        snap.minCount = (total > 0) ? minC : -1;
                        snap.minTypeId = minId;
                        snap.minTypeName = minName;

                        if (lastDiagSession_ != session || lastDiagMode_ != snap.contentMode) {
                            lastDiagSession_ = session;
                            lastDiagMode_ = snap.contentMode;
                            LogCatalogAndCollectibleDiagnostics(session, saveSvc, gameCfg, snap.contentMode,
                                sessVer, counts, availSet, items, cfg.smartTrashThreshold);
                        }
                    }
                }
            }
        }

        // Feature 10: Standard cards / non-Foil / pending swaps telemetry
        void* cardsSettings = nullptr;
        void* pcc = livePcc_.load();
        if (IsUnityObjectAlive(pcc) && offPccCardsSettings_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)pcc + offPccCardsSettings_, cardsSettings);
        }
        if (!Il2CppApi::IsValidPtr(cardsSettings) && Il2CppApi::IsValidPtr(gameCfg) && offGameCfgCardsSettings_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)gameCfg + offGameCfgCardsSettings_, cardsSettings);
        }
        if (Il2CppApi::IsValidPtr(cardsSettings) && offCardsSettingsCards_ != (size_t)-1) {
            std::unordered_set<int32_t> foilIds;
            CollectPlayerFoilCardIds(foilIds);
            void* arrObj = nullptr;
            if (seh::SafeRead((uint8_t*)cardsSettings + offCardsSettingsCards_, arrObj) && Il2CppApi::IsValidPtr(arrObj)) {
                std::vector<void*> allCards;
                if (ReadRefListOrArray(arrObj, allCards)) {
                    std::unordered_set<int32_t> stdIds;
                    int nonFoil = 0;
                    for (void* pd : allCards) {
                        int32_t cid = 0, setType = -1;
                        if (!IsStandardCardPickup(pd, cid, setType)) continue;
                        if (!stdIds.insert(cid).second) continue;
                        if (foilIds.count(cid) == 0) ++nonFoil;
                    }
                    snap.totalStandardCards = (int)stdIds.size();
                    snap.nonFoilCardsCount = nonFoil;
                }
            }
            snap.pendingCardSwaps = CountAvailableCardSwaps();
            if (!loggedCardCatalogDiag_ && snap.totalStandardCards > 0 && IsUnityObjectAlive(pcc)) {
                loggedCardCatalogDiag_ = true;
                KM_LOG_INFO("CardCatalogDiag: standardCards=%d foilOwned=%zu nonFoilRemaining=%d pendingSwaps=%d",
                    snap.totalStandardCards, foilIds.size(), snap.nonFoilCardsCount, snap.pendingCardSwaps);
            }
        }

        std::lock_guard<std::mutex> lk(statsMtx_);
        stats_ = snap;
    }

    // -------------------------------------------------------------------------
    // FEATURE 10: SMART CARD DROP (NON-FOIL ONLY) & AUTO-UPGRADE CARDS (3x->FOIL)
    // -------------------------------------------------------------------------
    bool IsStandardCardPickup(void* pd, int32_t& outCardId, int32_t& outSetType) const {
        if (!IsUnityObjectAlive(pd) || offPickupId_ == (size_t)-1 ||
            offPickupCardData_ == (size_t)-1 || offCardDataSetType_ == (size_t)-1) {
            return false;
        }
        void* cd = nullptr;
        if (!seh::SafeRead((uint8_t*)pd + offPickupCardData_, cd) || !Il2CppApi::IsValidPtr(cd)) return false;
        int32_t st = -1;
        if (!seh::SafeRead((uint8_t*)cd + offCardDataSetType_, st)) return false;
        if (st < 0 || st > 4) return false; // 0..4 = Blue,Light,Red,Dark,Battle; 5 = Limit (special)
        int32_t cid = 0;
        if (!seh::SafeRead((uint8_t*)pd + offPickupId_, cid)) return false;
        outCardId = cid;
        outSetType = st;
        return true;
    }

    bool CollectPlayerFoilCardIds(std::unordered_set<int32_t>& outFoilIds) const {
        outFoilIds.clear();
        void* pcc = livePcc_.load();
        if (!IsUnityObjectAlive(pcc) || offPccCardInfos_ == (size_t)-1 ||
            offCardInfoId_ == (size_t)-1 || offCardInfoQuality_ == (size_t)-1 || offCardInfoCount_ == (size_t)-1) {
            return false;
        }
        void* listObj = nullptr;
        if (!seh::SafeRead((uint8_t*)pcc + offPccCardInfos_, listObj) || !Il2CppApi::IsValidPtr(listObj)) {
            return false;
        }
        std::vector<void*> infos;
        if (!ReadRefListOrArray(listObj, infos)) return false;
        for (void* ci : infos) {
            if (!Il2CppApi::IsValidPtr(ci)) continue;
            int32_t q = 0, cnt = 0, id = 0;
            if (!seh::SafeRead((uint8_t*)ci + offCardInfoQuality_, q)) continue;
            if (!seh::SafeRead((uint8_t*)ci + offCardInfoCount_, cnt)) continue;
            if (q >= 4 && cnt > 0 && seh::SafeRead((uint8_t*)ci + offCardInfoId_, id)) {
                outFoilIds.insert(id);
            }
        }
        return true;
    }

    int CountAvailableCardSwaps() const {
        void* pcc = livePcc_.load();
        if (!IsUnityObjectAlive(pcc) || offPccCardInfos_ == (size_t)-1 ||
            offCardInfoQuality_ == (size_t)-1 || offCardInfoCount_ == (size_t)-1 || offCardInfoSet_ == (size_t)-1) {
            return 0;
        }
        void* listObj = nullptr;
        if (!seh::SafeRead((uint8_t*)pcc + offPccCardInfos_, listObj) || !Il2CppApi::IsValidPtr(listObj)) return 0;
        std::vector<void*> infos;
        if (!ReadRefListOrArray(listObj, infos)) return 0;

        // Simulate chained promotions per cardId so UI shows true total upgrades available!
        std::unordered_map<int32_t, int32_t[5]> byId;
        for (void* ci : infos) {
            if (!Il2CppApi::IsValidPtr(ci)) continue;
            int32_t id = 0, q = 0, cnt = 0, setT = 0;
            if (!seh::SafeRead((uint8_t*)ci + offCardInfoId_, id)) continue;
            if (!seh::SafeRead((uint8_t*)ci + offCardInfoQuality_, q)) continue;
            if (!seh::SafeRead((uint8_t*)ci + offCardInfoCount_, cnt)) continue;
            if (!seh::SafeRead((uint8_t*)ci + offCardInfoSet_, setT)) continue;
            if (setT < 0 || setT > 4 || q < 0 || q > 4 || cnt <= 0) continue;
            byId[id][q] += cnt;
        }
        int totalSwaps = 0;
        for (auto& kv : byId) {
            for (int q = 0; q < 4; ++q) {
                int s = kv.second[q] / 3;
                if (s > 0) {
                    totalSwaps += s;
                    kv.second[q + 1] += s;
                }
            }
        }
        return totalSwaps;
    }

    void StepAutoUpgradeCards(DWORD now) {
        bool manual = pendingUpgradeCardsManual_.exchange(false);
        bool triggered = pendingUpgradeCards_.exchange(false);
        bool autoOn = GetConfig().autoUpgradeCards;
        if (!manual && !triggered && !autoOn) return;
        if (!manual && !triggered && (now - lastAutoUpgradeTick_ < 600)) return;
        lastAutoUpgradeTick_ = now;

        void* pcc = livePcc_.load();
        if (!IsUnityObjectAlive(pcc)) {
            if (manual) SetLastStatus("Прокачка карт: коллекция ещё не загружена");
            return;
        }
        if (mPccGetIsCardDetailActive_) {
            bool detailActive = false;
            if (seh::SafeCallBool1(mPccGetIsCardDetailActive_, pcc, detailActive) && detailActive) {
                if (manual) SetLastStatus("Закройте карточку детально и нажмите F9 снова");
                return;
            }
        }
        uint8_t bookOpen = 0;
        if (offPccIsOpen_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)pcc + offPccIsOpen_, bookOpen);
        }
        if (!manual && bookOpen != 0) {
            return; // Automatic background mode waits until book is closed to avoid shifting pages under user
        }
        if (mPccHasAnySwapAvailable_) {
            bool hasAny = false;
            if (seh::SafeCallBool1(mPccHasAnySwapAvailable_, pcc, hasAny) && !hasAny) {
                if (manual) {
                    SetLastStatus("Прокачка карт: нет карт с 3+ повторами");
                    KM_LOG_INFO("AutoUpgradeCards[Manual]: HasAnySwapAvailable=false");
                }
                return;
            }
        }
        ExecuteUpgradeAllEligibleCards(pcc, manual ? "Manual-F9" : "Auto");
    }

    void ExecuteUpgradeAllEligibleCards(void* pcc, const char* source) {
        if (!clsCardInfo_ || !mGameEventsTakeCard_ || !mPccIsSwapAvailable_ ||
            offPccCardInfos_ == (size_t)-1 || offCardInfoSet_ == (size_t)-1 ||
            offCardInfoQuality_ == (size_t)-1 || offCardInfoId_ == (size_t)-1 || offCardInfoCount_ == (size_t)-1) {
            KM_LOG_WARN("AutoUpgradeCards[%s]: required class/fields/methods missing", source);
            return;
        }
        void* gameEvents = FindServiceByClassName("GameEventsService");
        if (!Il2CppApi::IsValidPtr(gameEvents)) {
            KM_LOG_WARN("AutoUpgradeCards[%s]: GameEventsService not found", source);
            return;
        }
        void* cardInfosList = nullptr;
        if (!seh::SafeRead((uint8_t*)pcc + offPccCardInfos_, cardInfosList) || !Il2CppApi::IsValidPtr(cardInfosList)) {
            return;
        }

        uint8_t bookOpen = 0;
        if (offPccIsOpen_ != (size_t)-1) seh::SafeRead((uint8_t*)pcc + offPccIsOpen_, bookOpen);

        constexpr int MAX_SWAPS_PER_RUN = 2000;
        int swapsDone = 0;
        int newFoils = 0;

        for (int iter = 0; iter < MAX_SWAPS_PER_RUN; ++iter) {
            std::vector<void*> infos;
            if (!ReadRefListOrArray(cardInfosList, infos) || infos.empty()) break;

            // Pick lowest-quality swappable CardInfo first so Torn -> Crumple -> Good -> Ideal -> Foil chains completely
            void* bestCi = nullptr;
            int32_t bestQ = 999;
            int32_t bestSet = 0, bestId = 0, bestCnt = 0;

            for (void* ci : infos) {
                if (!Il2CppApi::IsValidPtr(ci)) continue;
                bool avail = false;
                if (!seh::SafeCallBool2(mPccIsSwapAvailable_, pcc, ci, avail) || !avail) continue;
                int32_t q = 0, cnt = 0, id = 0, setT = 0;
                if (!seh::SafeRead((uint8_t*)ci + offCardInfoQuality_, q)) continue;
                if (!seh::SafeRead((uint8_t*)ci + offCardInfoCount_, cnt)) continue;
                if (!seh::SafeRead((uint8_t*)ci + offCardInfoId_, id)) continue;
                if (!seh::SafeRead((uint8_t*)ci + offCardInfoSet_, setT)) continue;
                if (cnt < 3 || q < 0 || q >= 4 || setT == 5) continue;
                if (q < bestQ) {
                    bestQ = q;
                    bestCi = ci;
                    bestSet = setT;
                    bestId = id;
                    bestCnt = cnt;
                }
            }
            if (!bestCi) break;

            // 1. Deduct 3 duplicates from source CardInfo; remove if count reaches 0
            int32_t remaining = bestCnt - 3;
            if (!seh::SafeWrite<int32_t>((uint8_t*)bestCi + offCardInfoCount_, remaining)) break;
            if (remaining <= 0) {
                seh::SafeRemoveRefFromList(cardInfosList, bestCi);
            }

            // 2. Allocate promoted CardInfo (Quality + 1, Count = 1)
            void* newCard = seh::SafeAllocObject(clsCardInfo_);
            if (!Il2CppApi::IsValidPtr(newCard)) {
                // Rollback deduction on allocation failure
                seh::SafeWrite<int32_t>((uint8_t*)bestCi + offCardInfoCount_, bestCnt);
                KM_LOG_ERROR("AutoUpgradeCards[%s]: il2cpp_object_new(CardInfo) failed!", source);
                break;
            }
            int32_t nextQ = bestQ + 1;
            seh::SafeWrite<int32_t>((uint8_t*)newCard + offCardInfoSet_, bestSet);
            seh::SafeWrite<int32_t>((uint8_t*)newCard + offCardInfoQuality_, nextQ);
            seh::SafeWrite<int32_t>((uint8_t*)newCard + offCardInfoId_, bestId);
            seh::SafeWrite<int32_t>((uint8_t*)newCard + offCardInfoCount_, 1);

            // 3. Dispatch legitimate GameEventsService.TakeCard(newCard)
            //    -> HandleTakeCardTable merges into _cardInfos, records Foil achievements, checks sets & swap state
            if (!seh::SafeCallVoid2Ptr(mGameEventsTakeCard_, gameEvents, newCard)) {
                KM_LOG_ERROR("AutoUpgradeCards[%s]: GameEventsService.TakeCard threw exception!", source);
                break;
            }

            // 4. If album book is open, refresh active 3D card item on page if present
            if (bookOpen != 0 && mPccReplaceActiveCardItem_) {
                std::vector<void*> updatedInfos;
                if (ReadRefListOrArray(cardInfosList, updatedInfos)) {
                    for (void* uci : updatedInfos) {
                        if (!Il2CppApi::IsValidPtr(uci)) continue;
                        int32_t uid = 0, uq = -1;
                        if (seh::SafeRead((uint8_t*)uci + offCardInfoId_, uid) &&
                            seh::SafeRead((uint8_t*)uci + offCardInfoQuality_, uq) &&
                            uid == bestId && uq == nextQ) {
                            seh::SafeCallVoid3Ptr(mPccReplaceActiveCardItem_, pcc, bestCi, uci);
                            break;
                        }
                    }
                }
            }

            ++swapsDone;
            if (nextQ == 4) ++newFoils;
        }

        if (swapsDone > 0) {
            if (mPccSave_) seh::SafeCallVoid1(mPccSave_, pcc);
            if (mPccRefreshSwapAvail_) seh::SafeCallVoid1(mPccRefreshSwapAvail_, pcc);
            KM_LOG_INFO("AutoUpgradeCards[%s]: SUCCESS swaps=%d newFoils=%d bookOpen=%d",
                source, swapsDone, newFoils, (int)bookOpen);
            std::string msg = "Прокачано карт: " + std::to_string(swapsDone);
            if (newFoils > 0) msg += " (новых Foil: " + std::to_string(newFoils) + ")";
            SetLastStatus(msg);
            forceStatsRefresh_.store(true);
        }
    }

    void LogCatalogAndCollectibleDiagnostics(
        void* session, void* saveSvc, void* gameCfg, int32_t mode, int32_t sessVer,
        const std::unordered_map<int32_t, int32_t>& counts,
        const std::unordered_map<void*, bool>& availSet,
        const std::vector<void*>& availItems,
        int32_t threshold)
    {
        std::vector<void*> rawCommons;
        if (offGameCfgCommonsData_ != (size_t)-1) {
            void* rawList = nullptr;
            if (seh::SafeRead((uint8_t*)gameCfg + offGameCfgCommonsData_, rawList)) {
                ReadRefListOrArray(rawList, rawCommons);
            }
        }

        int exclCnt = 0, overVerCnt = 0, mismatchIdCnt = 0, underAnyCnt = 0, notInAvailCnt = 0;
        struct DiagRow {
            int32_t id = 0, gid = 0, pver = 0, pct = 0, jt = -1, pileSize = 0;
            int32_t cntId = 0, cntGid = 0;
            bool excl = false, inAvail = false, hasPref = false;
            std::string name;
        };
        std::vector<DiagRow> allRows;
        const std::vector<void*>& src = rawCommons.empty() ? availItems : rawCommons;
        for (void* pd : src) {
            if (!IsUnityObjectAlive(pd)) continue;
            DiagRow r;
            if (offPickupId_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupId_, r.id);
            r.gid = GetPickupGalleryCountId(pd);
            r.pileSize = GetPickupPileSize(pd);
            if (offPickupCatalogVer_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupCatalogVer_, r.pver);
            if (offPickupSpawnPercent_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupSpawnPercent_, r.pct);
            if (offPickupJunkType_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupJunkType_, r.jt);
            if (offPickupPrefab_ != (size_t)-1) {
                void* pref = nullptr;
                r.hasPref = seh::SafeRead((uint8_t*)pd + offPickupPrefab_, pref) && IsUnityObjectAlive(pref);
            }
            if (mAchIsGalleryExcluded_) seh::SafeCallBool2(mAchIsGalleryExcluded_, gameCfg, pd, r.excl);
            r.inAvail = availSet.count(pd) > 0;
            r.cntId = counts.count(r.id) ? counts.at(r.id) : 0;
            r.cntGid = counts.count(r.gid) ? counts.at(r.gid) : 0;
            r.name = GetPickupName(pd);

            if (r.excl) ++exclCnt;
            if (r.pver > sessVer) ++overVerCnt;
            if (r.id != r.gid) ++mismatchIdCnt;
            if (!r.inAvail) ++notInAvailCnt;
            if (!r.excl && (r.cntId < threshold || r.cntGid < threshold)) ++underAnyCnt;
            allRows.push_back(std::move(r));
        }

        KM_LOG_INFO("TrashCatalogDiag: mode=%s sessVer=%d dictEntries=%zu rawCommons=%zu availCommons=%zu notInAvail=%d excl=%d pver>sessVer=%d id!=gid=%d underAny<%d=%d",
            ContentModeName(mode), sessVer, counts.size(), rawCommons.size(), availItems.size(),
            notInAvailCnt, exclCnt, overVerCnt, mismatchIdCnt, threshold, underAnyCnt);

        std::sort(allRows.begin(), allRows.end(), [](const DiagRow& a, const DiagRow& b) {
            return (std::min)(a.cntId, a.cntGid) < (std::min)(b.cntId, b.cntGid);
        });

        int logged = 0;
        for (const auto& r : allRows) {
            bool isUnder = (!r.excl && (r.cntId < threshold || r.cntGid < threshold));
            bool isSpecial = (r.id != r.gid || r.pver > sessVer || !r.inAvail || r.pct <= 0 || r.jt != JT_Common);
            if (isUnder || isSpecial || logged < 6) {
                KM_LOG_INFO("  TrashItem: id=%d gid=%d cntId=%d cntGid=%d size=%d pver=%d pct=%d jt=%d excl=%d avail=%d pref=%d name=\"%s\"",
                    r.id, r.gid, r.cntId, r.cntGid, r.pileSize, r.pver, r.pct, r.jt, (int)r.excl, (int)r.inAvail, (int)r.hasPref, r.name.c_str());
                if (++logged >= 25) break;
            }
        }

        // Collectible (Figure) state diagnostics (text/IDs only)
        if (offGameCfgCollectibleSettings_ != (size_t)-1) {
            void* collSettings = nullptr;
            seh::SafeRead((uint8_t*)gameCfg + offGameCfgCollectibleSettings_, collSettings);
            bool canPile = false, hasColl = false, hasAssign = false;
            int32_t limit = -1, spawned = -1, assignedZone = -99, targetOrd = -99, goalCnt = -99;
            uint8_t blocked = 0;
            if (saveSvc && mSaveCanSpawnPileColl_) seh::SafeCallBool1(mSaveCanSpawnPileColl_, saveSvc, canPile);
            if (Il2CppApi::IsValidPtr(collSettings)) {
                if (mCollHasCollectibles_) seh::SafeCallBool1(mCollHasCollectibles_, collSettings, hasColl);
                if (mJzpsGetCollPileLimit_) seh::SafeCallInt1(mJzpsGetCollPileLimit_, collSettings, limit);
                if (mJzpsGetCollPileSpawned_) seh::SafeCallInt2(mJzpsGetCollPileSpawned_, collSettings, session, spawned);
            }
            if (mJzpsHasCollAssign_) seh::SafeCallBool1(mJzpsHasCollAssign_, session, hasAssign);
            if (offSessCollAssignedZone_ != (size_t)-1) seh::SafeRead((uint8_t*)session + offSessCollAssignedZone_, assignedZone);
            if (offSessCollTargetOrder_ != (size_t)-1) seh::SafeRead((uint8_t*)session + offSessCollTargetOrder_, targetOrd);
            if (offSessCollGoalCount_ != (size_t)-1) seh::SafeRead((uint8_t*)session + offSessCollGoalCount_, goalCnt);
            if (offSessCollBlocked_ != (size_t)-1) seh::SafeRead((uint8_t*)session + offSessCollBlocked_, blocked);

            int totalCfg = 0, reservedCfg = 0, unreservedCfg = 0;
            if (Il2CppApi::IsValidPtr(collSettings) && mCollGetCollectibles_) {
                void* arr = nullptr;
                if (seh::SafeCallPtr1(mCollGetCollectibles_, collSettings, arr)) {
                    std::vector<void*> colls;
                    if (ReadRefListOrArray(arr, colls)) {
                        for (void* pd : colls) {
                            if (!IsUnityObjectAlive(pd)) continue;
                            ++totalCfg;
                            int32_t cid = -1;
                            if (offPickupId_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupId_, cid);
                            bool res = false;
                            if (mJzpsIsCollReserved_) seh::SafeCallBoolPtrInt(mJzpsIsCollReserved_, session, cid, res);
                            if (res) ++reservedCfg; else ++unreservedCfg;
                        }
                    }
                }
            }
            KM_LOG_INFO("CollectibleDiag: mode=%s canPile=%d hasColl=%d spawned=%d/%d hasAssign=%d assignedZone=%d targetOrd=%d goal=%d blocked=%d cfgTotal=%d reserved=%d unreserved=%d",
                ContentModeName(mode), (int)canPile, (int)hasColl, spawned, limit, (int)hasAssign,
                assignedZone, targetOrd, goalCnt, (int)blocked, totalCfg, reservedCfg, unreservedCfg);
        }
    }

    // -------------------------------------------------------------------------
    // HOOK DETOURS
    // -------------------------------------------------------------------------
    static float Hook_GetUpgradeValue1(void* self, int32_t levelType) {
        auto& g = Instance();
        g.liveParamsService_.store(self);
        float orig = origGetUpgradeValue1_(self, levelType);
        ModConfig c = g.GetConfig();

        switch (levelType) {
        case PT_PowerLevel:
            if (c.gatherSpeedMult > 1.001f && orig > 0.0f) {
                return std::clamp(orig * c.gatherSpeedMult, 0.1f, 1000.0f);
            }
            break;
        case PT_BagLevel:
            if (c.infiniteBag) {
                return (float)c.bagSafeLimit;
            }
            break;
        case PT_MagnetLevel:
            if (c.shredderRadiusMult > 1.001f) {
                float baseVal = (orig > 0.01f) ? orig : 1.5f;
                return baseVal * c.shredderRadiusMult;
            }
            break;
        case PT_RadiusLevel:
            if (c.playerRadiusMult > 1.001f) {
                float baseVal = (orig > 0.01f) ? orig : 0.25f;
                return baseVal * c.playerRadiusMult;
            }
            break;
        default:
            break;
        }
        return orig;
    }

    static int32_t Hook_GetUpgradeValueInt1(void* self, int32_t levelType) {
        auto& g = Instance();
        g.liveParamsService_.store(self);
        if (levelType == PT_BagLevel) {
            ModConfig c = g.GetConfig();
            if (c.infiniteBag) return c.bagSafeLimit;
        }
        return origGetUpgradeValueInt1_(self, levelType);
    }

    static void Hook_ParamsSumParameter(void* self, int32_t paramType, float delta) {
        auto& g = Instance();
        g.liveParamsService_.store(self);
        if (paramType == PT_Energy && delta < 0.0f && g.GetConfig().infiniteStamina) {
            return; // Block stamina drain completely
        }
        origParamsSumParameter_(self, paramType, delta);
    }

    static void Hook_ParamsSumParameterNoEvent(void* self, int32_t paramType, float delta) {
        auto& g = Instance();
        g.liveParamsService_.store(self);
        if (paramType == PT_Energy && delta < 0.0f && g.GetConfig().infiniteStamina) {
            return; // Block silent stamina drain
        }
        origParamsSumParameterNoEvent_(self, paramType, delta);
    }

    static void Hook_ParamsSetParameter(void* self, int32_t paramType, float value) {
        auto& g = Instance();
        g.liveParamsService_.store(self);
        if (paramType == PT_Energy && g.GetConfig().infiniteStamina && origGetUpgradeValue1_) {
            float maxE = 0.0f;
            if (seh::SafeCallFloatThisInt(origGetUpgradeValue1_, self, PT_EnergyLevel, maxE) && maxE > 0.0f && value < maxE) {
                value = maxE;
            }
        }
        origParamsSetParameter_(self, paramType, value);
    }

    static void Hook_PpcUpdate(void* self) {
        origPpcUpdate_(self);
        Instance().OnMainThreadTick(self);
    }

    static void Hook_PccUpdate(void* self) {
        auto& g = Instance();
        if (g.livePcc_.load() != self) {
            g.livePcc_.store(self);
            KM_LOG_INFO("Captured PlayerCollectionController @ 0x%llX", (unsigned long long)(uintptr_t)self);
        }
        origPccUpdate_(self);
        // Also drive auto-card & auto-upgrade state machines here in case PlayerPickupController is disabled
        DWORD now = GetTickCount();
        g.StepAutoCleanTable(now);
        g.StepAutoUpgradeCards(now);
        if (g.pendingSpawnRequest_.exchange(false)) {
            g.ExecuteSpawnItemsOnMainThread(g.pendingSpawnKind_.load(), g.pendingSpawnCount_.load());
        }
    }

    static void Hook_CleanTableClose(void* self) {
        auto& g = Instance();
        g.liveCleanTable_.store(self);
        if (g.autoCardMode_.load() != AUTO_CARD_NONE) {
            g.StopAutoCard("CleanTable closed by player", "Авто-обработка остановлена (выход со стола)");
        }
        origCleanTableClose_(self);
    }

    static void Hook_ShowingCardOnActivate(void* self) {
        auto& g = Instance();
        g.liveShowingCardView_.store(self);
        g.showingCardActivatedTick_.store(GetTickCount());
        origShowingCardOnActivate_(self);
    }

    static void Hook_ShowingCardOnDeactivate(void* self) {
        auto& g = Instance();
        if (g.liveShowingCardView_.load() == self) {
            g.liveShowingCardView_.store(nullptr);
        }
        origShowingCardOnDeactivate_(self);
    }

    static void Hook_PrcOnBehaviourStart(void* self, void* character) {
        auto& g = Instance();
        g.livePrc_.store(self);
        origPrcOnBehStart_(self, character);
        if (g.offPrcJunkDistance_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)self + g.offPrcJunkDistance_, g.origPrcJunkDistance_);
        }
        if (g.GetConfig().playerRadiusMult > 1.001f) {
            g.dirtyPlayerRadius_.store(true);
        }
        KM_LOG_INFO("Captured PlayerRaycastController @ 0x%llX (origJunkDist=%.3f)",
            (unsigned long long)(uintptr_t)self, g.origPrcJunkDistance_);
    }

    static void Hook_PrcCheckInteractables(void* self) {
        auto& g = Instance();
        void* prev = g.livePrc_.load();
        if (prev != self) {
            g.livePrc_.store(self);
            if (g.offPrcJunkDistance_ != (size_t)-1 && g.origPrcJunkDistance_ <= 0.0f) {
                seh::SafeRead((uint8_t*)self + g.offPrcJunkDistance_, g.origPrcJunkDistance_);
            }
            if (g.GetConfig().playerRadiusMult > 1.001f) {
                g.dirtyPlayerRadius_.store(true);
            }
            KM_LOG_INFO("Captured PlayerRaycastController (via CheckInteractables) @ 0x%llX (origJunkDist=%.3f)",
                (unsigned long long)(uintptr_t)self, g.origPrcJunkDistance_);
        }
        origPrcCheckInteractables_(self);
    }

    static void Hook_PrcHandleParamChanged(void* self, int32_t paramType) {
        Instance().livePrc_.store(self);
        origPrcHandleParam_(self, paramType);
    }

    static void Hook_TrashCanStart(void* self) {
        auto& g = Instance();
        g.liveTrashCan_.store(self);
        origTrashCanStart_(self);
        if (g.GetConfig().shredderRadiusMult > 1.001f) {
            g.dirtyShredderRadius_.store(true);
        }
        KM_LOG_INFO("Captured TrashCan @ 0x%llX", (unsigned long long)(uintptr_t)self);
    }

    static void Hook_TrashCanHandleParamChanged(void* self, int32_t paramType) {
        Instance().liveTrashCan_.store(self);
        origTrashCanHandleParam_(self, paramType);
    }

    static void Hook_VendingInteract(void* self) {
        auto& g = Instance();
        g.liveVending_.store(self);
        if (g.GetConfig().drinkBeerDirectlyFromVending) {
            if (g.ExecuteLegitimateVendingDrink(self, "Vending.Interact")) {
                return;
            }
        }
        origVendingInteract_(self);
    }

    // Feature 2: Guaranteed CardBox (Nyanchi Crunchy)
    static bool Hook_ShouldSpawnCardBox(void* self, void* zone) {
        auto& g = Instance();
        bool orig = origShouldSpawnCardBox_(self, zone);
        if (orig || !g.GetConfig().guaranteeCardBox) return orig;

        if (!g.IsUnityObjectAlive(zone) || g.offZoneIsOpen_ == (size_t)-1 || g.offZoneId_ == (size_t)-1) return false;
        uint8_t isOpen = 0;
        int32_t zoneId = -1;
        if (!seh::SafeRead((uint8_t*)zone + g.offZoneIsOpen_, isOpen) || !isOpen) return false;
        if (!seh::SafeRead((uint8_t*)zone + g.offZoneId_, zoneId) || zoneId == g.lastForcedCardBoxZone_) return false;

        void* save = nullptr;
        int32_t openOrder = 0;
        if (g.mJzpsGetSessionSave_) seh::SafeCallPtr0(g.mJzpsGetSessionSave_, save);
        if (g.mJzpsGetOpenOrder_) seh::SafeCallInt1(g.mJzpsGetOpenOrder_, zone, openOrder);
        if (!Il2CppApi::IsValidPtr(save) || openOrder < 1 || openOrder > 7) {
            KM_LOG_INFO("GuaranteeCardBox: skipped zoneId=%d (openOrder=%d)", zoneId, openOrder);
            return false;
        }

        if (g.offSessCardBoxAssignedZone_ != (size_t)-1) {
            int32_t assigned = 0;
            if (seh::SafeRead((uint8_t*)save + g.offSessCardBoxAssignedZone_, assigned) &&
                assigned > 0 && assigned != zoneId && g.mJzpsResetCardBoxSel_) {
                seh::SafeCallVoid1(g.mJzpsResetCardBoxSel_, self);
            }
        }
        if (g.offSessCardBoxBlocked_ != (size_t)-1) seh::SafeWrite<uint8_t>((uint8_t*)save + g.offSessCardBoxBlocked_, 0);
        if (g.offSessCardBoxSpawnedOrders_ != (size_t)-1) {
            void* listObj = nullptr;
            if (seh::SafeRead((uint8_t*)save + g.offSessCardBoxSpawnedOrders_, listObj)) {
                seh::SafeRemoveFromIntListOrClear(listObj, openOrder, 2);
            }
        }
        if (g.offSessCardBoxGoalCount_ != (size_t)-1) seh::SafeWrite<int32_t>((uint8_t*)save + g.offSessCardBoxGoalCount_, 2);
        if (g.offSessCardBoxTargetOrder_ != (size_t)-1) seh::SafeWrite<int32_t>((uint8_t*)save + g.offSessCardBoxTargetOrder_, openOrder);

        g.lastForcedCardBoxZone_ = zoneId;
        bool res = origShouldSpawnCardBox_(self, zone);
        KM_LOG_INFO("GuaranteeCardBox (Nyanchi Crunchy): zoneId=%d openOrder=%d -> spawned=%d", zoneId, openOrder, (int)res);
        return res;
    }

    // Feature 2: Guaranteed Cosplay (Case)
    static bool Hook_ShouldSpawnCase(void* self, void* zone, void* settings) {
        auto& g = Instance();
        bool orig = origShouldSpawnCase_(self, zone, settings);
        if (orig || !g.GetConfig().guaranteeCosplay) return orig;

        if (!g.IsUnityObjectAlive(zone) || !Il2CppApi::IsValidPtr(settings)) return false;
        uint8_t isOpen = 0;
        if (g.offZoneIsOpen_ == (size_t)-1 || !seh::SafeRead((uint8_t*)zone + g.offZoneIsOpen_, isOpen) || !isOpen) return false;

        void* saveSvc = g.FindServiceByClassName("SaveService");
        if (saveSvc && g.mSaveCanSpawnCases_) {
            bool canSpawn = false;
            if (seh::SafeCallBool1(g.mSaveCanSpawnCases_, saveSvc, canSpawn) && !canSpawn) {
                KM_LOG_INFO("GuaranteeCosplay: CanSpawnCases=false for current ContentMode, skipping");
                return false;
            }
        }
        if (g.mCaseIsConfigured_) {
            bool configured = false;
            if (!seh::SafeCallBool1(g.mCaseIsConfigured_, settings, configured) || !configured) return false;
        }

        void* save = nullptr;
        if (g.mJzpsGetSessionSave_) seh::SafeCallPtr0(g.mJzpsGetSessionSave_, save);
        if (!Il2CppApi::IsValidPtr(save)) return false;

        int32_t maxSpawn = 0, delivered = 0, spawned = 0;
        if (g.mCaseGetMaxSpawnCount_) seh::SafeCallInt1(g.mCaseGetMaxSpawnCount_, settings, maxSpawn);
        if (g.offSessCaseDeliveredCount_ != (size_t)-1) seh::SafeRead((uint8_t*)save + g.offSessCaseDeliveredCount_, delivered);
        if (g.offSessCaseSpawnedCount_ != (size_t)-1) seh::SafeRead((uint8_t*)save + g.offSessCaseSpawnedCount_, spawned);
        if (maxSpawn > 0 && (delivered >= maxSpawn || spawned >= maxSpawn)) {
            KM_LOG_INFO("GuaranteeCosplay: all unique cosplays already spawned/delivered (delivered=%d spawned=%d max=%d), skipping",
                delivered, spawned, maxSpawn);
            return false;
        }
        if (g.mJzpsHasCaseAssign_) {
            bool hasAssign = false;
            if (seh::SafeCallBool1(g.mJzpsHasCaseAssign_, save, hasAssign) && hasAssign) {
                KM_LOG_INFO("GuaranteeCosplay: cosplay already assigned to an open zone, skipping duplicate");
                return false;
            }
        }

        int32_t zoneId = -1, openOrder = 0;
        if (g.offZoneId_ != (size_t)-1) seh::SafeRead((uint8_t*)zone + g.offZoneId_, zoneId);
        if (zoneId == g.lastForcedCaseZone_) return false;
        if (g.mJzpsGetOpenOrder_) seh::SafeCallInt1(g.mJzpsGetOpenOrder_, zone, openOrder);
        if (openOrder < 1 || openOrder > 7) return false;

        if (g.offSessCaseBlocked_ != (size_t)-1) seh::SafeWrite<uint8_t>((uint8_t*)save + g.offSessCaseBlocked_, 0);
        if (g.offSessCaseTargetOrder_ != (size_t)-1) seh::SafeWrite<int32_t>((uint8_t*)save + g.offSessCaseTargetOrder_, openOrder);

        g.lastForcedCaseZone_ = zoneId;
        bool res = origShouldSpawnCase_(self, zone, settings);
        KM_LOG_INFO("GuaranteeCosplay: zoneId=%d openOrder=%d (delivered=%d/%d) -> spawned=%d",
            zoneId, openOrder, delivered, maxSpawn, (int)res);
        return res;
    }

    // Feature 2: Guaranteed Figure (Collectible - works for both Base & Blue Edition BlueFigures!)
    static bool Hook_ShouldSpawnCollectibles(void* self, void* zone, void* settings, void** outPickupDatas) {
        auto& g = Instance();
        bool orig = origShouldSpawnColl_(self, zone, settings, outPickupDatas);
        if (orig || !g.GetConfig().guaranteeFigure) return orig;

        if (!g.IsUnityObjectAlive(zone) || !Il2CppApi::IsValidPtr(settings)) return false;
        uint8_t isOpen = 0;
        if (g.offZoneIsOpen_ == (size_t)-1 || !seh::SafeRead((uint8_t*)zone + g.offZoneIsOpen_, isOpen) || !isOpen) return false;

        void* saveSvc = g.FindServiceByClassName("SaveService");
        int32_t mode = 0;
        if (saveSvc && g.offSaveMode_ != (size_t)-1) seh::SafeRead((uint8_t*)saveSvc + g.offSaveMode_, mode);
        if (saveSvc && g.mSaveCanSpawnPileColl_) {
            bool canSpawn = false;
            if (seh::SafeCallBool1(g.mSaveCanSpawnPileColl_, saveSvc, canSpawn) && !canSpawn) {
                KM_LOG_INFO("GuaranteeFigure: CanSpawnPileCollectibles=false (mode=%s), skipping", ContentModeName(mode));
                return false;
            }
        }
        if (g.mCollHasCollectibles_) {
            bool hasColl = false;
            if (!seh::SafeCallBool1(g.mCollHasCollectibles_, settings, hasColl) || !hasColl) {
                KM_LOG_INFO("GuaranteeFigure: HasCollectibles=false (mode=%s), skipping", ContentModeName(mode));
                return false;
            }
        }

        void* save = nullptr;
        if (g.mJzpsGetSessionSave_) seh::SafeCallPtr0(g.mJzpsGetSessionSave_, save);
        if (!Il2CppApi::IsValidPtr(save)) return false;

        int32_t limit = 0, spawned = 0;
        if (g.mJzpsGetCollPileLimit_) seh::SafeCallInt1(g.mJzpsGetCollPileLimit_, settings, limit);
        if (g.mJzpsGetCollPileSpawned_) seh::SafeCallInt2(g.mJzpsGetCollPileSpawned_, settings, save, spawned);
        if (limit <= 0 || spawned >= limit) {
            KM_LOG_INFO("GuaranteeFigure: all unique pile figures already spawned/collected (%d/%d, mode=%s), skipping",
                spawned, limit, ContentModeName(mode));
            return false;
        }

        int32_t zoneId = -1, openOrder = 0;
        if (g.offZoneId_ != (size_t)-1) seh::SafeRead((uint8_t*)zone + g.offZoneId_, zoneId);
        if (zoneId == g.lastForcedCollZone_) return false;
        if (g.mJzpsGetOpenOrder_) seh::SafeCallInt1(g.mJzpsGetOpenOrder_, zone, openOrder);
        if (openOrder < 1 || openOrder > 7) return false;

        // If a figure was assigned to another zone, reset selection so this pile can receive an unreserved figure too!
        if (g.mJzpsHasCollAssign_ && g.mJzpsResetCollSel_) {
            bool hasAssign = false;
            int32_t assignedZone = -1;
            if (g.offSessCollAssignedZone_ != (size_t)-1) seh::SafeRead((uint8_t*)save + g.offSessCollAssignedZone_, assignedZone);
            if (seh::SafeCallBool1(g.mJzpsHasCollAssign_, save, hasAssign) && hasAssign && assignedZone != zoneId) {
                seh::SafeCallVoid1(g.mJzpsResetCollSel_, self);
                KM_LOG_INFO("GuaranteeFigure: reset stale assignment (assignedZone=%d -> zoneId=%d)", assignedZone, zoneId);
            }
        }

        if (g.offSessCollBlocked_ != (size_t)-1) seh::SafeWrite<uint8_t>((uint8_t*)save + g.offSessCollBlocked_, 0);
        if (g.offSessCollSpawnedOrders_ != (size_t)-1) {
            void* listObj = nullptr;
            if (seh::SafeRead((uint8_t*)save + g.offSessCollSpawnedOrders_, listObj)) {
                seh::SafeRemoveFromIntListOrClear(listObj, openOrder, 2);
            }
        }
        if (g.offSessCollGoalCount_ != (size_t)-1) seh::SafeWrite<int32_t>((uint8_t*)save + g.offSessCollGoalCount_, 2);
        if (g.offSessCollTargetOrder_ != (size_t)-1) seh::SafeWrite<int32_t>((uint8_t*)save + g.offSessCollTargetOrder_, openOrder);

        g.lastForcedCollZone_ = zoneId;
        bool res = origShouldSpawnColl_(self, zone, settings, outPickupDatas);

        std::string pickedDesc = "none";
        if (res && outPickupDatas && Il2CppApi::IsValidPtr(*outPickupDatas)) {
            std::vector<void*> picked;
            if (g.ReadRefListOrArray(*outPickupDatas, picked) && !picked.empty()) {
                int32_t pid = g.GetPickupGalleryCountId(picked[0]);
                pickedDesc = "id=" + std::to_string(pid) + " name=\"" + g.GetPickupName(picked[0]) + "\"";
            }
        }
        KM_LOG_INFO("GuaranteeFigure: zoneId=%d openOrder=%d mode=%s (%d/%d) -> spawned=%d (%s)",
            zoneId, openOrder, ContentModeName(mode), spawned, limit, (int)res, pickedDesc.c_str());
        return res;
    }

    // Helper: Find specific common PickupData by id or galleryId in active session catalog
    void* FindAvailableCommonPickupById(void* gameCfg, int32_t targetId) const {
        if (targetId == 0 || !mGameCfgBuildAvailCommons_) return nullptr;
        if (!Il2CppApi::IsValidPtr(gameCfg)) {
            void* cfgSvc = FindServiceByClassName("ConfigsService");
            if (cfgSvc && offConfigsGame_ != (size_t)-1) seh::SafeRead((uint8_t*)cfgSvc + offConfigsGame_, gameCfg);
        }
        if (!Il2CppApi::IsValidPtr(gameCfg)) return nullptr;
        void* availList = nullptr;
        if (!seh::SafeCallPtr1(mGameCfgBuildAvailCommons_, gameCfg, availList)) return nullptr;
        std::vector<void*> items;
        if (!ReadRefListOrArray(availList, items)) return nullptr;
        for (void* pd : items) {
            if (!IsUnityObjectAlive(pd)) continue;
            if (offPickupPrefab_ != (size_t)-1) {
                void* pref = nullptr;
                if (!seh::SafeRead((uint8_t*)pd + offPickupPrefab_, pref) || !IsUnityObjectAlive(pref)) continue;
            }
            int32_t rawId = 0, gid = 0;
            bool hasRaw = (offPickupId_ != (size_t)-1) && seh::SafeRead((uint8_t*)pd + offPickupId_, rawId);
            bool hasGid = TryGetPickupGalleryCountId(pd, gid);
            if ((hasRaw && rawId == targetId) || (hasGid && gid == targetId)) {
                return pd;
            }
        }
        return nullptr;
    }

    // Feature 11: World Item Spawner (spawns pickups legitimately in a neat grid in front of player)
    void ExecuteSpawnItemsOnMainThread(int32_t kind, int32_t count) {
        count = std::clamp(count, 1, 50);
        void* ppc = livePpc_.load();
        if (!IsUnityObjectAlive(ppc)) {
            SetLastStatus("Спавнер: игрок ещё не загружен");
            KM_LOG_WARN("ItemSpawner: PlayerPickupController not ready");
            return;
        }
        if (!miObjectInstantiatePosRot_ || !mComponentGetTransform_ || !miTransformGetPos_ ||
            !miTransformGetForward_ || !miTransformGetRight_ || !mPickupSetData_) {
            SetLastStatus("Спавнер: не найдены методы спавна");
            KM_LOG_ERROR("ItemSpawner: required Unity/Pickup methods missing");
            return;
        }

        void* cfgSvc = FindServiceByClassName("ConfigsService");
        void* gameCfg = nullptr;
        if (cfgSvc && offConfigsGame_ != (size_t)-1) seh::SafeRead((uint8_t*)cfgSvc + offConfigsGame_, gameCfg);
        if (!Il2CppApi::IsValidPtr(gameCfg)) {
            SetLastStatus("Спавнер: GameConfig недоступен");
            return;
        }

        void* saveSvc = FindServiceByClassName("SaveService");
        void* session = nullptr;
        if (saveSvc && offSaveSession_ != (size_t)-1) seh::SafeRead((uint8_t*)saveSvc + offSaveSession_, session);

        void* targetPd = nullptr;
        void* caseSettings = nullptr;
        bool isCosplayCase = false;
        const char* kindLabel = "Item";
        std::string itemLabelRu = "предмет";

        switch (kind) {
        case SPAWN_CARDBOX: {
            kindLabel = "CardBox";
            itemLabelRu = "коробок Nyanchi Crunchy";
            void* cbSettings = nullptr;
            if (offGameCfgCardBoxSettings_ != (size_t)-1 &&
                seh::SafeRead((uint8_t*)gameCfg + offGameCfgCardBoxSettings_, cbSettings) &&
                Il2CppApi::IsValidPtr(cbSettings) && offCardBoxSettingsData_ != (size_t)-1) {
                seh::SafeRead((uint8_t*)cbSettings + offCardBoxSettingsData_, targetPd);
            }
            break;
        }
        case SPAWN_DIRTY_CARD: {
            kindLabel = "DirtyCard";
            itemLabelRu = "грязных карт";
            void* cs = nullptr;
            if (offGameCfgCardsSettings_ != (size_t)-1 &&
                seh::SafeRead((uint8_t*)gameCfg + offGameCfgCardsSettings_, cs) &&
                Il2CppApi::IsValidPtr(cs) && offCardsSettingsJunkCard_ != (size_t)-1) {
                void* jcs = nullptr;
                if (seh::SafeRead((uint8_t*)cs + offCardsSettingsJunkCard_, jcs) && Il2CppApi::IsValidPtr(jcs)) {
                    auto* obj = (Il2CppObject*)jcs;
                    size_t offPd = Il2CppApi::Instance().GetFieldOffset(obj->klass, "_pickupData");
                    if (offPd != (size_t)-1) seh::SafeRead((uint8_t*)jcs + offPd, targetPd);
                }
            }
            break;
        }
        case SPAWN_CARD_PART: {
            kindLabel = "CardPart";
            itemLabelRu = "обрывков карт";
            void* cs = nullptr;
            if (offGameCfgCardsSettings_ != (size_t)-1 &&
                seh::SafeRead((uint8_t*)gameCfg + offGameCfgCardsSettings_, cs) &&
                Il2CppApi::IsValidPtr(cs) && offCardsSettingsDirtyPart_ != (size_t)-1) {
                void* dps = nullptr;
                if (seh::SafeRead((uint8_t*)cs + offCardsSettingsDirtyPart_, dps) && Il2CppApi::IsValidPtr(dps)) {
                    auto* obj = (Il2CppObject*)dps;
                    size_t offPd = Il2CppApi::Instance().GetFieldOffset(obj->klass, "_pickupData");
                    if (offPd != (size_t)-1) seh::SafeRead((uint8_t*)dps + offPd, targetPd);
                }
            }
            break;
        }
        case SPAWN_COSPLAY_CASE: {
            kindLabel = "CosplayCase";
            itemLabelRu = "косплей-кейсов";
            if (saveSvc && mSaveCanSpawnCases_) {
                bool canCases = false;
                if (seh::SafeCallBool1(mSaveCanSpawnCases_, saveSvc, canCases) && !canCases) {
                    SetLastStatus("Косплей-кейсы недоступны в этом режиме");
                    KM_LOG_INFO("ItemSpawner[CosplayCase]: CanSpawnCases=false");
                    return;
                }
            }
            if (offGameCfgCaseSettings_ != (size_t)-1 &&
                seh::SafeRead((uint8_t*)gameCfg + offGameCfgCaseSettings_, caseSettings) &&
                Il2CppApi::IsValidPtr(caseSettings) && offCaseSettingsPickupData_ != (size_t)-1) {
                seh::SafeRead((uint8_t*)caseSettings + offCaseSettingsPickupData_, targetPd);
                isCosplayCase = true;
            }
            break;
        }
        case SPAWN_FIGURE: {
            kindLabel = "Figure";
            itemLabelRu = "фигурок";
            void* collSettings = nullptr;
            if (offGameCfgCollectibleSettings_ != (size_t)-1 &&
                seh::SafeRead((uint8_t*)gameCfg + offGameCfgCollectibleSettings_, collSettings) &&
                Il2CppApi::IsValidPtr(collSettings) && mCollGetCollectibles_) {
                void* arr = nullptr;
                if (seh::SafeCallPtr1(mCollGetCollectibles_, collSettings, arr)) {
                    std::vector<void*> colls;
                    if (ReadRefListOrArray(arr, colls)) {
                        for (void* pd : colls) {
                            if (!IsUnityObjectAlive(pd)) continue;
                            if (!targetPd) targetPd = pd;
                            int32_t cid = -1;
                            if (offPickupId_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + offPickupId_, cid);
                            bool res = false;
                            if (session && mJzpsIsCollReserved_ && seh::SafeCallBoolPtrInt(mJzpsIsCollReserved_, session, cid, res) && !res) {
                                targetPd = pd;
                                break;
                            }
                        }
                    }
                }
            }
            break;
        }
        case SPAWN_PINNED_TRASH: {
            kindLabel = "PinnedTrash";
            itemLabelRu = "ед. выбранного мусора";
            ModConfig cfg = GetConfig();
            if (cfg.pinnedTrashId != 0) {
                targetPd = FindAvailableCommonPickupById(gameCfg, cfg.pinnedTrashId);
            }
            if (!targetPd) {
                SetLastStatus("Сначала выберите тип мусора в п. 7!");
                return;
            }
            break;
        }
        default:
            break;
        }

        if (!IsUnityObjectAlive(targetPd) || offPickupPrefab_ == (size_t)-1) {
            SetLastStatus("Спавнер: предмет не найден в конфиге");
            KM_LOG_WARN("ItemSpawner[%s]: target PickupData invalid/null", kindLabel);
            return;
        }
        void* prefab = nullptr;
        if (!seh::SafeRead((uint8_t*)targetPd + offPickupPrefab_, prefab) || !IsUnityObjectAlive(prefab)) {
            SetLastStatus("Спавнер: у предмета нет префаба");
            KM_LOG_WARN("ItemSpawner[%s]: PickupData._prefab invalid/null", kindLabel);
            return;
        }

        // Determine spawn origin right in front of player (_dropPoint preferred, fallback to ppc.transform)
        void* refTransform = nullptr;
        if (offPpcDropPoint_ != (size_t)-1) {
            void* dp = nullptr;
            if (seh::SafeRead((uint8_t*)ppc + offPpcDropPoint_, dp) && IsUnityObjectAlive(dp)) {
                refTransform = dp;
            }
        }
        if (!refTransform) {
            seh::SafeCallPtr1(mComponentGetTransform_, ppc, refTransform);
        }
        if (!IsUnityObjectAlive(refTransform)) {
            SetLastStatus("Спавнер: не удалось получить позицию игрока");
            return;
        }

        seh::Vec3 origin{}, fwd{}, right{};
        if (!seh::SafeInvokeGetVec3(miTransformGetPos_, refTransform, origin)) return;
        if (!seh::SafeInvokeGetVec3(miTransformGetForward_, refTransform, fwd)) fwd = { 0.0f, 0.0f, 1.0f };
        if (!seh::SafeInvokeGetVec3(miTransformGetRight_, refTransform, right)) right = { 1.0f, 0.0f, 0.0f };

        // Project forward & right onto horizontal XZ plane so looking up/down never spawns underground
        fwd.y = 0.0f;
        float flen = std::sqrt(fwd.x * fwd.x + fwd.z * fwd.z);
        if (flen > 0.001f) { fwd.x /= flen; fwd.z /= flen; } else { fwd = { 0.0f, 0.0f, 1.0f }; }
        right.y = 0.0f;
        float rlen = std::sqrt(right.x * right.x + right.z * right.z);
        if (rlen > 0.001f) { right.x /= rlen; right.z /= rlen; } else { right = { 1.0f, 0.0f, 0.0f }; }

        int cols = (count <= 5) ? count : 5;
        float spacing = 0.55f;
        auto& api = Il2CppApi::Instance();

        int32_t caseDeliv = 0;
        if (isCosplayCase && session && offSessCaseDeliveredCount_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)session + offSessCaseDeliveredCount_, caseDeliv);
        }

        int spawnedOk = 0;
        for (int i = 0; i < count; ++i) {
            int col = i % cols;
            int row = (i / cols) % 4;
            int layer = i / (cols * 4);
            float lateral = (col - (cols - 1) * 0.5f) * spacing;
            float dist = 1.2f + row * spacing;
            float lift = 0.25f + layer * 0.50f;

            seh::Vec3 pos{
                origin.x + fwd.x * dist + right.x * lateral,
                origin.y + lift,
                origin.z + fwd.z * dist + right.z * lateral
            };
            seh::Quat rot{ 0.0f, 0.0f, 0.0f, 1.0f };

            void* inst = nullptr;
            if (!seh::SafeInvokeInstantiatePosRot(miObjectInstantiatePosRot_, prefab, pos, rot, inst) || !IsUnityObjectAlive(inst)) {
                continue;
            }

            seh::SafeCallVoid2Ptr(mPickupSetData_, inst, targetPd);

            bool isJunk = false;
            if (clsJunkPickup_ && api.class_is_subclass_of) {
                Il2CppClass* instCls = nullptr;
                if (seh::SafeRead(&((Il2CppObject*)inst)->klass, instCls) && Il2CppApi::IsValidPtr(instCls)) {
                    isJunk = (instCls == clsJunkPickup_) || api.class_is_subclass_of(instCls, clsJunkPickup_, false);
                }
            }
            if (isJunk) {
                if (isCosplayCase && caseSettings && mCaseGetSpawnTexture_ && mJunkPickupSetTexture_) {
                    void* tex = nullptr;
                    if (seh::SafeCallPtrThisInt(mCaseGetSpawnTexture_, caseSettings, caseDeliv + i, tex) && Il2CppApi::IsValidPtr(tex)) {
                        seh::SafeCallVoid2Ptr(mJunkPickupSetTexture_, inst, tex);
                    }
                }
                if (mJunkPickupShowRenders_) seh::SafeCallVoid1(mJunkPickupShowRenders_, inst);
                if (mJunkPickupInteractableEnable_) seh::SafeCallVoidThisBool(mJunkPickupInteractableEnable_, inst, true);
            }

            if (mPpcTrackPersistentPickup_) {
                seh::SafeCallVoid2Ptr(mPpcTrackPersistentPickup_, ppc, inst);
            }
            ++spawnedOk;
        }

        KM_LOG_INFO("ItemSpawner[%s]: spawned %d/%d of \"%s\" near (%.2f, %.2f, %.2f)",
            kindLabel, spawnedOk, count, GetPickupName(targetPd).c_str(), origin.x, origin.y, origin.z);
        SetLastStatus("Заспавнено: " + std::to_string(spawnedOk) + " " + itemLabelRu);
        forceStatsRefresh_.store(true);
    }

    // Feature 7: Smart Trash Spawner (< threshold) & Pin Specific Trash
    struct TrashCand {
        void* pickupData = nullptr;
        int32_t galleryId = 0;
        int32_t count = 0;
        int32_t pileSize = 0; // 0=Small, 1=Big
        std::string name;
    };

    static void* Hook_BuildComposition(void* palette, int32_t itemCount, float variation, void* randomObj) {
        void* result = origBuildComposition_(palette, itemCount, variation, randomObj);
        auto& g = Instance();
        ModConfig cfg = g.GetConfig();
        if (!cfg.pinTrashEnabled || cfg.pinnedTrashId == 0 || !Il2CppApi::IsValidPtr(result)) {
            return result;
        }
        void* targetPd = g.FindAvailableCommonPickupById(nullptr, cfg.pinnedTrashId);
        if (!targetPd) {
            KM_LOG_WARN("PinTrash[BuildComposition]: pinnedTrashId=%d not available in current session -> fallback", cfg.pinnedTrashId);
            return result;
        }
        std::vector<void*> origItems;
        if (!g.ReadRefListOrArray(result, origItems) || origItems.empty()) {
            return result;
        }
        std::vector<void*> pinnedList(origItems.size(), targetPd);
        if (seh::SafeReplaceRefList(result, pinnedList.data(), (int32_t)pinnedList.size())) {
            KM_LOG_INFO("PinTrash[BuildComposition]: replaced %zu/%zu items with id=%d (\"%s\")",
                pinnedList.size(), origItems.size(), cfg.pinnedTrashId, g.GetPickupName(targetPd).c_str());
        }
        return result;
    }

    static void* Hook_SelectPalette(void* catalog, int32_t count, void* history, void* collected, void* randomObj) {
        auto& g = Instance();
        ModConfig cfg = g.GetConfig();
        // Always let vanilla build a valid List<PickupData> first (never throws on small pools)
        void* result = origSelectPalette_(catalog, count, history, collected, randomObj);
        // When PinTrash is enabled, BuildComposition replaces 100% of items, so keep vanilla valid Small+Big palette here!
        if (cfg.pinTrashEnabled && cfg.pinnedTrashId != 0) {
            return result;
        }
        if (!cfg.smartTrashEnabled || !Il2CppApi::IsValidPtr(result)) {
            return result;
        }

        std::vector<void*> origItems;
        if (!g.ReadRefListOrArray(result, origItems) || origItems.empty()) {
            return result;
        }

        std::vector<void*> catItems;
        if (!g.ReadRefListOrArray(catalog, catItems) || catItems.empty()) {
            KM_LOG_WARN("SmartTrash[SelectPalette]: catalog unreadable/empty -> keeping vanilla palette");
            return result;
        }

        void* dictObj = collected;
        void* save = nullptr;
        if (g.mJzpsGetSessionSave_) seh::SafeCallPtr0(g.mJzpsGetSessionSave_, save);
        if (!Il2CppApi::IsValidPtr(dictObj) && Il2CppApi::IsValidPtr(save) && g.offSessGalleryCounts_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)save + g.offSessGalleryCounts_, dictObj);
        }

        std::unordered_map<int32_t, int32_t> counts;
        if (!Il2CppApi::IsValidPtr(dictObj) || !g.ReadIntIntDict(dictObj, counts)) {
            KM_LOG_WARN("SmartTrash[SelectPalette]: galleryPickupCounts unreadable -> keeping vanilla palette");
            return result;
        }

        void* cfgSvc = g.FindServiceByClassName("ConfigsService");
        void* gameCfg = nullptr;
        if (cfgSvc && g.offConfigsGame_ != (size_t)-1) seh::SafeRead((uint8_t*)cfgSvc + g.offConfigsGame_, gameCfg);
        int32_t sessVer = 999999;
        if (Il2CppApi::IsValidPtr(save) && g.offSessCatalogVer_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)save + g.offSessCatalogVer_, sessVer);
        }

        std::vector<TrashCand> allSmall, allBig;
        std::vector<TrashCand> underInVer, underAny;
        std::unordered_map<int32_t, bool> seenId;

        for (void* pd : catItems) {
            if (!g.IsUnityObjectAlive(pd)) continue;
            if (g.offPickupPrefab_ != (size_t)-1) {
                void* pref = nullptr;
                if (!seh::SafeRead((uint8_t*)pd + g.offPickupPrefab_, pref) || !g.IsUnityObjectAlive(pref)) continue;
            }
            if (g.offPickupSpawnPercent_ != (size_t)-1) {
                int32_t pct = 0;
                if (!seh::SafeRead((uint8_t*)pd + g.offPickupSpawnPercent_, pct) || pct <= 0) continue;
            }
            if (g.offPickupJunkType_ != (size_t)-1) {
                int32_t jt = -1;
                if (!seh::SafeRead((uint8_t*)pd + g.offPickupJunkType_, jt) || jt != JT_Common) continue;
            }
            if (gameCfg && g.mAchIsGalleryExcluded_) {
                bool excl = false;
                if (seh::SafeCallBool2(g.mAchIsGalleryExcluded_, gameCfg, pd, excl) && excl) continue;
            }

            // NOTE: PickupData._id / GalleryCountId are signed 32-bit hashes and CAN BE NEGATIVE!
            int32_t rawId = 0, gid = 0;
            bool hasRaw = (g.offPickupId_ != (size_t)-1) && seh::SafeRead((uint8_t*)pd + g.offPickupId_, rawId);
            if (!g.TryGetPickupGalleryCountId(pd, gid)) {
                if (!hasRaw) continue;
                gid = rawId;
            }
            if (seenId.count(gid)) continue;
            seenId[gid] = true;

            int32_t cur = counts.count(gid) ? counts[gid] : ((hasRaw && counts.count(rawId)) ? counts[rawId] : 0);
            int32_t psize = g.GetPickupPileSize(pd);
            TrashCand tc{ pd, gid, cur, psize, g.GetPickupName(pd) };
            if (psize == 1) allBig.push_back(tc);
            else allSmall.push_back(tc);

            bool inCatalogVer = true;
            if (g.offPickupCatalogVer_ != (size_t)-1) {
                int32_t pver = 0;
                if (seh::SafeRead((uint8_t*)pd + g.offPickupCatalogVer_, pver) && pver > sessVer) {
                    inCatalogVer = false;
                }
            }
            if (cur < cfg.smartTrashThreshold) {
                underAny.push_back(tc);
                if (inCatalogVer) underInVer.push_back(tc);
            }
        }

        size_t totalValid = allSmall.size() + allBig.size();
        std::vector<TrashCand>& under = !underInVer.empty() ? underInVer : underAny;

        if (under.empty()) {
            KM_LOG_INFO("SmartTrash[SelectPalette]: 0/%zu types < %d (sessVer=%d, all complete) -> fallback to vanilla random",
                totalValid, cfg.smartTrashThreshold, sessVer);
            return result;
        }

        // Split unfinished items by PileObjectSize (0=Small, 1=Big) because BuildComposition REQUIRES >=1 Small AND >=1 Big!
        std::vector<TrashCand> uSmall, uBig;
        for (const auto& tc : under) {
            if (tc.pileSize == 1) uBig.push_back(tc);
            else uSmall.push_back(tc);
        }

        static std::mt19937 rng{ std::random_device{}() };
        auto orderList = [&](std::vector<TrashCand>& vec) {
            std::shuffle(vec.begin(), vec.end(), rng);
            if (cfg.smartTrashStrategy == SMART_LOWEST_COUNT_FIRST) {
                std::stable_sort(vec.begin(), vec.end(),
                    [](const TrashCand& a, const TrashCand& b) { return a.count < b.count; });
            }
        };
        orderList(uSmall);
        orderList(uBig);

        size_t maxSlots = origItems.size();
        if (maxSlots < 2) maxSlots = 2;
        size_t wantSmall = (maxSlots + 1) / 2;
        size_t wantBig = maxSlots / 2;

        std::vector<TrashCand> chosen;
        bool usedFiller = false;

        if (!uSmall.empty() && !uBig.empty()) {
            // Best case: both sizes have unfinished items -> 100% unfinished palette, 0 completed items!
            size_t takeS = (std::min)(uSmall.size(), wantSmall);
            size_t takeB = (std::min)(uBig.size(), wantBig);
            // If one side has fewer than want*, fill leftover slots from the other unfinished side
            while (takeS + takeB < maxSlots) {
                if (takeS < uSmall.size()) ++takeS;
                else if (takeB < uBig.size()) ++takeB;
                else break;
            }
            for (size_t i = 0; i < takeS; ++i) chosen.push_back(uSmall[i]);
            for (size_t i = 0; i < takeB; ++i) chosen.push_back(uBig[i]);
        } else if (!uSmall.empty()) {
            // Only Small unfinished items left: BuildComposition requires >=1 Big item, so add 1 lowest-count Big filler
            size_t takeS = (std::min)(uSmall.size(), (maxSlots > 1) ? (maxSlots - 1) : 1);
            for (size_t i = 0; i < takeS; ++i) chosen.push_back(uSmall[i]);
            if (!allBig.empty()) {
                auto it = std::min_element(allBig.begin(), allBig.end(),
                    [](const TrashCand& a, const TrashCand& b) { return a.count < b.count; });
                chosen.push_back(*it);
                usedFiller = true;
            }
        } else if (!uBig.empty()) {
            // Only Big unfinished items left: BuildComposition requires >=1 Small item, so add 1 lowest-count Small filler
            size_t takeB = (std::min)(uBig.size(), (maxSlots > 1) ? (maxSlots - 1) : 1);
            for (size_t i = 0; i < takeB; ++i) chosen.push_back(uBig[i]);
            if (!allSmall.empty()) {
                auto it = std::min_element(allSmall.begin(), allSmall.end(),
                    [](const TrashCand& a, const TrashCand& b) { return a.count < b.count; });
                chosen.push_back(*it);
                usedFiller = true;
            }
        }

        if (chosen.size() < 2) {
            KM_LOG_WARN("SmartTrash[SelectPalette]: could not build Small+Big palette (chosen=%zu) -> keeping vanilla", chosen.size());
            return result;
        }

        std::vector<void*> outPtrs;
        outPtrs.reserve(chosen.size());
        std::string pickedLog;
        for (size_t i = 0; i < chosen.size(); ++i) {
            outPtrs.push_back(chosen[i].pickupData);
            if (i > 0) pickedLog += ", ";
            pickedLog += "id=" + std::to_string(chosen[i].galleryId) + "(" + chosen[i].name +
                         ":" + std::to_string(chosen[i].count) +
                         (chosen[i].pileSize ? "/Big" : "/Small") + ")";
        }

        if (seh::SafeReplaceRefList(result, outPtrs.data(), (int32_t)outPtrs.size())) {
            KM_LOG_INFO("SmartTrash[SelectPalette]: strategy=%s under<%d=%zu/%zu (S=%zu B=%zu%s) -> picked [%s]",
                cfg.smartTrashStrategy == SMART_LOWEST_COUNT_FIRST ? "MinCount" : "RandomUnder",
                cfg.smartTrashThreshold, under.size(), totalValid, uSmall.size(), uBig.size(),
                usedFiller ? " +1sizeFiller" : "", pickedLog.c_str());
            g.forceStatsRefresh_.store(true);
        } else {
            KM_LOG_WARN("SmartTrash[SelectPalette]: SafeReplaceRefList failed -> keeping vanilla");
        }
        return result;
    }

    static void* Hook_ResolveCommonDataForNewSpawn(void* junkSave, void* gameConfig) {
        void* origRes = origResolveCommon_(junkSave, gameConfig);
        auto& g = Instance();
        ModConfig cfg = g.GetConfig();
        if (!Il2CppApi::IsValidPtr(origRes) || !Il2CppApi::IsValidPtr(gameConfig)) {
            return origRes;
        }
        if (g.offJunkSavePickupData_ == (size_t)-1 || !g.mGameCfgBuildAvailCommons_) return origRes;

        void* curPd = nullptr;
        if (!seh::SafeRead((uint8_t*)origRes + g.offJunkSavePickupData_, curPd) || !g.IsUnityObjectAlive(curPd)) {
            return origRes;
        }
        if (g.offPickupJunkType_ != (size_t)-1) {
            int32_t jt = -1;
            if (!seh::SafeRead((uint8_t*)curPd + g.offPickupJunkType_, jt) || jt != JT_Common) return origRes;
        }

        // Priority 1: Pinned specific trash type
        if (cfg.pinTrashEnabled && cfg.pinnedTrashId != 0) {
            void* pinnedPd = g.FindAvailableCommonPickupById(gameConfig, cfg.pinnedTrashId);
            if (pinnedPd) {
                seh::SafeWrite((uint8_t*)origRes + g.offJunkSavePickupData_, pinnedPd);
                return origRes;
            }
        }
        if (!cfg.smartTrashEnabled) return origRes;

        void* save = nullptr;
        if (g.mJzpsGetSessionSave_) seh::SafeCallPtr0(g.mJzpsGetSessionSave_, save);
        if (!Il2CppApi::IsValidPtr(save) || g.offSessGalleryCounts_ == (size_t)-1) return origRes;

        void* dictObj = nullptr;
        seh::SafeRead((uint8_t*)save + g.offSessGalleryCounts_, dictObj);
        std::unordered_map<int32_t, int32_t> counts;
        if (!g.ReadIntIntDict(dictObj, counts)) return origRes;

        int32_t curGid = 0;
        if (g.TryGetPickupGalleryCountId(curPd, curGid)) {
            int32_t curCnt = counts.count(curGid) ? counts[curGid] : 0;
            if (curCnt < cfg.smartTrashThreshold && cfg.smartTrashStrategy == SMART_RANDOM_UNDER_THRESHOLD) {
                return origRes;
            }
        }

        void* availList = nullptr;
        if (!seh::SafeCallPtr1(g.mGameCfgBuildAvailCommons_, gameConfig, availList)) return origRes;
        std::vector<void*> items;
        if (!g.ReadRefListOrArray(availList, items)) return origRes;

        std::vector<TrashCand> under;
        for (void* pd : items) {
            if (!g.IsUnityObjectAlive(pd)) continue;
            bool excl = false;
            if (g.mAchIsGalleryExcluded_ && seh::SafeCallBool2(g.mAchIsGalleryExcluded_, gameConfig, pd, excl) && excl) continue;
            int32_t gid = 0;
            if (!g.TryGetPickupGalleryCountId(pd, gid)) continue;
            int32_t c = counts.count(gid) ? counts[gid] : 0;
            if (c < cfg.smartTrashThreshold) under.push_back({ pd, gid, c, g.GetPickupPileSize(pd), g.GetPickupName(pd) });
        }
        if (under.empty()) return origRes;

        static std::mt19937 rng{ std::random_device{}() };
        TrashCand pick;
        if (cfg.smartTrashStrategy == SMART_LOWEST_COUNT_FIRST) {
            pick = *std::min_element(under.begin(), under.end(),
                [](const TrashCand& a, const TrashCand& b) { return a.count < b.count; });
        } else {
            pick = under[rng() % under.size()];
        }
        seh::SafeWrite((uint8_t*)origRes + g.offJunkSavePickupData_, pick.pickupData);
        return origRes;
    }

    static void* Hook_GetCommonDatasForSpawner(void* gameConfig) {
        void* origList = origGetCommonDatasForSpawner_(gameConfig);
        auto& g = Instance();
        ModConfig cfg = g.GetConfig();
        if (!Il2CppApi::IsValidPtr(origList) || !Il2CppApi::IsValidPtr(gameConfig)) {
            return origList;
        }
        if (cfg.pinTrashEnabled && cfg.pinnedTrashId != 0) {
            void* pinnedPd = g.FindAvailableCommonPickupById(gameConfig, cfg.pinnedTrashId);
            if (pinnedPd) {
                std::vector<void*> origItems;
                if (g.ReadRefListOrArray(origList, origItems) && !origItems.empty()) {
                    void* one[1] = { pinnedPd };
                    if (seh::SafeReplaceRefList(origList, one, 1)) {
                        KM_LOG_INFO("PinTrash[GetCommonDatasForSpawner]: pinned id=%d (\"%s\")",
                            cfg.pinnedTrashId, g.GetPickupName(pinnedPd).c_str());
                    }
                }
                return origList;
            }
        }
        if (!cfg.smartTrashEnabled) return origList;
        if (!g.mGameCfgBuildAvailCommons_) return origList;

        void* save = nullptr;
        if (g.mJzpsGetSessionSave_) seh::SafeCallPtr0(g.mJzpsGetSessionSave_, save);
        if (!Il2CppApi::IsValidPtr(save) || g.offSessGalleryCounts_ == (size_t)-1) return origList;

        void* dictObj = nullptr;
        seh::SafeRead((uint8_t*)save + g.offSessGalleryCounts_, dictObj);
        std::unordered_map<int32_t, int32_t> counts;
        if (!g.ReadIntIntDict(dictObj, counts)) return origList;

        std::vector<void*> origItems;
        if (!g.ReadRefListOrArray(origList, origItems) || origItems.empty()) return origList;

        void* availList = nullptr;
        if (!seh::SafeCallPtr1(g.mGameCfgBuildAvailCommons_, gameConfig, availList)) return origList;
        std::vector<void*> availItems;
        if (!g.ReadRefListOrArray(availList, availItems)) return origList;

        std::vector<TrashCand> under;
        std::unordered_map<int32_t, bool> seen;
        for (void* pd : availItems) {
            if (!g.IsUnityObjectAlive(pd)) continue;
            if (g.offPickupSpawnPercent_ != (size_t)-1) {
                int32_t pct = 0;
                if (!seh::SafeRead((uint8_t*)pd + g.offPickupSpawnPercent_, pct) || pct <= 0) continue;
            }
            if (g.offPickupJunkType_ != (size_t)-1) {
                int32_t jt = -1;
                if (!seh::SafeRead((uint8_t*)pd + g.offPickupJunkType_, jt) || jt != JT_Common) continue;
            }
            if (g.mAchIsGalleryExcluded_) {
                bool excl = false;
                if (seh::SafeCallBool2(g.mAchIsGalleryExcluded_, gameConfig, pd, excl) && excl) continue;
            }
            int32_t rawId = 0, gid = 0;
            bool hasRaw = (g.offPickupId_ != (size_t)-1) && seh::SafeRead((uint8_t*)pd + g.offPickupId_, rawId);
            if (!g.TryGetPickupGalleryCountId(pd, gid)) {
                if (!hasRaw) continue;
                gid = rawId;
            }
            if (seen.count(gid)) continue;
            seen[gid] = true;
            int32_t cnt = counts.count(gid) ? counts[gid] : ((hasRaw && counts.count(rawId)) ? counts[rawId] : 0);
            if (cnt < cfg.smartTrashThreshold) {
                under.push_back({ pd, gid, cnt, g.GetPickupPileSize(pd), g.GetPickupName(pd) });
            }
        }

        if (under.empty()) {
            KM_LOG_INFO("SmartTrash[GetCommonDatasForSpawner]: 0 types < %d -> fallback to vanilla", cfg.smartTrashThreshold);
            return origList;
        }

        static std::mt19937 rng{ std::random_device{}() };
        if (cfg.smartTrashStrategy == SMART_LOWEST_COUNT_FIRST) {
            std::shuffle(under.begin(), under.end(), rng);
            std::stable_sort(under.begin(), under.end(),
                [](const TrashCand& a, const TrashCand& b) { return a.count < b.count; });
        } else {
            std::shuffle(under.begin(), under.end(), rng);
        }

        size_t takeN = (std::min)(under.size(), origItems.size());
        std::vector<void*> outPtrs;
        outPtrs.reserve(takeN);
        std::string pickedLog;
        for (size_t i = 0; i < takeN; ++i) {
            outPtrs.push_back(under[i].pickupData);
            if (i > 0) pickedLog += ", ";
            pickedLog += "id=" + std::to_string(under[i].galleryId) + "(" + under[i].name + ":" + std::to_string(under[i].count) + ")";
        }
        if (seh::SafeReplaceRefList(origList, outPtrs.data(), (int32_t)outPtrs.size())) {
            KM_LOG_INFO("SmartTrash[GetCommonDatasForSpawner]: under<%d=%zu -> replaced %zu/%zu [%s]",
                cfg.smartTrashThreshold, under.size(), outPtrs.size(), origItems.size(), pickedLog.c_str());
        }
        return origList;
    }

    // Feature 10A: Smart Card Drop (only non-Foil cards until all standard cards reach Foil)
    static void* Hook_GetWeightedCard(void* self, void* cardsList, void* ownedCardCounts) {
        auto& g = Instance();
        ModConfig cfg = g.GetConfig();
        if (!cfg.smartCardDrop || !Il2CppApi::IsValidPtr(cardsList)) {
            return origGetWeightedCard_(self, cardsList, ownedCardCounts);
        }

        std::unordered_set<int32_t> foilIds;
        if (!g.CollectPlayerFoilCardIds(foilIds)) {
            KM_LOG_WARN("SmartCardDrop: player collection unreadable -> fallback to vanilla");
            return origGetWeightedCard_(self, cardsList, ownedCardCounts);
        }

        std::vector<void*> origPool;
        if (!g.ReadRefListOrArray(cardsList, origPool) || origPool.empty()) {
            return origGetWeightedCard_(self, cardsList, ownedCardCounts);
        }

        // Step 1: Keep only cards in the rolled rarity pool that are NOT yet Foil
        std::vector<void*> nonFoilInPool;
        nonFoilInPool.reserve(origPool.size());
        for (void* pd : origPool) {
            if (!g.IsUnityObjectAlive(pd)) continue;
            int32_t cid = 0;
            if (g.offPickupId_ != (size_t)-1 && seh::SafeRead((uint8_t*)pd + g.offPickupId_, cid)) {
                if (foilIds.count(cid) == 0) nonFoilInPool.push_back(pd);
            }
        }

        if (!nonFoilInPool.empty()) {
            if (nonFoilInPool.size() == origPool.size()) {
                return origGetWeightedCard_(self, cardsList, ownedCardCounts);
            }
            void* picked = nullptr;
            if (seh::SafeReplaceRefList(cardsList, nonFoilInPool.data(), (int32_t)nonFoilInPool.size())) {
                picked = origGetWeightedCard_(self, cardsList, ownedCardCounts);
                seh::SafeReplaceRefList(cardsList, origPool.data(), (int32_t)origPool.size());
            } else {
                picked = origGetWeightedCard_(self, cardsList, ownedCardCounts);
            }
            int32_t pid = 0;
            if (Il2CppApi::IsValidPtr(picked) && g.offPickupId_ != (size_t)-1) {
                seh::SafeRead((uint8_t*)picked + g.offPickupId_, pid);
            }
            KM_LOG_INFO("SmartCardDrop[PoolFilter]: nonFoilInRarity=%zu/%zu -> picked cardId=%d",
                nonFoilInPool.size(), origPool.size(), pid);
            g.forceStatsRefresh_.store(true);
            return picked;
        }

        // Step 2: Rolled rarity is 100% Foil! Pick any remaining non-Foil standard card across all rarities
        std::vector<void*> nonFoilGlobal;
        if (Il2CppApi::IsValidPtr(self) && g.offCardsSettingsCards_ != (size_t)-1) {
            void* allArr = nullptr;
            if (seh::SafeRead((uint8_t*)self + g.offCardsSettingsCards_, allArr) && Il2CppApi::IsValidPtr(allArr)) {
                std::vector<void*> allCards;
                if (g.ReadRefListOrArray(allArr, allCards)) {
                    std::unordered_set<int32_t> seen;
                    for (void* pd : allCards) {
                        int32_t cid = 0, st = -1;
                        if (!g.IsStandardCardPickup(pd, cid, st)) continue;
                        if (foilIds.count(cid) > 0) continue;
                        if (seen.insert(cid).second) nonFoilGlobal.push_back(pd);
                    }
                }
            }
        }

        if (nonFoilGlobal.empty()) {
            KM_LOG_INFO("SmartCardDrop: all standard cards already Foil (%zu) -> fallback to vanilla", foilIds.size());
            return origGetWeightedCard_(self, cardsList, ownedCardCounts);
        }

        // Weight inversely by owned copies so cards with fewer copies drop more often
        std::unordered_map<int32_t, int32_t> ownedMap;
        if (Il2CppApi::IsValidPtr(ownedCardCounts)) {
            g.ReadIntIntDict(ownedCardCounts, ownedMap);
        }

        std::vector<int32_t> weights;
        weights.reserve(nonFoilGlobal.size());
        int64_t totalW = 0;
        for (void* pd : nonFoilGlobal) {
            int32_t cid = 0;
            if (g.offPickupId_ != (size_t)-1) seh::SafeRead((uint8_t*)pd + g.offPickupId_, cid);
            int32_t owned = ownedMap.count(cid) ? ownedMap[cid] : 0;
            int32_t w = (std::max)(10, 100 / (1 + (std::max)(0, owned)));
            weights.push_back(w);
            totalW += w;
        }

        static std::mt19937 rng{ std::random_device{}() };
        int64_t roll = (totalW > 0) ? (int64_t)(rng() % (uint64_t)totalW) : 0;
        void* picked = nonFoilGlobal.back();
        for (size_t i = 0; i < nonFoilGlobal.size(); ++i) {
            if (roll < weights[i]) {
                picked = nonFoilGlobal[i];
                break;
            }
            roll -= weights[i];
        }

        int32_t pid = 0;
        if (Il2CppApi::IsValidPtr(picked) && g.offPickupId_ != (size_t)-1) {
            seh::SafeRead((uint8_t*)picked + g.offPickupId_, pid);
        }
        KM_LOG_INFO("SmartCardDrop[CrossRarity]: rolled rarity 100%% Foil (%zu cards), nonFoilGlobal=%zu -> picked cardId=%d",
            origPool.size(), nonFoilGlobal.size(), pid);
        g.forceStatsRefresh_.store(true);
        return picked;
    }
};

} // namespace km
