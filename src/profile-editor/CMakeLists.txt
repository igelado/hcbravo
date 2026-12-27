# SPDX-License-Identifier: LGPL-2.1-only
add_executable(hcbravo-profile-editor
    main.cpp
    directory-selector.cpp
    plugin-installer-dialog.cpp
    dataref-catalog.cpp
    ${PROJECT_SOURCE_DIR}/src/common/console-logger.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

if(WIN32)
    set_target_properties(hcbravo-profile-editor PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(hcbravo-profile-editor PRIVATE windows-main.cpp)
    hcbravo_add_windows_version_resource(hcbravo-profile-editor "HCBravo Aircraft Profile Editor" "hcbravo-profile-editor.exe")
elseif(APPLE AND HCBRAVO_OSX_BUNDLE)
    set(hcbravo_plist "${PROJECT_BINARY_DIR}/generated/Info.plist")
    configure_file("${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in" "${hcbravo_plist}" @ONLY)
    set(hcbravo_icns "${PROJECT_SOURCE_DIR}/packaging/macos/hcbravo.icns")
    set_source_files_properties("${hcbravo_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(hcbravo-profile-editor PRIVATE "${hcbravo_icns}")
    set_target_properties(hcbravo-profile-editor PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${hcbravo_plist}"
        OUTPUT_NAME "hcbravo-profile-editor"
    )
endif()

target_include_directories(hcbravo-profile-editor PRIVATE "${PROJECT_BINARY_DIR}/generated")
target_compile_definitions(hcbravo-profile-editor PRIVATE GL_SILENCE_DEPRECATION)
target_link_libraries(hcbravo-profile-editor PRIVATE hcbravo-editor hcbravo-installer glfw OpenGL::GL)
if(CURL_FOUND)
    target_compile_definitions(hcbravo-profile-editor PRIVATE HCBRAVO_ONLINE_DATAREFS)
    target_link_libraries(hcbravo-profile-editor PRIVATE CURL::libcurl)
endif()
set_target_properties(hcbravo-profile-editor PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
hcbravo_harden(hcbravo-profile-editor)

if(APPLE AND HCBRAVO_OSX_BUNDLE)
    install(TARGETS hcbravo-profile-editor
        BUNDLE DESTINATION "."
        COMPONENT app
    )
elseif(WIN32)
    install(TARGETS hcbravo-profile-editor
        RUNTIME DESTINATION "${HCBRAVO_INSTALL_BIN_DIR}"
        COMPONENT app
    )
    if(CURL_FOUND)
        install(TARGETS hcbravo-profile-editor
            RUNTIME_DEPENDENCIES
                PRE_EXCLUDE_REGEXES "api-ms-.*" "ext-ms-.*"
                POST_EXCLUDE_REGEXES ".*system32/.*\\.dll" ".*SYSTEM32/.*\\.dll" ".*SysWOW64/.*\\.dll"
            RUNTIME DESTINATION "${HCBRAVO_INSTALL_BIN_DIR}"
            COMPONENT app
        )
    endif()
else()
    install(TARGETS hcbravo-profile-editor
        RUNTIME DESTINATION "${HCBRAVO_INSTALL_BIN_DIR}"
        COMPONENT app
    )
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/org.hcbravo.profile-editor.desktop"
        DESTINATION "share/applications"
        COMPONENT app)
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/org.hcbravo.profile-editor.appdata.xml"
        DESTINATION "share/metainfo"
        COMPONENT app)
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/hcbravo.png"
        DESTINATION "share/icons/hicolor/512x512/apps"
        COMPONENT app)
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/60-hcbravo.rules"
        DESTINATION "lib/udev/rules.d"
        COMPONENT app)
endif()
