# Luma Monitor

Нативний Windows-застосунок на Qt 6 Widgets. `main.cpp` лише створює залежності та запускає вікно; системні метрики, FPS, налаштування автозапуску й UI розділено на окремі компоненти.

## Збірка

Потрібні Qt 6.12.1 MinGW 64-bit kit, сумісний MinGW, CMake та PresentMon поруч із вихідними файлами в `build/` або `third_party/PresentMon/`.

```powershell
cmake -S . -B build-qt -G "MinGW Makefiles" `
  -DCMAKE_PREFIX_PATH="D:/qt/6.12.1/mingw_64" `
  -DCMAKE_CXX_COMPILER="D:/qt/Tools/mingw1510_64/bin/g++.exe" `
  -DCMAKE_MAKE_PROGRAM="D:/qt/Tools/mingw1510_64/bin/mingw32-make.exe"
cmake --build build-qt --config Release
```

`windeployqt` автоматично копіює Qt runtime до `build-qt`. Для ярлика в «Пуск» і реєстрації застосунку запусти `./Install-LumaMonitor.ps1`.

## Архітектура

- `src/main.cpp` — точка запуску.
- `src/ui` — компактний рядковий віджет і окремий екран статистики.
- `src/platform/windows` — CPU, RAM, NVIDIA VRAM, FPS і автозапуск.
- `include/luma/core` — модель знімка системи та інтерфейс метрик.

CPU читається через Windows Processor Utility. Окремо показується виділена відеопамʼять NVIDIA; її обсяг визначається з адаптера через DXGI. FPS збирається PresentMon для активного вікна.
