cmake_minimum_required(VERSION 3.22)
project(LumaMonitor VERSION 0.2.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Luma Monitor currently targets Windows only")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets)

add_executable(LumaMonitor WIN32
    src/main.cpp
    src/ui/MainWindow.cpp
    src/platform/windows/WindowsMetricsProvider.cpp
    src/platform/windows/WindowsStartupService.cpp
    src/platform/windows/PresentMonFpsProvider.cpp
    include/luma/ui/MainWindow.h
    include/luma/core/IMetricsProvider.h
    include/luma/core/SystemSnapshot.h
    include/luma/platform/windows/WindowsMetricsProvider.h
    include/luma/platform/windows/WindowsStartupService.h
    include/luma/platform/windows/PresentMonFpsProvider.h
)

target_include_directories(LumaMonitor PRIVATE include)
target_link_libraries(LumaMonitor PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets pdh dxgi advapi32)
target_compile_definitions(LumaMonitor PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

if(MINGW)
    target_link_options(LumaMonitor PRIVATE -municode)
endif()

find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${Qt6_DIR}/../../../bin" "$ENV{QT_ROOT}/bin")
if(WINDEPLOYQT_EXECUTABLE)
    add_custom_command(TARGET LumaMonitor POST_BUILD
        COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-translations --no-compiler-runtime "$<TARGET_FILE:LumaMonitor>"
        COMMENT "Deploying Qt runtime")
endif()

find_file(PRESENTMON_TOOL NAMES PresentMon.exe PresentMon-2.6.1-x64.exe
    HINTS "${CMAKE_SOURCE_DIR}/third_party/PresentMon" "${CMAKE_SOURCE_DIR}/build")
if(PRESENTMON_TOOL)
    add_custom_command(TARGET LumaMonitor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PRESENTMON_TOOL}"
            "$<TARGET_FILE_DIR:LumaMonitor>/PresentMon.exe")
endif()
