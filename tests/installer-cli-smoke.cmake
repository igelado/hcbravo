# SPDX-License-Identifier: LGPL-2.1-only
# End-to-end smoke test for hcbravo-install CLI.
# Required variables: HCBRAVO_INSTALL_EXE, TEST_ROOT

if(NOT HCBRAVO_INSTALL_EXE OR NOT EXISTS "${HCBRAVO_INSTALL_EXE}")
    message(FATAL_ERROR "HCBRAVO_INSTALL_EXE not found: ${HCBRAVO_INSTALL_EXE}")
endif()
if(NOT TEST_ROOT)
    message(FATAL_ERROR "TEST_ROOT is required")
endif()

file(REMOVE_RECURSE "${TEST_ROOT}")
file(MAKE_DIRECTORY "${TEST_ROOT}/xp/Resources/plugins")
if(APPLE)
    file(MAKE_DIRECTORY "${TEST_ROOT}/xp/X-Plane.app")
    set(OS_DIR "mac_x64")
elseif(WIN32)
    file(WRITE "${TEST_ROOT}/xp/X-Plane.exe" "fake")
    set(OS_DIR "win_x64")
else()
    file(WRITE "${TEST_ROOT}/xp/X-Plane-x86_64" "fake")
    set(OS_DIR "lin_x64")
endif()

set(PAYLOAD "${TEST_ROOT}/payload")
file(MAKE_DIRECTORY "${PAYLOAD}/Resources/plugins/hcbravo/${OS_DIR}")
file(MAKE_DIRECTORY "${PAYLOAD}/Resources/plugins/hcbravo/conf")
file(MAKE_DIRECTORY "${PAYLOAD}/Resources/joystick configs")
file(MAKE_DIRECTORY "${PAYLOAD}/Output/preferences")
file(WRITE "${PAYLOAD}/Resources/plugins/hcbravo/${OS_DIR}/hcbravo.xpl" "xpl-v1")
file(WRITE "${PAYLOAD}/Resources/plugins/hcbravo/Dear-ImGui-LICENSE.txt" "imgui")
file(WRITE "${PAYLOAD}/Resources/plugins/hcbravo/Roboto-LICENSE.txt" "roboto")
file(WRITE "${PAYLOAD}/Resources/plugins/hcbravo/conf/c172.yaml" "name: v1\n")
file(WRITE "${PAYLOAD}/Resources/joystick configs/HoneycombBravoThrottle_Win.joy" "joy-v1")
file(WRITE "${PAYLOAD}/Output/preferences/C172 - Joysticks.prf" "prf-v1")

# --version
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --version RESULT_VARIABLE rc OUTPUT_VARIABLE out)
if(NOT rc EQUAL 0 OR NOT out MATCHES "hcbravo-install ")
    message(FATAL_ERROR "--version failed (rc=${rc}, out=${out})")
endif()

# --help
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --help RESULT_VARIABLE rc OUTPUT_VARIABLE out)
if(NOT rc EQUAL 0 OR NOT out MATCHES "--xplane-dir")
    message(FATAL_ERROR "--help failed (rc=${rc}, out=${out})")
endif()

# Invalid --remove-configs without --uninstall
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --remove-configs RESULT_VARIABLE rc)
if(NOT rc EQUAL 2)
    message(FATAL_ERROR "Expected exit code 2 for --remove-configs without --uninstall, got ${rc}")
endif()

# Invalid empty --payload-dir=
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --payload-dir= RESULT_VARIABLE rc)
if(NOT rc EQUAL 2)
    message(FATAL_ERROR "Expected exit code 2 for --payload-dir=, got ${rc}")
endif()

# Invalid empty --xplane-dir=
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --xplane-dir= RESULT_VARIABLE rc)
if(NOT rc EQUAL 2)
    message(FATAL_ERROR "Expected exit code 2 for --xplane-dir=, got ${rc}")
endif()

# Invalid --list --uninstall
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --list --uninstall RESULT_VARIABLE rc)
if(NOT rc EQUAL 2)
    message(FATAL_ERROR "Expected exit code 2 for --list --uninstall, got ${rc}")
endif()

# Invalid --all --xplane-dir
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --all --xplane-dir "${TEST_ROOT}/xp" RESULT_VARIABLE rc)
if(NOT rc EQUAL 2)
    message(FATAL_ERROR "Expected exit code 2 for --all --xplane-dir, got ${rc}")
endif()

# Invalid --uninstall --overwrite-configs
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --uninstall --overwrite-configs RESULT_VARIABLE rc)
if(NOT rc EQUAL 2)
    message(FATAL_ERROR "Expected exit code 2 for --uninstall --overwrite-configs, got ${rc}")
endif()

# --dry-run leaves destination untouched
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --xplane-dir "${TEST_ROOT}/xp" --payload-dir "${PAYLOAD}" --dry-run
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "--dry-run failed (rc=${rc}, out=${out}, err=${err})")
endif()
if(EXISTS "${TEST_ROOT}/xp/Resources/plugins/hcbravo")
    message(FATAL_ERROR "--dry-run unexpectedly created files")
endif()

# Fresh install
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --xplane-dir "${TEST_ROOT}/xp" --payload-dir "${PAYLOAD}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "Fresh install failed (rc=${rc}, out=${out}, err=${err})")
endif()
if(NOT EXISTS "${TEST_ROOT}/xp/Resources/plugins/hcbravo/${OS_DIR}/hcbravo.xpl")
    message(FATAL_ERROR "hcbravo.xpl missing after install")
endif()

# Modify config and upgrade without --overwrite-configs
file(WRITE "${TEST_ROOT}/xp/Resources/plugins/hcbravo/conf/c172.yaml" "name: user-edit\n")
file(WRITE "${PAYLOAD}/Resources/plugins/hcbravo/conf/c172.yaml" "name: v2\n")
file(WRITE "${PAYLOAD}/Resources/plugins/hcbravo/${OS_DIR}/hcbravo.xpl" "xpl-v2")
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --xplane-dir "${TEST_ROOT}/xp" --payload-dir "${PAYLOAD}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "Upgrade failed (rc=${rc}, out=${out}, err=${err})")
endif()
file(READ "${TEST_ROOT}/xp/Resources/plugins/hcbravo/conf/c172.yaml" yaml_content)
if(NOT yaml_content STREQUAL "name: user-edit\n")
    message(FATAL_ERROR "Expected preserved user YAML, got: ${yaml_content}")
endif()
file(READ "${TEST_ROOT}/xp/Resources/plugins/hcbravo/${OS_DIR}/hcbravo.xpl" xpl_content)
if(NOT xpl_content STREQUAL "xpl-v2")
    message(FATAL_ERROR "Expected updated xpl-v2, got: ${xpl_content}")
endif()

# Upgrade with --overwrite-configs
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --xplane-dir "${TEST_ROOT}/xp" --payload-dir "${PAYLOAD}" --overwrite-configs
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "Overwrite upgrade failed (rc=${rc}, out=${out}, err=${err})")
endif()
file(READ "${TEST_ROOT}/xp/Resources/plugins/hcbravo/conf/c172.yaml" yaml_content)
if(NOT yaml_content STREQUAL "name: v2\n")
    message(FATAL_ERROR "Expected overwritten YAML v2, got: ${yaml_content}")
endif()
if(NOT EXISTS "${TEST_ROOT}/xp/Resources/plugins/hcbravo/conf/c172.yaml.bak")
    message(FATAL_ERROR "Expected .bak file after --overwrite-configs")
endif()

# Uninstall preserving configs
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --xplane-dir "${TEST_ROOT}/xp" --payload-dir "${PAYLOAD}" --uninstall
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "Uninstall failed (rc=${rc}, out=${out}, err=${err})")
endif()
if(EXISTS "${TEST_ROOT}/xp/Resources/plugins/hcbravo/${OS_DIR}/hcbravo.xpl")
    message(FATAL_ERROR "hcbravo.xpl still exists after uninstall")
endif()
if(NOT EXISTS "${TEST_ROOT}/xp/Resources/plugins/hcbravo/conf/c172.yaml")
    message(FATAL_ERROR "c172.yaml should be preserved on default uninstall")
endif()

# Unicode / non-ASCII installation path
set(UNICODE_XP "${TEST_ROOT}/xp-café-日本")
file(MAKE_DIRECTORY "${UNICODE_XP}/Resources/plugins")
if(APPLE)
    file(MAKE_DIRECTORY "${UNICODE_XP}/X-Plane.app")
elseif(WIN32)
    file(WRITE "${UNICODE_XP}/X-Plane.exe" "fake")
else()
    file(WRITE "${UNICODE_XP}/X-Plane-x86_64" "fake")
endif()
execute_process(COMMAND "${HCBRAVO_INSTALL_EXE}" --xplane-dir "${UNICODE_XP}" --payload-dir "${PAYLOAD}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "Unicode install failed (rc=${rc}, out=${out}, err=${err})")
endif()
if(NOT EXISTS "${UNICODE_XP}/Resources/plugins/hcbravo/${OS_DIR}/hcbravo.xpl")
    message(FATAL_ERROR "hcbravo.xpl missing after Unicode install")
endif()

# Cleanup
file(REMOVE_RECURSE "${TEST_ROOT}")
message(STATUS "hcbravo-install CLI smoke test passed")
