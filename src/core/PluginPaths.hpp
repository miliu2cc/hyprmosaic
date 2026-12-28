#pragma once

#include <dlfcn.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <unistd.h>

namespace Hyprdrive::PluginPaths {
    // dladdr reports the path used to load the plugin. On NixOS that may be
    // an /etc/hypr/plugins symlink to the library in the package directory.
    inline std::string sibling(std::string_view name) {
        static const auto DIR = []() -> std::filesystem::path {
            static const char ANCHOR = 0;
            Dl_info           info{};
            if (!dladdr(&ANCHOR, &info) || !info.dli_fname)
                return {};

            std::error_code ec;
            const auto      FILE = std::filesystem::canonical(info.dli_fname, ec);
            return ec ? std::filesystem::path(info.dli_fname).parent_path() : FILE.parent_path();
        }();
        return DIR.empty() ? std::string{} : (DIR / name).string();
    }

    inline std::string executable(std::string_view name) {
        const auto      PATH = sibling(name);
        std::error_code ec;
        return std::filesystem::is_regular_file(PATH, ec) && ::access(PATH.c_str(), X_OK) == 0 ? PATH : std::string{};
    }
}
