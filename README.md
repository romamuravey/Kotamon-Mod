# 🐱 Kotamon Mod (Single-Player QoL / Trainer)

![Platform](https://img.shields.io/badge/Windows-x64-0078D6?style=for-the-badge&logo=windows&logoColor=white)
![Language](https://img.shields.io/badge/C%2B%2B20-MSVC%20%2F%20IL2CPP-8b5cf6?style=for-the-badge&logo=cplusplus&logoColor=white)
![License](https://img.shields.io/badge/License-MIT-34d399?style=for-the-badge)

Автономное C++ мод-меню / QoL-трейнер с внутриигровым оверлеем для одиночной игры **Kotamon** (Unity IL2CPP x64).

> **Дисклеймер:** мод предназначен исключительно для одиночной (offline / single-player) игры. Репозиторий содержит только исходный код мода без файлов и ассетов самой игры.

---

## ✨ Возможности

Открытие/скрытие меню в игре: **`F6`** или **`Insert`**. Все настройки автоматически сохраняются в `kotamon_mod.ini`.

- **Ускорение сбора мусора** (`GatherSpeedMult`, `1x–10x`).
- **Гарантированный лут с куч** — гарантированный дроп фигурок, косплеев и коробок с картами (`GuaranteeFigure`, `GuaranteeCosplay`, `GuaranteeCardBox`).
- **Бесконечный мешок для мусора** (`InfiniteBag`, с безопасным лимитом `BagSafeLimit`).
- **Радиус подбора** — множитель магнита шредера (`ShredderRadiusMult`) и радиуса игрока (`PlayerRadiusMult`, `1x–10x`).
- **Бесконечная выносливость** (`InfiniteStamina`).
- **Умный спавн мусора** (`SmartTrash`) и закрепление конкретного ID предмета (`PinTrash`).
- **Умный дроп и авто-апгрейд карт** (`SmartCardDrop` — падают карты без Foil; `AutoUpgradeCards` — автоматическое объединение 3x → следующий тир → Foil).
- **Быстрое пиво из автомата** (`DrinkBeerDirectlyFromVending`) и спавнер предметов в мире (`SpawnItem`).

---

## 🚀 Быстрый запуск (готовая сборка)

1. Перейди в раздел **[Releases](https://github.com/romamuravey/Kotamon-Mod/releases)** и скачай архив **`Kotamon-Mod-v1.0.0.zip`**.
2. Распакуй архив в любую папку (важно, чтобы `KotamonLauncher.exe` и `KotamonMod.dll` лежали рядом).
3. Сначала запусти саму игру **Kotamon**, дождись загрузки.
4. Запусти **`KotamonLauncher.exe`** (при необходимости — от имени администратора).
5. В игре нажми **`F6`** или **`Insert`**, чтобы открыть оверлей!

> **Примечание про антивирус:** `KotamonLauncher.exe` — самописный неподписанный C++ загрузчик DLL для одиночной игры, поэтому Windows Defender может выдать ложное предупреждение. Весь исходный код полностью открыт в папке `src/`, при желании его легко собрать самостоятельно с нуля.

---

## 🛠️ Сборка из исходников

Требуется **Windows x64** и **Visual Studio** с компонентом *«Разработка классических приложений на C++» (MSVC x64)*.

```bat
build.bat
```

Скрипт автоматически найдёт установленную Visual Studio через `vswhere.exe` и соберёт `build\KotamonMod.dll` и `build\KotamonLauncher.exe`.

---

## 📁 Структура проекта

- `src/launcher/main.cpp` — консольный загрузчик `KotamonLauncher.exe` (x64).
- `src/mod/dllmain.cpp` — точка входа `KotamonMod.dll`.
- `src/mod/il2cpp_api.h` — работа с рантаймом Unity IL2CPP.
- `src/mod/hooker.h` — движок хуков функций.
- `src/mod/game_bridge.h` — игровая логика и функции мода.
- `src/mod/overlay.h` — внутриигровой оверлей-интерфейс.
- `src/common/config.h`, `src/common/logger.h` — сохранение `.ini` конфига и логгер.
