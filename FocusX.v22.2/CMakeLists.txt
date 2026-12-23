cmake_minimum_required(VERSION 3.21)
project(FocusX VERSION 23.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Widgets Network Multimedia)

# ---- QML files (flattened into one resource directory so types resolve by file name) ----
set(QML_SOURCES
    Main Overlay GraceBanner FloatTimer FloatClock
    AnalogClock MemeCard Theme
    FocusPage TimetablePage TasksPage StatsPage SettingsPage LoungePage
    ColorPick FxButton FxSwitch FxSlider FxStepper FxChips FxField Card SettingRow SectionTitle CellEditor
)
set(QML_PATHS "")
foreach(n ${QML_SOURCES})
    file(GLOB_RECURSE found "${CMAKE_CURRENT_SOURCE_DIR}/qml/${n}.qml")
    list(GET found 0 path)
    set_source_files_properties(${path} PROPERTIES QT_RESOURCE_ALIAS ${n}.qml)
    list(APPEND QML_PATHS ${path})
endforeach()
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_executable(FocusX WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/settingsmap.cpp src/timesource.cpp src/soundengine.cpp src/inputlocker.cpp src/sysutil.cpp
    src/fun.cpp src/stats.cpp src/tasks.cpp src/timetable.cpp src/pomodoro.cpp
)

qt_add_qml_module(FocusX
    URI FocusX
    VERSION 1.0
    RESOURCE_PREFIX /
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qmlmodules/FocusX
    QML_FILES ${QML_PATHS}
)

target_link_libraries(FocusX PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::Network Qt6::Multimedia)

if(WIN32)
    enable_language(RC)
    target_sources(FocusX PRIVATE resources/focusx.rc)
    target_link_libraries(FocusX PRIVATE user32 gdi32 advapi32)
endif()
if(APPLE)
    target_link_libraries(FocusX PRIVATE "-framework ApplicationServices" "-framework CoreFoundation")
endif()
