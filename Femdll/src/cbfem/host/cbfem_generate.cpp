// cbfem_generate --describe: escreve na saida os modelos e campos (JSON).
// cbfem_generate <pasta>: le <pasta>/request.json e grava <pasta>/input.json ou <pasta>/problems.json. Nao calcula nada.
#include "generate.h"

#include <filesystem>
#include <fstream>
#include <iostream>

#ifdef _WIN32
int wmain(int argc, wchar_t **argv)
#else
int main(int argc, char **argv)
#endif
{
    namespace fs = std::filesystem;
    if (argc != 2) {
        std::cerr << "uso: cbfem_generate --describe | <pasta>\n";
        return 2;
    }
    const fs::path job(argv[1]);
    try {
        if (job == fs::path("--describe")) {
            std::cout << cbfem::json_io::describeTemplates().dump();
            return 0;
        }
        fs::remove(job / "input.json");
        fs::remove(job / "problems.json");
        std::ifstream in(job / "request.json", std::ios::binary);
        if (!in || fs::file_size(job / "request.json") > 32ULL * 1024ULL * 1024ULL) {
            std::cerr << "request.json nao encontrado ou grande demais\n";
            std::ofstream(job / "problems.json", std::ios::binary)
                << nlohmann::json {{"problems", {"request.json nao encontrado ou grande demais"}}}.dump(1);
            return 2;
        }
        const nlohmann::json request = nlohmann::json::parse(in);
        nlohmann::json input;
        std::vector<std::string> problems;
        if (!cbfem::json_io::generateInput(request, input, problems)) {
            std::ofstream(job / "problems.json", std::ios::binary) << nlohmann::json {{"problems", problems}}.dump(1);
            return 1;
        }
        std::ofstream(job / "input.json", std::ios::binary) << input.dump(1);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "erro: " << e.what() << "\n";
        std::ofstream(job / "problems.json", std::ios::binary)
            << nlohmann::json {{"problems", {std::string("erro interno do gerador: ") + e.what()}}}.dump(1);
        return 2;
    }
}
