// Memorial (Adendo 10, 2.4): conteudo obrigatorio, lista de materiais conferida a mao, escape de texto e campo ausente como "⊘".
#include "memorial.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

using Json = nlohmann::json;

namespace {

int failures = 0;

void check(bool ok, const std::string &what)
{
    if (!ok) {
        ++failures;
        std::printf("FALHA: %s\n", what.c_str());
    }
}

bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

/// Arquivo de referencia (Adendo 11, B5): a saida inteira, byte a byte (sem o '\r' do checkout). Valores SINTETICOS.
/// MEMORIAL_GOLDEN_WRITE=1 regrava os arquivos: so depois de conferir a diferenca.
void golden(const std::string &name, const std::string &text)
{
    const std::string path = std::string(GOLDEN_DIR) + "/" + name;
    if (std::getenv("MEMORIAL_GOLDEN_WRITE")) {
        std::ofstream(path, std::ios::binary) << text;
    }
    std::ifstream in(path, std::ios::binary);
    std::stringstream stored;
    stored << in.rdbuf();
    std::string expected = stored.str();
    expected.erase(std::remove(expected.begin(), expected.end(), '\r'), expected.end());
    std::size_t at = 0;
    while (at < expected.size() && at < text.size() && expected[at] == text[at]) {
        ++at;
    }
    check(in && expected == text, "referencia " + name + " difere a partir do byte " + std::to_string(at) + ": \"" + text.substr(at, 60) + "\"");
}

} // namespace

int main()
{
    // chapa 200 x 100 x 10 com um furo de 20: V = (20000 - 314,159) x 10 = 196858 mm3 -> 1,545 kg
    const Json input = Json::parse(R"({
      "materials":[{"id":"aco<x>","fy":250,"fu":400,"E":200000,"nu":0.3}],
      "plates":[{"id":"mesa|1","material":"aco<x>","width":200,"height":100,"thickness":10,"holes":[{"u":50,"v":50,"diameter":20}]}],
      "boltGroups":[{"id":"g1","plate":"mesa|1","positions":[[50,50],[150,50]],"diameter":16,"gripLength":30,"fub":800}],
      "welds":[{"id":"s1","base":"mesa|1","attached":"alma","throat":5,"weldStrength":485}],
      "loadCases":[{"id":"ELU","loads":[{"id":"f","plate":"alma","edge":"v1","force":[0,0,1000],"moment":[0,0,0]}]}],
      "mesh":{"elementSize":10,"holeDivisions":16,"radialDivisions":3}
    })");
    const Json result = Json::parse(R"({
      "schema":"structura.cbfem.result","version":3,"status":"ok","indicative":true,"utilization":0.576,"loadFactorAtLimit":1.735,
      "governing":{"component":"plate:mesa|1"},"governingCase":"ELU","engine":{"core":"0.2","inputHash":"abc123"},
      "variant":{"strainMeasure":"equivalentPlasticNonlocalMean","strainLimit":0.05,"thicknessRule":"lobatto5"},
      "performance":{"elements":703,"dofs":4770},
      "assumptions":["<script>alert(1)</script>"],"warnings":[],
      "reference":{"status":"attention","caseId":"tstub-tf10-m4","differencePercent":5.0839},
      "cases":[{"id":"ELU","utilization":0.576,"loadFactorAtLimit":1.735,"governing":{"component":"plate:mesa|1"},
                "bolts":[{"group":"g1","position":0,"force":46900,"ratio":0.71}],
                "rigidity":{"mjRd":100000000,"sjIni":100000000000,"phiCd":0.002,"points":[{"moment":0,"rotation":0},{"moment":100000000,"rotation":0.002}]}}],
      "welds":[{"id":"s1","maxEquivalentPlasticStrain":0.01}]
    })");
    const cbfem::report::Memorial m = cbfem::report::buildMemorial(input, result);
    for (const std::string *text : {&m.markdown, &m.html}) {
        const std::string tag = text == &m.html ? "html: " : "md: ";
        for (const char *part : {"Memorial", "Entradas", "Malha", "703", "4770", "equivalentPlasticNonlocalMean", "0.2", "abc123",
                                 "ATENÇÃO (caso tstub-tf10-m4, diferença +5,1 %)", "57,6 %", "46,9", "71,0 %", "20,0 %", "Momento", "100,00", "2,000",
                                 "Lista de materiais", "1,545", "⊘", "Premissas", "lobatto5", "5,0 %"}) {
            check(has(*text, part), tag + "falta \"" + part + "\"");
        }
    }
    check(has(m.html, "<!doctype html>") && has(m.html, "<svg") && has(m.html, "<table>"), "html com tabela e grafico");
    check(!has(m.html, "<script>") && has(m.html, "&lt;script&gt;"), "texto do arquivo escapado no html");
    check(!has(m.html, "aco<x>") && has(m.html, "aco&lt;x&gt;"), "id de material escapado");
    check(!has(m.markdown, "<script>"), "texto escapado no markdown");
    check(has(m.markdown, "mesa\\|1"), "barra vertical escapada na tabela markdown");

    // falha e campos ausentes: nada de zero inventado
    const cbfem::report::Memorial failed = cbfem::report::buildMemorial(Json::object(),
        Json::parse(R"({"schema":"structura.cbfem.result","status":"failed","failure":"caso t: x","failureCode":"timeout"})"));
    check(has(failed.markdown, "tempo esgotado") && has(failed.markdown, "⊘"), "resultado com falha diz o motivo");
    check(!has(failed.markdown, "0,0 %") && !has(failed.markdown, "0,000 kg"), "ausente nao vira zero");
    check(has(failed.markdown, "INDICATIVO"), "sem selo e INDICATIVO");

    golden("memorial_attention.md", m.markdown);
    golden("memorial_attention.html", m.html);
    golden("memorial_failed.md", failed.markdown);
    Json validated = result;
    validated["indicative"] = false;
    validated["reference"] = {{"status", "validated"}, {"caseId", "tstub-tf20-m4"}, {"differencePercent", -2.4}};
    golden("memorial_validated.md", cbfem::report::buildMemorial(input, validated).markdown);
    Json outside = result;
    outside["reference"] = {{"status", "indicative"}, {"reason", "fora do dominio de validacao (plate0.thickness)"}};
    golden("memorial_indicative.md", cbfem::report::buildMemorial(input, outside).markdown);
    Json rich = input;
    rich["plates"][0]["cutouts"] = Json::parse(R"([{"u0":10,"v0":10,"u1":30,"v1":40}])");
    Json negative = result;
    negative["reference"]["differencePercent"] = -5.5;
    negative["warnings"] = Json::array({"aviso sintetico"});
    negative["unverifiable"] = Json::parse(R"([{"path":"weld","message":"sintetico"}])");
    golden("memorial_rich.md", cbfem::report::buildMemorial(rich, negative).markdown);

    std::printf("\n%d falha(s)\n", failures);
    return failures ? 1 : 0;
}
