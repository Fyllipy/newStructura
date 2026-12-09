// cbfem_viewer <arquivo.vtu | fields.pvd | pasta> [--array nome] [--scale k] [--list] [--png saida.png]
#include "viewer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static int run(int argc, char **argv)
{
    if (argc < 2) {
        std::printf("uso: cbfem_viewer <arquivo.vtu | fields.pvd | pasta> [--array nome] [--scale k] [--list] [--png saida.png]\n");
        return 2;
    }
    cbfem_viewer::RenderOptions options;
    std::string png;
    bool list = false;
    for (int i = 2; i < argc; ++i) {
        const auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (!std::strcmp(argv[i], "--array")) {
            options.array = next();
        } else if (!std::strcmp(argv[i], "--scale")) {
            options.deformationScale = std::atof(next().c_str());
        } else if (!std::strcmp(argv[i], "--png")) {
            png = next();
        } else if (!std::strcmp(argv[i], "--list")) {
            list = true;
        }
    }
    if (list) {
        const auto s = cbfem_viewer::summarize(argv[1]);
        if (!s.error.empty()) {
            std::printf("erro: %s\n", s.error.c_str());
            return 1;
        }
        std::printf("%s: %lld pontos, %lld celulas, versao dos campos %d\n", s.path.c_str(), s.points, s.cells, s.schemaVersion);
        for (const auto &a : s.cellArrays) {
            std::printf("  celula: %s\n", a.c_str());
        }
        for (const auto &a : s.pointArrays) {
            std::printf("  ponto: %s\n", a.c_str());
        }
        return 0;
    }
    const std::string error = png.empty() ? cbfem_viewer::showInteractive(argv[1], options) : cbfem_viewer::renderToPng(argv[1], options, png);
    if (!error.empty()) {
        std::printf("erro: %s\n", error.c_str());
        return 1;
    }
    return 0;
}

#ifdef _WIN32
#include <windows.h>
int wmain(int argc, wchar_t **wargv)   // argv de main() vem em ANSI: converte para UTF-8, que e o que o VTK espera
{
    std::vector<std::string> storage;
    std::vector<char *> argv;
    for (int i = 0; i < argc; ++i) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
        storage.emplace_back(static_cast<std::size_t>(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, storage.back().data(), n, nullptr, nullptr);
    }
    for (auto &s : storage) {
        argv.push_back(s.data());
    }
    return run(argc, argv.data());
}
#else
int main(int argc, char **argv)
{
    return run(argc, argv);
}
#endif
