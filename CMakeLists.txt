cmake_minimum_required(VERSION 3.22)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# With MSVC, Qt comes from Visual Studio's vcpkg. This has to be set up
# before project(), which runs vcpkg install.
include(VcpkgSetup)

project(gbemu)

include(DeployQt)

# On Windows, gbemu builds with MSVC (Qt from vcpkg) or with GCC from MSYS2's
# UCRT64 environment (MSYS2's Qt).
if(WIN32 AND NOT MSVC AND NOT (MINGW AND "$ENV{MSYSTEM}" STREQUAL "UCRT64"))
    message(FATAL_ERROR "On Windows, build gbemu with MSVC or from the MSYS2 UCRT64 shell. See BUILD_WINDOWS.md.")
endif()

# Compiler settings

# C++ 17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Release by default where the build folder holds one build type
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    # Read the sources as UTF-8 and follow the standard strictly. Release and
    # Debug keep CMake's defaults (/O2 and /Od).
    add_compile_options(/utf-8 /permissive-)
else()
    # Release builds use -O2, Debug builds -Og (debuggable, but fast enough to play)
    set(CMAKE_CXX_FLAGS_RELEASE "-O2")
    set(CMAKE_CXX_FLAGS_DEBUG "-g -Og")
endif()

# Dependencies

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Network)

# Targets

# The emulator core, which doesn't use Qt
file(GLOB_RECURSE CORE_FILES CONFIGURE_DEPENDS Source/Core/*.cpp)
add_library(gbemu_core STATIC ${CORE_FILES})
target_include_directories(gbemu_core PUBLIC Source)

# The debugger: breakpoints, stepping and disassembly, on top of the core's
# DebugHooks. Like the core, it doesn't use Qt.
file(GLOB_RECURSE DEBUGGER_FILES CONFIGURE_DEPENDS Source/Debugger/*.cpp)
add_library(gbemu_debugger STATIC ${DEBUGGER_FILES})
target_link_libraries(gbemu_debugger PUBLIC gbemu_core)

# The Qt application. WIN32 makes it a Windows GUI program, so it doesn't open
# a console window. MACOSX_BUNDLE makes it a macOS app, gbemu.app, which macOS
# needs to give it a Dock icon, bring it to the front and draw it sharply on
# Retina screens. Each platform ignores the other's.
file(GLOB_RECURSE FRONTEND_FILES CONFIGURE_DEPENDS Source/Frontend/*.cpp)
add_executable(gbemu WIN32 MACOSX_BUNDLE Source/Main.cpp ${FRONTEND_FILES})
target_link_libraries(gbemu PRIVATE gbemu_core gbemu_debugger Qt6::Widgets Qt6::Multimedia Qt6::Network)
gbemu_deploy_qt(gbemu)

# gbemu's ID: the macOS app's identifier, and on Linux the name of its
# .desktop file and icons, which Wayland matches its windows to
set(GBEMU_APP_ID io.github.briskycola.gbemu)
target_compile_definitions(gbemu PRIVATE GBEMU_APP_ID="${GBEMU_APP_ID}")

# Icons, made from icons/gbemu.svg. The PNGs are built into gbemu for its
# windows' icon, and on Linux installed into the icon theme.
set(GBEMU_ICON_SIZES 16 22 24 32 48 64 128 256 512)
set(GBEMU_ICON_FILES)
foreach(size IN LISTS GBEMU_ICON_SIZES)
    list(APPEND GBEMU_ICON_FILES icons/png/gbemu-${size}.png)
endforeach()
qt_add_resources(gbemu gbemu_icons PREFIX /icons BASE icons/png FILES ${GBEMU_ICON_FILES})

if(WIN32)
    # The .exe's icon, which Explorer, the taskbar and the windows show
    enable_language(RC)
    set(GBEMU_ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/icons/gbemu.ico")
    configure_file(cmake/gbemu.rc.in gbemu.rc @ONLY)
    target_sources(gbemu PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/gbemu.rc")
elseif(APPLE)
    # The app's icon, in gbemu.app/Contents/Resources
    target_sources(gbemu PRIVATE icons/gbemu.icns)
    set_source_files_properties(icons/gbemu.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(gbemu PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME gbemu
        MACOSX_BUNDLE_GUI_IDENTIFIER ${GBEMU_APP_ID}
        MACOSX_BUNDLE_ICON_FILE gbemu.icns)
else()
    # cmake --install puts gbemu in the applications menu: the program, its
    # .desktop file, and its icons in the hicolor theme
    include(GNUInstallDirs)
    install(TARGETS gbemu RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    # The .desktop file starts gbemu by its full path, so it is written when
    # installing, when the prefix (which --prefix can change) is known
    set(desktop_file "${CMAKE_CURRENT_BINARY_DIR}/${GBEMU_APP_ID}.desktop")
    install(CODE "
        set(GBEMU_APP_ID \"${GBEMU_APP_ID}\")
        set(GBEMU_BINDIR \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\")
        configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/cmake/gbemu.desktop.in\" \"${desktop_file}\" @ONLY)
    ")
    install(FILES "${desktop_file}" DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    set(icon_theme ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
    foreach(size IN LISTS GBEMU_ICON_SIZES)
        install(FILES icons/png/gbemu-${size}.png
            DESTINATION ${icon_theme}/${size}x${size}/apps RENAME ${GBEMU_APP_ID}.png)
    endforeach()
    install(FILES icons/gbemu.svg DESTINATION ${icon_theme}/scalable/apps RENAME ${GBEMU_APP_ID}.svg)
endif()

# A Visual Studio solution starts gbemu when debugging, instead of ALL_BUILD
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT gbemu)
