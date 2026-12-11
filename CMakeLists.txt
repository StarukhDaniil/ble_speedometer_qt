cmake_minimum_required(VERSION 3.16)

project(ble_speedometer VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Quick DBus)

qt_standard_project_setup(REQUIRES 6.10)

qt_add_executable(appble_speedometer
    main.cpp
    telemetry.cpp
)

qt_add_qml_module(appble_speedometer
    URI ble_speedometer
    SOURCES telemetry.h
    QML_FILES
        Main.qml
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appble_speedometer PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appble_speedometer
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appble_speedometer
    PRIVATE Qt6::Quick Qt6::DBus
)

install(TARGETS appble_speedometer
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
