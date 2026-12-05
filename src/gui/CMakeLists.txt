# ---- GayoSpace：GUI 前端（TS-SW 第 5 节：Qt6 Widgets + Glassmorphism）----
# 可复用的 UI 静态库：主程序与 Qt 测试共用同一份控件实现（防两处漂移）。
qt_add_library(gayospace_gui_ui STATIC
    ui/ThemeManager.cpp
    ui/AppSettings.cpp
    ui/LayoutIds.cpp
    ui/PortSelection.cpp
    ui/Widgets.cpp
    ui/WaveCanvas.cpp
    ui/Views.cpp
    ui/TitleBar.cpp
    ui/GlassBackground.cpp
    ui/SettingsDialog.cpp
    ui/MainWindow.cpp
    resources/gayospace.qrc
)
target_include_directories(gayospace_gui_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# 依赖 gayospace_core 是预留（版本号常量等），当前 GUI 尚未接 SerialChannel/Pipeline—
# 静态库未引用的对象不会进 exe，别据此判断"已接线"（R-360）。
target_link_libraries(gayospace_gui_ui PUBLIC gayospace_core Qt6::Widgets)
# UI 合规字符串（AGENTS.md 第三节，tools/ci/check_ui_string.py 会扫源文件）

add_executable(GayoSpace WIN32
    main.cpp
)
target_link_libraries(GayoSpace PRIVATE gayospace_gui_ui)

# Windows 可执行文件图标（资源编译器只在 MSVC 工具链下可用）
if(MSVC)
    target_sources(GayoSpace PRIVATE resources/gayospace.rc)
endif()
