// SPDX-License-Identifier: LGPL-2.1-only
#include "conf.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include <iostream>
#include <string>
#include <string_view>
#include <vector>

int main(int argc, char ** argv) {
#ifdef _WIN32
    std::vector<std::string> utf8_args;
    std::vector<char *> utf8_argv;
    int wargc = 0;
    if(LPWSTR * wargv = CommandLineToArgvW(GetCommandLineW(), &wargc)) {
        utf8_args.reserve(static_cast<size_t>(wargc));
        utf8_argv.reserve(static_cast<size_t>(wargc) + 1);
        for(int i = 0; i < wargc; ++i) {
            const int size = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
            std::string arg;
            if(size > 1) {
                arg.resize(static_cast<size_t>(size - 1));
                WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, arg.data(), size, nullptr, nullptr);
            }
            utf8_args.push_back(std::move(arg));
        }
        LocalFree(wargv);
        for(auto & arg : utf8_args) utf8_argv.push_back(arg.data());
        utf8_argv.push_back(nullptr);
        argc = wargc;
        argv = utf8_argv.data();
    }
#endif
    if(argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << "Usage: hcbravo-validate FILE.yaml [FILE.yaml ...]\n"
                     "Checks profile structure and values; DataRef availability requires X-Plane.\n";
        return 0;
    }
    if(argc < 2) {
        std::cerr << "Usage: hcbravo-validate FILE.yaml [FILE.yaml ...]\n";
        return 2;
    }
    bool failed = false;
    for(int i = 1; i < argc; ++i) {
        const auto result = conf::validate_file(argv[i]);
        if(result) std::cout << argv[i] << ": valid\n";
        else {
            std::cerr << argv[i] << ": " << result.error() << '\n';
            failed = true;
        }
    }
    return failed ? 1 : 0;
}
