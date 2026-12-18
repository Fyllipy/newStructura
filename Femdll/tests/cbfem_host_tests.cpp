// cbfem_host como processo separado. Uso: cbfem_host_tests <caminho do cbfem_host.exe>
#include "cbfem/host/entitlement.h"
#include "cbfem/host/generate.h"
#include <set>
#include "cbfem/host/joint_json.h"
#include "cbfem_test_util.h"
#include "tstub_book.h"

#include <filesystem>
#include <cstdlib>
#include <fstream>
#include <ctime>
#include <sstream>

extern "C" {
#include "cbfem/host/vendor/tweetnacl.h"
}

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
Run run(const fs::path &job, const std::string &killAfter = {}, const std::wstring &extraArguments = {}, const std::string *stdinText = nullptr)
{
    Run r;
    SECURITY_ATTRIBUTES inherit {sizeof inherit, nullptr, TRUE};
    HANDLE read = nullptr, write = nullptr;
    CreatePipe(&read, &write, &inherit, 0);
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    HANDLE inRead = nullptr, inWrite = nullptr;
    CreatePipe(&inRead, &inWrite, &inherit, 0);
    SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW start {};
    start.cb = sizeof start;
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdInput = inRead;
    start.hStdOutput = write;
    start.hStdError = write;
    PROCESS_INFORMATION process {};
    std::wstring command = L"\"" + host + L"\" --job \"" + job.wstring() + L"\"" + extraArguments;
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &process)) {
        CloseHandle(read);
        CloseHandle(write);
        CloseHandle(inRead);
        CloseHandle(inWrite);
        return r;
    }
    CloseHandle(write);
    CloseHandle(inRead);
    if (stdinText) {
        DWORD written = 0;
        WriteFile(inWrite, stdinText->data(), static_cast<DWORD>(stdinText->size()), &written, nullptr);
    }
    CloseHandle(inWrite);   // sem texto: fim de arquivo imediato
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
    // Adendo 13, R1: carga sobre a secao de um membro de varias chapas (otherPlates): ida e volta; lista invalida recusada
    {
        cbfem::json_io::Input section;
        std::string error;
        check(cbfem::json_io::fromJson(input(50, 512), section, error), "secao carregada: entrada base lida (" + error + ")");
        section.model.loadCases[0].loads[0].otherPlates = {"mesa"};
        const Json json = cbfem::json_io::toJson(section);
        cbfem::json_io::Input back;
        check(cbfem::json_io::fromJson(json, back, error) && back.model.loadCases[0].loads[0].otherPlates == std::vector<std::string> {"mesa"}
                  && cbfem::json_io::toJson(back) == json, "otherPlates: ida e volta (" + error + ")");
        Json wrong = json;
        wrong["loadCases"][0]["loads"][0]["otherPlates"] = Json::array({1});
        check(!cbfem::json_io::fromJson(wrong, back, error), "otherPlates com item que nao e texto: recusado");
    }
    // versao do esquema desconhecida e entrada ausente: codigo 2, sem resultado
    Json future = input(50, 512);
    future["version"] = 4;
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


// ---------------------------------------------------------------- D9: direito do modulo (token Ed25519 do servidor)
/// Par de chaves de TESTE (semente nula do tweetnacl): nenhuma chave real aparece aqui.
struct TestKeys {
    unsigned char pub[32] {}, sec[64] {};
    TestKeys() { crypto_sign_keypair(pub, sec); }
};

std::string b64url(const std::string &raw)
{
    static const char *alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    for (std::size_t i = 0; i < raw.size(); i += 3) {
        unsigned v = static_cast<unsigned char>(raw[i]) << 16;
        v |= i + 1 < raw.size() ? static_cast<unsigned char>(raw[i + 1]) << 8 : 0;
        v |= i + 2 < raw.size() ? static_cast<unsigned char>(raw[i + 2]) : 0;
        out += alphabet[(v >> 18) & 63];
        out += alphabet[(v >> 12) & 63];
        if (i + 1 < raw.size()) out += alphabet[(v >> 6) & 63];
        if (i + 2 < raw.size()) out += alphabet[v & 63];
    }
    return out;   // sem preenchimento, como o servidor
}

std::string hex(const unsigned char *p, std::size_t n)
{
    char b[3];
    std::string s;
    for (std::size_t i = 0; i < n; ++i) {
        std::snprintf(b, sizeof b, "%02x", p[i]);
        s += b;
    }
    return s;
}

const std::string kFingerprint(64, 'a');

/// Token no formato do servidor: b64url(json) "." b64url(assinatura de dominio||json).
std::string makeToken(const TestKeys &keys, Json claims, const std::string &domain = std::string("structura-module-token-v1\0", 26))
{
    const std::string raw = claims.dump();   // ordem das chaves e irrelevante para a verificacao: a assinatura cobre os bytes enviados
    const std::string message = domain + raw;
    std::string signed_(message.size() + 64, '\0');
    unsigned long long length = 0;
    crypto_sign(reinterpret_cast<unsigned char *>(signed_.data()), &length, reinterpret_cast<const unsigned char *>(message.data()), message.size(), keys.sec);
    return b64url(raw) + "." + b64url(signed_.substr(0, 64));
}

Json goodClaims()
{
    const long long now = static_cast<long long>(std::time(nullptr));
    return {{"typ", "cbfem-entitlement"}, {"lic", 7}, {"uid", 3}, {"mod", Json::array({"analise_numerica"})},
            {"fp", cbfem::entitlement::sha256Hex(kFingerprint)}, {"eng", "0.2"}, {"iat", now}, {"exp", now + 3600}, {"nonce", "0123456789abcdef"}};
}

std::string stdinFor(const TestKeys &keys, const std::string &token, const std::string &fingerprint = kFingerprint)
{
    return Json({{"token", token}, {"publicKey", hex(keys.pub, 32)}, {"fingerprint", fingerprint}}).dump() + "\n";
}

void entitlementTests()
{
    const TestKeys keys;
    const Json in = input(20, 512, 1);
    const std::wstring flag = L" --require-entitlement";

    const auto launch = [&](const char *name, const std::string &text, bool useFlag = true) {
        const fs::path job = jobFolder(name, in.dump());
        std::ofstream(job / "result.json") << "{\"stale\":true}";   // um resultado antigo nunca pode valer
        const Run r = run(job, {}, useFlag ? flag : std::wstring(), &text);
        struct Out { int exit; bool result; std::string text; } o {r.exit, fs::exists(job / "result.json"), r.out};
        return o;
    };
    const auto denied = [&](const char *what, const std::string &text, const std::string &reason) {
        const auto o = launch(what, text);
        check(o.exit == 3, std::string(what) + ": codigo de saida 3 (obtido " + std::to_string(o.exit) + ")", o.exit, 3);
        check(!o.result, std::string(what) + ": nenhum result.json (nem o antigo)");
        check(o.text.find(reason) != std::string::npos, std::string(what) + ": motivo '" + reason + "' na saida");
        check(o.text.find("\"status\"") == std::string::npos, std::string(what) + ": nada foi calculado");
    };

    {   // valido
        const auto o = launch("lic-ok", stdinFor(keys, makeToken(keys, goodClaims())));
        check(o.exit == 0 && o.result, "token valido: calcula (saida " + std::to_string(o.exit) + ")", o.exit, 0);
        check(o.text.find(makeToken(keys, goodClaims()).substr(0, 20)) == std::string::npos, "o token nunca e escrito na saida");
    }
    denied("lic-vazio", "", "ENTITLEMENT_MISSING");
    denied("lic-lixo", "isto nao e json\n", "ENTITLEMENT_MALFORMED");
    {   // assinatura com um bit trocado
        std::string token = makeToken(keys, goodClaims());
        char &c = token[token.find('.') + 1];
        c = c == 'A' ? 'B' : 'A';
        denied("lic-assinatura", stdinFor(keys, token), "ENTITLEMENT_SIGNATURE");
    }
    denied("lic-dominio", stdinFor(keys, makeToken(keys, goodClaims(), std::string("structura-token-v1\0", 19))), "ENTITLEMENT_SIGNATURE");
    {   // json alterado depois de assinar
        std::string token = makeToken(keys, goodClaims());
        const std::string edited = b64url(goodClaims().dump() + " ");
        denied("lic-adulterado", stdinFor(keys, edited + token.substr(token.find('.'))), "ENTITLEMENT_SIGNATURE");
    }
    {
        Json c = goodClaims();
        c["typ"] = "license";
        denied("lic-typ", stdinFor(keys, makeToken(keys, c)), "ENTITLEMENT_TYPE");
    }
    {
        Json c = goodClaims();
        c["exp"] = static_cast<long long>(std::time(nullptr)) - 10;
        denied("lic-vencido", stdinFor(keys, makeToken(keys, c)), "ENTITLEMENT_EXPIRED");
    }
    {
        Json c = goodClaims();
        c["iat"] = static_cast<long long>(std::time(nullptr)) + 7200;
        c["exp"] = static_cast<long long>(std::time(nullptr)) + 9000;
        denied("lic-futuro", stdinFor(keys, makeToken(keys, c)), "ENTITLEMENT_EXPIRED");
    }
    denied("lic-outra-maquina", stdinFor(keys, makeToken(keys, goodClaims()), std::string(64, 'b')), "ENTITLEMENT_FINGERPRINT");
    {
        Json c = goodClaims();
        c["mod"] = Json::array({"outro"});
        denied("lic-modulo", stdinFor(keys, makeToken(keys, c)), "ENTITLEMENT_MODULE");
    }
    {
        Json c = goodClaims();
        c["eng"] = "9.0";
        denied("lic-motor", stdinFor(keys, makeToken(keys, c)), "ENTITLEMENT_ENGINE");
    }
    {   // campos ausentes
        Json c = goodClaims();
        c.erase("fp");
        denied("lic-sem-fp", stdinFor(keys, makeToken(keys, c)), "ENTITLEMENT_");
    }
    {   // sem a opcao, o host continua como antes (modo de desenvolvimento, sem flag de liberacao)
        const auto o = launch("lic-sem-opcao", "", false);
        check(o.exit == 0 && o.result, "sem --require-entitlement: comportamento anterior", o.exit, 0);
    }
}

// Contrato v3 ampliado: campos novos opcionais (recorte poligonal, tipos de solda, borda e trecho do soldado). Ida e volta sem perda,
// o v3 antigo continua valido e o que nao e do contrato e recusado.
void extendedContract()
{
    namespace io = cbfem::json_io;
    const Json plain = input(20, 512);
    io::Input back;
    std::string error;
    check(io::fromJson(plain, back, error) && io::toJson(back) == plain, "contrato ampliado: v3 antigo (sem os campos novos) segue valido e igual na volta (" + error + ")");
    for (const char *type : {"doubleFillet", "butt", "tied"}) {
        Json in = plain;
        in["welds"][0]["type"] = type;
        in["welds"][0]["attachedEdge"] = "u1";
        in["welds"][0]["attachedSegment"] = {0.0, 5.0, 0.0, 25.0};
        in["plates"][0]["polygonCutouts"] = Json::array({Json::array({Json::array({10.0, 10.0}), Json::array({20.0, 10.0}), Json::array({20.0, 20.0})})});
        io::Input parsed;
        error.clear();
        const bool ok = io::fromJson(in, parsed, error);
        check(ok && io::toJson(parsed) == in, std::string("contrato ampliado: ") + type + ", borda, trecho e recorte poligonal: ida e volta sem perda (" + error + ")");
    }
    Json bad = plain;
    bad["welds"][0]["type"] = "weird";
    io::Input rejected;
    error.clear();
    check(!io::fromJson(bad, rejected, error) && error.find("welds.type") != std::string::npos, "contrato ampliado: tipo de solda desconhecido e recusado (" + error + ")");
    bad = plain;
    bad["welds"][0]["attachedEdge"] = "u9";
    error.clear();
    check(!io::fromJson(bad, rejected, error) && error.find("attachedEdge") != std::string::npos, "contrato ampliado: borda desconhecida e recusada (" + error + ")");
    bad = plain;
    bad["welds"][0]["attachedSegment"] = {1.0, 2.0, 3.0};
    error.clear();
    check(!io::fromJson(bad, rejected, error) && error.find("attachedSegment") != std::string::npos, "contrato ampliado: trecho com tres numeros e recusado (" + error + ")");
    for (int k = 0; k < 4; ++k) {   // cada um dos quatro numeros do trecho precisa ser numero
        bad = plain;
        bad["welds"][0]["attachedSegment"] = {1.0, 2.0, 3.0, 4.0};
        bad["welds"][0]["attachedSegment"][k] = "x";
        error.clear();
        check(!io::fromJson(bad, rejected, error), "contrato ampliado: trecho com texto na posicao " + std::to_string(k) + " e recusado (" + error + ")");
    }
    for (int k = 0; k < 2; ++k) {   // vertice do recorte poligonal: dois numeros, cada um numerico
        bad = plain;
        Json vertex = Json::array({10.0, 10.0});
        vertex[k] = "x";
        bad["plates"][0]["polygonCutouts"] = Json::array({Json::array({vertex, Json::array({20.0, 10.0}), Json::array({20.0, 20.0})})});
        error.clear();
        check(!io::fromJson(bad, rejected, error), "contrato ampliado: vertice com texto na posicao " + std::to_string(k) + " e recusado (" + error + ")");
    }
    bad = plain;
    bad["plates"][0]["polygonCutouts"] = Json::array({Json::array({Json::array({10.0}), Json::array({20.0, 10.0}), Json::array({20.0, 20.0})})});
    error.clear();
    check(!io::fromJson(bad, rejected, error), "contrato ampliado: vertice com um numero so e recusado (" + error + ")");
    bad = plain;
    bad["plates"][0]["polygonCutout"] = Json::array();   // erro de digitacao: campo desconhecido
    error.clear();
    check(!io::fromJson(bad, rejected, error), "contrato ampliado: campo desconhecido na chapa e recusado (" + error + ")");
    bad = plain;
    bad["welds"][0]["colour"] = "red";
    error.clear();
    check(!io::fromJson(bad, rejected, error), "contrato ampliado: campo desconhecido na solda e recusado (" + error + ")");
}

// No inteiro com duas chegadas (decisao do dono, 18/12/2026): pilar HEB300 (apoio, flanges em x = +-140,5) + viga a +x (tala de alma) + viga a -x
// (chapa de topo), no MESMO modelo. Referencia fisica: cada viga tem cortante na direcao da altura (z) e flexao forte; o momento resultante no
// centro do no de cada viga (momento + r x F) vale a flexao forte dada, no eixo y: 124 kN.m e 60 kN.m. As duas operacoes (op1 e op2) existem no
// modelo, junto com as chapas das tres barras, e cada operacao se apoia na flange DO SEU LADO: op1 em x > 0 e op2 em x < 0.
void nodeTwoArrivals()
{
    namespace io = cbfem::json_io;
    io::Json source = io::Json::parse(R"({"origin":"structura","nodeId":37,"connections":[],
        "members":[{"memberId":11,"end":"J","section":"HEB300","material":"S355","family":"W Laminado","direction":[0,0,-1],"depthAxis":[1,0,0],
                    "lengthMm":3000,"geometry":{"d":300,"bf":300,"tf":19,"tw":11},"E":200000,"nu":0.3,"fy":355,"fu":490,"bearing":true},
                   {"memberId":12,"end":"I","section":"IPE360","material":"S355","family":"W Laminado","direction":[1,0,0],"depthAxis":[0,0,1],
                    "lengthMm":6000,"geometry":{"d":360,"bf":170,"tf":12.7,"tw":8},"E":200000,"fy":355,"fu":490},
                   {"memberId":13,"end":"I","section":"IPE300","material":"S355","family":"W Laminado","direction":[-1,0,0],"depthAxis":[0,0,1],
                    "lengthMm":5000,"geometry":{"d":300,"bf":150,"tf":10.7,"tw":7.1},"E":200000,"fy":355,"fu":490}],
        "loadCases":[{"combination":"C1","members":[{"memberId":12,"end":"I","N":12000,"Vy":86000,"Vz":0,"T":0,"My":0,"Mz":124000000},
                                                     {"memberId":13,"end":"I","N":0,"Vy":50000,"Vz":0,"T":0,"My":0,"Mz":60000000}]}]})");
    source["options"] = io::Json::array({io::Json {{"connectionId", 0}, {"memberId", 12}, {"atEnd", false}, {"type", 0}, {"baseType", 0}, {"typeName", "Tala"}, {"group", "Cisalhamento"},
                                                  {"values", io::Json {{"plateT", 10.0}, {"rows", 3}, {"cols", 2}, {"pitch", 70.0}, {"pitchH", 50.0}, {"db", 20.0}}}, {"trimMm", 20.0}},
                                         io::Json {{"connectionId", 0}, {"memberId", 13}, {"atEnd", false}, {"type", 7}, {"baseType", 7}, {"typeName", "Chapa de topo"}, {"group", "Momento"},
                                                  {"values", io::Json {{"plateT", 16.0}, {"plateW", 160.0}, {"plateH", 340.0}, {"gauge", 90.0}, {"db", 20.0}}}, {"trimMm", 20.0}}});
    io::Json input;
    std::vector<std::string> problems;
    const bool ok = io::generateInput({{"template", "node"}, {"mode", "comparison"}, {"parameters", io::Json::object()}, {"source", source}}, input, problems);
    for (const auto &pr : problems) {
        std::printf("[no] problema: %s\n", pr.c_str());
    }
    check(ok && problems.empty(), "no com duas chegadas: gerado", static_cast<double>(problems.size()), 0);
    if (!ok) {
        return;
    }
    std::set<std::string> prefixes;
    for (const auto &p : input["plates"]) {
        const std::string id = p["id"];
        prefixes.insert(id.substr(0, id.find('_')));
    }
    check(prefixes.count("m11") && prefixes.count("m12") && prefixes.count("m13") && prefixes.count("op1") && prefixes.count("op2"), "no com duas chegadas: chapas das tres barras e das duas operacoes no mesmo modelo", static_cast<double>(prefixes.size()), 5);
    check(input["loadCases"].size() == 1 && input["loadCases"][0]["loads"].size() == 2, "no com duas chegadas: uma carga por viga no mesmo caso", static_cast<double>(input["loadCases"][0]["loads"].size()), 2);
    for (const auto &load : input["loadCases"][0]["loads"]) {
        const double fx = load["force"][0], fy = load["force"][1], fz = load["force"][2];
        const double px = load["point"][0], py = load["point"][1], pz = load["point"][2];
        const double mx = static_cast<double>(load["moment"][0]) + (py * fz - pz * fy);
        const double my = static_cast<double>(load["moment"][1]) + (pz * fx - px * fz);
        const double mz = static_cast<double>(load["moment"][2]) + (px * fy - py * fx);
        const bool alongX = std::string(load["plate"]).rfind("m12", 0) == 0;
        std::printf("[no] %s: momento resultante no centro (%.1f, %.1f, %.1f) N.mm\n", std::string(load["id"]).c_str(), mx, my, mz);
        const double wantY = alongX ? 124.0e6 : 60.0e6;
        check(std::abs(mx) < 1.0e5 && std::abs(std::abs(my) - wantY) < 1.0e5 && std::abs(mz) < 1.0e5,
              std::string("no com duas chegadas: ") + std::string(load["id"]) + " flexao forte no eixo certo e na intensidade dada", std::abs(my), wantY);
    }
    // cada operacao se apoia na chapa do pilar do seu lado (x > 0 para op1, x < 0 para op2); a chapa de apoio tem origem em x = +-(150 - tf) ... ou
    // a face da flange: o sinal de x da origem (e da normal) basta, pois as flanges ficam a +-140,5 e a viga esta do mesmo lado
    const auto plateOrigin = [&](const std::string &id) {
        for (const auto &p : input["plates"]) {
            if (p["id"] == id) {
                return p["origin"][0].get<double>();
            }
        }
        return 0.0;
    };
    for (const auto &bg : input["boltGroups"]) {
        const std::string owner = bg["plate"];
        const std::string other = bg["otherPlate"];
        const double sideWanted = owner.rfind("op1", 0) == 0 ? 1.0 : (owner.rfind("op2", 0) == 0 ? -1.0 : 0.0);
        if (sideWanted != 0.0) {
            const double x = plateOrigin(other);
            std::printf("[no] %s: apoio %s com origem x = %.1f\n", owner.c_str(), other.c_str(), x);
            check(x * sideWanted > 0.0, "no com duas chegadas: " + owner + " apoiada na flange do seu lado", x, sideWanted * 140.5);
        }
    }
}

// Viga que chega onde nao ha chapa do apoio paralela do seu lado (viga ao longo de y num pilar de flanges normais a x: chega na ponta da
// flange/alma): o gerador recusa como LIMITE DO METODO, em vez de ligar em chapa nao paralela ou do lado oposto.
void nodeRefusesNoSupport()
{
    namespace io = cbfem::json_io;
    io::Json source = io::Json::parse(R"({"origin":"structura","nodeId":38,"connections":[],
        "members":[{"memberId":11,"end":"J","section":"HEB300","material":"S355","family":"W Laminado","direction":[0,0,-1],"depthAxis":[1,0,0],
                    "lengthMm":3000,"geometry":{"d":300,"bf":300,"tf":19,"tw":11},"E":200000,"nu":0.3,"fy":355,"fu":490,"bearing":true},
                   {"memberId":13,"end":"I","section":"IPE300","material":"S355","family":"W Laminado","direction":[0,1,0],"depthAxis":[0,0,1],
                    "lengthMm":5000,"geometry":{"d":300,"bf":150,"tf":10.7,"tw":7.1},"E":200000,"fy":355,"fu":490}],
        "loadCases":[{"combination":"C1","members":[{"memberId":13,"end":"I","N":0,"Vy":50000,"Vz":0,"T":0,"My":0,"Mz":60000000}]}]})");
    source["options"] = io::Json::array({io::Json {{"connectionId", 0}, {"memberId", 13}, {"atEnd", false}, {"type", 7}, {"baseType", 7}, {"typeName", "Chapa de topo"}, {"group", "Momento"},
                                                  {"values", io::Json {{"plateT", 16.0}, {"plateW", 160.0}, {"plateH", 340.0}, {"gauge", 90.0}, {"db", 20.0}}}, {"trimMm", 20.0}}});
    io::Json input;
    std::vector<std::string> problems;
    const bool ok = io::generateInput({{"template", "node"}, {"mode", "comparison"}, {"parameters", io::Json::object()}, {"source", source}}, input, problems);
    bool limit = false;
    for (const auto &pr : problems) {
        limit = limit || pr.find("LIMITE DO METODO") != std::string::npos;
    }
    check(!ok && limit && input.is_null(), "no sem chapa de apoio do lado: recusa como LIMITE DO METODO e nao gera", static_cast<double>(problems.size()), 1);
}

// Gerador do no inteiro (template "node"): referencia fisica independente. Viga IPE360 ao longo de x, altura ao longo de z, N = 12 kN,
// cortante Vy = 86 kN (na direcao da altura) e Mz = 124 kN.m (flexao forte). O vetor momento da flexao forte e perpendicular ao cortante
// e ao eixo da barra: aponta ao longo de y. Forca: so x (N) e z (Vy). O pilar HEB300 e a barra de apoio.
void nodeGenerator()
{
    namespace io = cbfem::json_io;
    io::Json source = io::Json::parse(R"({"origin":"structura","nodeId":36,"connections":[],
        "members":[{"memberId":11,"end":"J","section":"HEB300","material":"S355","family":"W Laminado","direction":[0,0,-1],"depthAxis":[1,0,0],
                    "lengthMm":3000,"geometry":{"d":300,"bf":300,"tf":19,"tw":11},"E":200000,"nu":0.3,"fy":355,"fu":490},
                   {"memberId":12,"end":"I","section":"IPE360","material":"S355","family":"W Laminado","direction":[1,0,0],"depthAxis":[0,0,1],
                    "lengthMm":6000,"geometry":{"d":360,"bf":170,"tf":12.7,"tw":8},"E":200000,"fy":355,"fu":490}],
        "loadCases":[{"combination":"C1","members":[{"memberId":11,"end":"J","N":0,"Vy":0,"Vz":0,"T":0,"My":0,"Mz":0},
                                                     {"memberId":12,"end":"I","N":12000,"Vy":86000,"Vz":0,"T":0,"My":0,"Mz":124000000}]}]})");
    source["options"] = io::Json::array({io::Json {{"connectionId", 0}, {"memberId", 12}, {"atEnd", false}, {"type", 0}, {"baseType", 0}, {"typeName", "Tala"}, {"group", "Cisalhamento"},
                                                  {"values", io::Json {{"plateT", 10.0}, {"rows", 3}, {"cols", 2}, {"pitch", 70.0}, {"pitchH", 50.0}, {"db", 20.0}}}, {"trimMm", 20.0}}});
    io::Json input;
    std::vector<std::string> problems;
    const bool ok = io::generateInput({{"template", "node"}, {"mode", "comparison"}, {"parameters", io::Json::object()}, {"source", source}}, input, problems);
    check(ok && problems.empty(), "no inteiro: gerado", static_cast<double>(problems.size()), 0);
    if (!ok) {
        return;
    }
    double f[3] {}, m[3] {};
    for (const auto &lc : input["loadCases"]) {
        for (const auto &load : lc["loads"]) {
            for (int k = 0; k < 3; ++k) {
                f[k] += load["force"][k].get<double>();
                m[k] += load["moment"][k].get<double>();
            }
        }
    }
    std::printf("[no] forca (%.1f, %.1f, %.1f) N; momento (%.1f, %.1f, %.1f) N.mm\n", f[0], f[1], f[2], m[0], m[1], m[2]);
    check(std::abs(std::abs(f[0]) - 12000.0) < 1.0 && std::abs(f[1]) < 1.0 && std::abs(std::abs(f[2]) - 86000.0) < 1.0, "no inteiro: N ao longo de x e Vy ao longo da altura (z)", std::abs(f[2]), 86000.0);
    check(std::abs(m[0]) < 1.0 && std::abs(m[2]) < 1.0 && std::abs(m[1]) > 1.0e6, "no inteiro: momento de flexao forte ao longo de y (perpendicular ao cortante e a barra); a magnitude na ponta e M_no - r x F, conferida no centro do no abaixo", std::abs(m[1]), 124.0e6);
    check(input["plates"].size() >= 6, "no inteiro: chapas do pilar, da viga e da tala", static_cast<double>(input["plates"].size()), 6);

    // Momento resultante no centro do no (referencia fisica): so a viga recebe carga (o pilar e o apoio fixo). Os esforcos do Structura estao
    // no centro do no; levados ao centro, momento + r x F de todas as cargas das pontas dos tocos deve valer exatamente (0, +-124 kN.m, 0).
    // O toco tem alguns centimetros ate meio metro: o braco r x F (Vy = 86 kN) nao pode ser somado em duplicidade nem ignorado.
    double sm[3] {};
    for (const auto &lc : input["loadCases"]) {
        for (const auto &load : lc["loads"]) {
            const double fx = load["force"][0], fy = load["force"][1], fz = load["force"][2];
            double px = 0.0, py = 0.0, pz = 0.0;
            if (load.contains("point")) {
                px = load["point"][0];
                py = load["point"][1];
                pz = load["point"][2];
            }
            sm[0] += static_cast<double>(load["moment"][0]) + (py * fz - pz * fy);
            sm[1] += static_cast<double>(load["moment"][1]) + (pz * fx - px * fz);
            sm[2] += static_cast<double>(load["moment"][2]) + (px * fy - py * fx);
        }
    }
    std::printf("[no] momento resultante no centro do no (%.1f, %.1f, %.1f) N.mm; manual (0, +-1.24e8, 0)\n", sm[0], sm[1], sm[2]);
    check(std::abs(sm[0]) < 1.24e5 && std::abs(sm[2]) < 1.24e5 && std::abs(std::abs(sm[1]) - 124.0e6) < 1.24e5, "no inteiro: momento resultante no centro do no = 124 kN.m ao longo de y (0,1 %)", std::abs(sm[1]), 124.0e6);
}

// Adendo 11, C2-c: geracao pelos modelos parametrizados
void generateTemplates()
{
    namespace io = cbfem::json_io;
    const auto described = io::describeTemplates()["templates"];
    check(described.size() == 7, "gerador: sete modelos descritos", static_cast<double>(described.size()), 7);
    for (const auto &t : described) {
        io::Json input;
        std::vector<std::string> problems;
        const bool ok = io::generateInput({{"template", t["id"]}, {"mode", "comparison"}, {"parameters", io::Json::object()}}, input, problems);
        check(!ok && !problems.empty() && input.is_null() && t["fields"].size() > 8, "gerador " + t["id"].get<std::string>() + ": sem dados, lista o que falta e nao gera");
    }
    // T-stub completo: os mesmos dados do livro usados nos casos de referencia
    const auto b = bookTStub(20.0);
    const io::Json parameters {{"flangeThickness", *b.flangeThickness}, {"webThickness", *b.webThickness}, {"flangeWidth", *b.flangeWidth}, {"length", *b.length}, {"boltSpacing", *b.boltSpacing},
                               {"weldThroat", *b.weldThroat}, {"webHeight", *b.webHeight}, {"holeDiameter", *b.holeDiameter}, {"fy", *b.fy}, {"fu", *b.fu}, {"E", *b.E}, {"nu", *b.nu},
                               {"boltDiameter", *b.boltDiameter}, {"boltEffectiveArea", *b.boltEffectiveArea}, {"boltUltimate", *b.boltUltimate}, {"boltGripLength", *b.boltGripLength},
                               {"boltC1", *b.boltC1}, {"boltC2", *b.boltC2}, {"weldStrength", *b.weldStrength}, {"strainLimit", *b.strainLimit}, {"gammaPlate", *b.gammaPlate},
                               {"gammaConnector", *b.gammaConnector}, {"gammaWeld", *b.gammaWeld}, {"betaWeld", *b.betaWeld}, {"tension", *b.tension}};
    io::Json input;
    std::vector<std::string> problems;
    const bool ok = io::generateInput({{"template", "tstub"}, {"mode", "comparison"}, {"parameters", parameters}}, input, problems);
    check(ok && problems.empty(), "gerador T-stub completo: gera (" + (problems.empty() ? std::string() : problems.front()) + ")");
    if (ok) {
        io::Input read;
        std::string error;
        check(io::fromJson(input, read, error) && cbfem::validateJointModel(read.model).empty(), "gerador T-stub: a entrada gerada e aceita pelo contrato (" + error + ")");
    }
    io::Json wrong = parameters;
    wrong["naoExiste"] = 1.0;
    problems.clear();
    check(!io::generateInput({{"template", "tstub"}, {"mode", "comparison"}, {"parameters", wrong}}, input, problems) && !problems.empty() && problems.front().find("naoExiste") != std::string::npos,
          "gerador: parametro desconhecido e recusado pelo nome");
    problems.clear();
    check(!io::generateInput({{"template", "xyz"}, {"parameters", io::Json::object()}}, input, problems) && !problems.empty(), "gerador: modelo desconhecido");
    problems.clear();
    check(!io::generateInput(io::Json::array(), input, problems) && !problems.empty(), "gerador: pedido que nao e objeto");

    // contorno ortogonal (Adendo 11, C3): o campo vai e volta no arquivo
    const io::Json outline = io::Json::parse(R"({"schema":"structura.cbfem.input","version":3,"units":{"length":"mm","force":"N","stress":"MPa"},
        "materials":[{"id":"a","fy":235,"fu":360,"E":210000,"nu":0.3}],
        "plates":[{"id":"p","material":"a","width":60,"height":60,"thickness":8,"outline":[[0,0],[60,0],[60,30],[30,30],[30,60],[0,60]]}]})");
    io::Input parsed;
    std::string error;
    const bool read = io::fromJson(outline, parsed, error);
    check(read && parsed.model.plates[0].outline.size() == 6, "contorno: lido do arquivo (" + error + ")");
    check(read && io::toJson(parsed)["plates"][0].contains("outline") && io::toJson(parsed)["plates"][0]["outline"] == outline["plates"][0]["outline"], "contorno: gravado sem perda");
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

// Adendo 10, 1.4: tempo limite e maximo de passos pedidos pela interface; motivo claro, sem travar
void runLimits()
{
    const auto exec = [](const char *name, const Json &in) {
        const fs::path job = jobFolder(name, in.dump());
        const Run r = run(job);
        return std::make_pair(r, readResult(job));
    };
    Json timed = input(50, 512);
    timed["limits"]["timeSeconds"] = 1e-9;
    auto [t, tr] = exec("limite-tempo", timed);
    check(t.exit == 0 && tr["status"] == "failed" && tr["failureCode"] == "timeout" && !tr.contains("utilization"), "tempo limite: falha com failureCode timeout, sem aproveitamento (" + tr.value("failure", "") + ")");
    Json steps = input(50, 512);
    steps["limits"]["maxSteps"] = 1;
    auto [s, sr] = exec("limite-passos", steps);
    check(s.exit == 0 && sr["status"] == "failed" && sr["failureCode"] == "maxSteps" && !sr.contains("utilization"), "maximo de passos: falha com failureCode maxSteps, sem aproveitamento (" + sr.value("failure", "") + ")");
    Json generous = input(50, 512);
    generous["limits"]["timeSeconds"] = 3600;
    generous["limits"]["maxSteps"] = 100000;
    auto [g, gr] = exec("limite-folgado", generous);
    check(g.exit == 0 && gr["status"] == "ok" && !gr.contains("failureCode"), "limites folgados: resultado normal, sem failureCode");
    for (const char *bad : {"timeSeconds", "maxSteps"}) {
        Json invalid = input(50, 512);
        invalid["limits"][bad] = 0;
        const fs::path job = jobFolder(bad[0] == 't' ? "limite-invalido-tempo" : "limite-invalido-passos", invalid.dump());
        const Run r = run(job);
        check(r.exit == 2 && !fs::exists(job / "result.json"), std::string("limits.") + bad + " = 0: entrada invalida, codigo 2", r.exit, 2);
    }
}

void variants()
{
    cbfem::json_io::Input in;
    std::vector<cbfem::Issue> issues;
    in.model = cbfem::templates::buildTStub(bookTStub(50), issues);
    check(in.model.criterion.strainMeasure == cbfem::kDefaultStrainMeasure && cbfem::kDefaultStrainMeasure == cbfem::StrainMeasureKind::NonlocalMean, "padrao do template: medida (b), media nao local (Adendo 8, 2.2)");
    in.model.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;   // arquivo da versao 1: a medida (a) explicita
    in.model.typology = "custom";   // o arquivo da versao 1 nao tem tipologia
    in.model.generatorSignature.clear();
    in.memoryMB = 512;
    const Json defaults = cbfem::json_io::toJson(in);
    check(defaults["version"] == 1 && !defaults.contains("numerics") && !defaults["plates"][0].contains("elementSize"), "padrao: versao 1 e nenhum campo novo na entrada");
    const std::string defaultIdentity = cbfem::json_io::identityText(in);

    cbfem::json_io::Input v = in;
    v.model.numerics.thickness = cbfem::ThicknessIntegration::Simpson5;
    v.model.criterion.strainMeasure = cbfem::StrainMeasureKind::ElementMean;
    v.model.plates[0].elementSize = 6.0;
    const Json json = cbfem::json_io::toJson(v);
    check(json["version"] == 2 && json["numerics"]["thicknessRule"] == "simpson5" && json["criterion"]["strainMeasure"] == "equivalentPlasticElementMean"
              && json["plates"][0]["elementSize"] == 6.0, "variantes: versao 2 com regra, medida e malha da chapa");
    cbfem::json_io::Input back;
    std::string error;
    check(cbfem::json_io::fromJson(json, back, error) && cbfem::json_io::toJson(back) == json, "variantes: ida e volta sem perda (" + error + ")");
    check(cbfem::json_io::identityText(v) != defaultIdentity, "variantes: a identidade (hash) muda com a variante");

    Json badRule = json;
    badRule["numerics"]["thicknessRule"] = "foo";
    check(!cbfem::json_io::fromJson(badRule, back, error) && error.find("numerics.thicknessRule") != std::string::npos, "regra de espessura desconhecida: recusada com o caminho");
    Json oldWithNew = json;
    oldWithNew["version"] = 1;
    check(!cbfem::json_io::fromJson(oldWithNew, back, error), "versao 1 com campos da versao 2: recusada");
    Json badMeasure = json;
    badMeasure["criterion"]["strainMeasure"] = "foo";
    check(!cbfem::json_io::fromJson(badMeasure, back, error) && error.find("criterion.strainMeasure") != std::string::npos, "medida desconhecida: recusada com o caminho");
    Json defaultsParsed = defaults;
    check(cbfem::json_io::fromJson(defaultsParsed, back, error) && !back.model.numerics.thickness && !back.model.plates[0].elementSize, "versao 1 continua aceita e sem variante");

    // mola de rotacao das soldas (Adendo 8, 1.3): padrao nao aparece na entrada; falso e versao 2, ida e volta, recusa na versao 1
    check(!defaults.contains("numerics"), "weldRotationSpring padrao: nao aparece na entrada (bit a bit)");
    cbfem::json_io::Input noSpring = in;
    noSpring.model.numerics.weldRotationSpring = false;
    const Json springJson = cbfem::json_io::toJson(noSpring);
    check(springJson["version"] == 2 && springJson["numerics"]["weldRotationSpring"] == false, "weldRotationSpring falso: versao 2 com o campo");
    check(cbfem::json_io::fromJson(springJson, back, error) && !back.model.numerics.weldRotationSpring && cbfem::json_io::toJson(back) == springJson, "weldRotationSpring: ida e volta (" + error + ")");
    Json springOld = springJson;
    springOld["version"] = 1;
    check(!cbfem::json_io::fromJson(springOld, back, error), "weldRotationSpring na versao 1: recusado");
    Json springBad = springJson;
    springBad["numerics"]["weldRotationSpring"] = "nao";
    check(!cbfem::json_io::fromJson(springBad, back, error) && error.find("numerics.weldRotationSpring") != std::string::npos, "weldRotationSpring nao booleano: recusado com o caminho");
    check(cbfem::json_io::identityText(noSpring) != defaultIdentity, "weldRotationSpring falso: a identidade muda");

    // opcoes do chumbador (Adendo 15, P2): versao 2, ida e volta, muda a identidade
    cbfem::json_io::Input anchors = in;
    anchors.model.numerics.anchorGrossArea = true;
    anchors.model.numerics.anchorEn1992Yield = 640.0;
    anchors.model.numerics.anchorCutThreadFactor = 1.0;
    const Json anchorsJson = cbfem::json_io::toJson(anchors);
    check(anchorsJson["version"] == 2 && anchorsJson.contains("numerics") && anchorsJson["numerics"].value("anchorGrossArea", false), "opcoes do chumbador: versao 2 com os campos");
    check(cbfem::json_io::fromJson(anchorsJson, back, error) && back.model.numerics.anchorGrossArea && back.model.numerics.anchorEn1992Yield.value_or(0.0) == 640.0
              && back.model.numerics.anchorCutThreadFactor.value_or(0.0) == 1.0 && cbfem::json_io::toJson(back) == anchorsJson, "opcoes do chumbador: ida e volta (" + error + ")");
    check(cbfem::json_io::identityText(anchors) != defaultIdentity, "opcoes do chumbador: a identidade muda");

    // tipologia, origem e assinatura (Adendo 10, 1.2): entrada versao 3, ida e volta, recusa nas versoes 1 e 2
    {
        cbfem::json_io::Input typed = in;
        std::vector<cbfem::Issue> typedIssues;
        typed.model = cbfem::templates::buildTStub(bookTStub(50), typedIssues);   // como entregue pelo gerador (versao 3)
        typed.model.origin = "node";
        typed.model.originIds = {"no-12", "barra-7"};
        const Json tj = cbfem::json_io::toJson(typed);
        check(tj["version"] == 3 && tj["typology"] == "tstub" && tj["origin"]["kind"] == "node" && tj["origin"]["ids"][1] == "barra-7" && tj.contains("generatorSignature"),
              "modelo de gerador: versao 3 com tipologia, origem e assinatura");
        cbfem::json_io::Input again;
        std::string err;
        check(cbfem::json_io::fromJson(tj, again, err) && again.model.typology == "tstub" && again.model.origin == "node" && again.model.originIds.size() == 2
                  && again.model.generatorSignature == typed.model.generatorSignature && cbfem::json_io::toJson(again) == tj, "tipologia e origem: ida e volta (" + err + ")");
        check(cbfem::assessReference(again.model).fromGenerator, "a assinatura confere depois da ida e volta pelo JSON");
        Json old2 = tj;
        old2["version"] = 2;
        check(!cbfem::json_io::fromJson(old2, again, err), "tipologia na versao 2: recusada");
        Json badOrigin = tj;
        badOrigin["origin"]["kind"] = "outro";
        check(!cbfem::json_io::fromJson(badOrigin, again, err) && err.find("origin.kind") != std::string::npos, "origem desconhecida: recusada com o caminho");
        Json edited = tj;
        edited["plates"][0]["thickness"] = edited["plates"][0]["thickness"].get<double>() + 1.0;
        check(cbfem::json_io::fromJson(edited, again, err) && !cbfem::assessReference(again.model).fromGenerator, "espessura editada no arquivo: a assinatura deixa de conferir (indicativo)");
        const cbfem::JointResult res = cbfem::analyzeJoint(typed.model);
        const Json rj = cbfem::json_io::resultToJson(res, "hash", Json(), std::nullopt);
        check(rj["version"] == 3 && rj["reference"]["status"].is_string() && rj["reference"].contains("caseId") && rj["reference"].contains("inDomain") && rj["reference"].contains("distanceToDomain")
                  && rj["reference"].contains("verdict") && rj["reference"]["text"].is_string(), "resultado v3: bloco reference completo");
    }

    // classificacao pela rigidez (Adendo 7, 2.4): entrada versao 2, ida e volta, recusa na versao 1 e norma desconhecida
    cbfem::json_io::Input cls = in;
    cbfem::ClassificationInput ci;
    ci.norm = cbfem::StiffnessNorm::En1993;
    ci.beamStiffness = 1.0e9;
    ci.braced = true;
    ci.eta = 2.0;
    cls.classification = ci;
    const Json clsJson = cbfem::json_io::toJson(cls);
    check(clsJson["version"] == 2 && clsJson["classification"]["norm"] == "en1993" && clsJson["classification"]["eta"] == 2.0, "classificacao: versao 2 com a norma e o eta");
    check(cbfem::json_io::fromJson(clsJson, back, error) && back.classification && back.classification->braced && cbfem::json_io::toJson(back) == clsJson, "classificacao: ida e volta sem perda (" + error + ")");
    Json clsOld = clsJson;
    clsOld["version"] = 1;
    check(!cbfem::json_io::fromJson(clsOld, back, error), "classificacao na versao 1: recusada");
    Json clsBad = clsJson;
    clsBad["classification"]["norm"] = "foo";
    check(!cbfem::json_io::fromJson(clsBad, back, error) && error.find("classification.norm") != std::string::npos, "norma desconhecida: recusada com o caminho");
    check(cbfem::json_io::identityText(cls) != defaultIdentity, "classificacao: a identidade (hash) muda");

    // parafuso entre duas chapas (Adendo 7, 2.1): campos de cisalhamento, versao 2, ida e volta, recusa na versao 1
    cbfem::json_io::Input two = in;
    two.model.boltGroups[0].otherPlate = "alma";
    two.model.boltGroups[0].shearArea = 157.0;
    two.model.boltGroups[0].shearFactor = 0.6;
    two.model.boltGroups[0].shearStiffness = 2.0e5;
    const Json twoJson = cbfem::json_io::toJson(two);
    check(twoJson["version"] == 2 && twoJson["boltGroups"][0]["shearArea"] == 157.0 && twoJson["boltGroups"][0]["otherPlate"] == "alma", "parafuso entre chapas: versao 2 com os campos de cisalhamento");
    check(cbfem::json_io::fromJson(twoJson, back, error) && cbfem::json_io::toJson(back) == twoJson, "parafuso entre chapas: ida e volta sem perda (" + error + ")");
    Json twoOld = twoJson;
    twoOld["version"] = 1;
    check(!cbfem::json_io::fromJson(twoOld, back, error), "parafuso entre chapas na versao 1: recusado");

    // de ponta a ponta: o resultado diz qual variante foi usada
    fs::path job = jobFolder("variante-padrao", defaults.dump());
    Run r = run(job);
    Json out = readResult(job);
    check(r.exit == 0 && out["version"] == 3 && out["variant"]["thicknessRule"] == "simpson5" && out["variant"]["strainMeasure"] == "equivalentPlasticPointPeak"
              && out["variant"]["strainLimit"] == 0.05, "resultado do padrao: variante simpson5 / pico por ponto / 5 %");
    job = jobFolder("variante-escolhida", json.dump());
    r = run(job);
    out = readResult(job);
    check(r.exit == 0 && out["variant"]["thicknessRule"] == "simpson5" && out["variant"]["strainMeasure"] == "equivalentPlasticElementMean"
              && out["variant"]["elementSizes"][0]["size"] == 6.0, "resultado da variante: regra, medida e malha da chapa");
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::printf("uso: cbfem_host_tests <cbfem_host.exe> [grupo]\n");
        return 2;
    }
    if (argc >= 4 && std::string(argv[1]) == "--dump-input") {   // auxiliar: grava o input.json do T-stub do livro (para o visualizador e o IDEA)
        std::ofstream(fs::u8path(argv[2]), std::ios::binary) << input(std::atof(argv[3]), 4096).dump();
        return 0;
    }
    host = fs::path(argv[1]).wstring();   // argv de main() vem em ANSI
    return runGroups({{"concluido", completed}, {"invalido", invalidInput}, {"falta", missingData}, {"memoria", memoryLimit}, {"cancelar", cancel}, {"variantes", variants}, {"limites", runLimits}, {"contrato", contract}, {"no-inteiro", nodeGenerator}, {"no-duas-chegadas", nodeTwoArrivals}, {"no-recusa", nodeRefusesNoSupport}, {"contrato-ampliado", extendedContract}, {"casos", loadCasesHost}, {"licenca", entitlementTests}, {"gerador", generateTemplates}},
                     argc - 1, argv + 1);
}
