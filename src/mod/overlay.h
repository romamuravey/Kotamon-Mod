#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

#include "../common/logger.h"
#include "../common/config.h"
#include "game_bridge.h"

#pragma comment(lib, "comctl32.lib")

namespace km {

class OverlayWindow {
public:
    static OverlayWindow& Instance() {
        static OverlayWindow inst;
        return inst;
    }

    bool Start(HMODULE hMod, std::atomic<bool>* unloadFlag) {
        hMod_ = hMod;
        unloadFlag_ = unloadFlag;
        running_.store(true);
        thread_ = CreateThread(nullptr, 0, &OverlayWindow::ThreadProc, this, 0, nullptr);
        return thread_ != nullptr;
    }

    void Stop() {
        running_.store(false);
        if (hwnd_) {
            PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        }
        if (thread_) {
            WaitForSingleObject(thread_, 3000);
            CloseHandle(thread_);
            thread_ = nullptr;
        }
    }

private:
    OverlayWindow() = default;

    enum ControlId : int {
        IDC_SLIDER_GATHER = 101,
        IDC_LBL_GATHER = 102,
        IDC_CHK_FIGURE = 103,
        IDC_CHK_COSPLAY = 104,
        IDC_CHK_CARDBOX = 105,
        IDC_CHK_INFBAG = 106,
        IDC_SLIDER_SHREDDER = 107,
        IDC_LBL_SHREDDER = 108,
        IDC_SLIDER_PLAYER = 109,
        IDC_LBL_PLAYER = 110,
        IDC_CHK_BEER_DIRECT = 111,
        IDC_BTN_DRINK_BEER = 112,
        IDC_CHK_SMART_TRASH = 113,
        IDC_BTN_SMART_STRAT = 114,
        IDC_BTN_THRESH_MINUS = 115,
        IDC_LBL_THRESH = 116,
        IDC_BTN_THRESH_PLUS = 117,
        IDC_CHK_INF_STAMINA = 124,
        IDC_BTN_AUTO_CLEAN = 125,
        IDC_BTN_AUTO_CONNECT = 126,
        IDC_CHK_SMART_CARDS = 127,
        IDC_CHK_AUTO_UPGRADE_CARDS = 128,
        IDC_BTN_UPGRADE_CARDS_NOW = 129,
        IDC_CHK_PIN_TRASH = 130,
        IDC_CMB_TRASH = 131,
        IDC_CMB_SPAWN_ITEM = 132,
        IDC_BTN_SPAWN_M5 = 133,
        IDC_BTN_SPAWN_M1 = 134,
        IDC_LBL_SPAWN_CNT = 135,
        IDC_BTN_SPAWN_P1 = 136,
        IDC_BTN_SPAWN_P5 = 137,
        IDC_BTN_SPAWN_X1 = 138,
        IDC_BTN_SPAWN_X20 = 139,
        IDC_BTN_SPAWN_NOW = 140,
        IDC_LBL_STATS1 = 118,
        IDC_LBL_STATS2 = 119,
        IDC_LBL_STATS3 = 120,
        IDC_BTN_RESET = 121,
        IDC_BTN_HIDE = 122,
        IDC_BTN_UNLOAD = 123,
    };

    static constexpr int WIN_W = 740;
    static constexpr int WIN_H = 554;
    static constexpr UINT_PTR TIMER_HOTKEY = 1;
    static constexpr UINT_PTR TIMER_STATS = 2;

    HMODULE hMod_ = nullptr;
    std::atomic<bool>* unloadFlag_ = nullptr;
    std::atomic<bool> running_{ false };
    HANDLE thread_ = nullptr;
    HWND hwnd_ = nullptr;
    bool visible_ = false;
    bool hotkeysRegistered_ = false;
    bool prevF6_ = false;
    bool prevIns_ = false;
    bool prevF7_ = false;
    bool prevF8_ = false;
    bool prevF9_ = false;

    std::vector<int32_t> trashComboIds_;
    size_t lastCatalogSize_ = 0;

    HFONT fontTitle_ = nullptr;
    HFONT fontBody_ = nullptr;
    HFONT fontSmall_ = nullptr;
    HBRUSH brushBg_ = nullptr;
    HBRUSH brushCard_ = nullptr;
    HBRUSH brushHeader_ = nullptr;

    static DWORD WINAPI ThreadProc(LPVOID param) {
        auto* self = (OverlayWindow*)param;
        self->RunMessageLoop();
        return 0;
    }

    void RunMessageLoop() {
        INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
        InitCommonControlsEx(&icc);

        brushBg_ = CreateSolidBrush(RGB(22, 25, 33));
        brushCard_ = CreateSolidBrush(RGB(32, 37, 48));
        brushHeader_ = CreateSolidBrush(RGB(42, 52, 72));

        fontTitle_ = CreateFontW(18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        fontBody_ = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        fontSmall_ = CreateFontW(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Consolas");

        const wchar_t* clsName = L"KotamonModOverlayWnd";
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &OverlayWindow::WndProc;
        wc.hInstance = hMod_;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = brushBg_;
        wc.lpszClassName = clsName;
        RegisterClassExW(&wc);

        ModConfig cfg = GameBridge::Instance().GetConfig();
        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_LAYERED,
            clsName, L"Kotamon Mod Overlay",
            WS_POPUP | WS_BORDER,
            cfg.overlayX, cfg.overlayY, WIN_W, WIN_H,
            nullptr, nullptr, hMod_, this);

        if (!hwnd_) {
            KM_LOG_ERROR("Overlay CreateWindowExW failed: err=%lu", GetLastError());
            CleanupGdi();
            return;
        }

        SetLayeredWindowAttributes(hwnd_, 0, 242, LWA_ALPHA);
        CreateControls();
        SyncUiFromConfig();
        UpdateStatsLabels();

        SetTimer(hwnd_, TIMER_HOTKEY, 35, nullptr);
        SetTimer(hwnd_, TIMER_STATS, 500, nullptr);

        bool hkF6 = RegisterHotKey(hwnd_, 1, 0, VK_F6) != 0;
        bool hkIns = RegisterHotKey(hwnd_, 2, 0, VK_INSERT) != 0;
        bool hkF7 = RegisterHotKey(hwnd_, 3, 0, VK_F7) != 0;
        bool hkF8 = RegisterHotKey(hwnd_, 4, 0, VK_F8) != 0;
        bool hkF9 = RegisterHotKey(hwnd_, 5, 0, VK_F9) != 0;
        hotkeysRegistered_ = (hkF6 && hkIns && hkF7 && hkF8 && hkF9);
        KM_LOG_INFO("Overlay hotkeys registered: F6=%d Insert=%d F7=%d F8=%d F9=%d",
            (int)hkF6, (int)hkIns, (int)hkF7, (int)hkF8, (int)hkF9);

        ShowWindow(hwnd_, SW_HIDE);
        visible_ = false;
        KM_LOG_INFO("Overlay window ready (F6/Ins=menu, F7=clean, F8=connect, F9=upgrade cards, HWND=0x%llX)", (unsigned long long)(uintptr_t)hwnd_);

        MSG msg{};
        while (running_.load() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (hwnd_) {
            UnregisterHotKey(hwnd_, 1);
            UnregisterHotKey(hwnd_, 2);
            UnregisterHotKey(hwnd_, 3);
            UnregisterHotKey(hwnd_, 4);
            UnregisterHotKey(hwnd_, 5);
            KillTimer(hwnd_, TIMER_HOTKEY);
            KillTimer(hwnd_, TIMER_STATS);
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
        UnregisterClassW(clsName, hMod_);
        CleanupGdi();
    }

    void CleanupGdi() {
        if (fontTitle_) { DeleteObject(fontTitle_); fontTitle_ = nullptr; }
        if (fontBody_) { DeleteObject(fontBody_); fontBody_ = nullptr; }
        if (fontSmall_) { DeleteObject(fontSmall_); fontSmall_ = nullptr; }
        if (brushBg_) { DeleteObject(brushBg_); brushBg_ = nullptr; }
        if (brushCard_) { DeleteObject(brushCard_); brushCard_ = nullptr; }
        if (brushHeader_) { DeleteObject(brushHeader_); brushHeader_ = nullptr; }
    }

    HWND MakeLabel(const wchar_t* text, int x, int y, int w, int h, int id = 0, HFONT font = nullptr, DWORD extraStyle = SS_LEFT) {
        HWND hw = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | extraStyle,
            x, y, w, h, hwnd_, (HMENU)(INT_PTR)id, hMod_, nullptr);
        SendMessageW(hw, WM_SETFONT, (WPARAM)(font ? font : fontBody_), TRUE);
        return hw;
    }

    HWND MakeCheckbox(const wchar_t* text, int x, int y, int w, int h, int id) {
        HWND hw = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
            x, y, w, h, hwnd_, (HMENU)(INT_PTR)id, hMod_, nullptr);
        SendMessageW(hw, WM_SETFONT, (WPARAM)fontBody_, TRUE);
        return hw;
    }

    HWND MakeButton(const wchar_t* text, int x, int y, int w, int h, int id) {
        HWND hw = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            x, y, w, h, hwnd_, (HMENU)(INT_PTR)id, hMod_, nullptr);
        SendMessageW(hw, WM_SETFONT, (WPARAM)fontBody_, TRUE);
        return hw;
    }

    HWND MakeSlider(int x, int y, int w, int h, int id, int minV, int maxV) {
        HWND hw = CreateWindowExW(0, TRACKBAR_CLASSW, L"", WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
            x, y, w, h, hwnd_, (HMENU)(INT_PTR)id, hMod_, nullptr);
        SendMessageW(hw, TBM_SETRANGE, TRUE, MAKELONG(minV, maxV));
        return hw;
    }

    HWND MakeComboBox(int x, int y, int w, int dropH, int id) {
        HWND hw = CreateWindowExW(0, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST,
            x, y, w, dropH, hwnd_, (HMENU)(INT_PTR)id, hMod_, nullptr);
        SendMessageW(hw, WM_SETFONT, (WPARAM)fontBody_, TRUE);
        return hw;
    }

    void CreateControls() {
        const int xL = 16;
        const int xR = 378;
        const int wCol = 346;

        // ==================== LEFT COLUMN ====================
        int y = 44;

        // 1. Gather speed
        MakeLabel(L"1. Скорость сбора мусора: 1.0x", xL, y, wCol, 18, IDC_LBL_GATHER);
        y += 20;
        MakeSlider(xL, y, wCol, 24, IDC_SLIDER_GATHER, 10, 100);
        y += 30;

        // 2. Guaranteed min 1 per pile
        MakeLabel(L"2. Гарантированный минимум в куче (>= 1):", xL, y, wCol, 18);
        y += 20;
        MakeCheckbox(L"Мин. 1 фигурка (Base / Blue DLC)", xL + 6, y, wCol - 6, 20, IDC_CHK_FIGURE);
        y += 22;
        MakeCheckbox(L"Мин. 1 косплей (пока не собраны все)", xL + 6, y, wCol - 6, 20, IDC_CHK_COSPLAY);
        y += 22;
        MakeCheckbox(L"Мин. 1 коробка Nyanchi Crunchy", xL + 6, y, wCol - 6, 20, IDC_CHK_CARDBOX);
        y += 28;

        // 3. Safe infinite bag
        MakeCheckbox(L"3. Бесконечный мусорный пакет (99999)", xL, y, wCol, 22, IDC_CHK_INFBAG);
        y += 28;

        // 4. Shredder radius
        MakeLabel(L"4. Радиус мусородробилки: 1.0x", xL, y, wCol, 18, IDC_LBL_SHREDDER);
        y += 20;
        MakeSlider(xL, y, wCol, 24, IDC_SLIDER_SHREDDER, 10, 100);
        y += 30;

        // 5. Player radius
        MakeLabel(L"5. Радиус подбора игрока: 1.0x", xL, y, wCol, 18, IDC_LBL_PLAYER);
        y += 20;
        MakeSlider(xL, y, wCol, 24, IDC_SLIDER_PLAYER, 10, 100);
        y += 30;

        // 6. Beer from vending
        MakeCheckbox(L"6. Пить пиво сразу при клике на автомат", xL, y, wCol, 22, IDC_CHK_BEER_DIRECT);
        y += 24;
        MakeButton(L"Выпить пиво из автомата сейчас (с ачивкой)", xL, y, wCol, 26, IDC_BTN_DRINK_BEER);
        y += 34;

        // 8. Infinite stamina
        MakeCheckbox(L"8. Бесконечная выносливость (энергия 100%)", xL, y, wCol, 22, IDC_CHK_INF_STAMINA);

        // ==================== RIGHT COLUMN ====================
        int yr = 44;

        // 7. Smart trash + Specific trash selector
        MakeCheckbox(L"7. Умный спавн мусора (только типы < порога)", xR, yr, wCol, 20, IDC_CHK_SMART_TRASH);
        yr += 22;
        MakeButton(L"Стратегия: Случайный", xR, yr, 204, 24, IDC_BTN_SMART_STRAT);
        MakeButton(L"-100", xR + 208, yr, 40, 24, IDC_BTN_THRESH_MINUS);
        MakeLabel(L"1000", xR + 252, yr + 4, 46, 18, IDC_LBL_THRESH, fontSmall_, SS_CENTER);
        MakeButton(L"+100", xR + 302, yr, 44, 24, IDC_BTN_THRESH_PLUS);
        yr += 30;
        MakeCheckbox(L"Спавнить в кучах только выбранный мусор:", xR, yr, wCol, 20, IDC_CHK_PIN_TRASH);
        yr += 22;
        MakeComboBox(xR, yr, wCol, 260, IDC_CMB_TRASH);
        yr += 34;

        // 9. CleanTable auto-clean (F7) & auto-connect (F8)
        MakeLabel(L"9. Стол карт (очистить/склеить -> коллекция):", xR, yr, wCol, 18);
        yr += 20;
        int halfCol = (wCol - 8) / 2;
        MakeButton(L"[F7] Очистка: ВЫКЛ", xR, yr, halfCol, 26, IDC_BTN_AUTO_CLEAN);
        MakeButton(L"[F8] Склейка: ВЫКЛ", xR + halfCol + 8, yr, halfCol, 26, IDC_BTN_AUTO_CONNECT);
        yr += 34;

        // 10. Smart card drop (non-Foil) & Auto-upgrade cards
        MakeCheckbox(L"10. Дроп только карт без блеска (Foil)", xR, yr, wCol, 20, IDC_CHK_SMART_CARDS);
        yr += 22;
        MakeCheckbox(L"Авто-прокачка карт (3x -> Foil в фоне)", xR, yr, wCol, 20, IDC_CHK_AUTO_UPGRADE_CARDS);
        yr += 24;
        MakeButton(L"[F9] Прокачать все карты (доступно: 0)", xR, yr, wCol, 26, IDC_BTN_UPGRADE_CARDS_NOW);
        yr += 36;

        // 11. World Item Spawner
        MakeLabel(L"11. Спавнер предметов перед игроком:", xR, yr, wCol, 18);
        yr += 20;
        HWND cmbSpawn = MakeComboBox(xR, yr, wCol, 180, IDC_CMB_SPAWN_ITEM);
        SendMessageW(cmbSpawn, CB_ADDSTRING, 0, (LPARAM)L"Коробка Nyanchi Crunchy (CardBox)");
        SendMessageW(cmbSpawn, CB_ADDSTRING, 0, (LPARAM)L"Грязная карта (Dirty Card)");
        SendMessageW(cmbSpawn, CB_ADDSTRING, 0, (LPARAM)L"Обрывок карты (Card Part)");
        SendMessageW(cmbSpawn, CB_ADDSTRING, 0, (LPARAM)L"Косплей-кейс (Cosplay Case)");
        SendMessageW(cmbSpawn, CB_ADDSTRING, 0, (LPARAM)L"Фигурка (Figure Base / Blue)");
        SendMessageW(cmbSpawn, CB_ADDSTRING, 0, (LPARAM)L"Выбранный мусор (из п. 7)");
        SendMessageW(cmbSpawn, CB_SETCURSEL, 0, 0);
        yr += 30;

        MakeLabel(L"Кол-во:", xR, yr + 4, 52, 18);
        MakeButton(L"-5", xR + 54, yr, 36, 26, IDC_BTN_SPAWN_M5);
        MakeButton(L"-1", xR + 94, yr, 32, 26, IDC_BTN_SPAWN_M1);
        MakeLabel(L"20", xR + 130, yr + 5, 42, 18, IDC_LBL_SPAWN_CNT, fontSmall_, SS_CENTER);
        MakeButton(L"+1", xR + 176, yr, 32, 26, IDC_BTN_SPAWN_P1);
        MakeButton(L"+5", xR + 212, yr, 36, 26, IDC_BTN_SPAWN_P5);
        MakeButton(L"x1", xR + 256, yr, 40, 26, IDC_BTN_SPAWN_X1);
        MakeButton(L"x20", xR + 300, yr, 46, 26, IDC_BTN_SPAWN_X20);
        yr += 32;

        MakeButton(L"Заспавнить перед собой", xR, yr, wCol, 30, IDC_BTN_SPAWN_NOW);

        // ==================== BOTTOM TELEMETRY & ACTIONS ====================
        int yb = 424;
        int wFull = WIN_W - 32;
        MakeLabel(L"Режим: ... | Хуков: 0 | Без Foil: 0/0", xL, yb, wFull, 18, IDC_LBL_STATS1, fontSmall_);
        yb += 20;
        MakeLabel(L"<1000: ... | Мин.: ...", xL, yb, wFull, 18, IDC_LBL_STATS2, fontSmall_);
        yb += 20;
        MakeLabel(L"Пакет: ... | Пиво: ... | Статус: готов", xL, yb, wFull, 38, IDC_LBL_STATS3, fontSmall_);
        yb += 46;

        int bw = (wFull - 16) / 3;
        MakeButton(L"Сброс", xL, yb, bw, 30, IDC_BTN_RESET);
        MakeButton(L"Скрыть (F6)", xL + bw + 8, yb, bw, 30, IDC_BTN_HIDE);
        MakeButton(L"Выгрузить", xL + (bw + 8) * 2, yb, bw, 30, IDC_BTN_UNLOAD);
    }

    void PopulateTrashCombo(bool force = false) {
        HWND cb = GetDlgItem(hwnd_, IDC_CMB_TRASH);
        if (!cb) return;
        if (SendMessageW(cb, CB_GETDROPPEDSTATE, 0, 0) != 0) return; // Don't disturb open dropdown

        auto catalog = GameBridge::Instance().GetTrashCatalog();
        if (!force && catalog.size() == lastCatalogSize_ && !trashComboIds_.empty()) return;
        lastCatalogSize_ = catalog.size();

        ModConfig c = GameBridge::Instance().GetConfig();
        SendMessageW(cb, CB_RESETCONTENT, 0, 0);
        trashComboIds_.clear();

        if (catalog.empty()) {
            SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"(Ожидание каталога мусора...)");
            trashComboIds_.push_back(0);
            SendMessageW(cb, CB_SETCURSEL, 0, 0);
            return;
        }

        int selIdx = 0;
        for (size_t i = 0; i < catalog.size(); ++i) {
            const auto& e = catalog[i];
            std::string label = e.displayName + " (" + std::to_string(e.count) + (e.pileSize ? ", Big)" : ", Small)");
            std::wstring labelW = Utf8ToWide(label);
            SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)labelW.c_str());
            trashComboIds_.push_back(e.id);
            if (c.pinnedTrashId != 0 && (e.id == c.pinnedTrashId || e.galleryId == c.pinnedTrashId)) {
                selIdx = (int)i;
            }
        }
        SendMessageW(cb, CB_SETCURSEL, selIdx, 0);
        // If user hasn't picked one yet, keep pinnedTrashId synced with selection once checkbox is checked
        if (c.pinnedTrashId == 0 && !trashComboIds_.empty()) {
            c.pinnedTrashId = trashComboIds_[selIdx];
            GameBridge::Instance().UpdateConfig(c, false);
        }
    }

    void SyncUiFromConfig() {
        ModConfig c = GameBridge::Instance().GetConfig();
        SendDlgItemMessageW(hwnd_, IDC_SLIDER_GATHER, TBM_SETPOS, TRUE, (LPARAM)(int)(c.gatherSpeedMult * 10.0f + 0.5f));
        SendDlgItemMessageW(hwnd_, IDC_SLIDER_SHREDDER, TBM_SETPOS, TRUE, (LPARAM)(int)(c.shredderRadiusMult * 10.0f + 0.5f));
        SendDlgItemMessageW(hwnd_, IDC_SLIDER_PLAYER, TBM_SETPOS, TRUE, (LPARAM)(int)(c.playerRadiusMult * 10.0f + 0.5f));

        CheckDlgButton(hwnd_, IDC_CHK_FIGURE, c.guaranteeFigure ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_COSPLAY, c.guaranteeCosplay ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_CARDBOX, c.guaranteeCardBox ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_INFBAG, c.infiniteBag ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_BEER_DIRECT, c.drinkBeerDirectlyFromVending ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_SMART_TRASH, c.smartTrashEnabled ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_PIN_TRASH, c.pinTrashEnabled ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_INF_STAMINA, c.infiniteStamina ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_SMART_CARDS, c.smartCardDrop ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, IDC_CHK_AUTO_UPGRADE_CARDS, c.autoUpgradeCards ? BST_CHECKED : BST_UNCHECKED);

        SendDlgItemMessageW(hwnd_, IDC_CMB_SPAWN_ITEM, CB_SETCURSEL, (WPARAM)c.spawnItemType, 0);

        wchar_t cntBuf[32]{};
        swprintf_s(cntBuf, L"%d", c.spawnItemCount);
        SetDlgItemTextW(hwnd_, IDC_LBL_SPAWN_CNT, cntBuf);

        PopulateTrashCombo(false);
        UpdateAutoCardButtons();
        UpdateSliderLabels(c);

        SetDlgItemTextW(hwnd_, IDC_BTN_SMART_STRAT,
            c.smartTrashStrategy == SMART_LOWEST_COUNT_FIRST
            ? L"Стратегия: Мин. счётчик"
            : L"Стратегия: Случайный");
        wchar_t tbuf[32]{};
        swprintf_s(tbuf, L"%d", c.smartTrashThreshold);
        SetDlgItemTextW(hwnd_, IDC_LBL_THRESH, tbuf);
    }

    void UpdateSliderLabels(const ModConfig& c) {
        LiveStatsSnapshot st = GameBridge::Instance().GetLiveStats();
        wchar_t buf[128]{};
        swprintf_s(buf, L"1. Скорость сбора мусора: %.1fx", c.gatherSpeedMult);
        SetDlgItemTextW(hwnd_, IDC_LBL_GATHER, buf);

        swprintf_s(buf, L"4. Радиус мусородробилки: %.1fx (%.2f)", c.shredderRadiusMult, st.shredderRadius);
        SetDlgItemTextW(hwnd_, IDC_LBL_SHREDDER, buf);

        swprintf_s(buf, L"5. Радиус подбора игрока: %.1fx (%.2f)", c.playerRadiusMult, st.playerRadius);
        SetDlgItemTextW(hwnd_, IDC_LBL_PLAYER, buf);
    }

    void UpdateStatsLabels() {
        LiveStatsSnapshot st = GameBridge::Instance().GetLiveStats();
        ModConfig c = GameBridge::Instance().GetConfig();

        PopulateTrashCombo(false);

        const wchar_t* modeStr = L"Original";
        if (st.contentMode == CM_BlueEdition) modeStr = L"BlueEdition";
        else if (st.contentMode == CM_RedEdition) modeStr = L"RedEdition";

        wchar_t b1[256]{};
        swprintf_s(b1, L"Режим: %s | Хуков: %d | Без Foil: %d/%d | Доступно апгрейдов: %d",
            modeStr, st.hooksInstalled, st.nonFoilCardsCount, st.totalStandardCards, st.pendingCardSwaps);
        SetDlgItemTextW(hwnd_, IDC_LBL_STATS1, b1);

        wchar_t b2[256]{};
        if (st.totalCommonTypes > 0) {
            std::string shortName = st.minTypeName;
            const std::string pfx = "Trash/trash_name_";
            if (shortName.rfind(pfx, 0) == 0) shortName = shortName.substr(pfx.size());
            std::wstring minNameW = Utf8ToWide(shortName);
            swprintf_s(b2, L"Мусор <%d: %d/%d шт. | Минимум: %d (%s) | В списке: %zu",
                c.smartTrashThreshold, st.underThresholdCount, st.totalCommonTypes,
                st.minCount, minNameW.c_str(), trashComboIds_.size());
        } else {
            swprintf_s(b2, L"Мусор <%d: ожидание активной игровой сессии...", c.smartTrashThreshold);
        }
        SetDlgItemTextW(hwnd_, IDC_LBL_STATS2, b2);

        wchar_t b3[384]{};
        std::wstring statusW = Utf8ToWide(st.lastStatusMsg);
        swprintf_s(b3, L"Пакет: %d/%d | $%d | Пиво: %d | Энергия: %.0f/%.0f | Грязн.карт: %d | Частей: %d\r\nСтатус: %s",
            st.bagCount, st.bagCapacity, st.money, st.beerAchCount,
            st.energyCur, st.energyMax, st.dirtyCards, st.dirtyParts,
            statusW.empty() ? L"F6=меню | F7=очистка | F8=склейка | F9=прокачка карт" : statusW.c_str());
        SetDlgItemTextW(hwnd_, IDC_LBL_STATS3, b3);

        wchar_t bUpg[96]{};
        swprintf_s(bUpg, L"[F9] Прокачать все карты (доступно: %d)", st.pendingCardSwaps);
        SetDlgItemTextW(hwnd_, IDC_BTN_UPGRADE_CARDS_NOW, bUpg);

        UpdateAutoCardButtons();
        UpdateSliderLabels(c);
    }

    void UpdateAutoCardButtons() {
        int mode = GameBridge::Instance().GetAutoCardMode();
        int cnt = GameBridge::Instance().GetAutoCardProcessed();
        wchar_t bClean[64]{}, bConn[64]{};
        if (mode == AUTO_CARD_CLEAN) swprintf_s(bClean, L"[F7] Очистка: ВКЛ (%d)", cnt);
        else swprintf_s(bClean, L"[F7] Очистка: ВЫКЛ");

        if (mode == AUTO_CARD_CONNECT) swprintf_s(bConn, L"[F8] Склейка: ВКЛ (%d)", cnt);
        else swprintf_s(bConn, L"[F8] Склейка: ВЫКЛ");

        SetDlgItemTextW(hwnd_, IDC_BTN_AUTO_CLEAN, bClean);
        SetDlgItemTextW(hwnd_, IDC_BTN_AUTO_CONNECT, bConn);
    }

    void ToggleVisibility() {
        visible_ = !visible_;
        if (visible_) {
            GameBridge::Instance().RequestRefreshStats();
            PopulateTrashCombo(true);
            SyncUiFromConfig();
            UpdateStatsLabels();
            ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
            SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            KM_LOG_INFO("Overlay SHOWN");
        } else {
            ShowWindow(hwnd_, SW_HIDE);
            KM_LOG_INFO("Overlay HIDDEN");
        }
    }

    void PollHotkeys() {
        if (hotkeysRegistered_) return;
        bool f6 = (GetAsyncKeyState(VK_F6) & 0x8001) != 0;
        bool ins = (GetAsyncKeyState(VK_INSERT) & 0x8001) != 0;
        bool f7 = (GetAsyncKeyState(VK_F7) & 0x8001) != 0;
        bool f8 = (GetAsyncKeyState(VK_F8) & 0x8001) != 0;
        bool f9 = (GetAsyncKeyState(VK_F9) & 0x8001) != 0;
        if ((f6 && !prevF6_) || (ins && !prevIns_)) ToggleVisibility();
        if (f7 && !prevF7_) { GameBridge::Instance().ToggleAutoClean(); UpdateStatsLabels(); }
        if (f8 && !prevF8_) { GameBridge::Instance().ToggleAutoConnect(); UpdateStatsLabels(); }
        if (f9 && !prevF9_) { GameBridge::Instance().RequestUpgradeAllCardsNow(); UpdateStatsLabels(); }
        prevF6_ = f6; prevIns_ = ins; prevF7_ = f7; prevF8_ = f8; prevF9_ = f9;
    }

    void OnComboChanged(int id) {
        ModConfig c = GameBridge::Instance().GetConfig();
        if (id == IDC_CMB_TRASH) {
            int sel = (int)SendDlgItemMessageW(hwnd_, IDC_CMB_TRASH, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && (size_t)sel < trashComboIds_.size()) {
                c.pinnedTrashId = trashComboIds_[(size_t)sel];
                GameBridge::Instance().UpdateConfig(c, true);
            }
        } else if (id == IDC_CMB_SPAWN_ITEM) {
            int sel = (int)SendDlgItemMessageW(hwnd_, IDC_CMB_SPAWN_ITEM, CB_GETCURSEL, 0, 0);
            if (sel >= 0) {
                c.spawnItemType = sel;
                GameBridge::Instance().UpdateConfig(c, true);
            }
        }
    }

    void OnControlChanged(int id) {
        ModConfig c = GameBridge::Instance().GetConfig();
        bool changed = false;

        switch (id) {
        case IDC_CHK_FIGURE:
            c.guaranteeFigure = (IsDlgButtonChecked(hwnd_, IDC_CHK_FIGURE) == BST_CHECKED);
            changed = true;
            break;
        case IDC_CHK_COSPLAY:
            c.guaranteeCosplay = (IsDlgButtonChecked(hwnd_, IDC_CHK_COSPLAY) == BST_CHECKED);
            changed = true;
            break;
        case IDC_CHK_CARDBOX:
            c.guaranteeCardBox = (IsDlgButtonChecked(hwnd_, IDC_CHK_CARDBOX) == BST_CHECKED);
            changed = true;
            break;
        case IDC_CHK_INFBAG:
            c.infiniteBag = (IsDlgButtonChecked(hwnd_, IDC_CHK_INFBAG) == BST_CHECKED);
            changed = true;
            break;
        case IDC_CHK_BEER_DIRECT:
            c.drinkBeerDirectlyFromVending = (IsDlgButtonChecked(hwnd_, IDC_CHK_BEER_DIRECT) == BST_CHECKED);
            changed = true;
            break;
        case IDC_BTN_DRINK_BEER:
            GameBridge::Instance().RequestDrinkBeerNow();
            break;
        case IDC_CHK_SMART_TRASH:
            c.smartTrashEnabled = (IsDlgButtonChecked(hwnd_, IDC_CHK_SMART_TRASH) == BST_CHECKED);
            changed = true;
            break;
        case IDC_CHK_PIN_TRASH: {
            c.pinTrashEnabled = (IsDlgButtonChecked(hwnd_, IDC_CHK_PIN_TRASH) == BST_CHECKED);
            int sel = (int)SendDlgItemMessageW(hwnd_, IDC_CMB_TRASH, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && (size_t)sel < trashComboIds_.size() && trashComboIds_[(size_t)sel] != 0) {
                c.pinnedTrashId = trashComboIds_[(size_t)sel];
            }
            changed = true;
            break;
        }
        case IDC_BTN_SMART_STRAT:
            c.smartTrashStrategy = (c.smartTrashStrategy == SMART_RANDOM_UNDER_THRESHOLD)
                ? SMART_LOWEST_COUNT_FIRST : SMART_RANDOM_UNDER_THRESHOLD;
            changed = true;
            break;
        case IDC_BTN_THRESH_MINUS:
            c.smartTrashThreshold = (std::max)(100, c.smartTrashThreshold - 100);
            changed = true;
            break;
        case IDC_BTN_THRESH_PLUS:
            c.smartTrashThreshold = (std::min)(10000, c.smartTrashThreshold + 100);
            changed = true;
            break;
        case IDC_CHK_INF_STAMINA:
            c.infiniteStamina = (IsDlgButtonChecked(hwnd_, IDC_CHK_INF_STAMINA) == BST_CHECKED);
            changed = true;
            break;
        case IDC_BTN_AUTO_CLEAN:
            GameBridge::Instance().ToggleAutoClean();
            UpdateStatsLabels();
            return;
        case IDC_BTN_AUTO_CONNECT:
            GameBridge::Instance().ToggleAutoConnect();
            UpdateStatsLabels();
            return;
        case IDC_CHK_SMART_CARDS:
            c.smartCardDrop = (IsDlgButtonChecked(hwnd_, IDC_CHK_SMART_CARDS) == BST_CHECKED);
            changed = true;
            break;
        case IDC_CHK_AUTO_UPGRADE_CARDS:
            c.autoUpgradeCards = (IsDlgButtonChecked(hwnd_, IDC_CHK_AUTO_UPGRADE_CARDS) == BST_CHECKED);
            changed = true;
            break;
        case IDC_BTN_UPGRADE_CARDS_NOW:
            GameBridge::Instance().RequestUpgradeAllCardsNow();
            UpdateStatsLabels();
            return;
        case IDC_BTN_SPAWN_M5:
            c.spawnItemCount = (std::max)(1, c.spawnItemCount - 5);
            changed = true;
            break;
        case IDC_BTN_SPAWN_M1:
            c.spawnItemCount = (std::max)(1, c.spawnItemCount - 1);
            changed = true;
            break;
        case IDC_BTN_SPAWN_P1:
            c.spawnItemCount = (std::min)(50, c.spawnItemCount + 1);
            changed = true;
            break;
        case IDC_BTN_SPAWN_P5:
            c.spawnItemCount = (std::min)(50, c.spawnItemCount + 5);
            changed = true;
            break;
        case IDC_BTN_SPAWN_X1:
            c.spawnItemCount = 1;
            changed = true;
            break;
        case IDC_BTN_SPAWN_X20:
            c.spawnItemCount = 20;
            changed = true;
            break;
        case IDC_BTN_SPAWN_NOW: {
            int sel = (int)SendDlgItemMessageW(hwnd_, IDC_CMB_SPAWN_ITEM, CB_GETCURSEL, 0, 0);
            if (sel < 0) sel = c.spawnItemType;
            GameBridge::Instance().RequestSpawnItems(sel, c.spawnItemCount);
            UpdateStatsLabels();
            return;
        }
        case IDC_BTN_RESET:
            GameBridge::Instance().ResetToDefaults();
            SyncUiFromConfig();
            UpdateStatsLabels();
            return;
        case IDC_BTN_HIDE:
            ToggleVisibility();
            return;
        case IDC_BTN_UNLOAD:
            KM_LOG_INFO("User requested safe mod unload from overlay");
            if (unloadFlag_) unloadFlag_->store(true);
            PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            return;
        default:
            break;
        }

        if (changed) {
            GameBridge::Instance().UpdateConfig(c, true);
            SyncUiFromConfig();
            UpdateStatsLabels();
        }
    }

    void OnSliderScroll() {
        ModConfig c = GameBridge::Instance().GetConfig();
        int gPos = (int)SendDlgItemMessageW(hwnd_, IDC_SLIDER_GATHER, TBM_GETPOS, 0, 0);
        int sPos = (int)SendDlgItemMessageW(hwnd_, IDC_SLIDER_SHREDDER, TBM_GETPOS, 0, 0);
        int pPos = (int)SendDlgItemMessageW(hwnd_, IDC_SLIDER_PLAYER, TBM_GETPOS, 0, 0);

        c.gatherSpeedMult = gPos / 10.0f;
        c.shredderRadiusMult = sPos / 10.0f;
        c.playerRadiusMult = pPos / 10.0f;
        GameBridge::Instance().UpdateConfig(c, true);
        UpdateSliderLabels(c);
    }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        OverlayWindow* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = (CREATESTRUCTW*)lp;
            self = (OverlayWindow*)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
        } else {
            self = (OverlayWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        }

        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

        switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, self->brushBg_);

            // Header bar
            RECT hdr{ 0, 0, rc.right, 36 };
            FillRect(hdc, &hdr, self->brushHeader_);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(235, 240, 250));
            SelectObject(hdc, self->fontTitle_);
            RECT txt{ 14, 7, rc.right - 14, 32 };
            DrawTextW(hdc, L"Kotámon Mod Overlay  [F6 / Insert]   |   F7 Очистка  •  F8 Склейка  •  F9 Прокачка карт",
                -1, &txt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            // Subtle vertical & horizontal divider lines
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(58, 66, 86));
            HGDIOBJ oldPen = SelectObject(hdc, pen);
            MoveToEx(hdc, 370, 44, nullptr);
            LineTo(hdc, 370, 410);
            MoveToEx(hdc, 14, 416, nullptr);
            LineTo(hdc, rc.right - 14, 416);
            SelectObject(hdc, oldPen);
            DeleteObject(pen);

            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_NCHITTEST: {
            POINT pt{ (short)LOWORD(lp), (short)HIWORD(lp) };
            ScreenToClient(hwnd, &pt);
            if (pt.y >= 0 && pt.y < 36) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_EXITSIZEMOVE: {
            RECT r{};
            if (GetWindowRect(hwnd, &r)) {
                ModConfig c = GameBridge::Instance().GetConfig();
                c.overlayX = r.left;
                c.overlayY = r.top;
                GameBridge::Instance().UpdateConfig(c, true);
            }
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, RGB(228, 232, 240));
            SetBkColor(hdc, RGB(22, 25, 33));
            return (LRESULT)self->brushBg_;
        }
        case WM_COMMAND:
            if (HIWORD(wp) == BN_CLICKED) {
                self->OnControlChanged(LOWORD(wp));
            } else if (HIWORD(wp) == CBN_SELCHANGE) {
                self->OnComboChanged(LOWORD(wp));
            }
            return 0;
        case WM_HSCROLL:
            self->OnSliderScroll();
            return 0;
        case WM_HOTKEY:
            if (wp == 1 || wp == 2) {
                self->ToggleVisibility();
            } else if (wp == 3) {
                GameBridge::Instance().ToggleAutoClean();
                if (self->visible_) self->UpdateStatsLabels();
            } else if (wp == 4) {
                GameBridge::Instance().ToggleAutoConnect();
                if (self->visible_) self->UpdateStatsLabels();
            } else if (wp == 5) {
                GameBridge::Instance().RequestUpgradeAllCardsNow();
                if (self->visible_) self->UpdateStatsLabels();
            }
            return 0;
        case WM_TIMER:
            if (wp == TIMER_HOTKEY) {
                self->PollHotkeys();
            } else if (wp == TIMER_STATS && self->visible_) {
                self->UpdateStatsLabels();
            }
            return 0;
        case WM_CLOSE:
            self->running_.store(false);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
    }
};

} // namespace km
