#pragma once
#include "luma/core/IMetricsProvider.h"
#include <windows.h>
#include <pdh.h>
#include <string>

namespace luma {

class WindowsMetricsProvider final : public IMetricsProvider {
public:
    WindowsMetricsProvider();
    ~WindowsMetricsProvider() override;
    SystemSnapshot read() override;

private:
    void initializeGpuAdapter();
    double readCpuUtility();
    double readDedicatedVram() const;

    PDH_HQUERY cpuQuery_ = nullptr;
    PDH_HCOUNTER cpuUtility_ = nullptr;
    PDH_HQUERY gpuQuery_ = nullptr;
    PDH_HCOUNTER vramCounter_ = nullptr;
    std::wstring adapterLuid_;
    double vramTotalGiB_ = 0.0;
    bool nvidiaFound_ = false;
    ULONGLONG previousIdle_ = 0;
    ULONGLONG previousKernel_ = 0;
    ULONGLONG previousUser_ = 0;
    bool hasPreviousCpuSample_ = false;
};

}
