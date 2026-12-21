# SPDX-License-Identifier: LGPL-2.1-only
add_executable(hcbravo-validate conf-validator.cpp
    ${PROJECT_SOURCE_DIR}/src/common/console-logger.cpp)
target_link_libraries(hcbravo-validate PRIVATE hcbravo-conf)
set_target_properties(hcbravo-validate PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
hcbravo_add_windows_version_resource(hcbravo-validate "HCBravo Profile Configuration Validator" "hcbravo-validate.exe")

add_executable(hcbravo-install plugin-installer.cpp)
target_include_directories(hcbravo-install PRIVATE "${PROJECT_BINARY_DIR}/generated")
target_link_libraries(hcbravo-install PRIVATE hcbravo-installer)
set_target_properties(hcbravo-install PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
hcbravo_harden(hcbravo-install)
hcbravo_add_windows_version_resource(hcbravo-install "HCBravo X-Plane Plugin Installer" "hcbravo-install.exe")

install(TARGETS hcbravo-validate hcbravo-install
    RUNTIME DESTINATION "${HCBRAVO_INSTALL_BIN_DIR}"
    COMPONENT tools
)
