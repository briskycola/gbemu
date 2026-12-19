# Copies the Qt a program needs next to it: the plugins after each build, so it
# runs from the build folder, and everything for a portable package.

include_guard(GLOBAL)

# bitrex_deploy_qt(<target>)
#
# MSVC: vcpkg copies the DLLs <target> links next to it, but not Qt's plugins
# (the Windows platform plugin, styles, multimedia). windeployqt copies those.
# vcpkg's Qt has a windeployqt.debug.bat that deploys the Debug plugins for
# Debug builds. Elsewhere this does nothing: on Linux, programs find Qt's
# plugins where Qt is installed, and MSYS2 builds run from the UCRT64 shell.
function(bitrex_deploy_qt target)
    if(NOT MSVC OR NOT TARGET Qt6::windeployqt)
        return()
    endif()

    get_target_property(windeployqt Qt6::windeployqt IMPORTED_LOCATION_RELEASE)
    if(NOT windeployqt)
        get_target_property(windeployqt Qt6::windeployqt IMPORTED_LOCATION)
    endif()
    get_filename_component(windeployqt_folder "${windeployqt}" DIRECTORY)
    set(windeployqt_debug "${windeployqt_folder}/windeployqt.debug.bat")
    if(NOT EXISTS "${windeployqt_debug}")
        set(windeployqt_debug "${windeployqt}")
    endif()

    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "$<IF:$<CONFIG:Debug>,${windeployqt_debug},${windeployqt}>"
            --no-translations --no-compiler-runtime --no-system-d3d-compiler --no-opengl-sw
            "$<TARGET_FILE:${target}>"
        COMMENT "Copying the Qt plugins ${target} needs next to it"
        VERBATIM)
endfunction()

# bitrex_package_portable(<target>)
#
# Makes the package target create a .zip on Windows, and a .tar.gz elsewhere,
# with <target> and the license. On Windows and macOS, it also has the Qt that
# <target> needs, which takes Qt 6.5 or newer. On Linux, <target> uses the
# distribution's Qt, so that it looks like the rest of the desktop.
function(bitrex_package_portable target)
    install(TARGETS ${target} RUNTIME DESTINATION . BUNDLE DESTINATION .)
    install(FILES LICENSE DESTINATION .)

    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|ARM64|arm64)$")
        set(processor arm64)
    else()
        set(processor x86_64)
    endif()
    if(WIN32)
        set(CPACK_GENERATOR ZIP)
        set(system windows-${processor})
        bitrex_install_qt(${target})
    elseif(APPLE)
        set(CPACK_GENERATOR TGZ)
        set(system macos-universal)
        bitrex_install_qt(${target})
    else()
        set(CPACK_GENERATOR TGZ)
        set(system linux-${processor})
    endif()
    set(CPACK_PACKAGE_FILE_NAME "bitrex-${BITREX_VERSION}-${system}")
    include(CPack)
endfunction()

# Installs the Qt libraries and plugins <target> needs, and the notices for
# them: next to it on Windows, and inside the app on macOS
function(bitrex_install_qt target)
    if(Qt6_VERSION VERSION_LESS 6.5)
        message(FATAL_ERROR "BITREX_PORTABLE needs Qt 6.5 or newer. This is Qt ${Qt6_VERSION}.")
    endif()

    set(program "$<TARGET_FILE_NAME:${target}>")
    set(system_options "")
    if(APPLE)
        string(APPEND program .app)
        # Apple silicon only runs signed apps. This signature has no name on
        # it, so macOS still asks before opening bitrex the first time.
        set(system_options "DEPLOY_TOOL_OPTIONS -codesign=-")
    elseif(MSVC)
        # The Visual C++ runtime's DLLs, which Windows doesn't come with
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
        include(InstallRequiredSystemLibraries)
    endif()

    qt_generate_deploy_script(TARGET ${target} OUTPUT_SCRIPT deploy_script CONTENT "
set(QT_DEPLOY_BIN_DIR .)
set(QT_DEPLOY_LIB_DIR lib)
set(QT_DEPLOY_PLUGINS_DIR plugins)
qt_deploy_runtime_dependencies(
    EXECUTABLE \"${program}\"
    GENERATE_QT_CONF
    NO_TRANSLATIONS
    NO_COMPILER_RUNTIME
    ${system_options})
")
    install(SCRIPT "${deploy_script}")

    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/CMake/NOTICES.txt.in" "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt" DESTINATION .)
endfunction()
