#pragma once

struct Metrics {
    float cpu_percent;
    float memory_used_gb;
    float memory_total_gb;
    float nvidia_vram_used_gb;
    float nvidia_vram_total_gb;
    bool nvidia_gpu_available;
    float fps;
    bool fps_available;
};

Metrics read_metrics();
void start_frame_capture();
void stop_frame_capture();
