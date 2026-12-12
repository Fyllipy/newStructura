// cbfem_memorial <pasta>: le <pasta>/input.json e <pasta>/result.json e grava <pasta>/memorial.md e <pasta>/memorial.html. So leitura do resultado.
#include "memorial.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using Json = nlohmann::json;

int wmain(int argc, wchar_t **argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "uso: cbfem_memorial <pasta>\n");
        return 2;
    }
    const fs::path job = argv[1];
    std::ifstream inputFile(job / "input.json", std::ios::binary), resultFile(job / "result.json", std::ios::binary);
    const Json input = inputFile ? Json::parse(inputFile, nullptr, false) : Json();
    const Json result = resultFile ? Json::parse(resultFile, nullptr, false) : Json();
    if (!input.is_object() || !result.is_object() || result.value("schema", "") != "structura.cbfem.result") {
        std::fprintf(stderr, "input.json ou result.json ausente ou invalido\n");
        return 2;
    }
    try {
        const cbfem::report::Memorial memorial = cbfem::report::buildMemorial(input, result);
        std::ofstream(job / "memorial.md", std::ios::binary) << memorial.markdown;
        std::ofstream(job / "memorial.html", std::ios::binary) << memorial.html;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "erro ao montar o memorial: %s\n", e.what());
        return 5;
    }
    return 0;
}
