# Luma Monitor

Компактний Windows-віджет поверх інших вікон. Нативна частина написана на C++, інтерфейс — HTML/CSS/JavaScript у WebView2. Node.js і Rust не потрібні.

## Збірка у Windows

Потрібні Visual Studio Build Tools із C++ workload, CMake, WebView2 Runtime і NuGet-пакет `Microsoft.Web.WebView2` (SDK). Вкажіть `WEBVIEW2_SDK_DIR` на каталог розпакованого NuGet-пакета, де є `build/native/include/WebView2.h` і `build/native/x64/WebView2LoaderStatic.lib`.

```powershell
cmake -S . -B build -DWEBVIEW2_SDK_DIR="C:/path/to/Microsoft.Web.WebView2"
cmake --build build --config Release
```

Після збірки запусти `Install-LumaMonitor.ps1` з PowerShell. Скрипт створює ярлик у меню «Пуск» і додає застосунок до автозапуску поточного користувача. Для ярлика без автозапуску запусти `./Install-LumaMonitor.ps1 -DisableStartup`.

Після збірки каталог `build/Release/ui` міститиме файли інтерфейсу, а `LumaMonitor.exe` запускатиме віджет. Для перегляду макета без збірки можна відкрити `src/index.html` у браузері.

## Стан реалізації

- Готове нативне always-on-top вікно, яке розгортається натисканням.
- C++ збирає системне навантаження CPU та використання фізичної пам'яті; графік показує останню хвилину CPU.
- Використання виділеної відеопам'яті NVIDIA збирається через GPU Adapter Memory counters, адаптер визначається за NVIDIA vendor ID та DXGI LUID; AMD не включається в значення.
- CPU використовує Windows Processor Utility PDH counter, щоб краще збігатися з диспетчером завдань.
- FPS збирається PresentMon для процесу активного вікна. `PresentMon-2.6.1-x64.exe` має лежати поруч із `LumaMonitor.exe`.
- Температури ще не підключені.
- Вікно відкривається по центру робочої області. Меню віджета дозволяє вимкнути автозапуск і згорнути його в маленький індикатор.
