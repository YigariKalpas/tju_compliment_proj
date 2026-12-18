#include "cli/graphviz.h"

#ifdef _WIN32
#include <process.h>
#else
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
#ifdef __APPLE__
#include <crt_externs.h>
#else
extern char** environ;
#endif
#endif

namespace mc::cli {

bool render_svg(const std::filesystem::path& dot, const std::filesystem::path& svg) {
#ifdef _WIN32
    // _wspawn 会把参数拼成 Windows 命令行，保留带空格路径的双引号。
    const auto input = L"\"" + std::filesystem::absolute(dot).wstring() + L"\"";
    const auto output = L"\"" + std::filesystem::absolute(svg).wstring() + L"\"";
    const wchar_t* args[] = {L"dot.exe", L"-Tsvg", input.c_str(), L"-o", output.c_str(), nullptr};
    return _wspawnvp(_P_WAIT, args[0], args) == 0;
#else
    auto input = std::filesystem::absolute(dot).string();
    auto output = std::filesystem::absolute(svg).string();
    char name[] = "dot", format[] = "-Tsvg", option[] = "-o";
    char* args[] = {name, format, input.data(), option, output.data(), nullptr};
#ifdef __APPLE__
    auto env = *_NSGetEnviron();
#else
    auto env = environ;
#endif
    pid_t pid;
    if (posix_spawnp(&pid, name, nullptr, nullptr, args, env) != 0)
        return false;
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            return false;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

}  // namespace mc::cli
