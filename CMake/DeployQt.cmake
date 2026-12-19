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
# with <target>, the Qt libraries and plugins it needs, the license and the
# notices for Qt. On macOS, Qt goes inside the app. Needs Qt 6.5 or newer.
function(bitrex_package_portable target)
    if(Qt6_VERSION VERSION_LESS 6.5)
        message(FATAL_ERROR "BITREX_PORTABLE needs Qt 6.5 or newer. This is Qt ${Qt6_VERSION}.")
    endif()

    install(TARGETS ${target} RUNTIME DESTINATION . BUNDLE DESTINATION .)
    if(APPLE)
        set(program "$<TARGET_FILE_NAME:${target}>.app")
    else()
        set(program "$<TARGET_FILE_NAME:${target}>")
    endif()

    set(system_options "")
    if(UNIX AND NOT APPLE)
        # Qt is found through the program's library path, so that has Qt's
        # folder in it until the libraries are copied to lib
        set_target_properties(${target} PROPERTIES INSTALL_RPATH "$ORIGIN/lib" INSTALL_RPATH_USE_LINK_PATH ON)
        # The XCB libraries have no library path of their own. An RPATH, unlike
        # the RUNPATH that linkers write by default, works for them too.
        target_link_options(${target} PRIVATE "LINKER:--disable-new-dtags")
        # Qt only picks X11 by itself, and adds plugins for QML and for devices
        # without a desktop, which bitrex doesn't use
        set(system_options "INCLUDE_PLUGINS qwayland EXCLUDE_PLUGIN_TYPES qmltooling egldeviceintegrations generic")
    elseif(APPLE)
        # Apple silicon only runs signed apps. This signature has no name on
        # it, so macOS still asks before opening bitrex the first time.
        set(system_options "DEPLOY_TOOL_OPTIONS -codesign=-")
    endif()
    if(MSVC)
        # The Visual C++ runtime's DLLs, which Windows doesn't come with
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
        include(InstallRequiredSystemLibraries)
    endif()

    # On Linux, the system's own libraries aren't copied, except these parts
    # of XCB, which Qt needs on X11 and many distributions don't install
    # (libxkbcommon comes along as its two libraries only work as a pair)
    qt_generate_deploy_script(TARGET ${target} OUTPUT_SCRIPT deploy_script CONTENT "
set(QT_DEPLOY_BIN_DIR .)
set(QT_DEPLOY_LIB_DIR lib)
set(QT_DEPLOY_PLUGINS_DIR plugins)
qt_deploy_runtime_dependencies(
    EXECUTABLE \"${program}\"
    GENERATE_QT_CONF
    NO_TRANSLATIONS
    NO_COMPILER_RUNTIME
    ${system_options}
    POST_INCLUDE_REGEXES \"/libxcb-(cursor|icccm|image|keysyms|render-util|util|xinerama|xkb)[.]so\" \"/libxkbcommon(-x11)?[.]so\")
")
    install(SCRIPT "${deploy_script}")
    if(UNIX AND NOT APPLE)
        install(CODE "file(RPATH_SET FILE \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${program}\" NEW_RPATH \"\$ORIGIN/lib\")")
    endif()

    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/CMake/NOTICES.txt.in" "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt" @ONLY)
    install(FILES LICENSE "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt" DESTINATION .)

    set(CPACK_GENERATOR TGZ)
    set(system linux-x86_64)
    if(WIN32)
        set(CPACK_GENERATOR ZIP)
        set(system windows-x86_64)
    elseif(APPLE)
        set(system macos-universal)
    endif()
    set(CPACK_PACKAGE_FILE_NAME "bitrex-${BITREX_VERSION}-${system}")
    include(CPack)
endfunction()
