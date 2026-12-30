#include "metrics.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dxgi1_2.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <algorithm>
#include <string>
#include <vector>
#include <cwctype>
#include <deque>
#include <mutex>
#include <thread>
#include <chrono>
#include <sstream>
#include <cstdlib>
#include <atomic>
#include <shlwapi.h>
#include <map>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "pdh.lib")

namespace {
ULONGLONG prev_idle = 0, prev_kernel = 0, prev_user = 0;
bool has_prev = false;
PDH_HQUERY gpu_query = nullptr;
PDH_HCOUNTER gpu_counter = nullptr;
PDH_HCOUNTER vram_counter = nullptr;
PDH_HQUERY cpu_query = nullptr;
PDH_HCOUNTER cpu_utility_counter = nullptr;
bool gpu_initialized = false;
bool nvidia_found = false;
std::wstring nvidia_luid;
float nvidia_vram_total_gb = 0.0f;
std::mutex fps_mutex;
std::deque<std::chrono::steady_clock::time_point> frame_times;
std::atomic<bool> fps_running{false};
std::atomic<float> current_fps{0.0f};
std::atomic<bool> fps_available{false};
std::thread fps_thread;
HANDLE fps_process_handle = nullptr;
ULONGLONG value(FILETIME t) {
    ULARGE_INTEGER v{};
    v.LowPart = t.dwLowDateTime;
    v.HighPart = t.dwHighDateTime;
    return v.QuadPart;
}

void initialize_gpu_counter() {
    gpu_initialized = true;
    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) return;
    for (UINT index = 0;; ++index) {
        IDXGIAdapter1* adapter = nullptr;
        if (factory->EnumAdapters1(index, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc)) && desc.VendorId == 0x10DE) {
            nvidia_found = true;
            nvidia_vram_total_gb = static_cast<float>(desc.DedicatedVideoMemory / (1024.0 * 1024.0 * 1024.0));
            wchar_t luid[64]{};
            swprintf_s(luid, L"luid_0x%08x_0x%08x", static_cast<unsigned>(desc.AdapterLuid.HighPart), desc.AdapterLuid.LowPart);
            nvidia_luid = luid;
            adapter->Release();
            break;
        }
        adapter->Release();
    }
    factory->Release();
    if (!nvidia_found) return;
    if (PdhOpenQueryW(nullptr, 0, &gpu_query) != ERROR_SUCCESS) return;
    if (PdhAddEnglishCounterW(gpu_query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu_counter) != ERROR_SUCCESS) {
        PdhCloseQuery(gpu_query); gpu_query = nullptr; gpu_counter = nullptr;
        return;
    }
    if (PdhAddEnglishCounterW(gpu_query, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &vram_counter) != ERROR_SUCCESS) vram_counter = nullptr;
    PdhOpenQueryW(nullptr, 0, &cpu_query);
    if (cpu_query && PdhAddEnglishCounterW(cpu_query, L"\\Processor Information(_Total)\\% Processor Utility", 0, &cpu_utility_counter) != ERROR_SUCCESS) {
        PdhCloseQuery(cpu_query); cpu_query = nullptr; cpu_utility_counter = nullptr;
    }
}

struct NvidiaStats { float vram_used_gb; float vram_total_gb; bool available; };

NvidiaStats read_nvidia_gpu() {
    if (!gpu_initialized) initialize_gpu_counter();
    if (!nvidia_found || !gpu_query || !gpu_counter) return {0.0f, nvidia_vram_total_gb, false};
    if (PdhCollectQueryData(gpu_query) != ERROR_SUCCESS) return {0.0f, nvidia_vram_total_gb, false};
    DWORD bytes = 0, count = 0;
    auto status = PdhGetFormattedCounterArrayW(gpu_counter, PDH_FMT_DOUBLE, &bytes, &count, nullptr);
    if (status != PDH_MORE_DATA || bytes == 0) return {0.0f, nvidia_vram_total_gb, false};
    std::vector<unsigned char> buffer(bytes);
    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
    status = PdhGetFormattedCounterArrayW(gpu_counter, PDH_FMT_DOUBLE, &bytes, &count, items);
    if (status != ERROR_SUCCESS) return {0.0f, nvidia_vram_total_gb, false};
    double vram_used = 0;
    if (vram_counter) {
        DWORD mem_bytes = 0, mem_count = 0;
        auto mem_status = PdhGetFormattedCounterArrayW(vram_counter, PDH_FMT_LARGE, &mem_bytes, &mem_count, nullptr);
        if (mem_status == PDH_MORE_DATA && mem_bytes) {
            std::vector<unsigned char> mem_buffer(mem_bytes);
            auto* mem_items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(mem_buffer.data());
            mem_status = PdhGetFormattedCounterArrayW(vram_counter, PDH_FMT_LARGE, &mem_bytes, &mem_count, mem_items);
            if (mem_status == ERROR_SUCCESS) {
                for (DWORD i = 0; i < mem_count; ++i) {
                    if (!mem_items[i].szName || mem_items[i].FmtValue.CStatus != ERROR_SUCCESS) continue;
                    std::wstring name(mem_items[i].szName);
                    std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
                    if (name.find(nvidia_luid) != std::wstring::npos) vram_used += static_cast<double>(mem_items[i].FmtValue.largeValue);
                }
            }
        }
    }
    std::map<unsigned, double> by_engine;
    for (DWORD i = 0; i < count; ++i) {
        if (!items[i].szName || items[i].FmtValue.CStatus != ERROR_SUCCESS) continue;
        std::wstring name(items[i].szName);
        std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
        if (name.find(nvidia_luid) == std::wstring::npos) continue;
        const auto engine_pos = name.find(L"_eng_");
        if (engine_pos == std::wstring::npos) continue;
        const auto number_start = engine_pos + 5;
        const auto number_end = name.find(L'_', number_start);
        if (number_end == std::wstring::npos) continue;
        const auto engine_id = static_cast<unsigned>(std::wcstoul(name.substr(number_start, number_end - number_start).c_str(), nullptr, 10));
        by_engine[engine_id] += items[i].FmtValue.doubleValue;
    }
    return {static_cast<float>(vram_used / (1024.0 * 1024.0 * 1024.0)), nvidia_vram_total_gb, vram_counter != nullptr};
}

std::vector<std::string> parse_csv(const std::string& row) {
    std::vector<std::string> fields;
    std::string field; bool quoted = false;
    for (size_t i = 0; i < row.size(); ++i) {
        const char ch = row[i];
        if (ch == '"') {
            if (quoted && i + 1 < row.size() && row[i + 1] == '"') { field.push_back('"'); ++i; }
            else quoted = !quoted;
        } else if (ch == ',' && !quoted) { fields.push_back(std::move(field)); field.clear(); }
        else field.push_back(ch);
    }
    fields.push_back(std::move(field));
    return fields;
}

void frame_capture_loop() {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    PathRemoveFileSpecW(exe);
    std::wstring tool = std::wstring(exe) + L"\\PresentMon-2.6.1-x64.exe";
    if (GetFileAttributesW(tool.c_str()) == INVALID_FILE_ATTRIBUTES) {
        tool = std::wstring(exe) + L"\\PresentMon.exe";
        if (GetFileAttributesW(tool.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    }

    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE read_pipe = nullptr, write_pipe = nullptr;
    if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) return;
    SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW startup{}; startup.cb = sizeof(startup); startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = write_pipe; startup.hStdError = GetStdHandle(STD_ERROR_HANDLE); startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + tool + L"\" --output_stdout --no_console_stats";
    if (!CreateProcessW(tool.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, exe, &startup, &process)) {
        CloseHandle(read_pipe); CloseHandle(write_pipe); return;
    }
    fps_process_handle = process.hProcess;
    CloseHandle(write_pipe);

    std::string line; char chunk[4096]; DWORD received = 0;
    int pid_col = -1, interval_col = -1;
    while (fps_running && ReadFile(read_pipe, chunk, sizeof(chunk), &received, nullptr) && received) {
        for (DWORD n = 0; n < received; ++n) {
            if (chunk[n] != '\n') { if (chunk[n] != '\r') line.push_back(chunk[n]); continue; }
            if (line.empty()) continue;
            const auto columns = parse_csv(line);
            line.clear();
            if (pid_col < 0) {
                for (size_t c = 0; c < columns.size(); ++c) {
                    if (columns[c] == "ProcessID") pid_col = static_cast<int>(c);
                    if (columns[c] == "MsBetweenPresents") interval_col = static_cast<int>(c);
                }
                continue;
            }
            if (pid_col >= static_cast<int>(columns.size()) || interval_col >= static_cast<int>(columns.size())) continue;
            wchar_t* end = nullptr;
            const DWORD row_pid = static_cast<DWORD>(wcstoul(std::wstring(columns[pid_col].begin(), columns[pid_col].end()).c_str(), &end, 10));
            if (!row_pid || row_pid == GetCurrentProcessId()) continue;
            const auto fg = GetForegroundWindow(); DWORD fg_pid = 0;
            if (fg) GetWindowThreadProcessId(fg, &fg_pid);
            if (!fg_pid || row_pid != fg_pid) continue;
            const double frame_ms = std::strtod(columns[interval_col].c_str(), nullptr);
            if (frame_ms <= 0.0 || frame_ms > 1000.0) continue;
            const auto now = std::chrono::steady_clock::now();
            std::lock_guard<std::mutex> lock(fps_mutex);
            frame_times.push_back(now);
            while (!frame_times.empty() && now - frame_times.front() > std::chrono::seconds(1)) frame_times.pop_front();
            current_fps = static_cast<float>(frame_times.size());
            fps_available = true;
        }
    }
    CloseHandle(read_pipe);
    if (WaitForSingleObject(process.hProcess, 1000) == WAIT_TIMEOUT) TerminateProcess(process.hProcess, 0);
    CloseHandle(process.hThread); CloseHandle(process.hProcess);
    fps_process_handle = nullptr;
}
}

void start_frame_capture() {
    if (fps_running.exchange(true)) return;
    fps_thread = std::thread(frame_capture_loop);
}

void stop_frame_capture() {
    fps_running = false;
    if (fps_process_handle) TerminateProcess(fps_process_handle, 0);
    if (fps_thread.joinable()) fps_thread.join();
}

Metrics read_metrics() {
    FILETIME idle{}, kernel{}, user{};
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (!GetSystemTimes(&idle, &kernel, &user) || !GlobalMemoryStatusEx(&mem)) return {};

    const auto i = value(idle), k = value(kernel), u = value(user);
    float cpu = 0;
    bool cpu_read = false;
    if (cpu_query && cpu_utility_counter && PdhCollectQueryData(cpu_query) == ERROR_SUCCESS) {
        PDH_FMT_COUNTERVALUE value{};
        if (PdhGetFormattedCounterValue(cpu_utility_counter, PDH_FMT_DOUBLE, nullptr, &value) == ERROR_SUCCESS && value.CStatus == ERROR_SUCCESS) {
            cpu = static_cast<float>(value.doubleValue);
            cpu_read = true;
        }
    }
    if (!cpu_read && has_prev) {
        const auto total = (k - prev_kernel) + (u - prev_user);
        const auto idle_delta = i - prev_idle;
        if (total) cpu = 100.0f * static_cast<float>(total - idle_delta) / static_cast<float>(total);
    }
    prev_idle = i; prev_kernel = k; prev_user = u; has_prev = true;
    constexpr double gib = 1024.0 * 1024.0 * 1024.0;
    const auto gpu = read_nvidia_gpu();
    return {cpu,
        static_cast<float>((mem.ullTotalPhys - mem.ullAvailPhys) / gib),
        static_cast<float>(mem.ullTotalPhys / gib), gpu.vram_used_gb, gpu.vram_total_gb, gpu.available, current_fps.load(), fps_available.load()};
}
