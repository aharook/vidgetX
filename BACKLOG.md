# Luma Monitor backlog

## Active

- [blocked] Compare live values with Task Manager and test FPS over an actual game; no game is running in the available session.
- [ ] Complete install/start-menu validation on the user's Windows session.

## Done

- [x] Migrate from WebView2 to Qt 6 Widgets.
- [x] Split app startup, UI, Windows metrics, startup settings, and FPS collection into separate components.
- [x] Read CPU using Windows Processor Utility with GetSystemTimes fallback.
- [x] Read system RAM and NVIDIA dedicated VRAM using Windows APIs, DXGI, and PDH.
- [x] Build and deploy Qt 6.12.1 MinGW application with `windeployqt`.
- [x] Keep the compact and expanded screens separate; both show metrics in a horizontal row.
