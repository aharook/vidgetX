#include "luma/platform/windows/WindowsMetricsProvider.h"
#include <dxgi1_2.h>
#include <pdhmsg.h>
#include <algorithm>
#include <vector>
#include <cwctype>

namespace luma {
namespace {
constexpr double kBytesPerGiB = 1024.0 * 1024.0 * 1024.0;

double counterValue(PDH_HCOUNTER counter, DWORD format) {
    if (!counter) return 0.0;
    PDH_FMT_COUNTERVALUE value{};
    if (PdhGetFormattedCounterValue(counter, format, nullptr, &value) != ERROR_SUCCESS || value.CStatus != ERROR_SUCCESS) return 0.0;
    return format == PDH_FMT_LARGE ? static_cast<double>(value.largeValue) : value.doubleValue;
}

std::wstring lower(std::wstring text) {
    std::transform(text.begin(), text.end(), text.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
    return text;
}
}

WindowsMetricsProvider::WindowsMetricsProvider() {
    if (PdhOpenQueryW(nullptr, 0, &cpuQuery_) == ERROR_SUCCESS)
        PdhAddEnglishCounterW(cpuQuery_, L"\\Processor Information(_Total)\\% Processor Utility", 0, &cpuUtility_);

    initializeGpuAdapter();
    if (nvidiaFound_ && PdhOpenQueryW(nullptr, 0, &gpuQuery_) == ERROR_SUCCESS)
        PdhAddEnglishCounterW(gpuQuery_, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &vramCounter_);
}

WindowsMetricsProvider::~WindowsMetricsProvider() {
    if (cpuQuery_) PdhCloseQuery(cpuQuery_);
    if (gpuQuery_) PdhCloseQuery(gpuQuery_);
}

void WindowsMetricsProvider::initializeGpuAdapter() {
    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) return;
    for (UINT index = 0;; ++index) {
        IDXGIAdapter1* adapter = nullptr;
        const auto result = factory->EnumAdapters1(index, &adapter);
        if (result == DXGI_ERROR_NOT_FOUND) break;
        if (FAILED(result) || !adapter) continue;
        DXGI_ADAPTER_DESC1 description{};
        if (SUCCEEDED(adapter->GetDesc1(&description)) && description.VendorId == 0x10DE) {
            nvidiaFound_ = true;
            vramTotalGiB_ = description.DedicatedVideoMemory / kBytesPerGiB;
            wchar_t luid[64]{};
            swprintf(luid, 64, L"luid_0x%08x_0x%08x", static_cast<unsigned>(description.AdapterLuid.HighPart), description.AdapterLuid.LowPart);
            adapterLuid_ = lower(luid);
            adapter->Release();
            break;
        }
        adapter->Release();
    }
    factory->Release();
}

double WindowsMetricsProvider::readCpuUtility() {
    if (cpuQuery_ && cpuUtility_ && PdhCollectQueryData(cpuQuery_) == ERROR_SUCCESS) {
        PDH_FMT_COUNTERVALUE formatted{};
        if (PdhGetFormattedCounterValue(cpuUtility_, PDH_FMT_DOUBLE, nullptr, &formatted) == ERROR_SUCCESS && formatted.CStatus == ERROR_SUCCESS)
            return formatted.doubleValue;
    }
    FILETIME idle{}, kernel{}, user{};
    if (!GetSystemTimes(&idle, &kernel, &user)) return 0.0;
    ULARGE_INTEGER i{}, k{}, u{};
    i.LowPart=idle.dwLowDateTime; i.HighPart=idle.dwHighDateTime;
    k.LowPart=kernel.dwLowDateTime; k.HighPart=kernel.dwHighDateTime;
    u.LowPart=user.dwLowDateTime; u.HighPart=user.dwHighDateTime;
    double result = 0.0;
    if (hasPreviousCpuSample_) {
        const auto total=(k.QuadPart-previousKernel_)+(u.QuadPart-previousUser_);
        const auto idleDelta=i.QuadPart-previousIdle_;
        if(total) result=100.0*static_cast<double>(total-idleDelta)/static_cast<double>(total);
    }
    previousIdle_=i.QuadPart; previousKernel_=k.QuadPart; previousUser_=u.QuadPart; hasPreviousCpuSample_=true;
    return result;
}

double WindowsMetricsProvider::readDedicatedVram() const {
    if (!gpuQuery_ || !vramCounter_ || PdhCollectQueryData(gpuQuery_) != ERROR_SUCCESS) return 0.0;
    DWORD bytes = 0, count = 0;
    auto status = PdhGetFormattedCounterArrayW(vramCounter_, PDH_FMT_LARGE, &bytes, &count, nullptr);
    if (status != PDH_MORE_DATA || bytes == 0) return 0.0;
    std::vector<unsigned char> buffer(bytes);
    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
    status = PdhGetFormattedCounterArrayW(vramCounter_, PDH_FMT_LARGE, &bytes, &count, items);
    if (status != ERROR_SUCCESS) return 0.0;

    double usedBytes = 0.0;
    for (DWORD i = 0; i < count; ++i) {
        if (items[i].FmtValue.CStatus != ERROR_SUCCESS || !items[i].szName) continue;
        if (lower(items[i].szName).find(adapterLuid_) != std::wstring::npos)
            usedBytes += static_cast<double>(items[i].FmtValue.largeValue);
    }
    return usedBytes / kBytesPerGiB;
}

SystemSnapshot WindowsMetricsProvider::read() {
    SystemSnapshot snapshot;
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        snapshot.memoryTotalGiB = memory.ullTotalPhys / kBytesPerGiB;
        snapshot.memoryUsedGiB = (memory.ullTotalPhys - memory.ullAvailPhys) / kBytesPerGiB;
    }
    snapshot.cpuUtilityPercent = readCpuUtility();
    snapshot.nvidiaAvailable = nvidiaFound_ && vramCounter_;
    snapshot.nvidiaVramTotalGiB = vramTotalGiB_;
    snapshot.nvidiaVramUsedGiB = readDedicatedVram();
    return snapshot;
}

}
