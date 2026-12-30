cmake_minimum_required(VERSION 3.22)
project(LumaMonitor LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "Luma Monitor currently targets Windows only")
endif()

set(WEBVIEW2_SDK_DIR "" CACHE PATH "Path to the NuGet Microsoft.Web.WebView2 package")
find_path(WEBVIEW2_INCLUDE_DIR WebView2.h
  HINTS "${WEBVIEW2_SDK_DIR}/build/native/include" "$ENV{WEBVIEW2_SDK_DIR}/build/native/include")
find_file(WEBVIEW2_LOADER_DLL WebView2Loader.dll
  HINTS "${WEBVIEW2_SDK_DIR}/build/native/x64" "$ENV{WEBVIEW2_SDK_DIR}/build/native/x64")
if(NOT WEBVIEW2_INCLUDE_DIR OR NOT WEBVIEW2_LOADER_DLL)
  message(FATAL_ERROR "WebView2 SDK not found. Install Microsoft.Web.WebView2 NuGet package and set WEBVIEW2_SDK_DIR to its package folder.")
endif()

add_executable(LumaMonitor WIN32 src-native/main.cpp src-native/metrics.cpp)
target_compile_features(LumaMonitor PRIVATE cxx_std_17)
target_compile_definitions(LumaMonitor PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MINGW)
  target_link_options(LumaMonitor PRIVATE -municode)
endif()
target_include_directories(LumaMonitor PRIVATE "${WEBVIEW2_INCLUDE_DIR}")
target_link_libraries(LumaMonitor PRIVATE ole32 shlwapi urlmon dxgi pdh advapi32 shell32)
add_custom_command(TARGET LumaMonitor POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/src" "$<TARGET_FILE_DIR:LumaMonitor>/ui")
add_custom_command(TARGET LumaMonitor POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${WEBVIEW2_LOADER_DLL}" "$<TARGET_FILE_DIR:LumaMonitor>/WebView2Loader.dll")
if(EXISTS "${CMAKE_BINARY_DIR}/PresentMon-2.6.1-x64.exe")
  add_custom_command(TARGET LumaMonitor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/PresentMon-2.6.1-x64.exe" "$<TARGET_FILE_DIR:LumaMonitor>/PresentMon-2.6.1-x64.exe")
endif()
