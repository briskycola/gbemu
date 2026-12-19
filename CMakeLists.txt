cmake_minimum_required(VERSION 3.22)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/CMake")

# Makes the package target create an archive with bitrex, and on Windows and
# macOS the Qt it needs. On Linux, bitrex uses the distribution's Qt.
option(BITREX_PORTABLE "Package a portable bitrex" OFF)

# Packages are always Release builds. On macOS, they are for Apple silicon and
# Intel, from the oldest macOS that Qt supports. This has to be set before
# project().
if(BITREX_PORTABLE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
    set(CMAKE_CONFIGURATION_TYPES Release CACHE STRING "" FORCE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
    set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "")
endif()

# With MSVC, Qt comes from Visual Studio's vcpkg. This has to be set up
# before project(), which runs vcpkg install.
include(VcpkgSetup)

project(bitrex)

# The version that bitrex, its packages and its releases show
set(BITREX_VERSION 1.0.0-rc1)

include(DeployQt)

# On Windows, bitrex builds with MSVC (Qt from vcpkg) or with GCC from MSYS2's
# UCRT64 environment (MSYS2's Qt).
if(WIN32 AND NOT MSVC AND NOT (MINGW AND "$ENV{MSYSTEM}" STREQUAL "UCRT64"))
    message(FATAL_ERROR "On Windows, build bitrex with MSVC or from the MSYS2 UCRT64 shell. See BUILD_WINDOWS.md.")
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
    # Show the compiler's warnings, which can point out real bugs
    add_compile_options(-Wall -Wextra)
    # Release builds use -O2, Debug builds -Og (debuggable, but fast enough to play)
    set(CMAKE_CXX_FLAGS_RELEASE "-O2")
    set(CMAKE_CXX_FLAGS_DEBUG "-g -Og")
endif()

# Dependencies

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Network)

# Targets

# The emulator core, which doesn't use Qt
file(GLOB_RECURSE CORE_FILES CONFIGURE_DEPENDS Source/Core/*.cpp)
add_library(bitrex_core STATIC ${CORE_FILES})
target_include_directories(bitrex_core PUBLIC Source)

# The debugger: breakpoints, stepping and disassembly, on top of the core's
# DebugHooks. Like the core, it doesn't use Qt.
file(GLOB_RECURSE DEBUGGER_FILES CONFIGURE_DEPENDS Source/Debugger/*.cpp)
add_library(bitrex_debugger STATIC ${DEBUGGER_FILES})
target_link_libraries(bitrex_debugger PUBLIC bitrex_core)

# The Qt application. WIN32 makes it a Windows GUI program, so it doesn't open
# a console window. MACOSX_BUNDLE makes it a macOS app, bitrex.app, which macOS
# needs to give it a Dock icon, bring it to the front and draw it sharply on
# Retina screens. Each platform ignores the other's.
file(GLOB_RECURSE FRONTEND_FILES CONFIGURE_DEPENDS Source/Frontend/*.cpp)
add_executable(bitrex WIN32 MACOSX_BUNDLE Source/Main.cpp ${FRONTEND_FILES})
target_link_libraries(bitrex PRIVATE bitrex_core bitrex_debugger Qt6::Widgets Qt6::Multimedia Qt6::Network)
bitrex_deploy_qt(bitrex)

# bitrex's ID: the macOS app's identifier, and on Linux the name of its
# .desktop file and icons, which Wayland matches its windows to
set(BITREX_APP_ID io.github.briskycola.bitrex)
target_compile_definitions(bitrex PRIVATE BITREX_APP_ID="${BITREX_APP_ID}" BITREX_VERSION="${BITREX_VERSION}")

# Icons, made from Icons/bitrex.svg. The PNGs are built into bitrex for its
# windows' icon, and on Linux installed into the icon theme.
set(BITREX_ICON_SIZES 16 22 24 32 48 64 128 256 512)
set(BITREX_ICON_FILES)
foreach(size IN LISTS BITREX_ICON_SIZES)
    list(APPEND BITREX_ICON_FILES Icons/PNG/bitrex-${size}.png)
endforeach()
qt_add_resources(bitrex bitrex_icons PREFIX /icons BASE Icons/PNG FILES ${BITREX_ICON_FILES})

if(WIN32)
    # The .exe's icon, which Explorer, the taskbar and the windows show
    enable_language(RC)
    set(BITREX_ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/Icons/bitrex.ico")
    configure_file(CMake/bitrex.rc.in bitrex.rc @ONLY)
    target_sources(bitrex PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/bitrex.rc")
elseif(APPLE)
    # The app's icon, in bitrex.app/Contents/Resources
    target_sources(bitrex PRIVATE Icons/bitrex.icns)
    set_source_files_properties(Icons/bitrex.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(bitrex PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/CMake/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME bitrex
        MACOSX_BUNDLE_GUI_IDENTIFIER ${BITREX_APP_ID}
        MACOSX_BUNDLE_ICON_FILE bitrex.icns)
elseif(NOT BITREX_PORTABLE)
    # cmake --install puts bitrex in the applications menu: the program, its
    # .desktop file, and its icons in the hicolor theme
    include(GNUInstallDirs)
    install(TARGETS bitrex RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    # The .desktop file starts bitrex by its full path, so it is written when
    # installing, when the prefix (which --prefix can change) is known
    set(desktop_file "${CMAKE_CURRENT_BINARY_DIR}/${BITREX_APP_ID}.desktop")
    install(CODE "
        set(BITREX_APP_ID \"${BITREX_APP_ID}\")
        set(BITREX_BINDIR \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\")
        configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/CMake/bitrex.desktop.in\" \"${desktop_file}\" @ONLY)
    ")
    install(FILES "${desktop_file}" DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    set(icon_theme ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
    foreach(size IN LISTS BITREX_ICON_SIZES)
        install(FILES Icons/PNG/bitrex-${size}.png
            DESTINATION ${icon_theme}/${size}x${size}/apps RENAME ${BITREX_APP_ID}.png)
    endforeach()
    install(FILES Icons/bitrex.svg DESTINATION ${icon_theme}/scalable/apps RENAME ${BITREX_APP_ID}.svg)
endif()

if(BITREX_PORTABLE)
    bitrex_package_portable(bitrex)
endif()

# A Visual Studio solution starts bitrex when debugging, instead of ALL_BUILD
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT bitrex)
