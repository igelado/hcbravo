// SPDX-License-Identifier: LGPL-2.1-only
#ifndef HCBRAVO_DATAREF_CATALOG_H
#define HCBRAVO_DATAREF_CATALOG_H

#include <stop_token>
#include <string>
#include <unordered_set>

// Initializes global HTTP library state on the main thread before async downloads.
class dataref_catalog_runtime {
    bool initialized_ = false;

public:
    dataref_catalog_runtime() noexcept;
    ~dataref_catalog_runtime() noexcept;
    dataref_catalog_runtime(const dataref_catalog_runtime &) = delete;
    dataref_catalog_runtime & operator=(const dataref_catalog_runtime &) = delete;
};

std::unordered_set<std::string> download_dataref_catalog(std::stop_token stop);

#endif
