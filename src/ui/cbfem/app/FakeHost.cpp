// Hospedeiro falso SO para os testes do cbfem_app: comportamento pela palavra do arquivo <job>/mode.txt.
//   ok       : emite progresso, grava result.json minimo e sai com 0
//   sleep    : cria um processo filho (ping) e fica emitindo progresso para sempre (testa cancelar e o Job Object)
//   license  : sai com 3
// Com --require-entitlement le o stdin inteiro e grava so o TAMANHO em <job>/stdin_bytes.txt (nunca o conteudo).
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>

#include <windows.h>

int wmain(int argc, wchar_t **argv)
{
    if (argc == 3 && std::wstring(argv[1]) == L"--model") {   // aberto pelo lancador com um arquivo
        const std::wstring file = argv[2];
        const bool exists = std::ifstream(file).good();
        std::ofstream("launched.txt") << argc << (exists ? " existe" : " ausente");
        return 0;
    }
    // no papel do cbfem_generate: --describe, ou uma pasta com request.json
    if (argc == 2 && std::wstring(argv[1]) == L"--describe") {
        std::cout << R"({"templates":[{"id":"a","label":"Modelo A","fields":[{"name":"w","label":"Largura","unit":"mm"},{"name":"h","label":"Altura","unit":"mm"}]},)"
                     R"({"id":"b","label":"Modelo B","fields":[{"name":"z","label":"Zeta","unit":""}]}]})";
        return 0;
    }
    if (argc == 2 && std::wstring(argv[1]) != L"--job") {
        const std::wstring folder = argv[1];
        std::ifstream in(folder + L"\\request.json");
        if (in) {
            const std::string request((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if ((request.find("\"w\":100") != std::string::npos && request.find("\"h\":50.5") != std::string::npos)
                || request.find("\"template\":\"node\"") != std::string::npos) {
                std::ofstream(folder + L"\\input.json")
                    << R"({"schema":"structura.cbfem.input","version":3,"typology":"node","plates":[{"id":"p","width":100,"height":50.5,"thickness":8,"holes":[{"u":20,"v":20,"diameter":10}]}]})";
                return 0;
            }
            std::ofstream(folder + L"\\problems.json") << R"({"problems":["a.w: FALTA INFORMAR"]})";
            return 1;
        }
    }
    std::wstring job;
    bool entitlement = false;
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a == L"--job" && i + 1 < argc) {
            job = argv[++i];
        } else if (a == L"--require-entitlement") {
            entitlement = true;
        }
    }
    if (argc == 1) {   // aberto como "cbfem_app.exe" pelo teste do lancador: marca que foi aberto, sem argumentos
        std::ofstream("launched.txt") << argc;
        return 0;
    }
    if (job.empty()) {
        return 2;
    }
    const auto path = [&](const wchar_t *name) { return job + L"\\" + name; };
    if (entitlement) {
        std::string all((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
        std::ofstream(path(L"stdin_bytes.txt")) << all.size();
    }
    std::string mode;
    std::ifstream(path(L"mode.txt")) >> mode;
    if (mode == "license") {
        return 3;
    }
    if (mode == "sleep") {
        wchar_t command[] = L"ping.exe -n 120 127.0.0.1";
        STARTUPINFOW si {};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi {};
        if (CreateProcessW(nullptr, command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            std::ofstream(path(L"child.pid")) << pi.dwProcessId;
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        for (int step = 1;; ++step) {
            std::printf("{\"phase\":\"solve\",\"step\":%d,\"loadFactor\":%g}\n", step, 0.01 * step);
            std::fflush(stdout);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    for (int step = 1; step <= 3; ++step) {
        std::printf("{\"phase\":\"solve\",\"step\":%d,\"loadFactor\":%g}\n", step, 0.1 * step);
        std::fflush(stdout);
    }
    std::ofstream(path(L"result.json")) << "{\"schema\":\"structura.cbfem.result\",\"version\":3,\"status\":\"failed\",\"failure\":\"teste\",\"failureCode\":\"failed\"}";
    return 0;
}
