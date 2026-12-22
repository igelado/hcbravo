# SPDX-License-Identifier: LGPL-2.1-only
# Stages app, tools, and payload components and builds the native OS installer(s).
# Invoked by CMake's `installer` target.

foreach(var BUILD_DIR SOURCE_DIR HCBRAVO_VERSION)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "Missing required variable: ${var}")
    endif()
endforeach()

set(stage_dir "${BUILD_DIR}/installer-stage")
set(dist_dir "${BUILD_DIR}/dist")

file(REMOVE_RECURSE "${stage_dir}")
file(MAKE_DIRECTORY "${stage_dir}" "${dist_dir}")

set(config_args "")
if(DEFINED BUILD_CONFIG AND NOT "${BUILD_CONFIG}" STREQUAL "")
    list(APPEND config_args --config "${BUILD_CONFIG}")
endif()

foreach(comp app tools payload)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" ${config_args}
            --component "${comp}" --prefix "${stage_dir}"
        RESULT_VARIABLE rc
    )
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "Failed to install component '${comp}' (exit code ${rc})")
    endif()
endforeach()

if(CMAKE_HOST_WIN32)
    set(iscc "${ISCC_EXECUTABLE}")
    if(NOT iscc OR NOT EXISTS "${iscc}")
        set(candidates
            "C:/Program Files (x86)/Inno Setup 6/ISCC.exe"
            "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6/ISCC.exe"
        )
        find_program(iscc NAMES iscc ISCC HINTS ${candidates})
    endif()
    if(NOT iscc OR NOT EXISTS "${iscc}")
        message(FATAL_ERROR
            "Inno Setup compiler (ISCC.exe) not found.\n"
            "Install it with: winget install JRSoftware.InnoSetup\n"
            "Staged files are ready at: ${stage_dir}")
    endif()

    file(TO_NATIVE_PATH "${stage_dir}" native_stage)
    file(TO_NATIVE_PATH "${dist_dir}" native_dist)
    file(TO_NATIVE_PATH "${SOURCE_DIR}/packaging/windows/hcbravo.iss" native_iss)

    execute_process(
        COMMAND "${iscc}"
            "/DVersion=${HCBRAVO_VERSION}"
            "/DStageDir=${native_stage}"
            "/DOutputDir=${native_dist}"
            "${native_iss}"
        RESULT_VARIABLE rc
    )
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "Inno Setup failed (exit code ${rc})")
    endif()
elseif(CMAKE_HOST_APPLE)
    execute_process(
        COMMAND bash "${SOURCE_DIR}/packaging/macos/package.sh"
            "${stage_dir}" "${dist_dir}" "${HCBRAVO_VERSION}"
        RESULT_VARIABLE rc
    )
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "macOS packaging failed (exit code ${rc})")
    endif()
else()
    if(EXISTS "${BUILD_DIR}/CPackConfig.cmake")
        set(cpack_dir "${BUILD_DIR}/cpack-deb")
        file(REMOVE_RECURSE "${cpack_dir}")
        file(MAKE_DIRECTORY "${cpack_dir}")
        execute_process(
            COMMAND "${CMAKE_CPACK_COMMAND}" --config "${BUILD_DIR}/CPackConfig.cmake"
                -G DEB
                -D "CPACK_PACKAGING_INSTALL_PREFIX=/usr"
                -D "CPACK_DEB_COMPONENT_INSTALL=ON"
                -D "CPACK_COMPONENTS_GROUPING=ALL_COMPONENTS_IN_ONE"
                -D "CPACK_COMPONENTS_ALL=app;tools;payload"
                -B "${cpack_dir}"
            RESULT_VARIABLE rc
        )
        if(NOT rc EQUAL 0)
            message(FATAL_ERROR "DEB packaging failed (exit code ${rc})")
        endif()
        file(GLOB deb_files "${cpack_dir}/*.deb")
        if(NOT deb_files)
            message(FATAL_ERROR "DEB packaging succeeded, but no .deb file was found in ${cpack_dir}")
        endif()
        file(COPY ${deb_files} DESTINATION "${dist_dir}")
        file(REMOVE_RECURSE "${cpack_dir}")
    endif()

    set(appimagetool "$ENV{APPIMAGETOOL}")
    if(NOT appimagetool AND APPIMAGETOOL_EXECUTABLE AND EXISTS "${APPIMAGETOOL_EXECUTABLE}")
        set(appimagetool "${APPIMAGETOOL_EXECUTABLE}")
    endif()
    if(NOT appimagetool)
        find_program(appimagetool NAMES appimagetool appimagetool-x86_64.AppImage)
    endif()
    if(appimagetool)
        execute_process(
            COMMAND "${CMAKE_COMMAND}" -E env "APPIMAGETOOL=${appimagetool}"
                bash "${SOURCE_DIR}/packaging/linux/package-appimage.sh"
                "${stage_dir}" "${dist_dir}" "${HCBRAVO_VERSION}"
            RESULT_VARIABLE rc
        )
        if(NOT rc EQUAL 0)
            message(FATAL_ERROR "AppImage packaging failed (exit code ${rc})")
        endif()
    else()
        message(STATUS "appimagetool not found; skipping AppImage (.deb was generated in ${dist_dir}).")
    endif()
endif()

message(STATUS "Installer output written to: ${dist_dir}")
