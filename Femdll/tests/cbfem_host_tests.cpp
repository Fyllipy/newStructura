// cbfem_host como processo separado. Uso: cbfem_host_tests <caminho do cbfem_host.exe>
#include "cbfem/host/joint_json.h"
#include "cbfem_test_util.h"
#include "tstub_book.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

using namespace testutil;
using cbfem::json_io::Json;
namespace fs = std::filesystem;

namespace {

std::wstring host;

struct Run {
    int exit {-1};
    std::string out;
};

/// Executa o host. `killAfter`: encerra o processo assim que a saida contiver o texto (cancelamento).
Run run(const fs::path &job, const std::string &killAfter = {})
{
    Run r;
    SECURITY_ATTRIBUTES inherit {sizeof inherit, nullptr, TRUE};
    HANDLE read = nullptr, write = nullptr;
    CreatePipe(&read, &write, &inherit, 0);
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW start {};
    start.cb = sizeof start;
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdOutput = write;
    start.hStdError = write;
    PROCESS_INFORMATION process {};
    std::wstring command = L"\"" + host + L"\" --job \"" + job.wstring() + L"\"";
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &process)) {
        CloseHandle(read);
        CloseHandle(write);
        return r;
    }
    CloseHandle(write);
    char buffer[4096];
    DWORD got = 0;
    bool killed = false;
    while (ReadFile(read, buffer, sizeof buffer, &got, nullptr) && got) {
        r.out.append(buffer, got);
        if (!killed && !killAfter.empty() && r.out.find(killAfter) != std::string::npos) {
            TerminateProcess(process.hProcess, 99);
            killed = true;
        }
    }
    WaitForSingleObject(process.hProcess, 120000);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    r.exit = static_cast<int>(code);
    CloseHandle(read);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    return r;
}

fs::path jobFolder(const char *name, const std::string &input)
{
    const fs::path job = fs::temp_directory_path() / "cbfem_host_test" / fs::u8path(name);
    fs::remove_all(job);
    fs::create_directories(job);
    std::ofstream(job / "input.json", std::ios::binary) << input;
    return job;
}

Json input(double tf, double memoryMB, int fieldsEvery = 1)
{
    cbfem::json_io::Input in;
    std::vector<cbfem::Issue> issues;
    in.model = cbfem::templates::buildTStub(bookTStub(tf), issues);
    in.memoryMB = memoryMB;
    in.fieldsEvery = fieldsEvery;
    return cbfem::json_io::toJson(in);
}

Json readResult(const fs::path &job)
{
    std::ifstream in(job / "result.json", std::ios::binary);
    return in ? Json::parse(in, nullptr, false) : Json();
}

void completed()
{
    const Json in = input(50, 512);
    cbfem::json_io::Input back;
    std::string error;
    check(cbfem::json_io::fromJson(in, back, error) && cbfem::json_io::toJson(back) == in, "entrada: ida e volta sem perda (" + error + ")");
    const fs::path job = jobFolder("ok ção", in.dump());   // caminho com acento e espaco
    std::ofstream(job / "result.json") << "{\"status\":\"antigo\"}";
    const Run r = run(job);
    check(r.exit == 0, "concluido: codigo 0", r.exit, 0);
    const Json out = readResult(job);
    check(out.is_object() && out.value("schema", "") == "structura.cbfem.result" && out.value("status", "") == "ok", "result.json com status ok: " + r.out.substr(0, 200));
    if (!out.is_object() || out.value("status", "") != "ok") {
        return;
    }
    check(out["engine"]["inputHash"].get<std::string>().size() == 64, "hash da entrada (SHA-256)");
    check(out["utilization"].get<double>() > 0.0 && out["loadFactorAtLimit"].get<double>() > 0.0, "aproveitamento presente");
    check(out["assumptions"].dump().find("+7 %") != std::string::npos, "vies da malha declarado no resultado");
    check(r.out.find("\"phase\":\"solve\"") != std::string::npos && r.out.find("\"phase\":\"done\"") != std::string::npos, "progresso em linhas JSON");
    check(fs::exists(job / "fields.pvd") && out["fields"]["index"] == "fields.pvd" && !fs::is_empty(job / "fields"), "campos e indice gravados");
    check(!fs::exists(job / "result.json.tmp"), "sem arquivo temporario");
    std::printf("[medida] host tf50: fator %.4f\n", out["loadFactorAtLimit"].get<double>());
}

void invalidInput()
{
    const auto expect = [](const char *name, const std::string &text, const std::string &why) {
        const fs::path job = jobFolder(name, text);
        std::ofstream(job / "result.json") << "{\"status\":\"ok\"}";   // resultado antigo
        const Run r = run(job);
        check(r.exit == 2, std::string(name) + ": codigo 2", r.exit, 2);
        check(!fs::exists(job / "result.json"), std::string(name) + ": resultado antigo apagado, nenhum novo");
        check(r.out.find(why) != std::string::npos, std::string(name) + ": motivo informado: " + r.out.substr(0, 160));
    };
    expect("malformado", "{ nao e json", "malformado");
    Json unknown = input(50, 512);
    unknown["boltGroups"][0]["preloud"] = 1000;
    expect("campo-desconhecido", unknown.dump(), "preloud");
    Json units = input(50, 512);
    units["units"]["length"] = "m";
    expect("unidades", units.dump(), "units");
    Json type = input(50, 512);
    type["plates"][0]["thickness"] = "20";
    expect("tipo-errado", type.dump(), "thickness");
    Json memory = input(50, 512);
    memory["limits"] = Json::object();
    expect("sem-limite", memory.dump(), "memoryMB");
}

void missingData()
{
    Json in = input(50, 512);
    in["boltGroups"][0].erase("fub");
    const fs::path job = jobFolder("falta", in.dump());
    const Run r = run(job);
    const Json out = readResult(job);
    check(r.exit == 0 && out.is_object() && out.value("status", "") == "unverifiable", "dado ausente: codigo 0, nao verificavel", r.exit, 0);
    check(out.is_object() && out.dump().find("boltGroups[0].fub") != std::string::npos && !out.contains("utilization"), "campo apontado, sem aproveitamento");
}

void memoryLimit()
{
    const fs::path job = jobFolder("memoria", input(10, 9, 0).dump());
    const Run r = run(job);
    check(r.exit == 4, "limite de memoria: codigo 4: " + r.out.substr(r.out.size() > 200 ? r.out.size() - 200 : 0), r.exit, 4);
    check(!fs::exists(job / "result.json"), "limite de memoria: sem resultado");
}

void cancel()
{
    const fs::path job = jobFolder("cancelado", input(10, 512, 0).dump());
    const Run r = run(job, "\"phase\":\"solve\"");
    check(r.exit == 99 && r.out.find("\"phase\":\"done\"") == std::string::npos, "processo encerrado no meio", r.exit, 99);
    check(!fs::exists(job / "result.json"), "cancelado: sem result.json, logo sem resultado");
}

void contract()
{
    // versao do esquema desconhecida e entrada ausente: codigo 2, sem resultado
    Json future = input(50, 512);
    future["version"] = 2;
    fs::path job = jobFolder("versao", future.dump());
    Run r = run(job);
    check(r.exit == 2 && !fs::exists(job / "result.json") && r.out.find("versao") != std::string::npos, "versao do esquema desconhecida: codigo 2 e motivo", r.exit, 2);
    job = jobFolder("sem-entrada", "");
    fs::remove(job / "input.json");
    r = run(job);
    check(r.exit == 2 && !fs::exists(job / "result.json"), "sem input.json: codigo 2", r.exit, 2);

    // sem campos: resultado ok, sem indice de campos
    job = jobFolder("sem-campos", input(50, 512, 0).dump());
    r = run(job);
    Json out = readResult(job);
    check(r.exit == 0 && out.value("status", "") == "ok" && !out.contains("fields") && !fs::exists(job / "fields.pvd") && !fs::exists(job / "fields"),
          "fields.every = 0: sem campos e sem indice", r.exit, 0);

    // identidade do resultado: a mesma entrada de engenharia da o mesmo hash, e o hash NAO depende de limite de memoria nem de frequencia de campos
    const auto hashOf = [&](const char *name, const Json &in) {
        const fs::path j = jobFolder(name, in.dump());
        run(j);
        const Json o = readResult(j);
        return o.is_object() && o.contains("engine") ? o["engine"].value("inputHash", "") : std::string();
    };
    const std::string base = hashOf("hash-a", input(50, 512, 1));
    check(base.size() == 64 && base == hashOf("hash-b", input(50, 512, 1)), "mesma entrada, mesmo hash");
    check(base == hashOf("hash-c", input(50, 1024, 0)), "limite de memoria e campos nao mudam o hash (identidade do resultado)");
    Json force = input(50, 512, 1);
    force["loadCases"][0]["loads"][0]["force"][2] = 12345.0;
    check(base != hashOf("hash-d", force), "forca diferente, hash diferente");
    Json steel = input(50, 512, 1);
    steel["materials"][0]["fy"] = 355.0;
    check(base != hashOf("hash-e", steel), "aco diferente, hash diferente");
}


void loadCasesHost()
{
    Json in = input(20, 512, 1);
    Json second = in["loadCases"][0];
    second["id"] = "metade";
    second["loads"][0]["force"][2] = 0.5 * second["loads"][0]["force"][2].get<double>();
    in["loadCases"].push_back(second);
    const fs::path job = jobFolder("casos", in.dump());
    const Run r = run(job);
    const Json out = readResult(job);
    check(r.exit == 0 && out.value("status", "") == "ok", "dois casos: ok (" + out.value("status", "?") + ")", r.exit, 0);
    if (!out.is_object() || !out.contains("cases")) {
        check(false, "result.json traz um resultado por caso");
        return;
    }
    check(out["cases"].size() == 2 && out["cases"][0]["id"] == "tracao" && out["cases"][1]["id"] == "metade", "cases na ordem do modelo");
    check(out.value("governingCase", "") == "tracao", "governa o caso de maior aproveitamento: " + out.value("governingCase", ""));
    check(std::abs(out["cases"][1]["utilization"].get<double>() - 0.5 * out["cases"][0]["utilization"].get<double>()) < 1e-6, "aproveitamento proporcional a forca");
    check(out["utilization"].get<double>() == out["cases"][0]["utilization"].get<double>(), "aproveitamento do topo = o do caso que governa");
    check(out.contains("fields") && out["fields"].contains("indices") && out["fields"]["indices"].size() == 2, "um indice de campos por caso");
    bool files = out.contains("fields") && out["fields"].contains("indices");
    if (files) {
        for (const auto &[caseId, file] : out["fields"]["indices"].items()) {
            files = files && fs::exists(job / fs::u8path(file.get<std::string>()));
        }
    }
    check(files, "os indices dos casos existem");
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::printf("uso: cbfem_host_tests <cbfem_host.exe> [grupo]\n");
        return 2;
    }
    host = fs::path(argv[1]).wstring();   // argv de main() vem em ANSI
    return runGroups({{"concluido", completed}, {"invalido", invalidInput}, {"falta", missingData}, {"memoria", memoryLimit}, {"cancelar", cancel}, {"contrato", contract}, {"casos", loadCasesHost}},
                     argc - 1, argv + 1);
}
