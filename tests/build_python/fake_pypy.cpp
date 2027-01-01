// A stand-in for PyPy's interpreter (tests/CMakeLists.txt: build_python_pypy_dir, build_python_port*), built on every
// platform: it answers "PyPy" to the engine's implementation question and runs everything else with the build's
// Python 3 (BOZO_TEST_PYTHON), its arguments passed on as they are.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#include <windows.h>

// an argument quoted for CreateProcess's command line (the rules of CommandLineToArgvW)
static std::string quoted(const std::string &a)
{
    if (!a.empty() && a.find_first_of(" \t\n\v\"") == std::string::npos)
        return a;
    std::string out = "\"";
    for (size_t i = 0;; ++i)
    {
        size_t slashes = 0;
        while (i < a.size() && a[i] == '\\')
            ++i, ++slashes;
        if (i == a.size())
        {
            out.append(slashes * 2, '\\');
            break;
        }
        if (a[i] == '"')
            out.append(slashes * 2 + 1, '\\');
        else
            out.append(slashes, '\\');
        out += a[i];
    }
    return out + "\"";
}
#else
#include <unistd.h>
#endif

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i)
        if (std::strstr(argv[i], "python_implementation"))
        {
            std::puts("PyPy");
            return 0;
        }
    const char *python = std::getenv("BOZO_TEST_PYTHON");
    if (!python || !*python)
        python = "python3";
#ifdef _WIN32
    std::string line = quoted(python);
    for (int i = 1; i < argc; ++i)
        line += " " + quoted(argv[i]);
    STARTUPINFOA si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi))
        return 127;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
#else
    argv[0] = const_cast<char *>(python);
    execvp(python, argv);
    return 127;
#endif
}
