// SPDX-License-Identifier: LGPL-2.1-only
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <cstdlib>
#include <string>
#include <vector>

int main(int argc, char ** argv);

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    int wargc = 0;
    LPWSTR * wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    if(wargv == nullptr) {
        return main(__argc, __argv);
    }

    std::vector<std::string> utf8_args;
    utf8_args.reserve(static_cast<size_t>(wargc));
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

    std::vector<char *> utf8_argv;
    utf8_argv.reserve(static_cast<size_t>(wargc) + 1);
    for(auto & arg : utf8_args) utf8_argv.push_back(arg.data());
    utf8_argv.push_back(nullptr);

    return main(wargc, utf8_argv.data());
}
