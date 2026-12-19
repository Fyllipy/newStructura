// cbfem_host --job <pasta>: le <pasta>/input.json e grava <pasta>/result.json (por ultimo, por renomeacao), fields/ e fields.pvd.
// Progresso: uma linha JSON por evento no stdout. Cancelamento: encerrar o processo (sem result.json nao ha resultado).
// Saida: 0 concluido (inclui nao verificavel e analise que falhou), 2 entrada invalida, 3 sem direito de uso, 4 memoria, 5 erro interno.
// Com --require-entitlement (D9) o host le do stdin {"token","publicKey","fingerprint"} e so calcula com um token de direito valido
// (saida 3 e nenhum result.json caso contrario). Sem a opcao o comportamento e o de desenvolvimento. NAO ligado a mefs.dll.
#include "cbfem/vtu.h"
#include "entitlement.h"
#include "joint_json.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <map>
#include <new>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

namespace fs = std::filesystem;
using cbfem::json_io::Json;

namespace {

enum Exit { Done = 0, InvalidInput = 2, NotLicensed = 3, OutOfMemory = 4, Internal = 5 };

void progress(const Json &event)
{
    std::printf("%s\n", event.dump().c_str());
    std::fflush(stdout);
}

/// Limite de memoria do proprio processo, por Job Object.
bool limitMemory(double megabytes)
{
    const HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job) {
        return false;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info {};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    info.ProcessMemoryLimit = static_cast<SIZE_T>(megabytes * 1024.0 * 1024.0);
    return SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof info) && AssignProcessToJobObject(job, GetCurrentProcess());
}

std::string sha256(const std::string &data)
{
    unsigned char digest[32] {};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char *>(data.data())), static_cast<ULONG>(data.size()),
                   digest, sizeof digest) != 0) {
        return {};
    }
    std::string hex;
    char byte[3];
    for (const unsigned char c : digest) {
        std::snprintf(byte, sizeof byte, "%02x", c);
        hex += byte;
    }
    return hex;
}

bool writeAtomically(const fs::path &target, const std::string &text)
{
    const fs::path temporary = target.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary);
        out << text;
        if (!out.good()) {
            return false;
        }
    }
    std::error_code error;
    fs::rename(temporary, target, error);
    return !error;
}

/// Le o stdin inteiro (limite de 16 KB) e verifica o direito. Nada do token vai para a saida.
int checkEntitlement()
{
    std::string text;
    char buffer[1024];
    std::size_t got;
    while (text.size() < 16384 && (got = std::fread(buffer, 1, sizeof buffer, stdin)) > 0) {
        text.append(buffer, got);
    }
    cbfem::entitlement::Request request;
    cbfem::entitlement::Verdict verdict = cbfem::entitlement::parseRequest(text, request);
    if (verdict == cbfem::entitlement::Verdict::Ok) {
        verdict = cbfem::entitlement::verify(request, static_cast<std::int64_t>(std::time(nullptr)), cbfem::json_io::kEngineVersion);
    }
    if (verdict == cbfem::entitlement::Verdict::Ok) {
        return Done;
    }
    progress({{"event", "denied"}, {"code", cbfem::entitlement::code(verdict)}});
    std::fprintf(stderr, "sem direito de uso: %s\n", cbfem::entitlement::code(verdict));
    return NotLicensed;
}

int run(const fs::path &job, bool requireEntitlement)
{
    std::error_code error;
    // um resultado antigo nunca pode passar por resultado desta execucao
    fs::remove(job / "result.json", error);
    fs::remove(job / "fields.pvd", error);
    for (const auto &entry : fs::directory_iterator(job, error)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("fields_c", 0) == 0 && entry.path().extension() == ".pvd") {
            fs::remove(entry.path(), error);
        }
    }
    fs::remove_all(job / "fields", error);
    if (requireEntitlement) {
        const int licensed = checkEntitlement();
        if (licensed != Done) {
            return licensed;
        }
    }

    std::ifstream file(job / "input.json", std::ios::binary);
    if (!file) {
        std::fprintf(stderr, "input.json nao encontrado\n");
        return InvalidInput;
    }
    const Json document = Json::parse(file, nullptr, false);
    cbfem::json_io::Input input;
    std::string why = "JSON malformado";
    if (document.is_discarded() || !cbfem::json_io::fromJson(document, input, why)) {
        std::fprintf(stderr, "entrada invalida: %s\n", why.c_str());
        return InvalidInput;
    }
    if (!input.memoryMB || !(*input.memoryMB > 0.0)) {
        std::fprintf(stderr, "entrada invalida: limits.memoryMB: FALTA INFORMAR\n");
        return InvalidInput;
    }
    if (!limitMemory(*input.memoryMB)) {
        std::fprintf(stderr, "nao foi possivel aplicar o limite de memoria\n");
        return Internal;
    }
    const int totalCases = std::max(1, static_cast<int>(input.model.loadCases.size()));
    const bool epsMode = input.model.numerics.stopAtUnitLoad;
    {
        char detail[256];
        std::snprintf(detail, sizeof detail,
                      "Modelo carregado: %zu chapa(s), %zu grupo(s) de parafusos, %zu solda(s), %d caso(s) (%s)",
                      input.model.plates.size(), input.model.boltGroups.size(), input.model.welds.size(),
                      totalCases, epsMode ? "EPS" : "DR");
        progress({{"phase", "start"}, {"percent", 5}, {"stage", "Preparando modelo"}, {"detail", detail}});
        progress({{"phase", "mesh"}, {"percent", 10}, {"stage", "Gerando malha de elementos finitos"},
                  {"detail", "Malhando chapas, furos, soldas e montando matriz de rigidez..."}});
    }

    // campos: um indice por caso (um so, "fields.pvd", quando ha um caso)
    const bool multiple = input.model.loadCases.size() > 1;
    std::vector<std::string> caseOrder;
    std::map<std::string, std::vector<cbfem::PvdEntry>> entries;
    bool fieldsFailed = false;
    bool meshLogged = false;
    std::string stopReason;   // "timeout" | "maxSteps": o hospedeiro mandou parar (Adendo 10, 1.4)
    const auto began = std::chrono::steady_clock::now();
    cbfem::JointResult result = cbfem::analyzeJoint(input.model, [&](const cbfem::JointFe &fe, const cbfem::JointCurvePoint &point,
                                                                      const Eigen::VectorXd &u, int step) {
        auto posIt = std::find(caseOrder.begin(), caseOrder.end(), point.caseId);
        const int caseIdx = posIt == caseOrder.end() ? static_cast<int>(caseOrder.size()) : static_cast<int>(posIt - caseOrder.begin());
        if (!meshLogged) {
            meshLogged = true;
            char mdetail[256];
            std::snprintf(mdetail, sizeof mdetail, "Malha pronta: %zu nos, %zu elementos de casca, %zu conectores",
                          fe.mesh.nodes.size(), fe.shells.size(), fe.bolts.size());
            progress({{"phase", "mesh"}, {"percent", 15}, {"stage", "Malha concluida"}, {"detail", mdetail}});
        }
        double caseFrac = 0.0;
        if (epsMode) {
            caseFrac = std::clamp(point.loadFactor, 0.0, 1.0);
        } else if (input.maxSteps && *input.maxSteps > 0.0) {
            caseFrac = std::clamp(static_cast<double>(step) / *input.maxSteps, 0.0, 0.98);
        } else {
            caseFrac = std::min(0.95, 1.0 - std::exp(-static_cast<double>(std::max(step, 1)) / 8.0));
        }
        const int pct = std::clamp(15 + static_cast<int>(std::round(75.0 * (static_cast<double>(caseIdx) + caseFrac) / static_cast<double>(totalCases))), 15, 90);
        char sdetail[256];
        std::snprintf(sdetail, sizeof sdetail,
                      "Caso %s (%d/%d) · passo %d · fator de carga = %.4f · desloc. = %.3f mm",
                      point.caseId.c_str(), std::min(caseIdx + 1, totalCases), totalCases, step, point.loadFactor, point.displacement);
        progress({{"phase", "solve"}, {"step", step}, {"loadFactor", point.loadFactor}, {"percent", pct},
                  {"stage", "Resolvendo analise nao linear"}, {"detail", sdetail}});
        if (input.timeSeconds && std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() > *input.timeSeconds) {
            stopReason = "timeout";
            return false;
        }
        if (input.maxSteps && static_cast<double>(step) >= *input.maxSteps) {
            stopReason = "maxSteps";
            return false;
        }
        if (input.fieldsEvery > 0 && step % input.fieldsEvery == 0) {
            fs::create_directories(job / "fields");
            auto position = std::find(caseOrder.begin(), caseOrder.end(), point.caseId);
            if (position == caseOrder.end()) {
                caseOrder.push_back(point.caseId);
                position = caseOrder.end() - 1;
            }
            char name[48];
            if (multiple) {
                std::snprintf(name, sizeof name, "c%d_step_%05d.vtu", static_cast<int>(position - caseOrder.begin()), step);
            } else {
                std::snprintf(name, sizeof name, "step_%05d.vtu", step);
            }
            std::string notes = input.model.meshRule.declaredBias.empty() ? "INDICATIVO: sem regra de malha" : "PROVISORIO: " + input.model.meshRule.declaredBias;
            if (!cbfem::writeVtu((job / "fields" / name).u8string(), input.model, fe, u, notes)) {
                fieldsFailed = true;
                return false;
            }
            entries[point.caseId].push_back({point.loadFactor, std::string("fields/") + name});
        }
        return true;
    });
    if (fieldsFailed) {
        std::fprintf(stderr, "nao foi possivel gravar os campos\n");
        return Internal;
    }
    progress({{"phase", "write"}, {"percent", 95}, {"stage", "Gravando resultados"},
              {"detail", "Exportando result.json e indices de campos 3D (fields.pvd)..."}});
    Json fields;
    if (!multiple && !caseOrder.empty()) {
        if (cbfem::writePvd((job / "fields.pvd").u8string(), entries[caseOrder[0]])) {
            fields = {{"index", "fields.pvd"}, {"schemaVersion", 1}};
        }
    } else if (multiple && !caseOrder.empty()) {
        Json indices = Json::object();
        for (std::size_t c = 0; c < caseOrder.size(); ++c) {
            const std::string file = "fields_c" + std::to_string(c) + ".pvd";
            if (cbfem::writePvd((job / file).u8string(), entries[caseOrder[c]])) {
                indices[caseOrder[c]] = file;
            }
        }
        fields = {{"indices", indices}, {"schemaVersion", 1}};
    }
    const Json out = cbfem::json_io::resultToJson(result, sha256(cbfem::json_io::identityText(input)), fields, input.classification, stopReason);
    if (!writeAtomically(job / "result.json", out.dump(1))) {
        std::fprintf(stderr, "nao foi possivel gravar result.json\n");
        return Internal;
    }
    progress({{"phase", "done"}, {"percent", 100}, {"stage", "Concluido"},
              {"detail", std::string("Calculo concluido (status: ") + out.value("status", std::string("ok")) + ")"},
              {"status", out["status"]}});
    return Done;
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    const bool requireEntitlement = argc == 4 && std::wstring(argv[3]) == L"--require-entitlement";
    if ((argc != 3 && !requireEntitlement) || std::wstring(argv[1]) != L"--job") {
        std::fprintf(stderr, "uso: cbfem_host --job <pasta> [--require-entitlement]\n");
        return InvalidInput;
    }
    try {
        return run(fs::path(argv[2]), requireEntitlement);
    } catch (const std::bad_alloc &) {
        std::fputs("memoria insuficiente para o limite pedido\n", stderr);
        return OutOfMemory;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "erro interno: %s\n", e.what());
        return Internal;
    }
}
