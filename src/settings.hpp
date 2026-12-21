#pragma once
// Small key=value file in the usual per-user settings folder: ~/.config/pixel-gambit on Linux, %APPDATA%\pixel-gambit on
// Windows, ~/Library/Application Support/pixel-gambit on macOS. Unknown or broken lines are ignored.
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
struct Setting { const char* key; int* i; bool* b; int lo, hi; };
struct Settings {
    std::vector<Setting> items; std::string last;
    static std::filesystem::path path() {
#ifdef _WIN32
        const wchar_t* a = _wgetenv(L"APPDATA");  // wide, so any user name works
        std::filesystem::path base = a && *a ? a : L".";
#else
        const char *x = getenv("XDG_CONFIG_HOME"), *h = getenv("HOME");
#ifdef __APPLE__
        const char* dir = "Library/Application Support";
#else
        const char* dir = ".config";
#endif
        std::filesystem::path base = x && *x ? std::filesystem::path(x) : std::filesystem::path(h ? h : ".") / dir;
#endif
        return base / "pixel-gambit" / "settings.ini";
    }
    std::string text() const { std::string s; for (auto& e : items) s += std::string(e.key) + "=" + std::to_string(e.i ? *e.i : (int)*e.b) + "\n"; return s; }
    void load() {
        std::ifstream f(path()); std::string l;
        while (std::getline(f, l)) {
            size_t q = l.find('='); if (q == std::string::npos) continue;
            char* end = nullptr; long v = strtol(l.c_str() + q + 1, &end, 10); if (end == l.c_str() + q + 1) continue;
            for (auto& e : items) if (l.compare(0, q, e.key) == 0) { if (e.i) *e.i = (int)std::clamp(v, (long)e.lo, (long)e.hi); else *e.b = v != 0; }
        }
        last = text();
    }
    void saveIfChanged() {  // called every frame; only touches the disk when something changed
        std::string now = text(); if (now == last) return;
        last = now; std::error_code ec; auto p = path(), tmp = p; tmp += ".tmp"; std::filesystem::create_directories(p.parent_path(), ec);
        { std::ofstream f(tmp); f << now; if (!f.flush()) return; }
        std::filesystem::rename(tmp, p, ec);
    }
};
