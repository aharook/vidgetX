# Luma Monitor backlog

## Active

- [blocked] Verify live FPS values against an actual game process; no game is running in the available session.
- [blocked] Verify NVIDIA VRAM reading against Task Manager on the user's game workload; no game is running in this session.
- [blocked] Verify all live values and expanded-panel rendering on the user's display; the sandbox cannot capture the interactive WebView2 window or game workload.

## Done

- [x] Obtain WebView2 SDK from the user's NuGet restore at `C:\Users\Admin\.nuget\packages\microsoft.web.webview2\1.0.4443.33`.
- [x] Build the Windows desktop app and fix compile/link issues. `cmake --build build --config Release` succeeds with MinGW 13.1.0; `LumaMonitor.exe` starts and stays running.
- [x] Integrate PresentMon stdout capture, select frame events from the foreground process, and show FPS in the compact widget. PresentMon 2.6.1 is copied beside the app at build time.
- [x] Center the window and keep it centered as it expands or collapses.
- [x] Add tiny indicator mode, autostart toggle, and Start menu shortcut creation.
- [x] Redesign compact view as four metric cards with green/amber/red utilization colors.
- [x] Correct compact native window dimensions to match the redesigned UI; add per-monitor DPI awareness and transparent WebView2 background.
- [x] Move compact, expanded, and mini windows to the top-center of the work area.
- [x] Add install/uninstall scripts for Start menu and Windows app registration.
- [ ] Verify NVIDIA-only GPU counter matching and render unavailable state correctly.

## Done

- [x] Replace Tauri/Rust with C++ and WebView2 host.
- [x] Collect CPU and RAM metrics in native code.
- [x] Add NVIDIA-only GPU Adapter Memory counter filtering using DXGI adapter LUID.
- [x] Replace CPU wall-time estimate with Windows Processor Utility counter to match Task Manager semantics.
