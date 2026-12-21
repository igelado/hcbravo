# SPDX-License-Identifier: LGPL-2.1-only
add_library(hcbravo-installer STATIC
    xplane-discovery.cpp
    payload-locator.cpp
    plugin-installer.cpp
)
set_target_properties(hcbravo-installer PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(hcbravo-installer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
hcbravo_harden(hcbravo-installer)
