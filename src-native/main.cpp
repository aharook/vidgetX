#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <WebView2.h>
#include <shlwapi.h>
#include <urlmon.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <iterator>
#include <functional>
#include <atomic>
#include <winreg.h>
#include <shlobj.h>
#include "metrics.h"

template<class Interface, class... Args>
class LambdaHandler final : public Interface {
public:
    explicit LambdaHandler(std::function<HRESULT(Args...)> callback) : callback_(std::move(callback)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (!object) return E_POINTER;
        *object = static_cast<Interface*>(this); AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override { const auto count = --references_; if (!count) delete this; return count; }
    HRESULT STDMETHODCALLTYPE Invoke(Args... args) override { return callback_(args...); }
private:
    std::atomic<ULONG> references_{1};
    std::function<HRESULT(Args...)> callback_;
};

template<class Interface, class... Args, class F>
LambdaHandler<Interface, Args...>* make_handler(F&& callback) {
    return new LambdaHandler<Interface, Args...>(std::function<HRESULT(Args...)>(std::forward<F>(callback)));
}

namespace {
constexpr wchar_t kClass[] = L"LumaMonitorWindow";
constexpr UINT kCompactWidth = 620, kCompactHeight = 144;
constexpr UINT kOpenWidth = 760, kOpenHeight = 460;
constexpr UINT kMiniWidth = 74, kMiniHeight = 34;
HWND g_window = nullptr;
ICoreWebView2Controller* g_controller = nullptr;
ICoreWebView2* g_webview = nullptr;
bool g_open = false;
bool g_collapsed = false;
EventRegistrationToken g_message_token{};

UINT system_dpi() {
    const auto user32 = GetModuleHandleW(L"user32.dll");
    using GetDpiFn = UINT(WINAPI*)();
    const auto get_dpi = reinterpret_cast<GetDpiFn>(GetProcAddress(user32, "GetDpiForSystem"));
    return get_dpi ? get_dpi() : 96;
}

void position_centered(UINT width, UINT height) {
    RECT area{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    const UINT dpi = system_dpi();
    const int pixel_width = MulDiv(static_cast<int>(width), static_cast<int>(dpi), 96);
    const int pixel_height = MulDiv(static_cast<int>(height), static_cast<int>(dpi), 96);
    const int x = area.left + (area.right - area.left - pixel_width) / 2;
    const int y = area.top + 22;
    SetWindowPos(g_window, HWND_TOPMOST, x, y, pixel_width, pixel_height, SWP_NOACTIVATE);
}

std::wstring app_dir() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    PathRemoveFileSpecW(path);
    return path;
}

void send_metrics() {
    const auto m = read_metrics();
    std::wostringstream json;
    json << std::fixed << std::setprecision(2)
         << L"{\"type\":\"metrics\",\"cpu_percent\":" << m.cpu_percent
         << L",\"memory_used_gb\":" << m.memory_used_gb
         << L",\"memory_total_gb\":" << m.memory_total_gb
         << L",\"nvidia_vram_used_gb\":" << m.nvidia_vram_used_gb
         << L",\"nvidia_vram_total_gb\":" << m.nvidia_vram_total_gb
         << L",\"nvidia_gpu_available\":" << (m.nvidia_gpu_available ? L"true" : L"false")
         << L",\"fps\":" << m.fps
         << L",\"fps_available\":" << (m.fps_available ? L"true" : L"false") << L"}";
    g_webview->PostWebMessageAsJson(json.str().c_str());
}

void toggle_details() {
    if (g_collapsed) return;
    g_open = !g_open;
    position_centered(g_open ? kOpenWidth : kCompactWidth, g_open ? kOpenHeight : kCompactHeight);
    if (g_webview) g_webview->PostWebMessageAsJson(g_open ? L"{\"type\":\"open\"}" : L"{\"type\":\"close\"}");
}

bool autostart_enabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    wchar_t value[1024]{}; DWORD bytes = sizeof(value), type = 0;
    const auto status = RegQueryValueExW(key, L"LumaMonitor", nullptr, &type, reinterpret_cast<BYTE*>(value), &bytes);
    RegCloseKey(key);
    return status == ERROR_SUCCESS && type == REG_SZ && value[0] != L'\0';
}

bool autostart_configured() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    const auto status = RegQueryValueExW(key, L"LumaMonitor", nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

void set_autostart(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    if (enabled) {
        wchar_t path[MAX_PATH]{}; GetModuleFileNameW(nullptr, path, MAX_PATH);
        const std::wstring command = L"\"" + std::wstring(path) + L"\"";
        RegSetValueExW(key, L"LumaMonitor", 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    } else {
        const wchar_t disabled[] = L"";
        RegSetValueExW(key, L"LumaMonitor", 0, REG_SZ, reinterpret_cast<const BYTE*>(disabled), sizeof(disabled));
    }
    RegCloseKey(key);
}

void ensure_start_menu_shortcut() {
    PWSTR programs = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Programs, KF_FLAG_CREATE, nullptr, &programs))) return;
    wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const std::wstring shortcut = std::wstring(programs) + L"\\Luma Monitor.lnk";
    CoTaskMemFree(programs);
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link)))) return;
    link->SetPath(exe); link->SetDescription(L"Luma Monitor — системний віджет"); link->SetIconLocation(exe, 0);
    IPersistFile* file = nullptr;
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file)))) {
        file->Save(shortcut.c_str(), TRUE); file->Release();
    }
    link->Release();
}

void set_collapsed(bool collapsed) {
    g_collapsed = collapsed; g_open = false;
    position_centered(collapsed ? kMiniWidth : kCompactWidth, collapsed ? kMiniHeight : kCompactHeight);
    if (g_webview) g_webview->PostWebMessageAsJson(collapsed ? L"{\"type\":\"mini\"}" : L"{\"type\":\"restore\"}");
}

LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (g_controller) {
            RECT bounds{}; GetClientRect(hwnd, &bounds); g_controller->put_Bounds(bounds);
        }
        return 0;
    case WM_TIMER: send_metrics(); return 0;
    case WM_DESTROY: KillTimer(hwnd, 1); stop_frame_capture(); PostQuitMessage(0); return 0;
    default: return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

HRESULT initialize_webview() {
    const auto user_data = app_dir() + L"\\WebView2Data";
    const auto loader_path = app_dir() + L"\\WebView2Loader.dll";
    HMODULE loader = LoadLibraryW(loader_path.c_str());
    if (!loader) return HRESULT_FROM_WIN32(GetLastError());
    using CreateEnvironmentFn = HRESULT(STDAPICALLTYPE*)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
    const auto create_environment = reinterpret_cast<CreateEnvironmentFn>(GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions"));
    if (!create_environment) return HRESULT_FROM_WIN32(GetLastError());
    auto* env_handler = make_handler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment*>(
            [](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(result) || !env) return result;
                auto* controller_handler = make_handler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller*>(
                        [](HRESULT hr, ICoreWebView2Controller* controller) -> HRESULT {
                            if (FAILED(hr) || !controller) return hr;
                            g_controller = controller; g_controller->AddRef();
                            g_controller->put_IsVisible(TRUE);
                            g_controller->put_ZoomFactor(1.0);
                            ICoreWebView2Controller2* controller2 = nullptr;
                            if (SUCCEEDED(g_controller->QueryInterface(IID_ICoreWebView2Controller2, reinterpret_cast<void**>(&controller2)))) {
                                COREWEBVIEW2_COLOR transparent{0, 0, 0, 0};
                                controller2->put_DefaultBackgroundColor(transparent);
                                controller2->Release();
                            }
                            g_controller->get_CoreWebView2(&g_webview);
                            RECT bounds{}; GetClientRect(g_window, &bounds); g_controller->put_Bounds(bounds);
                            const auto file_path = app_dir() + L"\\ui\\index.html";
                            wchar_t url[2048]{};
                            DWORD url_length = static_cast<DWORD>(std::size(url));
                            if (FAILED(UrlCreateFromPathW(file_path.c_str(), url, &url_length, 0))) return E_FAIL;
                            g_webview->Navigate(url);
                            auto* message_handler = make_handler<ICoreWebView2WebMessageReceivedEventHandler, ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*>(
                                    [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                        LPWSTR message = nullptr;
                                        if (SUCCEEDED(args->get_WebMessageAsJson(&message)) && message) {
                                            const std::wstring incoming(message);
                                            CoTaskMemFree(message);
                                            if (incoming.find(L"toggle") != std::wstring::npos) toggle_details();
                                            else if (incoming.find(L"autostart_on") != std::wstring::npos) { set_autostart(true); if (g_webview) g_webview->PostWebMessageAsJson(L"{\"type\":\"autostart\",\"enabled\":true}"); }
                                            else if (incoming.find(L"autostart_off") != std::wstring::npos) { set_autostart(false); if (g_webview) g_webview->PostWebMessageAsJson(L"{\"type\":\"autostart\",\"enabled\":false}"); }
                                            else if (incoming.find(L"mini") != std::wstring::npos) set_collapsed(true);
                                            else if (incoming.find(L"restore") != std::wstring::npos) set_collapsed(false);
                                            else if (incoming.find(L"metrics") != std::wstring::npos) send_metrics();
                                            else if (incoming.find(L"ready") != std::wstring::npos && g_webview) g_webview->PostWebMessageAsJson(autostart_enabled() ? L"{\"type\":\"autostart\",\"enabled\":true}" : L"{\"type\":\"autostart\",\"enabled\":false}");
                                        }
                                        return S_OK;
                                    });
                            g_webview->add_WebMessageReceived(message_handler, &g_message_token);
                            message_handler->Release();
                            SetTimer(g_window, 1, 1000, nullptr);
                            return S_OK;
                        });
                const auto hr = env->CreateCoreWebView2Controller(g_window, controller_handler);
                controller_handler->Release();
                return hr;
            });
    const auto hr = create_environment(nullptr, user_data.c_str(), nullptr, env_handler);
    env_handler->Release();
    return hr;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    if (const auto user32 = GetModuleHandleW(L"user32.dll")) {
        using SetDpiContextFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        if (const auto set_dpi = reinterpret_cast<SetDpiContextFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")))
            set_dpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ensure_start_menu_shortcut();
    if (!autostart_configured()) set_autostart(true);
    WNDCLASSW wc{}; wc.hInstance = instance; wc.lpfnWndProc = window_proc;
    wc.lpszClassName = kClass; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const UINT dpi = system_dpi();
    const int initial_width = MulDiv(static_cast<int>(kCompactWidth), static_cast<int>(dpi), 96);
    const int initial_height = MulDiv(static_cast<int>(kCompactHeight), static_cast<int>(dpi), 96);
    const int initial_x = work.left + (work.right - work.left - initial_width) / 2;
    const int initial_y = work.top + 22;
    g_window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kClass, L"Luma Monitor",
        WS_POPUP, initial_x, initial_y, initial_width, initial_height, nullptr, nullptr, instance, nullptr);
    if (!g_window) return 1;
    ShowWindow(g_window, show);
    start_frame_capture();
    const auto hr = initialize_webview();
    if (FAILED(hr)) { MessageBoxW(g_window, L"Не вдалося запустити WebView2. Перевірте, чи встановлено WebView2 Runtime.", L"Luma Monitor", MB_ICONERROR); return 1; }
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
