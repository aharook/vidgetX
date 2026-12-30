#pragma once

namespace luma {

struct SystemSnapshot {
    double cpuUtilityPercent = 0.0;
    double memoryUsedGiB = 0.0;
    double memoryTotalGiB = 0.0;
    double nvidiaVramUsedGiB = 0.0;
    double nvidiaVramTotalGiB = 0.0;
    double fps = 0.0;
    bool nvidiaAvailable = false;
    bool fpsAvailable = false;
};

}
