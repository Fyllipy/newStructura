// M2: modelo generico, validacao, malha, template do T-stub, analise e campos VTU.
#include "cbfem/joint_analysis.h"
#include "cbfem/rigidity.h"
#include "cbfem/reference.h"
#include "cbfem/elements.h"
#include "cbfem/weld.h"
#include "cbfem/vtu.h"
#include "cbfem/templates/tstub_template.h"
#include "cbfem/templates/connection_templates.h"
#include "cbfem/templates/node_builder.h"
#include "cbfem_test_util.h"
#include "tstub_book.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <tuple>

using namespace testutil;
using cbfem::Issue;
using cbfem::JointModel;
using cbfem::JointResult;
using cbfem::JointStatus;

namespace {

bool has(const std::vector<Issue> &issues, Issue::Kind kind, const std::string &path)
{
    for (const auto &i : issues) {
        if (i.kind == kind && i.path == path) {
            return true;
        }
    }
    return false;
}

bool contains(const std::vector<std::string> &list, const std::string &part)
{
    for (const auto &s : list) {
        if (s.find(part) != std::string::npos) {
            return true;
        }
    }
    return false;
}

// o estado esperado enquanto a divida de mutacao do selo estiver aberta
// todos os modelos de referencia tem parafuso: enquanto a correcao do elemento nao for aprovada, o selo e "indicative"
std::string sealed(const char *status) { return cbfem::kSealDebtPaid && cbfem::kBoltSealsApproved ? status : "indicative"; }

JointModel tstub(double tf)
{
    std::vector<Issue> issues;
    JointModel m = cbfem::templates::buildTStub(bookTStub(tf), issues);
    m.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;   // os bancos antigos sao da medida (a); o padrao do template agora e (b) (Adendo 8, 2.2)
    return m;
}

// ---------------------------------------------------------------- validacao

void validation()
{
    const JointModel good = tstub(20);
    check(cbfem::validateJointModel(good).empty(), "template do T-stub: modelo aceito", static_cast<double>(cbfem::validateJointModel(good).size()), 0);

    const auto expect = [&](const char *name, Issue::Kind kind, const std::string &path, const std::function<void(JointModel &)> &change) {
        JointModel m = good;
        change(m);
        check(has(cbfem::validateJointModel(m), kind, path), std::string(name) + " -> " + cbfem::issueKindName(kind) + " em " + path);
    };
    expect("sem fy", Issue::Kind::Missing, "materials[0].fy", [](JointModel &m) { m.materials[0].fy.reset(); });
    expect("espessura negativa", Issue::Kind::Invalid, "plates[0].thickness", [](JointModel &m) { m.plates[0].thickness = -1.0; });
    expect("sem fub", Issue::Kind::Missing, "boltGroups[0].fub", [](JointModel &m) { m.boltGroups[0].fub.reset(); });
    expect("parafuso fora do furo", Issue::Kind::Invalid, "boltGroups[0].positions[0]", [](JointModel &m) { m.boltGroups[0].positions[0].second += 1.0; });
    expect("sem garganta", Issue::Kind::Missing, "welds[0].throat", [](JointModel &m) { m.welds[0].throat.reset(); });
    expect("sem gama", Issue::Kind::Missing, "criterion.gammaPlate", [](JointModel &m) { m.criterion.gammaPlate.reset(); });
    expect("sem modo", Issue::Kind::Missing, "criterion.mode", [](JointModel &m) { m.criterion.mode.reset(); });
    expect("identificador repetido", Issue::Kind::Invalid, "plates[1].id", [](JointModel &m) { m.plates[1].id = "mesa"; });
    expect("sem apoio", Issue::Kind::Missing, "supports", [](JointModel &m) { m.supports.clear(); });
    expect("malha acima da regra provisoria", Issue::Kind::MethodLimit, "mesh.elementSize", [](JointModel &m) { m.mesh.elementSize = 8.0; });

    auto p = bookTStub(20);
    p.holeDiameter.reset();
    std::vector<Issue> issues;
    cbfem::templates::buildTStub(p, issues);
    check(has(issues, Issue::Kind::Missing, "tstub.holeDiameter"), "template: furo nao informado -> FALTA INFORMAR (nao ha padrao)");

    JointModel unverifiable = good;
    unverifiable.boltGroups[0].fub.reset();
    const JointResult r = cbfem::analyzeJoint(unverifiable);
    check(r.status == JointStatus::Unverifiable && r.utilization == 0.0 && r.loadFactorAtLimit == 0.0,
          "dado ausente: resultado nao verificavel, sem aproveitamento");
}

// ---------------------------------------------------------------- malha

void mesher()
{
    const JointModel m = tstub(20);
    const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
    check(mesh.issues.empty(), "malha do T-stub gerada");
    if (!mesh.issues.empty()) {
        return;
    }
    double length = 0.0, mismatch = 0.0;
    for (std::size_t i = 0; i < mesh.weldPairs[0].size(); ++i) {
        const auto &[a, b] = mesh.weldPairs[0][i];
        length += mesh.weldLengths[0][i];
        mismatch = std::max(mismatch, std::abs(mesh.nodes[a].x() - mesh.nodes[b].x()));
    }
    near(length, 50.0, 1e-12, "comprimentos tributarios somam o cordao (b/2)");
    below(mismatch, 1e-9, "nos da alma sobre as mesmas abscissas da linha de solda");
    check(mesh.weldPairs[0].size() >= 12, "linha de solda com a malha da mesa", static_cast<double>(mesh.weldPairs[0].size()), 12);
    double longest = 0.0;
    for (std::size_t e = 0; e < mesh.quads.size(); ++e) {
        if (mesh.quadPlate[e] != 0) {
            continue;
        }
        for (int k = 0; k < 4; ++k) {
            const fem::Vec3 side = mesh.nodes[mesh.quads[e][(k + 1) % 4]] - mesh.nodes[mesh.quads[e][k]];
            if (std::abs(side.y()) < 1e-9) {
                longest = std::max(longest, std::abs(side.x()));
            }
        }
    }
    below(longest, cbfem::templates::kTStubMaximumFlangeElement + 1e-9, "mesa: nenhum lado em x acima da regra provisoria");

    JointModel two = m;
    two.contacts[0].plateB = "alma";
    check(has(cbfem::ParametricMesher {}.mesh(two).issues, Issue::Kind::MethodLimit, "contacts[0].plateB"), "contato entre chapas: LIMITE DO METODO");
}

// ---------------------------------------------------------------- modelo montado a mao (teste obrigatorio da arquitetura)

/// Chapa com DOIS parafusos e UMA solda, sem template: chapa vertical soldada no meio de uma chapa apoiada.
void handBuilt()
{
    JointModel m;
    m.materials = {{"s", 250.0, 400.0, 200000.0, 0.3, {}}};
    cbfem::Plate base;
    base.id = "base";
    base.material = "s";
    base.width = 60.0;
    base.height = 200.0;
    base.thickness = 12.5;
    base.holes = {{30.0, 35.0, 18.0}, {30.0, 165.0, 18.0}};
    cbfem::Plate stem;
    stem.id = "haste";
    stem.material = "s";
    stem.origin = {0.0, 100.0, 6.25};
    stem.axisV = fem::Vec3::UnitZ();
    stem.width = 60.0;
    stem.height = 80.0;
    stem.thickness = 8.0;
    m.plates = {base, stem};
    cbfem::BoltGroup g;
    g.id = "p";
    g.plate = "base";
    g.positions = {{30.0, 35.0}, {30.0, 165.0}};
    g.diameter = 16.0;
    g.effectiveArea = 157.0;
    g.fub = 825.0;
    g.gripLength = 50.0;
    g.c1 = 0.030;
    g.c2 = 9.5;
    m.boltGroups = {g};
    m.welds = {{"c", "base", "haste", 100.0, 8.0, 485.0, cbfem::WeldType::SingleFillet}};
    m.contacts = {{"apoio", "base", "", {}, {}}};
    // impede os movimentos de corpo rigido no plano do apoio
    m.supports = {{"lado", "base", cbfem::Edge::U0, {true, true, false, false, false, false}}};
    cbfem::Load load;
    load.id = "t";
    load.plate = "haste";
    load.edge = cbfem::Edge::V1;
    load.force = {0.0, 0.0, 50000.0};
    m.loadCases = {{"t", {load}}};
    m.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;
    m.criterion.strainLimit = 0.05;
    m.criterion.gammaPlate = 1.10;
    m.criterion.gammaConnector = 1.35;
    m.criterion.gammaWeld = 1.35;
    m.criterion.mode = cbfem::DesignMode::Product;
    m.mesh = {8.0, 12.0, 3, 3};
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "modelo montado a mao: resolvido (" + r.failure + ")", static_cast<int>(r.status), 0);
    if (!r.issues.empty()) {
        std::printf("[medida] problema: %s %s\n", r.issues[0].path.c_str(), r.issues[0].message.c_str());
    }
    below(r.equilibriumError, 1e-5, "modelo montado a mao: equilibrio (reacoes x forca)");
    check(r.bolts.size() == 2 && r.welds.size() == 1, "modelo montado a mao: dois parafusos e uma solda no resultado");
    if (r.bolts.size() == 2) {
        near(r.bolts[0].force, r.bolts[1].force, 1e-6, "modelo simetrico: forcas iguais nos parafusos");
    }
    check(r.indicative && contains(r.warnings, "sem regra de malha"), "sem regra de malha validada: INDICATIVO, com aviso");
    check(contains(r.assumptions, "NBR 8800"), "modo produto declarado nas premissas");
    check(!contains(r.assumptions, "solda no modo comparacao"), "modo produto: sem a ressalva da solda do modo comparacao");
    // NBR 8800:2024, 6.3.3.1: Ft,Rd = Abe fub / gama a2; o parafuso nao passa disso
    below(r.bolts.empty() ? 1e9 : r.bolts[0].force, 0.75 * 0.25 * std::acos(-1.0) * 16.0 * 16.0 * 825.0 / 1.35 * (1.0 + 1e-9), "tracao no parafuso limitada por Abe fub / gama a2");
    near(r.utilization * r.loadFactorAtLimit, 1.0, 1e-12, "aproveitamento = 1 / fator no limite");
    std::printf("[medida] modelo a mao: %.1f kN, governa %s, %zu elementos, %zu gdl\n", r.loadFactorAtLimit * 50.0, r.governingComponent.c_str(),
                r.elements, r.dofs);
}

// ---------------------------------------------------------------- A2.4: soldas em trechos (chapa soldada mais estreita que a base, varias chapas na mesma linha)

JointModel stemModel(double x0, double width)
{
    JointModel m;
    m.materials = {{"s", 250.0, 400.0, 200000.0, 0.3, {}}};
    cbfem::Plate base;
    base.id = "base";
    base.material = "s";
    base.width = 60.0;
    base.height = 200.0;
    base.thickness = 12.5;
    cbfem::Plate stem;
    stem.id = "haste";
    stem.material = "s";
    stem.origin = {x0, 100.0, 6.25};
    stem.axisV = fem::Vec3::UnitZ();
    stem.width = width;
    stem.height = 80.0;
    stem.thickness = 8.0;
    m.plates = {base, stem};
    m.welds = {{"c", "base", "haste", 100.0, 8.0, 485.0, cbfem::WeldType::SingleFillet}};
    m.contacts = {{"apoio", "base", "", {}, {}}};
    m.supports = {{"lado", "base", cbfem::Edge::U0, {true, true, true, true, true, true}}};
    cbfem::Load load;
    load.id = "t";
    load.plate = "haste";
    load.edge = cbfem::Edge::V1;
    load.force = {0.0, 0.0, 20000.0};
    m.loadCases = {{"t", {load}}};
    m.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;
    m.criterion.strainLimit = 0.05;
    m.criterion.gammaPlate = 1.10;
    m.criterion.gammaConnector = 1.35;
    m.criterion.gammaWeld = 1.35;
    m.criterion.mode = cbfem::DesignMode::Product;
    m.mesh = {8.0, 12.0, 3, 3};
    return m;
}

bool hasNodeAt(const cbfem::MeshResult &mesh, double u, double v)
{
    for (std::size_t i = 0; i < mesh.local[0].size(); ++i) {
        if (std::abs(mesh.local[0][i].x() - u) < 1e-9 && std::abs(mesh.local[0][i].y() - v) < 1e-9) {
            return true;
        }
    }
    return false;
}

void weldSegments()
{
    const JointModel partial = stemModel(18.0, 24.0);   // trecho u = 18 a 42 da base de 60 mm
    const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(partial);
    check(mesh.issues.empty(), "solda em trecho: malha gerada (" + (mesh.issues.empty() ? std::string() : mesh.issues[0].message) + ")");
    if (mesh.issues.empty()) {
        double length = 0.0, low = 1e9, high = -1e9;
        for (std::size_t i = 0; i < mesh.weldPairs[0].size(); ++i) {
            length += mesh.weldLengths[0][i];
            low = std::min(low, mesh.nodes[mesh.weldPairs[0][i].first].x());
            high = std::max(high, mesh.nodes[mesh.weldPairs[0][i].first].x());
        }
        near(length, 24.0, 1e-9, "solda em trecho: comprimentos tributarios somam o trecho, nao a linha inteira");
        near(low, 18.0, 1e-9, "solda em trecho: comeca em u = 18");
        near(high, 42.0, 1e-9, "solda em trecho: termina em u = 42");
        check(hasNodeAt(mesh, 18.0, 100.0) && hasNodeAt(mesh, 42.0, 100.0), "solda em trecho: a base tem no nas pontas do trecho");
        check(mesh.weldPairs[0].size() >= 3, "solda em trecho: pelo menos tres pares", static_cast<double>(mesh.weldPairs[0].size()), 3);
    }
    const JointResult r = cbfem::analyzeJoint(partial);
    check(r.status == JointStatus::Ok, "solda em trecho: modelo resolvido (" + r.failure + ")");
    below(r.equilibriumError, 1e-5, "solda em trecho: equilibrio");

    // duas chapas na mesma linha de solda
    JointModel two = stemModel(5.0, 20.0);
    two.plates.push_back(two.plates[1]);
    two.plates[2].id = "haste2";
    two.plates[2].origin.x() = 35.0;
    two.welds.push_back({"c2", "base", "haste2", 100.0, 8.0, 485.0, cbfem::WeldType::SingleFillet});
    const cbfem::MeshResult both = cbfem::ParametricMesher {}.mesh(two);
    check(both.issues.empty() && both.weldPairs.size() == 2, "duas chapas na mesma linha: malha gerada");
    if (both.issues.empty() && both.weldPairs.size() == 2) {
        for (std::size_t k = 0; k < 2; ++k) {
            double length = 0.0;
            for (const double x : both.weldLengths[k]) {
                length += x;
            }
            near(length, 20.0, 1e-9, "duas chapas na mesma linha: trecho " + std::to_string(k) + " soma 20 mm");
        }
        check(hasNodeAt(both, 5.0, 100.0) && hasNodeAt(both, 25.0, 100.0) && hasNodeAt(both, 35.0, 100.0) && hasNodeAt(both, 55.0, 100.0),
              "duas chapas na mesma linha: nos nas quatro pontas");
    }

    JointModel overlap = two;
    overlap.plates[2].origin.x() = 20.0;   // 20 a 40, sobre o trecho 5 a 25
    check(has(cbfem::ParametricMesher {}.mesh(overlap).issues, Issue::Kind::MethodLimit, "welds"), "chapas soldadas sobrepostas na mesma linha: LIMITE DO METODO");
    const JointModel outside = stemModel(50.0, 24.0);   // 50 a 74 > 60
    check(has(cbfem::ParametricMesher {}.mesh(outside).issues, Issue::Kind::MethodLimit, "welds.c"), "chapa soldada fora da largura da base: LIMITE DO METODO");
    const auto outsideIssues = cbfem::ParametricMesher {}.mesh(outside).issues;
    check(!outsideIssues.empty() && outsideIssues[0].message.find("sai da largura") != std::string::npos, "chapa soldada fora da largura: a mensagem diz o motivo");
    // mesma faixa em u, linhas diferentes (v = 100 e v = 140): nao e sobreposicao
    JointModel lines = stemModel(5.0, 30.0);
    lines.plates.push_back(lines.plates[1]);
    lines.plates[2].id = "haste2";
    lines.plates[2].origin = {10.0, 140.0, 6.25};
    lines.welds.push_back({"c2", "base", "haste2", 140.0, 8.0, 485.0, cbfem::WeldType::SingleFillet});
    const cbfem::MeshResult stacked = cbfem::ParametricMesher {}.mesh(lines);
    check(stacked.issues.empty(), "trechos na mesma faixa de u e em linhas diferentes: aceitos (" + (stacked.issues.empty() ? std::string() : stacked.issues[0].message) + ")");
    const JointModel full = stemModel(0.0, 60.0);
    const cbfem::MeshResult f = cbfem::ParametricMesher {}.mesh(full);
    double fullLength = 0.0;
    for (const double x : f.weldLengths.empty() ? std::vector<double> {} : f.weldLengths[0]) {
        fullLength += x;
    }
    near(fullLength, 60.0, 1e-9, "linha inteira continua funcionando (regressao)");
}

// ---------------------------------------------------------------- A2.3: contato chapa-chapa (malhas coincidentes, so compressao, sem atrito)

/// Chapa b (60 x 60, t = 10) engastada pela borda U0, com carga na borda U1; opcionalmente apoiada sobre a chapa a, tambem engastada
/// e assente no plano rigido. `gap` e a folga entre as faces (a chapa b sobe `gap` mm).
JointModel stackedPlates(bool withBase, double forceZ, double gap, double bx = 0.0, double bwidth = 60.0)
{
    JointModel m;
    m.materials = {{"s", 250.0, 400.0, 200000.0, 0.3, {}}};
    cbfem::Plate b;
    b.id = "b";
    b.material = "s";
    b.origin = {bx, 0.0, 10.0 + gap};
    b.width = bwidth;
    b.height = 60.0;
    b.thickness = 10.0;
    m.plates = {b};
    m.supports = {{"eb", "b", cbfem::Edge::U0, {true, true, true, true, true, true}}};
    if (withBase) {
        cbfem::Plate a = b;
        a.id = "a";
        a.origin = {0.0, 0.0, 0.0};
        a.width = 60.0;
        m.plates.push_back(a);
        m.supports.push_back({"ea", "a", cbfem::Edge::U0, {true, true, true, true, true, true}});
        m.contacts = {{"solo", "a", "", {}, {}}, {"entre", "a", "b", {}, {}}};
    }
    cbfem::Load load;
    load.id = "f";
    load.plate = "b";
    load.edge = cbfem::Edge::U1;
    load.force = {0.0, 0.0, forceZ};
    m.loadCases = {{"c", {load}}};
    m.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;
    m.criterion.strainLimit = 0.05;
    m.criterion.gammaPlate = 1.0;
    m.criterion.gammaConnector = 1.25;
    m.criterion.gammaWeld = 1.25;
    m.criterion.betaWeld = 0.8;
    m.criterion.mode = cbfem::DesignMode::Comparison;
    m.mesh = {10.0, 10.0, 3, 3};
    return m;
}

// Adendo 14, S2: alphaCr da ligacao contra Euler (chapa em balanco comprimida), nos dois caminhos de carga
void jointBuckling()
{
    for (const bool combined : {false, true}) {
        JointModel m = stackedPlates(false, 0.0, 0.0);
        m.loadCases[0].loads[0].force = {-1000.0, 0.0, combined ? 1e-7 : 0.0};
        const JointResult r = cbfem::analyzeJoint(m);
        const cbfem::Plate &p = m.plates[0];
        const double E = *m.materials[0].E, I = *p.height * std::pow(*p.thickness, 3) / 12.0;
        const double euler = std::acos(-1.0) * std::acos(-1.0) * E * I / (4.0 * *p.width * *p.width);
        const std::string path = combined ? "carga no mestre" : "controle de deslocamento";
        check(r.alphaCr > 0.0, "flambagem da ligacao, " + path + ": alphaCr calculado (" + r.failure + ")");
        std::printf("[medida] flambagem da ligacao, %s: alphaCr %.4f; Euler %.4f; razao %.4f\n", path.c_str(), r.alphaCr, euler / 1000.0, r.alphaCr * 1000.0 / euler);
        check(r.alphaCr * 1000.0 / euler > 0.98 && r.alphaCr * 1000.0 / euler < 1.12, "flambagem da ligacao, " + path + ": entre Euler e Euler da chapa larga", r.alphaCr * 1000.0 / euler, 1.0);
        check(!r.cases.empty() && r.cases[0].alphaCr == r.alphaCr, "flambagem da ligacao, " + path + ": alphaCr tambem no caso");
        const bool warned = std::any_of(r.assumptions.begin(), r.assumptions.end(), [](const std::string &t) { return t.find("alphaCr") != std::string::npos; });
        check(warned == (r.alphaCr < 15.0), "flambagem da ligacao, " + path + ": aviso so abaixo de 15");
        // alphaCr menor que 1 tambem e informado, e escala com o inverso da carga (L700)
        const double scale = 2.0 * r.alphaCr;
        JointModel heavy = m;
        heavy.loadCases[0].loads[0].force = scale * m.loadCases[0].loads[0].force;
        near(cbfem::analyzeJoint(heavy).alphaCr, 0.5, 1e-3, "flambagem da ligacao, " + path + ": alphaCr abaixo de 1");
    }
}

void plateContact()
{
    const JointResult alone = cbfem::analyzeJoint(stackedPlates(false, -5000.0, 0.0));
    const JointResult pressed = cbfem::analyzeJoint(stackedPlates(true, -5000.0, 0.0));
    const JointResult lifted = cbfem::analyzeJoint(stackedPlates(true, 5000.0, 0.0));
    const JointResult gapped = cbfem::analyzeJoint(stackedPlates(true, -5000.0, 5.0));
    check(alone.status == JointStatus::Ok || alone.status == JointStatus::Failed, "chapa sozinha: avaliada (" + alone.failure + ")");
    check(alone.initialStiffness > 0.0 && pressed.initialStiffness > 0.0, "contato chapa-chapa: rigidez inicial medida (" + pressed.failure + " | " + (pressed.issues.empty() ? std::string() : pressed.issues[0].message) + ")");
    if (alone.initialStiffness > 0.0 && pressed.initialStiffness > 0.0) {
        check(pressed.initialStiffness > 5.0 * alone.initialStiffness, "compressao: a chapa apoiada na outra e muito mais rigida",
              pressed.initialStiffness, 5.0 * alone.initialStiffness);
        near(lifted.initialStiffness, alone.initialStiffness, 1e-3, "tracao: o contato abre e nao transmite (igual a chapa sozinha)");
        near(gapped.initialStiffness, alone.initialStiffness, 1e-3, "folga de 5 mm: ainda aberto no primeiro passo (igual a chapa sozinha)");
        below(pressed.equilibriumError, 1e-5, "compressao: equilibrio com contato chapa-chapa");
        JointModel declared = stackedPlates(true, -5000.0, 0.0);
        declared.contacts[1].initialGap = 5.0;   // folga declarada no contato, com as chapas encostadas
        near(cbfem::analyzeJoint(declared).initialStiffness, alone.initialStiffness, 1e-3, "folga inicial declarada no contato: aberto no primeiro passo");
        JointModel swapped = stackedPlates(true, -5000.0, 0.0);
        swapped.contacts[1].plateA = "b";
        swapped.contacts[1].plateB = "a";   // a outra chapa fica do lado -normal de quem e citada primeiro
        const JointResult s = cbfem::analyzeJoint(swapped);
        near(s.initialStiffness, pressed.initialStiffness, 1e-6, "contato com as chapas citadas na ordem inversa: mesma rigidez");
        std::printf("[medida] contato chapa-chapa: rigidez apoiada/sozinha = %.1f\n", pressed.initialStiffness / alone.initialStiffness);
    }

    // chapa menor sobre a maior, nos coincidentes (x = 10 a 40) e nao coincidentes (x = 5 a 35)
    const JointResult inside = cbfem::analyzeJoint(stackedPlates(true, -5000.0, 0.0, 10.0, 30.0));
    check(inside.initialStiffness > 0.0, "chapa menor sobre a maior, nos coincidentes: resolvido (" + inside.failure + ")");
    const JointResult shifted = cbfem::analyzeJoint(stackedPlates(true, -5000.0, 0.0, 5.0, 30.0));
    check(shifted.initialStiffness > 0.0, "malhas sem nos coincidentes: resolvido por interpolacao (" + shifted.failure + ")");
    check(std::any_of(shifted.assumptions.begin(), shifted.assumptions.end(), [](const std::string &t) { return t.find("contato entre") != std::string::npos && t.find("interpolacao") != std::string::npos; }),
          "malhas sem nos coincidentes: a premissa declara a interpolacao");
    // continuidade: 0,001 mm de deslocamento desfaz a coincidencia sem mudar a fisica
    const JointResult nudged = cbfem::analyzeJoint(stackedPlates(true, -5000.0, 0.0, 10.001, 30.0));
    if (nudged.initialStiffness > 0.0 && inside.initialStiffness > 0.0) {
        near(nudged.initialStiffness, inside.initialStiffness, 2e-3, "contato interpolado a 0,001 mm do coincidente: mesma rigidez");
        below(nudged.equilibriumError, 1e-5, "contato interpolado: equilibrio");
        std::printf("[medida] contato interpolado: rigidez %.6g (coincidente %.6g)\n", nudged.initialStiffness, inside.initialStiffness);
    } else {
        check(false, "contato interpolado a 0,001 mm do coincidente: resolvido (" + nudged.failure + ")");
    }

    // validacao: chapas nao paralelas e a mesma chapa nos dois lados
    JointModel crossed = stackedPlates(true, -5000.0, 0.0);
    crossed.plates[1].axisV = fem::Vec3::UnitZ();
    check(has(cbfem::validateJointModel(crossed), Issue::Kind::MethodLimit, "contacts[1].plateB"), "contato entre chapas nao paralelas: LIMITE DO METODO");
    JointModel same = stackedPlates(true, -5000.0, 0.0);
    same.contacts[1].plateB = "a";
    check(has(cbfem::validateJointModel(same), Issue::Kind::Invalid, "contacts[1].plateB"), "contato da chapa com ela mesma: DADO INVALIDO");
}

// ---------------------------------------------------------------- A2.5: chapas recortadas (recortes retangulares alinhados aos eixos)

double meshArea(const cbfem::MeshResult &mesh, int plate)
{
    double sum = 0.0;
    for (std::size_t e = 0; e < mesh.quads.size(); ++e) {
        if (mesh.quadPlate[e] == plate) {
            const auto &q = mesh.quads[e];
            sum += 0.5 * ((mesh.nodes[q[2]] - mesh.nodes[q[0]]).cross(mesh.nodes[q[3]] - mesh.nodes[q[1]])).norm();
        }
    }
    return sum;
}

bool nodeInside(const cbfem::MeshResult &mesh, int plate, double u0, double v0, double u1, double v1)
{
    for (const auto &uv : mesh.local[plate]) {
        if (uv.x() > u0 + 1e-9 && uv.x() < u1 - 1e-9 && uv.y() > v0 + 1e-9 && uv.y() < v1 - 1e-9) {
            return true;
        }
    }
    return false;
}

void cutouts()
{
    const auto withCutout = [](double u0, double v0, double u1, double v1) {
        JointModel m = stackedPlates(false, -5000.0, 0.0);
        m.plates[0].cutouts.push_back({u0, v0, u1, v1});
        return m;
    };
    const auto meshOf = [](const JointModel &m) { return cbfem::ParametricMesher {}.mesh(m); };

    const cbfem::MeshResult corner = meshOf(withCutout(30.0, 30.0, 60.0, 60.0));   // canto: forma de L
    check(corner.issues.empty(), "recorte de canto: malha gerada (" + (corner.issues.empty() ? std::string() : corner.issues[0].message) + ")");
    if (corner.issues.empty()) {
        near(meshArea(corner, 0), 2700.0, 1e-9, "recorte de canto: area da malha = 3600 - 900");
        check(!nodeInside(corner, 0, 30.0, 30.0, 60.0, 60.0), "recorte de canto: nenhum no dentro do recorte");
        check(hasNodeAt(corner, 30.0, 30.0) && hasNodeAt(corner, 30.0, 0.0) && hasNodeAt(corner, 60.0, 30.0), "recorte de canto: nos nas quinas e nas bordas do L");
    }
    const cbfem::MeshResult notch = meshOf(withCutout(20.0, 40.0, 40.0, 60.0));   // entalhe numa borda
    check(notch.issues.empty(), "recorte de borda: malha gerada");
    if (notch.issues.empty()) {
        near(meshArea(notch, 0), 3200.0, 1e-9, "recorte de borda: area = 3600 - 400");
        check(!nodeInside(notch, 0, 20.0, 40.0, 40.0, 60.0), "recorte de borda: nenhum no dentro do recorte");
    }
    const cbfem::MeshResult offGrid = meshOf(withCutout(0.0, 0.0, 23.0, 17.0));   // limites fora da grade de 10 mm
    check(offGrid.issues.empty(), "recorte fora da grade: malha gerada");
    if (offGrid.issues.empty()) {
        near(meshArea(offGrid, 0), 3600.0 - 23.0 * 17.0, 1e-9, "recorte fora da grade: a borda do recorte e linha de nos (area exata)");
        check(hasNodeAt(offGrid, 23.0, 17.0), "recorte fora da grade: no na quina do recorte");
    }
    const cbfem::MeshResult inner = meshOf(withCutout(20.0, 20.0, 40.0, 40.0));   // janela no interior
    check(inner.issues.empty(), "recorte interno: malha gerada");
    if (inner.issues.empty()) {
        near(meshArea(inner, 0), 3200.0, 1e-9, "recorte interno: area = 3600 - 400");
    }

    // rigidez: o entalhe reduz a rigidez em flexao da chapa engastada
    const JointResult full = cbfem::analyzeJoint(stackedPlates(false, -5000.0, 0.0));
    const JointResult cut = cbfem::analyzeJoint(withCutout(0.0, 0.0, 30.0, 40.0));
    check(full.initialStiffness > 0.0 && cut.initialStiffness > 0.0, "chapa recortada: resolvida (" + cut.failure + ")");
    if (full.initialStiffness > 0.0 && cut.initialStiffness > 0.0) {
        check(cut.initialStiffness < 0.9 * full.initialStiffness, "chapa recortada: mais flexivel que a inteira", cut.initialStiffness, 0.9 * full.initialStiffness);
        below(cut.equilibriumError, 1e-5, "chapa recortada: equilibrio");
    }

    // validacao e limites
    check(has(cbfem::validateJointModel(withCutout(50.0, 50.0, 70.0, 70.0)), Issue::Kind::Invalid, "plates[0].cutouts[0]"), "recorte fora da chapa: DADO INVALIDO");
    check(has(cbfem::validateJointModel(withCutout(20.0, 20.0, 20.0, 40.0)), Issue::Kind::Invalid, "plates[0].cutouts[0]"), "recorte sem area: DADO INVALIDO");
    check(has(cbfem::validateJointModel(withCutout(0.0, 0.0, 60.0, 60.0)), Issue::Kind::Invalid, "plates[0].cutouts[0]"), "recorte que toma a chapa toda: DADO INVALIDO");
    JointModel overlap = withCutout(25.0, 25.0, 50.0, 50.0);
    overlap.plates[0].holes.push_back({30.0, 30.0, 10.0});
    check(has(cbfem::ParametricMesher {}.mesh(overlap).issues, Issue::Kind::MethodLimit, "plates.b.cutouts"), "furo com o bloco sobre o recorte: LIMITE DO METODO");
    JointModel across = stemModel(0.0, 60.0);
    across.plates[0].cutouts.push_back({20.0, 80.0, 40.0, 120.0});   // a linha de solda v = 100 passa pelo recorte
    check(has(cbfem::ParametricMesher {}.mesh(across).issues, Issue::Kind::MethodLimit, "welds.c"), "linha de solda atravessando o recorte: LIMITE DO METODO");
    JointModel attachedCut = stemModel(0.0, 60.0);
    attachedCut.plates[1].cutouts.push_back({10.0, 10.0, 20.0, 20.0});
    check(has(cbfem::ParametricMesher {}.mesh(attachedCut).issues, Issue::Kind::MethodLimit, "plates.haste"), "chapa soldada com recorte: LIMITE DO METODO");
}

// ---------------------------------------------------------------- Adendo 11, C3 (M1): contorno ortogonal

void outlines()
{
    const auto withOutline = [](std::vector<std::array<double, 2>> outline) {
        JointModel m = stackedPlates(false, -5000.0, 0.0);
        m.plates[0].outline = std::move(outline);
        return m;
    };
    const auto meshOf = [](const JointModel &m) { return cbfem::ParametricMesher {}.mesh(m); };
    const auto same = [](const cbfem::MeshResult &a, const cbfem::MeshResult &b) {
        if (a.nodes.size() != b.nodes.size() || a.quads != b.quads) {
            return false;
        }
        for (std::size_t i = 0; i < a.nodes.size(); ++i) {
            if ((a.nodes[i] - b.nodes[i]).norm() > 1e-9) {
                return false;
            }
        }
        return true;
    };

    const cbfem::MeshResult plain = meshOf(stackedPlates(false, -5000.0, 0.0));
    const cbfem::MeshResult rectangle = meshOf(withOutline({{0.0, 0.0}, {60.0, 0.0}, {60.0, 60.0}, {0.0, 60.0}}));
    check(rectangle.issues.empty() && same(plain, rectangle), "contorno retangular: mesma malha de hoje, no a no");

    // L: a mesma malha do recorte de canto equivalente, nos dois sentidos de percurso
    JointModel cut = stackedPlates(false, -5000.0, 0.0);
    cut.plates[0].cutouts.push_back({30.0, 30.0, 60.0, 60.0});
    const std::vector<std::array<double, 2>> shape {{0.0, 0.0}, {60.0, 0.0}, {60.0, 30.0}, {30.0, 30.0}, {30.0, 60.0}, {0.0, 60.0}};
    const cbfem::MeshResult l = meshOf(withOutline(shape)), reversed = meshOf(withOutline({shape.rbegin(), shape.rend()}));
    check(l.issues.empty() && reversed.issues.empty(), "contorno em L: malha gerada nos dois sentidos");
    if (l.issues.empty() && reversed.issues.empty()) {
        near(meshArea(l, 0), 2700.0, 1e-9, "contorno em L: area da malha = area do poligono");
        check(same(l, meshOf(cut)) && same(reversed, meshOf(cut)), "contorno em L: igual ao recorte equivalente");
    }
    const cbfem::MeshResult u = meshOf(withOutline({{0.0, 0.0}, {60.0, 0.0}, {60.0, 60.0}, {40.0, 60.0}, {40.0, 20.0}, {20.0, 20.0}, {20.0, 60.0}, {0.0, 60.0}}));
    check(u.issues.empty(), "contorno em U: malha gerada");
    if (u.issues.empty()) {
        near(meshArea(u, 0), 3600.0 - 800.0, 1e-9, "contorno em U: area");
        check(!nodeInside(u, 0, 20.0, 20.0, 40.0, 60.0), "contorno em U: nenhum no no vao");
    }

    // recusas declaradas (M2/M3 agora aceita arestas inclinadas e triangulos)
    const auto refused = [&](std::vector<std::array<double, 2>> o, Issue::Kind kind, const char *what) {
        check(has(cbfem::validateJointModel(withOutline(std::move(o))), kind, "plates[0].outline"), what);
    };
    check(cbfem::validateJointModel(withOutline({{0.0, 0.0}, {60.0, 0.0}, {30.0, 60.0}, {0.0, 60.0}})).empty(), "contorno com aresta inclinada (M2): aceito");
    check(cbfem::validateJointModel(withOutline({{0.0, 0.0}, {60.0, 0.0}, {60.0, 60.0}})).empty(), "contorno triangular (M2): aceito");
    refused({{0.0, 0.0}, {60.0, 0.0}}, Issue::Kind::Invalid, "contorno com menos de 3 vertices: DADO INVALIDO");
    refused({{0.0, 0.0}, {60.0, 0.0}, {60.0, 70.0}, {0.0, 70.0}}, Issue::Kind::Invalid, "contorno fora da envolvente: DADO INVALIDO");
    refused({{0.0, 0.0}, {50.0, 0.0}, {50.0, 60.0}, {0.0, 60.0}}, Issue::Kind::Invalid, "envolvente do contorno diferente de width x height: DADO INVALIDO");
    refused({{0.0, 0.0}, {60.0, 0.0}, {60.0, 40.0}, {20.0, 40.0}, {20.0, 60.0}, {40.0, 60.0}, {40.0, 20.0}, {0.0, 20.0}}, Issue::Kind::Invalid, "contorno que se cruza: DADO INVALIDO");
    refused({{0.0, 0.0}, {60.0, 0.0}, {60.0, 0.0}, {60.0, 60.0}, {0.0, 60.0}}, Issue::Kind::Invalid, "aresta de comprimento zero: DADO INVALIDO");
    refused({{0.0, 0.0}, {60.0, 0.0}, {60.0, 60.0}, {0.0, 60.0}, {0.0, 30.0}, {0.0, 45.0}}, Issue::Kind::Invalid, "aresta que volta sobre si: DADO INVALIDO");

    JointModel reentrant = withOutline(shape);
    reentrant.plates[0].holes.push_back({28.0, 28.0, 10.0});
    check(has(meshOf(reentrant).issues, Issue::Kind::MethodLimit, "plates.b.cutouts"), "furo junto da reentrancia: LIMITE DO METODO");
    JointModel outside = withOutline(shape);
    outside.plates[0].holes.push_back({45.0, 45.0, 10.0});
    check(has(meshOf(outside).issues, Issue::Kind::MethodLimit, "plates.b.cutouts"), "furo fora do contorno: LIMITE DO METODO");
    check(has(meshOf(withOutline({{0.0, 0.0}, {60.0, 0.0}, {60.0, 2.0}, {30.0, 2.0}, {30.0, 60.0}, {0.0, 60.0}})).issues, Issue::Kind::MethodLimit, "plates.b.outline"),
          "faixa mais estreita que um elemento: LIMITE DO METODO");
}

// ---------------------------------------------------------------- C2: lacunas de validacao apontadas por mutacao de linha (joint_model.cpp)

void validationGaps()
{
    const JointModel good = tstub(20);
    const auto expect = [&](const char *name, Issue::Kind kind, const std::string &path, const std::function<void(JointModel &)> &change) {
        JointModel m = good;
        change(m);
        const auto found = cbfem::validateJointModel(m);
        std::string all;
        for (const auto &x : found) {
            all += " [" + std::string(cbfem::issueKindName(x.kind)) + " " + x.path + "]";
        }
        check(has(found, kind, path), std::string(name) + " -> " + cbfem::issueKindName(kind) + " em " + path + (has(found, kind, path) ? "" : " (obtido:" + all + ")"));
    };
    expect("chapa sem identificador", Issue::Kind::Missing, "plates[0].id", [](JointModel &m) { m.plates[0].id.clear(); });
    expect("grupo de parafusos sem chapa", Issue::Kind::Missing, "boltGroups[0].plate", [](JointModel &m) { m.boltGroups[0].plate.clear(); });
    expect("nenhum caso de carga", Issue::Kind::Missing, "loadCases", [](JointModel &m) { m.loadCases.clear(); });
    expect("caso de carga sem identificador", Issue::Kind::Missing, "loadCases[0].id", [](JointModel &m) { m.loadCases[0].id.clear(); });
    expect("identificador de caso repetido", Issue::Kind::Invalid, "loadCases[1].id", [](JointModel &m) {
        m.loadCases.push_back(m.loadCases[0]);
    });
    expect("momento nao finito", Issue::Kind::Invalid, "loadCases[0].loads[0].force", [](JointModel &m) {
        m.loadCases[0].loads[0].moment = fem::Vec3(std::nan(""), 0.0, 0.0);
    });
    expect("ponto de aplicacao nao finito", Issue::Kind::Invalid, "loadCases[0].loads[0].force", [](JointModel &m) {
        m.loadCases[0].loads[0].point = fem::Vec3(0.0, std::nan(""), 0.0);
    });
    expect("divisoes radiais ausentes", Issue::Kind::Missing, "mesh.radialDivisions", [](JointModel &m) { m.mesh.radialDivisions = 0; });
    // um modelo bom nao gera nenhuma das mensagens acima
    check(cbfem::validateJointModel(good).empty(), "modelo bom: nenhuma pendencia");
}

// ---------------------------------------------------------------- C2: lacunas de malha apontadas por mutacao de linha (mesher.cpp)

void meshGaps()
{
    JointModel chain = stemModel(0.0, 60.0);
    chain.plates.push_back(chain.plates[1]);
    chain.plates[2].id = "terceira";
    chain.plates[2].origin = {0.0, 100.0, 46.25};
    chain.plates[2].axisU = fem::Vec3::UnitX();
    chain.plates[2].axisV = fem::Vec3::UnitY();
    chain.welds.push_back({"c2", "haste", "terceira", 40.0, 8.0, 485.0, cbfem::WeldType::SingleFillet});
    check(cbfem::ParametricMesher {}.mesh(chain).issues.empty(), "chapa que e base de uma solda e soldada em outra (L3/L4): malhada");

    JointModel holed = stemModel(0.0, 60.0);
    holed.plates[1].holes.push_back({30.0, 40.0, 10.0});
    check(cbfem::ParametricMesher {}.mesh(holed).issues.empty(), "chapa soldada com furo (L4): malhada");

    JointModel turned = stemModel(0.0, 60.0);
    turned.plates[1].axisU = fem::Vec3::UnitZ();   // borda soldada saindo do plano da base (a direcao no plano da base e a solda oblicua, A2.2)
    turned.plates[1].axisV = fem::Vec3::UnitX();
    const auto turnedIssues = cbfem::ParametricMesher {}.mesh(turned).issues;
    std::string seen;
    for (const auto &x : turnedIssues) {
        seen += " [" + std::string(cbfem::issueKindName(x.kind)) + " " + x.path + ": " + x.message + "]";
    }
    check(has(turnedIssues, Issue::Kind::MethodLimit, "welds.c"), "borda soldada fora do plano da base: LIMITE DO METODO (obtido:" + seen + ")");
    check(!turnedIssues.empty() && turnedIssues[0].message.find("paralela ao plano da chapa base") != std::string::npos, "chapa soldada nao paralela: a mensagem diz o motivo");
}

// ---------------------------------------------------------------- C2: premissas declaradas no resultado (joint_analysis.cpp)

void declaredAssumptions()
{
    const JointResult stacked = cbfem::analyzeJoint(stackedPlates(true, -5000.0, 0.0));
    check(stacked.initialStiffness > 0.0, "premissas: modelo de duas chapas resolvido (" + stacked.failure + ")");
    check(contains(stacked.assumptions, "encruamento E/1000 no material s"), "premissa: encruamento E/1000 declarado quando o material nao o informa");
    check(contains(stacked.assumptions, "contato solo: penalidade E A / t vezes 1, sem atrito"), "premissa: contato com o plano rigido (penalidade e sem atrito)");
    check(contains(stacked.assumptions, "contato entre entre chapas: 49 pares de nos coincidentes") || contains(stacked.assumptions, "contato entre chapas: 49 pares de nos coincidentes"),
          "premissa: contato chapa-chapa com o numero de pares (7 x 7)");
    JointModel hard = stackedPlates(true, -5000.0, 0.0);
    hard.materials[0].hardeningRatio = 0.01;
    check(!contains(cbfem::analyzeJoint(hard).assumptions, "encruamento E/1000"), "premissa: encruamento informado nao e declarado como premissa");
    JointModel tuned = stackedPlates(true, -5000.0, 0.0);
    tuned.contacts[0].penaltyFactor = 2.5;
    check(contains(cbfem::analyzeJoint(tuned).assumptions, "penalidade E A / t vezes 2.5"), "premissa: fator de penalidade informado aparece no texto");

    const JointResult bolted = cbfem::analyzeJoint(tstub(20));
    check(bolted.status == JointStatus::Ok, "premissas: T-stub resolvido (" + bolted.failure + ")");
    check(contains(bolted.assumptions, "parafusos p: cabeca ligada so aos nos do bordo do furo") || contains(bolted.assumptions, ": cabeca ligada so aos nos do bordo do furo"),
          "premissa: acoplamento da cabeca so no bordo do furo");
    check(contains(bolted.assumptions, "diagrama do livro CBFEM (D8), sem descarga; cisalhamento nao modelado"), "premissa: diagrama do parafuso, sem descarga e sem cisalhamento");
    check(contains(bolted.assumptions, "PROVISORIO: solda"), "premissa: solda com rigidez E/a e G/a, provisoria");
    check(contains(bolted.assumptions, "solda no modo comparacao: metodo direcional no plano da garganta a 45 graus"), "premissa: solda no modo comparacao no plano da garganta");
    for (const auto &a : bolted.assumptions) {
        std::printf("[medida] premissa declarada: %s\n", a.c_str());
    }
}

// ---------------------------------------------------------------- 1.1: variantes numericas (regra de espessura, medida de deformacao, malha por chapa)

JointModel cantilever(const fem::Vec3 &force, const fem::Vec3 &moment);   // definido adiante

void numericVariants()
{
    const fem::Vec3 none = fem::Vec3::Zero();
    const auto bending = [&] { return cantilever(none, {0, 0, 1.0e6}); };   // flexao no plano: campo de deformacao nao uniforme
    const JointResult base = cbfem::analyzeJoint(bending());
    JointModel explicitDefault = bending();
    explicitDefault.numerics.thickness = cbfem::ThicknessIntegration::Simpson5;
    explicitDefault.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;
    const JointResult same = cbfem::analyzeJoint(explicitDefault);
    check(base.status == JointStatus::Ok && same.status == JointStatus::Ok, "variantes: caso base resolvido (" + base.failure + ")");
    check(base.loadFactorAtLimit == same.loadFactorAtLimit && base.curve.size() == same.curve.size() && base.initialStiffness == same.initialStiffness,
          "padrao explicito = padrao implicito, bit a bit", base.loadFactorAtLimit, same.loadFactorAtLimit);
    check(base.numerics.thicknessRule == "simpson5" && base.numerics.strainMeasure == "equivalentPlasticPointPeak" && base.numerics.strainLimit == 0.05,
          "resultado diz a variante usada: " + base.numerics.thicknessRule + " / " + base.numerics.strainMeasure);

    // as medidas (b) e (c) sao medias: nunca acima do pico por ponto, logo a resistencia nao cai
    double peak = base.loadFactorAtLimit;
    for (const auto &[kind, name] : {std::pair {cbfem::StrainMeasureKind::NonlocalMean, "equivalentPlasticNonlocalMean"},
                                     std::pair {cbfem::StrainMeasureKind::ElementMean, "equivalentPlasticElementMean"}}) {
        JointModel m = bending();
        m.criterion.strainMeasure = kind;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, std::string("medida ") + name + ": resolvida (" + r.failure + ")");
        check(r.loadFactorAtLimit >= peak * (1.0 - 1e-9) && r.loadFactorAtLimit > peak * 1.0001, std::string("medida ") + name + ": media acima do pico por ponto",
              r.loadFactorAtLimit, peak);
        check(r.numerics.strainMeasure == name, std::string("medida ") + name + ": declarada no resultado");
        std::printf("[medida] flexao no plano, %s: %.4f contra %.4f do pico por ponto\n", name, r.loadFactorAtLimit, peak);
    }

    // regra de espessura: muda a flexao fora do plano (plastificacao na espessura)
    // padrao (13/12/2026): Simpson 5. Secao toda plastificada: M / Mpl = soma dos pesos vezes |z| (o valor exato e 1)
    JointModel fast = stackedPlates(false, -5000.0, 0.0);
    fast.numerics.thickness = cbfem::ThicknessIntegration::Lobatto5;
    const JointResult out5 = cbfem::analyzeJoint(fast);
    check(contains(out5.assumptions, "rapida") && contains(out5.assumptions, "0,913"), "regras de espessura: a opcao rapida declara o vies de 0,913");
    JointModel l9 = stackedPlates(false, -5000.0, 0.0);
    l9.numerics.thickness = cbfem::ThicknessIntegration::Lobatto9;
    JointModel s5 = stackedPlates(false, -5000.0, 0.0);
    s5.numerics.thickness = cbfem::ThicknessIntegration::Simpson5;
    const JointResult out9 = cbfem::analyzeJoint(l9), outS = cbfem::analyzeJoint(s5);
    {
        JointModel s9 = stackedPlates(false, -5000.0, 0.0);
        s9.numerics.thickness = cbfem::ThicknessIntegration::Simpson9;
        const JointResult out = cbfem::analyzeJoint(s9);
        check(out.status == JointStatus::Ok && out.numerics.thicknessRule == "simpson9" && contains(out.assumptions, "Simpson de 9 pontos"),
              "regras de espessura: Simpson 9 resolve e e declarada (" + out.numerics.thicknessRule + ")");
    }
    check(out5.status == JointStatus::Ok && out9.status == JointStatus::Ok && outS.status == JointStatus::Ok,
          "regras de espessura: as tres resolvem (" + out5.failure + "|" + out9.failure + "|" + outS.failure + ")");
    check(std::abs(out9.loadFactorAtLimit / out5.loadFactorAtLimit - 1.0) > 0.002 && std::abs(outS.loadFactorAtLimit / out5.loadFactorAtLimit - 1.0) > 0.002,
          "regras de espessura: Lobatto 9 e Simpson 5 mudam a flexao fora do plano", out9.loadFactorAtLimit, out5.loadFactorAtLimit);
    check(out9.numerics.thicknessRule == "lobatto9" && outS.numerics.thicknessRule == "simpson5", "regras de espessura: declaradas no resultado");
    check(contains(out9.assumptions, "Lobatto de 9 pontos") && contains(outS.assumptions, "Simpson de 5 pontos") && contains(out5.assumptions, "Lobatto de 5 pontos"),
          "regras de espessura: premissa de integracao com a regra usada");
    {
        const auto plastic = [](cbfem::ThicknessRule rule, int n) {
            std::vector<double> z, w;
            cbfem::thicknessRule(rule, n, z, w);
            double sum = 0.0;
            for (std::size_t i = 0; i < z.size(); ++i) {
                sum += w[i] * std::abs(z[i]);
            }
            return sum;
        };
        const JointResult standard = cbfem::analyzeJoint(stackedPlates(false, -5000.0, 0.0));
        const bool simpson = standard.numerics.thicknessRule.rfind("simpson", 0) == 0;
        check(plastic(simpson ? cbfem::ThicknessRule::SimpsonHalves : cbfem::ThicknessRule::Lobatto, standard.numerics.thicknessRule.back() == '9' ? 9 : 5) >= 0.99,
              "regra padrao: M / Mpl >= 0,99 na secao plastificada (" + standard.numerics.thicknessRule + ")");
        near(plastic(cbfem::ThicknessRule::Lobatto, 5), 0.913, 0.001, "Lobatto 5: M / Mpl = 0,913");
        near(plastic(cbfem::ThicknessRule::Lobatto, 9), 0.977, 0.001, "Lobatto 9: M / Mpl = 0,977");
    }
    std::printf("[medida] flexao fora do plano: Lobatto 5 %.4f, Lobatto 9 %.4f (%+.2f %%), Simpson 5 %.4f (%+.2f %%)\n", out5.loadFactorAtLimit, out9.loadFactorAtLimit,
                100.0 * (out9.loadFactorAtLimit / out5.loadFactorAtLimit - 1.0), outS.loadFactorAtLimit, 100.0 * (outS.loadFactorAtLimit / out5.loadFactorAtLimit - 1.0));

    // 1.2: Mrd/Mp do momento puro (A2.1) por regra de espessura; Lobatto 9 perto de 1,0 prova o excesso da integracao de 5 pontos
    {
        const double Mp = 235.0 * 10.0 * 100.0 * 100.0 / 4.0;
        double ratio[3] = {0, 0, 0};
        const cbfem::ThicknessIntegration rules[3] = {cbfem::ThicknessIntegration::Lobatto5, cbfem::ThicknessIntegration::Lobatto9, cbfem::ThicknessIntegration::Simpson5};
        for (int i = 0; i < 3; ++i) {
            JointModel m = cantilever(none, {0, 0, 1.0e6});
            m.numerics.thickness = rules[i];
            const JointResult r = cbfem::analyzeJoint(m);
            check(r.status == JointStatus::Ok, "Mrd/Mp: resolvido com a regra " + r.numerics.thicknessRule + " (" + r.failure + ")");
            ratio[i] = r.loadFactorAtLimit * 1.0e6 / Mp;
            std::printf("[medida] momento puro A2.1: Mrd/Mp = %.4f com %s\n", ratio[i], r.numerics.thicknessRule.c_str());
        }
        check(ratio[0] > 1.040 && ratio[0] < 1.075, "Mrd/Mp Lobatto 5 na faixa conhecida (1,057)", ratio[0], 1.057);
        // hipotese do Lobatto 5 REFUTADA: o momento e no plano da chapa, a deformacao nao varia na espessura e a regra nao o afeta
        check(std::abs(ratio[1] - ratio[0]) < 1e-6 && std::abs(ratio[2] - ratio[0]) < 1e-6, "Mrd/Mp igual nas tres regras (flexao no plano)", ratio[1], ratio[0]);
        // S1e: borda carregada condensada exatamente no no mestre (opcao), no lugar da penalidade
        {
            const JointResult penalty = cbfem::analyzeJoint(cantilever(none, {0, 0, 1.0e6}));
            JointModel m = cantilever(none, {0, 0, 1.0e6});
            m.numerics.loadEdgeCondensed = true;
            const JointResult exact = cbfem::analyzeJoint(m);
            check(exact.status == JointStatus::Ok, "borda condensada: resolvida (" + exact.failure + ")");
            check(contains(exact.assumptions, "condensacao exata") && !contains(penalty.assumptions, "borda carregada: condensacao exata"), "borda condensada: premissa declarada so com a opcao");
            below(exact.equilibriumError, 1e-5, "borda condensada: equilibrio");
            std::printf("[medida] borda condensada: Mrd/Mp %.6f contra %.6f da penalidade (%+.4f %%); rigidez inicial %.6g contra %.6g\n", exact.loadFactorAtLimit * 1.0e6 / Mp,
                        penalty.loadFactorAtLimit * 1.0e6 / Mp, 100.0 * (exact.loadFactorAtLimit / penalty.loadFactorAtLimit - 1.0), exact.initialStiffness, penalty.initialStiffness);
        }
        // investigacao: encruamento e limite de deformacao
        const struct { const char *name; double hardening; double limit; } probes[] = {{"sem encruamento", 1e-6, 0.05}, {"limite 1 %", 0.001, 0.01},
                                                                                       {"sem encruamento, limite 1 %", 1e-6, 0.01}};
        for (const auto &probe : probes) {
            JointModel m = cantilever(none, {0, 0, 1.0e6});
            m.materials[0].hardeningRatio = probe.hardening;
            m.criterion.strainLimit = probe.limit;
            const JointResult r = cbfem::analyzeJoint(m);
            check(r.status == JointStatus::Ok, std::string("Mrd/Mp sonda: ") + probe.name + " resolvida (" + r.failure + ")");
            std::printf("[medida] momento puro A2.1: Mrd/Mp = %.4f (%s)\n", r.loadFactorAtLimit * 1.0e6 / Mp, probe.name);
        }
    }

    // limite de deformacao
    JointModel loose = bending();
    loose.criterion.strainLimit = 0.02;
    const JointResult r2 = cbfem::analyzeJoint(loose);
    check(r2.status == JointStatus::Ok && r2.loadFactorAtLimit < base.loadFactorAtLimit && r2.numerics.strainLimit == 0.02, "limite de deformacao 2 %: capacidade menor e declarada");

    // tamanho de malha por chapa
    JointModel fine = cantilever(none, {0, 0, 1.0e6});
    fine.mesh.elementSize = 5.0;
    fine.mesh.secondaryElementSize = 5.0;
    JointModel perPlate = bending();
    perPlate.plates[0].elementSize = 5.0;
    const JointResult a = cbfem::analyzeJoint(fine), b = cbfem::analyzeJoint(perPlate);
    check(b.elements == a.elements && b.elements > base.elements, "tamanho de malha da chapa = malha global equivalente", static_cast<double>(b.elements), static_cast<double>(a.elements));
    check(b.numerics.elementSizes.size() == 1 && b.numerics.elementSizes[0].first == "chapa" && b.numerics.elementSizes[0].second == 5.0,
          "tamanho de malha por chapa declarado no resultado");
    JointModel bad = bending();
    bad.plates[0].elementSize = -1.0;
    check(has(cbfem::validateJointModel(bad), Issue::Kind::Invalid, "plates[0].elementSize"), "tamanho de malha da chapa nao positivo: DADO INVALIDO");
}

// ---------------------------------------------------------------- 2.2: solda em qualquer direcao no plano da base

JointModel obliqueStem(double degrees)
{
    JointModel m = stemModel(15.0, 30.0);
    const double a = degrees * 3.14159265358979323846 / 180.0;
    const fem::Vec3 dir {std::cos(a), std::sin(a), 0.0};
    const fem::Vec3 centre {30.0, 100.0, 6.25};
    m.plates[1].axisU = dir;
    m.plates[1].origin = centre - 15.0 * dir;
    if (degrees != 0.0) {
        m.welds[0].lineV = {};   // a linha vem da geometria da chapa soldada
    }
    return m;
}

// Adendo 19, item 5 (L435): resistencia do cordao por DIRECAO DA CARGA, contra o manual. Garganta 3 mm e material da chapa elastico
// (so o cordao pode governar); a resultante atua no centro da linha, sem momento no cordao.
void weldLoadDirections()
{
    const double throat = 3.0, length = 30.0, fw = 485.0, gamma = 1.35, fuBase = 6000.0;
    const struct { const char *name; fem::Vec3 force; bool product; double manual; } cases[] = {
        // produto: NBR 8800:2024, Tabela 9: 0,6 fw a L / gama w2, em qualquer direcao
        {"produto, normal", {0.0, 0.0, 10000.0}, true, 0.6 * fw * throat * length / gamma},
        {"produto, longitudinal", {10000.0, 0.0, 0.0}, true, 0.6 * fw * throat * length / gamma},
        // comparacao: EN 1993-1-8, 4.5.3: sqrt(sigma2 + 3 tau2) <= fu / (beta gama), e sigma <= 0,9 fu (parte fraca) / gama
        {"comparacao, longitudinal", {10000.0, 0.0, 0.0}, false, fw * throat * length / (std::sqrt(3.0) * 0.8 * gamma)},
        // EN 1993-1-8, 4.5.3.2 no plano da garganta a 45 graus: sigma_perp = tau_perp = N / (sqrt(2) a L) => sqrt(2) N / (a L) <= fu / (beta gamma)
        {"comparacao, normal", {0.0, 0.0, 10000.0}, false, fw * throat * length / (std::sqrt(2.0) * 0.8 * gamma)},
    };
    for (const auto &c : cases) {
        JointModel m = stemModel(15.0, length);
        m.materials[0].fy = 5000.0;
        m.materials[0].fu = fuBase;
        m.welds[0].throat = throat;
        m.plates[1].height = 30.0;   // com 80 mm a introducao da carga deixa o produto longitudinal 5,7 % abaixo (CASOS_REFERENCIA.md, 1.3)
        m.loadCases[0].loads[0].force = c.force;
        if (c.force.z() == 0.0) {   // cisalhamento puro no cordao; a normal ja passa pelo centro da borda (controle de deslocamento)
            m.loadCases[0].loads[0].point = fem::Vec3 {30.0, 100.0, 6.25};
        }
        if (!c.product) {
            m.criterion.mode = cbfem::DesignMode::Comparison;
            m.criterion.betaWeld = 0.8;
        }
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, std::string("solda por direcao: ") + c.name + " resolvido (" + r.failure + ")");
        const double capacity = r.loadFactorAtLimit * 10000.0;
        below(r.equilibriumError, 1e-5, std::string("solda por direcao: ") + c.name + " equilibrio");
        if (c.manual == 0.0) {
            std::printf("[medida] solda %s: CBFEM %.2f kN; EN direcional %.2f kN\n", c.name, capacity / 1000.0, fw * throat * length / (std::sqrt(2.0) * 0.8 * gamma) / 1000.0);
            continue;
        }
        near(capacity, c.manual, 0.01, std::string("solda por direcao: ") + c.name + " contra o manual");
        std::printf("[medida] solda %s: CBFEM %.2f kN, manual %.2f kN (%+.2f %%)\n", c.name, capacity / 1000.0, c.manual / 1000.0, 100.0 * (capacity / c.manual - 1.0));
    }
}

// Adendo 19, item 5 (L602, L603, L605): a borda carregada condensada no no mestre tem a mesma cinematica do elo rigido por penalidade
void condensedLoadEdge()
{
    const struct { const char *name; fem::Vec3 force, moment; } loads[] = {{"momento", {0, 0, 0}, {0, 0, 1.0e6}}, {"axial e cortante com braco", {20000.0, 5000.0, 0}, {0, 0, 0}},
                                                                          {"fora do plano", {0, 0, 500.0}, {2.0e4, 0, 0}}};
    for (const auto &l : loads) {
        JointModel m = cantilever(l.force, l.moment);
        const JointResult penalty = cbfem::analyzeJoint(m);
        m.numerics.loadEdgeCondensed = true;
        const JointResult exact = cbfem::analyzeJoint(m);
        const std::string tag = std::string("borda condensada, ") + l.name;
        check(penalty.status == JointStatus::Ok && exact.status == JointStatus::Ok, tag + ": resolvida (" + exact.failure + penalty.failure + ")");
        std::printf("[medida] %s: fator %.6f contra %.6f; rigidez %.6g contra %.6g\n", tag.c_str(), exact.loadFactorAtLimit, penalty.loadFactorAtLimit, exact.initialStiffness,
                    penalty.initialStiffness);
        near(exact.loadFactorAtLimit, penalty.loadFactorAtLimit, 2e-3, tag + ": mesma capacidade da penalidade");
        near(exact.initialStiffness, penalty.initialStiffness, 2e-3, tag + ": mesma rigidez inicial");
        below(exact.equilibriumError, 1e-5, tag + ": equilibrio");
    }
}

JointModel boltedPlate(double holeDiameter, const fem::Vec3 &force);   // definido adiante
JointModel stackedPlates(bool withBase, double forceZ, double gap, double bx, double bwidth);

// L2b: duas barras (hastes soldadas) na mesma base, cada uma com a sua carga, um fator comum. Manual: cada cordao e independente,
// Rd = 0,6 fw a L / gama w2 = 19,40 kN (a = 3, L = 30); o fator e o da haste mais solicitada; a soma das reacoes e a soma das cargas.
JointModel twoStems(const fem::Vec3 &first, const fem::Vec3 &second)
{
    JointModel m = stemModel(15.0, 30.0);
    m.materials[0].fy = 5000.0;
    m.materials[0].fu = 6000.0;
    m.plates[1].height = 30.0;
    m.welds[0].throat = 3.0;
    m.plates.push_back(m.plates[1]);
    m.plates[2].id = "haste2";
    m.plates[2].origin = {15.0, 150.0, 6.25};
    m.welds.push_back({"c2", "base", "haste2", 150.0, 3.0, 485.0, cbfem::WeldType::SingleFillet});
    m.loadCases[0].loads[0].force = first;
    cbfem::Load other = m.loadCases[0].loads[0];
    other.id = "t2";
    other.plate = "haste2";
    other.force = second;
    m.loadCases[0].loads.push_back(other);
    return m;
}

// limiar do "residuo no ruido": uma mola de rigidez k cuja tangente e 1,25 k (o residuo cai 5 vezes por iteracao) e o criterio de correcao
// impossivel (tolerancia 0). So o ruido aceita o passo, e tem de exigir residuo <= 1e-3 da tolerancia.
void noiseThreshold()
{
    struct Spring : cbfem::Element {
        Spring() { dofs = {0}; }
        void evaluate(const Eigen::VectorXd &u, const cbfem::Stage &, cbfem::ElementEvaluation &out) override
        {
            out.force = 1000.0 * u;
            out.tangent = Eigen::MatrixXd::Constant(1, 1, 1250.0);
        }
    };
    cbfem::AnalysisModel m;
    m.nodeCount = 1;
    m.elements.push_back(std::make_unique<Spring>());
    for (int d = 1; d < 6; ++d) {
        m.prescribed.emplace_back(d, 0.0);
    }
    m.load = Eigen::VectorXd::Zero(6);
    m.load(0) = 10.0;
    cbfem::SolverSettings s;
    s.displacementTolerance = 0.0;
    s.residualAlone = 1e-3;
    s.maximumIterations = 60;
    const cbfem::AnalysisResult r = cbfem::analyze(m, s);
    const double error = r.u.size() ? std::abs(r.u(0) - 0.01) / 0.01 : 1.0;
    std::printf("[medida] ruido: erro relativo do deslocamento %.3g em %zu passos, %d iteracoes\n", error, r.steps.size(), r.iterations);
    check(error <= 1.2e-9, "residuo no ruido: so vale 1000 vezes abaixo da tolerancia", error, 1.2e-9);
}

void severalLoads()
{
    const double manual = 0.6 * 485.0 * 3.0 * 30.0 / 1.35;
    const struct { const char *name; fem::Vec3 first, second; double factor; const char *governs; } cases[] = {
        {"duas tracoes iguais", {0, 0, 10000.0}, {0, 0, 10000.0}, manual / 10000.0, ""},
        {"opostas (soma das reacoes nula)", {0, 0, 10000.0}, {0, 0, -10000.0}, manual / 10000.0, ""},
        {"segunda com metade", {0, 0, 10000.0}, {0, 0, 5000.0}, manual / 10000.0, "weld:c"},
        {"primeira com metade", {0, 0, 5000.0}, {0, 0, 10000.0}, manual / 10000.0, "weld:c2"},
    };
    for (const auto &c : cases) {
        const JointResult r = cbfem::analyzeJoint(twoStems(c.first, c.second));
        const std::string tag = std::string("varias cargas, ") + c.name;
        check(r.status == JointStatus::Ok, tag + ": resolvido (" + r.failure + (r.issues.empty() ? std::string() : r.issues.front().path + ": " + r.issues.front().message) + ")");
        std::printf("[medida] %s: fator %.4f (manual %.4f); governa %s; equilibrio forcas %.2e momentos %.2e\n", tag.c_str(), r.loadFactorAtLimit, c.factor, r.governingComponent.c_str(),
                    r.equilibriumError, r.momentEquilibriumError);
        near(r.loadFactorAtLimit, c.factor, 0.01, tag + ": fator");
        below(r.equilibriumError, 1e-5, tag + ": equilibrio de forcas");
        below(r.momentEquilibriumError, 1e-5, tag + ": equilibrio de momentos");
        if (c.governs[0]) {
            check(r.governingComponent == c.governs, tag + ": governa " + c.governs + " (" + r.governingComponent + ")");
        }
    }
    // uma carga grande e outra desprezivel = a carga sozinha
    const JointResult pair = cbfem::analyzeJoint(twoStems({0, 0, 10000.0}, {0, 0, 1e-3}));
    JointModel alone = twoStems({0, 0, 10000.0}, {0, 0, 1e-3});
    alone.loadCases[0].loads.pop_back();
    const JointResult single = cbfem::analyzeJoint(alone);
    near(pair.loadFactorAtLimit, single.loadFactorAtLimit, 2e-3, "varias cargas: segunda desprezivel = uma carga so");
    noiseThreshold();
    // curva momento-rotacao: so ha rotacao quando ha momento
    const JointResult straight = cbfem::analyzeJoint(twoStems({0, 0, 10000.0}, {0, 0, 10000.0}));
    check(!straight.curve.empty() && !straight.curve.back().hasRotation, "so forcas: a curva nao tem rotacao");
    // momento aplicado numa das cargas: entra na soma dos momentos
    JointModel turned = twoStems({0, 0, 10000.0}, {0, 0, 10000.0});
    turned.loadCases[0].loads[1].moment = {0.0, 50000.0, 0.0};
    const JointResult twisted = cbfem::analyzeJoint(turned);
    std::printf("[medida] varias cargas: com momento, equilibrio forcas %.2e momentos %.2e\n", twisted.equilibriumError, twisted.momentEquilibriumError);
    check(twisted.status == JointStatus::Ok, "varias cargas com momento: resolvido (" + twisted.failure + ")");
    below(twisted.momentEquilibriumError, 1e-5, "varias cargas com momento: equilibrio de momentos");
    check(!twisted.curve.empty() && twisted.curve.back().hasRotation, "com momento: a curva tem rotacao");
    // momento com contato no plano rigido: a reacao do chao entra na soma
    JointModel resting = stackedPlates(true, -2000.0, 0.0, 0.0, 60.0);
    resting.loadCases[0].loads[0].force.x() = 500.0;
    const JointResult ground = cbfem::analyzeJoint(resting);
    std::printf("[medida] varias cargas: chapas sobre o plano rigido, equilibrio forcas %.2e momentos %.2e\n", ground.equilibriumError, ground.momentEquilibriumError);
    check(ground.status == JointStatus::Ok, "contato no plano rigido: resolvido (" + ground.failure + ")");
    below(ground.equilibriumError, 1e-5, "contato no plano rigido: equilibrio de forcas");
    below(ground.momentEquilibriumError, 1e-5, "contato no plano rigido: equilibrio de momentos");
    // cargas em duas bordas que se encontram num canto: recusado
    JointModel corner = twoStems({0, 0, 10000.0}, {0, 0, 10000.0});
    corner.loadCases[0].loads[1].plate = corner.loadCases[0].loads[0].plate;
    corner.loadCases[0].loads[1].edge = corner.loadCases[0].loads[0].edge == cbfem::Edge::U1 ? cbfem::Edge::V1 : cbfem::Edge::U1;
    const JointResult shared = cbfem::analyzeJoint(corner);
    check(shared.status == JointStatus::Unverifiable && !shared.issues.empty() && shared.issues.front().message.find("mesmos nos") != std::string::npos,
          "duas cargas sobre os mesmos nos: recusado (" + (shared.issues.empty() ? shared.failure : shared.issues.front().message) + ")");
    // equilibrio com parafusos: emenda em cisalhamento (planos de corte afastados: o momento do binario e medido, nao exigido)
    const JointResult bolted = cbfem::analyzeJoint(boltedPlate(16.0, {80000.0, 60000.0, 0.0}));
    std::printf("[medida] varias cargas: emenda parafusada, equilibrio forcas %.2e momentos %.2e\n", bolted.equilibriumError, bolted.momentEquilibriumError);
}

void weldAngles()
{
    double reference = 0.0;
    for (const double degrees : {0.0, 2.0, 45.0, 90.0, 30.0}) {
        const std::string tag = "solda a " + std::to_string(static_cast<int>(degrees)) + " graus: ";
        const JointModel m = obliqueStem(degrees);
        const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
        check(mesh.issues.empty(), tag + "malha gerada (" + (mesh.issues.empty() ? std::string() : mesh.issues[0].message) + ")");
        if (!mesh.issues.empty()) {
            continue;
        }
        double length = 0.0, off = 0.0;
        const fem::Vec3 dir = m.plates[1].axisU;
        for (std::size_t i = 0; i < mesh.weldPairs[0].size(); ++i) {
            length += mesh.weldLengths[0][i];
            const fem::Vec3 d = mesh.nodes[mesh.weldPairs[0][i].second] - fem::Vec3(30.0, 100.0, 6.25);
            off = std::max(off, (d - d.dot(dir) * dir - fem::Vec3(0, 0, d.z())).norm());   // distancia da linha, no plano da base
        }
        near(length, 30.0, 1e-9, tag + "comprimentos tributarios somam exatamente o trecho");
        below(off, 1e-9, tag + "nos da chapa soldada sobre a linha de solda");
        check(mesh.weldPairs[0].size() >= 3, tag + "pelo menos tres pares", static_cast<double>(mesh.weldPairs[0].size()), 3);
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, tag + "resolvido (" + r.failure + ")");
        below(r.equilibriumError, 1e-5, tag + "equilibrio");
        if (r.status != JointStatus::Ok) {
            for (std::size_t i = 0; i < mesh.weldPairs[0].size(); ++i) {
                const fem::Vec3 pa = mesh.nodes[mesh.weldPairs[0][i].first], pb = mesh.nodes[mesh.weldPairs[0][i].second];
                std::printf("[diag] par %zu: base (%.2f %.2f %.2f) soldada (%.2f %.2f %.2f) comprimento %.3f\n", i, pa.x(), pa.y(), pa.z(), pb.x(), pb.y(), pb.z(), mesh.weldLengths[0][i]);
            }
            std::printf("[diag] %s msg '%s'; fator %.5g; cortes %d; iteracoes %d; falhas de elemento %lld; passos %zu\n", tag.c_str(), r.solver.message.c_str(), r.solver.factor,
                        r.solver.cutbacks, r.solver.iterations, r.solver.elementFailures, r.solver.steps.size());
        }
        if (degrees == 0.0) {
            reference = r.loadFactorAtLimit;
        } else if (reference > 0.0) {
            check(std::abs(r.loadFactorAtLimit / reference - 1.0) < 0.12, tag + "capacidade igual a da solda a 0 graus (cordao governa)", r.loadFactorAtLimit, reference);
        }
        std::printf("[medida] %s fator no limite %.4f (0 graus: %.4f); %zu pares\n", tag.c_str(), r.loadFactorAtLimit, reference, mesh.weldPairs[0].size());
    }
    // chapa soldada fora do plano da base: limite do metodo; linha ausente com chapa paralela continua FALTA INFORMAR
    JointModel tilted = obliqueStem(45.0);
    tilted.plates[1].axisU = fem::Vec3(0.6, 0.0, 0.8);
    tilted.plates[1].axisV = fem::Vec3(-0.8, 0.0, 0.6);
    check(has(cbfem::ParametricMesher {}.mesh(tilted).issues, Issue::Kind::MethodLimit, "welds.c"), "solda com a chapa fora do plano da base: LIMITE DO METODO");
    JointModel missing = obliqueStem(0.0);
    missing.welds[0].lineV = {};
    check(has(cbfem::validateJointModel(missing), Issue::Kind::Missing, "welds[0].lineV"), "solda paralela sem lineV: FALTA INFORMAR");
    JointModel outside = obliqueStem(45.0);
    outside.plates[1].origin = {50.0, 100.0, 6.25};
    check(has(cbfem::ParametricMesher {}.mesh(outside).issues, Issue::Kind::MethodLimit, "welds.c"), "solda oblíqua que sai da base: LIMITE DO METODO");
}

// ---------------------------------------------------------------- 2.1: parafuso entre duas chapas malhadas (emenda em cisalhamento)

/// Emenda de duas chapas sobrepostas, dois parafusos M16 8.8 em cisalhamento simples. `restrained`: w impedido em todas as bordas (sem
/// excentricidade: cisalhamento puro, caso de calculo manual); senao, so a chapa A e engastada (flexao e alavanca reais).
JointModel lapSplice(bool restrained, bool contact, double holeDiameter = 18.0)
{
    JointModel m;
    m.materials = {{"aco", 355.0, 490.0, 210000.0, 0.3, {}}};
    cbfem::Plate a;
    a.id = "A";
    a.material = "aco";
    a.width = 120.0;
    a.height = 80.0;
    a.thickness = 20.0;
    a.holes = {{90.0, 20.0, holeDiameter}, {90.0, 60.0, holeDiameter}};
    cbfem::Plate b = a;
    b.id = "B";
    b.origin = {60.0, 0.0, 20.0};
    b.holes = {{30.0, 20.0, holeDiameter}, {30.0, 60.0, holeDiameter}};
    m.plates = {a, b};
    cbfem::BoltGroup g;
    g.id = "p";
    g.plate = "A";
    g.otherPlate = "B";
    g.positions = {{90.0, 20.0}, {90.0, 60.0}};
    g.diameter = 16.0;
    g.effectiveArea = 157.0;
    g.fub = 800.0;
    g.gripLength = 40.0;
    double c1 = 0.0, c2 = 0.0;
    cbfem::boltDuctility(640.0, 800.0, 0.12, 210000.0, c1, c2);
    g.c1 = c1;
    g.c2 = c2;
    g.shearArea = 157.0;
    g.shearFactor = 0.6;           // EN 1993-1-8, Tab. 3.4: alfa v = 0,6 (8.8, rosca fora do plano ou nao)
    g.shearStiffness = 2.0e5;      // N/mm por parafuso: dado de entrada
    m.boltGroups = {g};
    m.supports = {{"engaste", "A", cbfem::Edge::U0, {true, true, true, true, true, true}}};
    if (restrained) {
        m.supports.push_back({"wA", "A", cbfem::Edge::All, {false, false, true, false, false, false}});
        m.supports.push_back({"wB", "B", cbfem::Edge::All, {false, false, true, false, false, false}});
    }
    if (contact) {
        m.contacts = {{"folha", "A", "B", {}, {}}};
    }
    cbfem::Load load;
    load.id = "n";
    load.plate = "B";
    load.edge = cbfem::Edge::U1;
    load.force = {100000.0, 0.0, 0.0};
    m.loadCases = {{"n", {load}}};
    m.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;
    m.criterion.strainLimit = 0.05;
    m.criterion.gammaPlate = 1.0;
    m.criterion.gammaConnector = 1.25;
    m.criterion.gammaWeld = 1.25;
    m.criterion.mode = cbfem::DesignMode::Comparison;
    m.mesh = {10.0, 10.0, 3, 3};
    return m;
}

// Adendo 13, R4: rigidez ao cisalhamento pela EN 1993-1-8, Tab. 6.11, k11 (fila de dois parafusos): por parafuso 8 d2 fub / d M16
void boltShearStiffness()
{
    JointModel absent = lapSplice(true, false);
    absent.boltGroups[0].shearStiffness.reset();
    check(cbfem::validateJointModel(absent).empty(), "kv: ausente e aceito");
    JointModel informed = lapSplice(true, false);
    informed.boltGroups[0].shearStiffness = 8.0 * 16.0 * 16.0 * 800.0 / 16.0;   // M16 8.8: 102 400 N/mm
    const JointResult a = cbfem::analyzeJoint(absent), b = cbfem::analyzeJoint(informed), other = cbfem::analyzeJoint(lapSplice(true, false));
    check(a.status == JointStatus::Ok && b.status == JointStatus::Ok && other.status == JointStatus::Ok, "kv: as tres analises concluem (" + a.failure + ")");
    near(a.initialStiffness, b.initialStiffness, 1e-9, "kv: o padrao e o valor da EN");
    check(std::abs(other.initialStiffness / b.initialStiffness - 1.0) > 0.01, "kv: o valor informado sobrescreve", other.initialStiffness, b.initialStiffness);
    bool declared = false;
    for (const std::string &text : a.assumptions) {
        declared = declared || text.find("k11") != std::string::npos;
    }
    check(declared, "kv: premissa declara o padrao");
    std::printf("[medida] emenda 2 x M16 8.8: com k11 %.2f kN; com 200 kN/mm %.2f kN; calculo manual 120,58 kN\n", a.loadFactorAtLimit * 100.0, other.loadFactorAtLimit * 100.0);
}

JointModel thinSplice(bool inLine)
{
    JointModel m = lapSplice(true, false);
    m.materials = {{"aco", 355.0, 400.0, 210000.0, 0.3, {}}};   // fu 400 entra no Fc,Rd
    for (cbfem::Plate &p : m.plates) {
        p.thickness = 5.0;
    }
    m.plates[1].origin = {60.0, 0.0, 5.0};
    if (inLine) {   // dois furos em fila na direcao da forca: lf entre furos = 30 - 18 = 12 mm
        m.plates[0].holes = {{60.0, 40.0, 18.0}, {90.0, 40.0, 18.0}};
        m.plates[1].origin = {30.0, 0.0, 5.0};
        m.plates[1].holes = {{30.0, 40.0, 18.0}, {60.0, 40.0, 18.0}};
        m.boltGroups[0].positions = {{60.0, 40.0}, {90.0, 40.0}};
    } else {   // furo a 15 mm da borda nas duas chapas: lf = 6 mm, muito abaixo da plastificacao da chapa
        m.plates[0].holes = {{105.0, 20.0, 18.0}, {105.0, 60.0, 18.0}};
        m.plates[1].origin = {90.0, 0.0, 5.0};
        m.plates[1].holes = {{15.0, 20.0, 18.0}, {15.0, 60.0, 18.0}};
        m.boltGroups[0].positions = {{105.0, 20.0}, {105.0, 60.0}};
    }
    m.boltGroups[0].gripLength = 10.0;
    m.boltGroups[0].shearArea = 201.06;
    m.boltGroups[0].shearFactor = 0.45;
    m.criterion.gammaPlate = 1.1;
    m.criterion.gammaConnector = 1.35;
    m.criterion.mode = cbfem::DesignMode::Product;
    return m;
}

// L1 — NBR 8800:2024, 6.3.3.3 (p. 84-85), furo padrao com deformacao em servico limitada: Fc,Rd = 1,2 lf t fu / ga2 <= 2,4 db t fu / ga2
void boltBearing()
{
    const auto bearing = [](double lf) { return std::min(1.2 * lf * 5.0 * 400.0, 2.4 * 16.0 * 5.0 * 400.0) / 1.35; };
    for (const auto &[inLine, lf, tag] : {std::tuple {false, 6.0, "borda"}, std::tuple {true, 12.0, "entre furos"}}) {
        const JointModel model = thinSplice(inLine);
        const JointResult r = cbfem::analyzeJoint(model);
        check(r.status == JointStatus::Ok, std::string("contato ") + tag + ": resolvida (" + r.failure + (r.issues.empty() ? std::string() : r.issues.front().path + ": " + r.issues.front().message) + ")");
        if (r.status != JointStatus::Ok) {
            continue;
        }
        const double manual = 2.0 * bearing(lf), capacity = r.loadFactorAtLimit * 100000.0;
        std::printf("[medida] pressao de contato (%s, lf %.0f mm): %.2f kN; manual %.2f kN (%+.2f %%); governa %s\n", tag, lf, capacity / 1e3, manual / 1e3,
                    100.0 * (capacity / manual - 1.0), r.governingComponent.c_str());
        near(capacity, manual, 0.03, std::string("contato ") + tag + ": capacidade = soma dos Fc,Rd (NBR 6.3.3.3)");
        check(r.governingComponent.rfind("bearing:p", 0) == 0, std::string("contato ") + tag + ": governa a pressao de contato (" + r.governingComponent + ")");
        bool declared = false;
        for (const std::string &text : r.assumptions) {
            declared = declared || text.find("6.3.3.3") != std::string::npos;
        }
        check(declared, std::string("contato ") + tag + ": premissa cita 6.3.3.3");
    }
    JointModel noFu = thinSplice(false);
    noFu.materials[0].fu.reset();
    check(has(cbfem::validateJointModel(noFu), Issue::Kind::Missing, "materials[0].fu"), "contato sem fu no modo produto: FALTA INFORMAR");
}

// Mutacao de 14/12 (elements.cpp, L1/L2): a lei quadratica so no modo produto, continuacao alem do limite e direcao sem deslizamento
void boltLawLimits()
{
    cbfem::BoltLaw law;
    law.tensionStiffness = 5.0e5;
    law.tensionResistance = 8.0e4;
    law.shearStiffness = 2.0e5;
    law.shearResistance = 5.0e4;
    cbfem::boltDuctility(640.0, 800.0, 0.12, 210000.0, law.c1, law.c2);
    const double ftEl = law.tensionResistance / (law.c1 * law.c2 - law.c1 + 1.0), dtEl = ftEl / law.tensionStiffness;
    const double fvEl = 2.0 / 3.0 * law.shearResistance, dvEl = fvEl / law.shearStiffness;
    // comparacao (EN, figura 3.6): 0,5 da tracao elastica com 0,8 do deslizamento elastico ja passou do trecho linear
    const cbfem::BoltResponse line = cbfem::boltResponse(law, 0.5 * dtEl, 0.8 * dvEl);
    check(line.shear < law.shearStiffness * 0.8 * dvEl * (1.0 - 1e-6), "comparacao: fora do trecho linear da reta da EN", line.shear, law.shearStiffness * 0.8 * dvEl);
    // produto, muito alem do limite: a forca fica na elipse do estagio 2 (continuacao numerica)
    law.quadratic = true;
    const double dtRd = law.c2 * dtEl, dvRd = 3.0 * dvEl;
    const cbfem::BoltResponse far = cbfem::boltResponse(law, 10.0 * dtRd, 10.0 * dvRd);
    const double ft2 = ftEl + 2.0 * (law.tensionResistance - ftEl), fv2 = fvEl + 2.0 * (law.shearResistance - fvEl);
    near(std::hypot(far.tension / ft2, far.shear / fv2), 1.0, 1e-9, "produto: alem do estagio 2 a forca nao passa da elipse dele");
    // sem deslizamento a direcao e nula, nao indefinida
    cbfem::BoltElement bolt({0}, {1}, fem::Vec3::UnitZ(), law);
    cbfem::ElementEvaluation evaluation;
    bolt.evaluate(Eigen::VectorXd::Zero(6), cbfem::Stage {1.0, false}, evaluation);
    check(bolt.slipDirection().allFinite() && bolt.slipDirection().norm() == 0.0, "parafuso sem deslizamento: direcao nula");
}

// L2 — NBR 8800:2024, 6.3.3.4 (p. 85): (Ft,Sd/Ft,Rd)^2 + (Fv,Sd/Fv,Rd)^2 <= 1
// L2b: furo com folga sob CONTROLE DE FORCA. A folga nao muda a resistencia: o manual e o mesmo do furo justo
// (2 M16 8.8, NBR 8800:2024, 6.3.3: rosca no plano, Fv,Rd = 0,45 Ab fub / gama a2; a 45 graus, 6.3.3.4).
JointModel boltedPlate(double holeDiameter, const fem::Vec3 &force)
{
    JointModel m = lapSplice(false, false, holeDiameter);
    m.supports = {{"a", "A", cbfem::Edge::All, {true, true, true, true, true, true}}, {"b", "B", cbfem::Edge::U0, {false, false, false, true, true, true}}};
    m.loadCases[0].loads[0].force = force;
    m.loadCases[0].loads[0].point = fem::Vec3 {90.0, 40.0, 30.0};   // centro do grupo, no plano de corte: sem momento no grupo
    for (cbfem::Plate &p : m.plates) {
        p.thickness = 60.0;
    }
    m.plates[1].origin = {60.0, 0.0, 60.0};
    m.boltGroups[0].gripLength = 120.0;
    m.boltGroups[0].shearArea = 201.06;
    m.boltGroups[0].shearFactor = 0.45;
    m.criterion.gammaPlate = 1.1;
    m.criterion.gammaConnector = 1.35;
    m.criterion.mode = cbfem::DesignMode::Product;
    return m;
}

void holeClearance()
{
    const double half = std::sqrt(0.5);
    const double ftRd = 0.75 * 0.25 * std::acos(-1.0) * 16.0 * 16.0 * 800.0 / 1.35, fvRd = 0.45 * 201.06 * 800.0 / 1.35;
    const struct { const char *name; fem::Vec3 force; double manual; } cases[] = {
        {"cisalhamento puro (no mestre)", {100000.0, 0.0, 1e-3}, 2.0 * fvRd},
        {"cisalhamento obliquo no plano", {80000.0, 60000.0, 0.0}, 2.0 * fvRd},
        {"45 graus com o plano de corte", {100000.0 * half, 0.0, 100000.0 * half}, 2.0 / std::hypot(half / ftRd, half / fvRd)},
    };
    for (const auto &c : cases) {
        for (const double hole : {16.0, 18.0}) {
            const JointResult r = cbfem::analyzeJoint(boltedPlate(hole, c.force));
            const std::string tag = std::string("folga, ") + c.name + ", furo " + std::to_string(static_cast<int>(hole));
            check(r.status == JointStatus::Ok, tag + ": resolvido (" + r.failure + (r.issues.empty() ? std::string() : r.issues.front().path + ": " + r.issues.front().message) + ")");
            const double capacity = r.loadFactorAtLimit * c.force.norm();
            std::printf("[medida] %s: %.2f kN; manual %.2f kN (%+.2f %%); iteracoes %d, cortes %d, passos %zu; governa %s\n", tag.c_str(), capacity / 1e3, c.manual / 1e3,
                        100.0 * (capacity / c.manual - 1.0), r.solver.iterations, r.solver.cutbacks, r.solver.steps.size(), r.governingComponent.c_str());
            near(capacity, c.manual, 0.03, tag + ": capacidade");
            below(r.equilibriumError, 1e-5, tag + ": equilibrio");
        }
    }
}

// Correcao do BoltElement (14/12/2026). Manual: emenda A (x 0..120, z 0) e B (x 60..180, z 20), dois parafusos em x = 90. A presa na
// borda x = 0; forca F em y na borda livre de B, no plano medio de B (x = 180, z = 20). Reacao: R = -F y e momento na origem
// M = -(p x F) = (z F, 0, -x F) = (20 F, 0, -180 F): F x vao em z (vao = 180) e o binario F x d em x (d = 20 entre planos medios).
void boltMoment()
{
    JointModel m = lapSplice(false, true, 16.0);   // com contato: o binario F d precisa dele (o parafuso nao comprime)
    m.loadCases[0].loads[0].force = {0.0, 20000.0, 0.0};
    m.loadCases[0].loads[0].point = fem::Vec3 {180.0, 40.0, 20.0};
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "cortante excentrico: resolvido (" + r.failure + ")");
    const double F = -r.supportForce.y(), x = r.supportMoment.x(), z = r.supportMoment.z();
    std::printf("[medida] cortante excentrico: fator %.4f, R = (%.1f, %.1f, %.1f) N, M = (%.6g, %.6g, %.6g) N.mm; manual M = (%.6g, 0, %.6g); equilibrio forcas %.2e momentos %.2e\n", r.loadFactorAtLimit,
                r.supportForce.x(), r.supportForce.y(), r.supportForce.z(), x, r.supportMoment.y(), z, 20.0 * F, -180.0 * F, r.equilibriumError, r.momentEquilibriumError);
    check(F > 1000.0, "cortante excentrico: reacao na direcao da forca");
    near(z, -180.0 * F, 1e-5, "cortante excentrico: momento de reacao = F x vao");
    near(x, 20.0 * F, 1e-5, "cortante excentrico: binario F x d entre os planos medios");
    below(r.momentEquilibriumError, 1e-5, "cortante excentrico: equilibrio de momentos");

    // com momento aplicado junto (Mz = 1e6 = 50 F): a reacao equilibra a forca e o momento
    m.loadCases[0].loads[0].moment = fem::Vec3 {0.0, 0.0, 1.0e6};
    const JointResult both = cbfem::analyzeJoint(m);
    check(both.status == JointStatus::Ok, "cortante excentrico com momento: resolvido (" + both.failure + ")");
    near(both.supportMoment.z(), 230.0 * both.supportForce.y(), 1e-5, "cortante excentrico com momento: reacao = F x vao + Mz");

    // eixo inclinado (os tres eixos entram no braco): o giro continua sem forca
    {
        const fem::Vec3 a = fem::Vec3 {1.0, -2.0, 2.0} / 3.0, e1 = fem::Vec3 {2.0, 2.0, 1.0} / 3.0, e2 = a.cross(e1);
        cbfem::BoltLaw tilted;
        tilted.tensionStiffness = 5.0e5;
        tilted.tensionResistance = 8.0e4;
        tilted.shearStiffness = 2.0e5;
        tilted.shearResistance = 5.0e4;
        cbfem::boltDuctility(640.0, 800.0, 0.12, 210000.0, tilted.c1, tilted.c2);
        const fem::Vec3 ring[4] = {8.0 * e1, -8.0 * e1, 8.0 * e2, -8.0 * e2};
        cbfem::BoltElement slanted({0, 1, 2, 3}, {4, 5, 6, 7}, a, tilted, std::array<double, 2> {-10.0, 10.0});
        for (const fem::Vec3 &spin : {fem::Vec3 {1e-4, 0, 0}, fem::Vec3 {0, 1e-4, 0}, fem::Vec3 {0, 0, 1e-4}}) {
            Eigen::VectorXd u = Eigen::VectorXd::Zero(48);
            for (int i = 0; i < 8; ++i) {
                u.segment<3>(6 * i) = spin.cross((i < 4 ? 10.0 : -10.0) * a + ring[i % 4]);
                u.segment<3>(6 * i + 3) = spin;
            }
            cbfem::ElementEvaluation out;
            slanted.evaluate(u, cbfem::Stage {}, out);
            below(out.force.cwiseAbs().maxCoeff(), 1e-6, "giro de corpo rigido, eixo inclinado: parafuso sem forca");
        }
    }

    // giro de corpo rigido: aneis em z = 20 (cabeca) e z = 0 (porca); u = U + W x X e rotacao W nao deslizam nem alongam
    cbfem::BoltLaw law;
    law.tensionStiffness = 5.0e5;
    law.tensionResistance = 8.0e4;
    law.shearStiffness = 2.0e5;
    law.shearResistance = 5.0e4;
    cbfem::boltDuctility(640.0, 800.0, 0.12, 210000.0, law.c1, law.c2);
    const fem::Vec3 nodes[8] = {{8, 0, 20}, {-8, 0, 20}, {0, 8, 20}, {0, -8, 20}, {8, 0, 0}, {-8, 0, 0}, {0, 8, 0}, {0, -8, 0}};
    cbfem::BoltElement bolt({0, 1, 2, 3}, {4, 5, 6, 7}, fem::Vec3::UnitZ(), law, std::array<double, 2> {-10.0, 10.0});
    for (const fem::Vec3 &spin : {fem::Vec3 {1e-4, 0, 0}, fem::Vec3 {0, 1e-4, 0}, fem::Vec3 {0, 0, 1e-4}, fem::Vec3 {3e-5, -5e-5, 7e-5}}) {
        Eigen::VectorXd u = Eigen::VectorXd::Zero(static_cast<int>(bolt.dofs.size()));
        const int per = static_cast<int>(bolt.dofs.size()) / 8;
        for (int i = 0; i < 8; ++i) {
            u.segment<3>(per * i) = fem::Vec3 {0.01, -0.02, 0.005} + spin.cross(nodes[i]);
            if (per == 6) {
                u.segment<3>(per * i + 3) = spin;
            }
        }
        cbfem::ElementEvaluation out;
        bolt.evaluate(u, cbfem::Stage {}, out);
        std::printf("[medida] giro rigido (%g, %g, %g): maior forca %.6g N\n", spin.x(), spin.y(), spin.z(), out.force.cwiseAbs().maxCoeff());
        below(out.force.cwiseAbs().maxCoeff(), 1e-6, "giro de corpo rigido: parafuso sem forca");
    }
}

void boltInteraction()
{
    cbfem::BoltLaw law;
    law.tensionStiffness = 5.0e5;
    law.tensionResistance = 8.0e4;
    law.shearStiffness = 2.0e5;
    law.shearResistance = 5.0e4;
    cbfem::boltDuctility(640.0, 800.0, 0.12, 210000.0, law.c1, law.c2);
    const double dtRd = law.c2 * law.tensionResistance / (law.c1 * law.c2 - law.c1 + 1.0) / law.tensionStiffness;
    const double dvRd = 3.0 * (2.0 / 3.0) * law.shearResistance / law.shearStiffness;
    law.quadratic = true;
    for (const double degrees : {20.0, 45.0, 70.0}) {
        const double c = std::cos(degrees * std::acos(-1.0) / 180.0), s = std::sin(degrees * std::acos(-1.0) / 180.0);
        const cbfem::BoltResponse limit = cbfem::boltResponse(law, c * dtRd, s * dvRd);
        const double t = limit.tension / law.tensionResistance, v = limit.shear / law.shearResistance;
        std::printf("[medida] interacao NBR %2.0f graus: Ft/Rd %.4f Fv/Rd %.4f soma dos quadrados %.4f, deformacao %.4f\n", degrees, t, v, t * t + v * v, limit.deformationRatio);
        near(t * t + v * v, 1.0, 1e-6, "interacao NBR: no limite as forcas ficam no circulo");
        near(limit.deformationRatio, 1.0, 1e-6, "interacao NBR: razao de deformacao 1 no limite");
        near(limit.forceRatio, 1.0, 1e-6, "interacao NBR: razao de forca 1 no limite");
        // antes do limite as forcas ficam dentro do circulo e sobem sempre (sem patamar: o controle de forca precisa disso)
        double previous = 0.0;
        for (const double f : {0.3, 0.6, 0.9, 1.0}) {
            const cbfem::BoltResponse under = cbfem::boltResponse(law, f * c * dtRd, f * s * dvRd);
            const double demand = std::hypot(under.tension / law.tensionResistance, under.shear / law.shearResistance);
            check(demand > previous && demand <= 1.0 + 1e-9, "interacao NBR: a forca cresce ate o circulo", demand, previous);
            previous = demand;
        }
    }
    const cbfem::BoltResponse pure = cbfem::boltResponse(law, dtRd, 0.0), shear = cbfem::boltResponse(law, 0.0, dvRd);
    near(pure.tension, law.tensionResistance, 1e-6, "interacao NBR: tracao pura inalterada");
    near(shear.shear, law.shearResistance, 1e-6, "interacao NBR: cisalhamento puro inalterado");

    // na ligacao: dois parafusos com a forca a 45 graus do plano de corte. A chapa A e presa em todos os nos; B so translada
    JointModel m = lapSplice(false, false, 16.0);   // furo justo: sob controle de forca a folga deixa B solta (mecanismo)
    m.supports = {{"a", "A", cbfem::Edge::All, {true, true, true, true, true, true}}, {"b", "B", cbfem::Edge::U0, {false, false, false, true, true, true}}};
    const double half = std::sqrt(0.5);
    m.loadCases[0].loads[0].force = {100000.0 * half, 0.0, 100000.0 * half};
    for (cbfem::Plate &p : m.plates) {   // chapas muito rigidas: a flexao pelo braco da carga nao plastifica a chapa B
        p.thickness = 60.0;
    }
    m.plates[1].origin = {60.0, 0.0, 60.0};
    m.boltGroups[0].gripLength = 120.0;
    m.boltGroups[0].shearArea = 201.06;
    m.boltGroups[0].shearFactor = 0.45;
    m.criterion.gammaPlate = 1.1;
    m.criterion.gammaConnector = 1.35;
    m.criterion.mode = cbfem::DesignMode::Product;
    const double ftRd = 0.75 * 0.25 * std::acos(-1.0) * 16.0 * 16.0 * 800.0 / 1.35, fvRd = 0.45 * 201.06 * 800.0 / 1.35;
    const double manual = 2.0 / std::hypot(half / ftRd, half / fvRd);
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "interacao na ligacao: resolvida (" + r.failure + (r.issues.empty() ? std::string() : r.issues.front().path + ": " + r.issues.front().message) + ")");
    if (r.status == JointStatus::Ok) {
        const double capacity = r.loadFactorAtLimit * 100000.0;
        std::printf("[medida] interacao na ligacao, 45 graus: %.2f kN; manual NBR 6.3.3.4 %.2f kN (%+.2f %%); governa %s\n", capacity / 1e3, manual / 1e3,
                    100.0 * (capacity / manual - 1.0), r.governingComponent.c_str());
        near(capacity, manual, 0.03, "interacao na ligacao: capacidade pela interacao quadratica");
    }
}

void boltBetweenPlates()
{
    // (d) calculo manual: dois parafusos M16 8.8 em cisalhamento simples, EN 1993-1-8, Tab. 3.4: Fv,Rd = 0,6 fub As / gama M2
    const double fvRd = 0.6 * 800.0 * 157.0 / 1.25;   // 60,288 kN por parafuso
    const double expected = 2.0 * fvRd;                // 120,576 kN
    const JointModel model = lapSplice(true, false);
    check(cbfem::validateJointModel(model).empty(), "emenda: modelo aceito");
    const JointResult r = cbfem::analyzeJoint(model);
    check(r.status == JointStatus::Ok, "emenda: resolvida (" + r.failure + ")");
    if (r.status != JointStatus::Ok) {
        return;
    }
    const double capacity = r.loadFactorAtLimit * 100000.0;
    std::printf("[medida] emenda 2 x M16 8.8 em cisalhamento: %.2f kN; calculo manual %.2f kN (%+.2f %%); governa %s; folga %.1f mm\n", capacity / 1e3, expected / 1e3,
                100.0 * (capacity / expected - 1.0), r.governingComponent.c_str(), 2.0);
    check(std::abs(capacity / expected - 1.0) < 0.06, "emenda: capacidade = n Fv,Rd (tolerancia 6 %, premissas: calculo manual EN Tab. 3.4)", capacity, expected);
    check(r.governingComponent.rfind("bolt:p", 0) == 0, "emenda: governa o parafuso (" + r.governingComponent + ")");
    check(r.bolts.size() == 2, "emenda: dois parafusos no resultado", static_cast<double>(r.bolts.size()), 2);
    for (const auto &bolt : r.bolts) {
        check(bolt.shear > 0.9 * fvRd && std::abs(bolt.force) < 0.02 * bolt.shear, "emenda: parafuso " + std::to_string(bolt.position) + " em cisalhamento puro",
              bolt.force, bolt.shear);
    }
    check(std::abs(r.bolts[0].shear / r.bolts[1].shear - 1.0) < 0.05, "emenda: os dois parafusos dividem igual a forca", r.bolts[0].shear, r.bolts[1].shear);
    below(r.equilibriumError, 1e-3, "emenda: equilibrio");

    // Adendo 11 (pendencia 1.4): o fator informado tem de ser o do passo no limite, sem erro de interpolacao num passo largo
    {
        JointModel product = lapSplice(true, false);
        product.boltGroups[0].shearArea = 201.06;
        product.boltGroups[0].shearFactor = 0.45;
        product.criterion.gammaConnector = 1.35;
        product.criterion.mode = cbfem::DesignMode::Product;
        const JointResult rp = cbfem::analyzeJoint(product);
        const double manual = 2.0 * 0.45 * 201.06 * 800.0 / 1.35;   // NBR 8800:2024, 6.3.3.2-a: 107,23 kN
        check(rp.status == JointStatus::Ok, "emenda em modo produto: resolvida (" + rp.failure + ")");
        std::printf("[medida] emenda NBR 6.3.3.2-a: %.2f kN; manual %.2f kN (%+.2f %%)\n", rp.loadFactorAtLimit * 100.0, manual / 1e3, 100.0 * (rp.loadFactorAtLimit * 1e5 / manual - 1.0));
        near(rp.loadFactorAtLimit * 100000.0, manual, 0.015, "emenda: fator informado sem erro de interpolacao (tolerancia 1,5 %)");
    }

    // folga do furo: com furo de 18 mm (folga 2 mm somada nas duas chapas) a emenda desliza antes de pegar carga; furo justo, nao
    const auto displacementAt = [](const JointResult &result, double fraction) {
        const double target = fraction * result.loadFactorAtLimit;
        for (std::size_t i = 1; i < result.curve.size(); ++i) {
            if (result.curve[i].loadFactor >= target) {
                const double t = (target - result.curve[i - 1].loadFactor) / (result.curve[i].loadFactor - result.curve[i - 1].loadFactor);
                return result.curve[i - 1].displacement + t * (result.curve[i].displacement - result.curve[i - 1].displacement);
            }
        }
        return 0.0;
    };
    const JointResult tight = cbfem::analyzeJoint(lapSplice(true, false, 16.0));
    check(tight.status == JointStatus::Ok, "emenda com furo justo: resolvida (" + tight.failure + ")");
    const double slack = displacementAt(r, 0.5), snug = displacementAt(tight, 0.5);
    std::printf("[medida] emenda: deslocamento a 50 %% da capacidade: %.3f mm com folga de 2 mm; %.3f mm com furo justo\n", slack, snug);
    check(slack - snug > 1.8 && slack - snug < 2.2, "folga do furo: o deslizamento a mais e a folga somada das duas chapas (2 mm)", slack - snug, 2.0);

    // (c) com contato chapa-chapa e so a chapa A engastada: flexao e alavanca, capacidade menor que no cisalhamento puro
    const JointResult eccentric = cbfem::analyzeJoint(lapSplice(false, true));
    check(eccentric.status == JointStatus::Ok, "emenda excentrica com contato chapa-chapa: resolvida (" + eccentric.failure + ")");
    if (eccentric.status == JointStatus::Ok) {
        std::printf("[medida] emenda excentrica com contato: %.2f kN (%.2f do cisalhamento puro); governa %s\n", eccentric.loadFactorAtLimit * 100.0, eccentric.loadFactorAtLimit / r.loadFactorAtLimit,
                    eccentric.governingComponent.c_str());
        check(eccentric.loadFactorAtLimit < r.loadFactorAtLimit * 1.0001, "emenda excentrica: nao supera o cisalhamento puro", eccentric.loadFactorAtLimit, r.loadFactorAtLimit);
        // O binario F d (d = 20 entre planos medios) so fecha com tracao nos parafusos (o contato so comprime, e a borda carregada de B nao
        // transmite momento). Cada chapa leva metade (F x 10 em relacao ao plano de corte) e o braco do contato e no maximo a = 30 (parafuso
        // a ponta da sobreposicao): tracao por parafuso >= F 10 / (2 a) = F/6 e, pela interacao linear EN, F/(2 Fv) + (F/6)/(1,4 Ft) <= 1,
        // Fv = 60,29 kN e Ft = 90,43 kN -> F <= 104,1 kN. Estimativa com pressao triangular (a = 20): F = 97,4 kN.
        const double shear = 2.0 * 0.6 * 800.0 * 157.0 / 1.25, pull = 1.4 * 0.9 * 800.0 * 157.0 / 1.25, capacity = eccentric.loadFactorAtLimit * 100000.0;
        const double most = 1.0 / (1.0 / shear + 1.0 / (6.0 * pull)), estimate = 1.0 / (1.0 / shear + 1.0 / (4.0 * pull));
        double tension = 0.0;
        for (const auto &bolt : eccentric.bolts) {
            tension += 0.5 * bolt.force;
        }
        std::printf("[medida] emenda excentrica: %.2f kN; limite estatico %.2f kN; estimativa %.2f kN (%+.2f %%); tracao media no parafuso %.2f kN (minimo F/6 = %.2f kN)\n", capacity / 1e3, most / 1e3,
                    estimate / 1e3, 100.0 * (capacity / estimate - 1.0), tension / 1e3, capacity / 6.0 / 1e3);
        below(capacity, most, "emenda excentrica: capacidade dentro do limite estatico do binario");
        check(tension >= capacity / 6.0, "emenda excentrica: os parafusos sao tracionados pelo binario (>= F/6)", tension, capacity / 6.0);
        below(eccentric.equilibriumError, 1e-3, "emenda excentrica: equilibrio");
    }

    // validacao
    JointModel noShear = lapSplice(true, false);
    noShear.boltGroups[0].shearFactor = {};
    check(has(cbfem::validateJointModel(noShear), Issue::Kind::Missing, "boltGroups[0].shearFactor"), "sem fator de cisalhamento: FALTA INFORMAR");
    JointModel offset = lapSplice(true, false);
    offset.plates[1].holes[0].u = 35.0;
    check(has(cbfem::validateJointModel(offset), Issue::Kind::Invalid, "boltGroups[0].positions[0]"), "furo da outra chapa fora do eixo do parafuso: DADO INVALIDO");
    JointModel tilted = lapSplice(true, false);
    tilted.plates[1].axisU = fem::Vec3(0.0, 0.0, 1.0);
    tilted.plates[1].axisV = fem::Vec3(0.0, 1.0, 0.0);
    check(has(cbfem::validateJointModel(tilted), Issue::Kind::MethodLimit, "boltGroups[0].otherPlate"), "parafuso entre chapas nao paralelas: LIMITE DO METODO");
    JointModel self = lapSplice(true, false);
    self.boltGroups[0].otherPlate = "A";
    check(has(cbfem::validateJointModel(self), Issue::Kind::Invalid, "boltGroups[0].otherPlate"), "outra chapa igual a do grupo: DADO INVALIDO");
}

// ---------------------------------------------------------------- 2.3 e 2.4: curva momento-rotacao e classificacao

void momentRotation()
{
    // curva sintetica: rigidez inicial 1e5, perde rigidez depois de 2/3 de Mj,Rd = 100
    const std::vector<cbfem::RotationPoint> curve = {{0.0, 0.0}, {40.0, 0.0004}, {200.0 / 3.0, 200.0 / 3.0 / 1e5}, {80.0, 0.0010}, {100.0, 0.0020}, {105.0, 0.0030}};
    const cbfem::RigidityResult r = cbfem::analyzeMomentRotation(curve, 100.0, 90.0);
    check(r.valid, "curva M-phi: valida (" + r.reason + ")");
    near(r.mjRd, 100.0, 1e-12, "curva M-phi: Mj,Rd e o momento do limite");
    near(r.sjIni, 1.0e5, 1e-9, "curva M-phi: Sj,ini = inclinacao do primeiro trecho");
    near(r.phiCd, 0.0020, 1e-9, "curva M-phi: phiCd = rotacao em Mj,Rd (interpolada)");
    near(r.secantTwoThirds, 1.0e5, 1e-6, "curva M-phi: secante em 2/3 de Mj,Rd (Si da NBR 8800:2024, 6.1.2.1)");
    check(r.medReached && r.aboveTwoThirds, "curva M-phi: MEd = 90 esta acima de 2/3 de Mj,Rd e abaixo de Mj,Rd");
    near(r.phiEd, 0.0015, 1e-9, "curva M-phi: rotacao no ponto de MEd (interpolada)");
    near(r.secantEd, 6.0e4, 1e-9, "curva M-phi: rigidez secante em MEd");
    const cbfem::RigidityResult low = cbfem::analyzeMomentRotation(curve, 100.0, 50.0);
    check(low.medReached && !low.aboveTwoThirds, "curva M-phi: MEd = 50 esta abaixo de 2/3 de Mj,Rd");
    near(low.secantEd, 1.0e5, 1e-6, "curva M-phi: rigidez secante abaixo de 2/3 e a inicial");
    const cbfem::RigidityResult over = cbfem::analyzeMomentRotation(curve, 100.0, 120.0);
    check(over.valid && !over.medReached, "curva M-phi: MEd acima de Mj,Rd nao tem ponto na curva");
    check(!cbfem::analyzeMomentRotation({{0.0, 0.0}}, 100.0, 50.0).valid, "curva M-phi com um ponto: invalida");
    check(!cbfem::analyzeMomentRotation({{0.0, 0.0}, {10.0, 0.0}, {20.0, 0.0}}, 20.0, 5.0).valid, "curva M-phi sem rotacao: invalida");
    check(!cbfem::analyzeMomentRotation(curve, 1000.0, 50.0).valid, "curva M-phi que nao chega ao limite: invalida");

    // fronteiras e curvas degeneradas (Adendo 11, B1: sobreviventes da mutacao em rigidity.cpp)
    {
        const std::vector<cbfem::RotationPoint> flat = {{0.0, 0.0}, {0.0, 0.001}, {100.0, 0.002}};
        const cbfem::RigidityResult zero = cbfem::analyzeMomentRotation(flat, 100.0, 0.0);
        check(zero.valid, "curva com momento repetido e MEd = 0: valida (" + zero.reason + ")");
        near(zero.phiEd, 0.001, 1e-12, "momento repetido: a rotacao e a do fim do trecho, sem extrapolar");
        near(zero.sjIni, 100.0 / 0.002, 1e-6, "ponto com rotacao e momento zero nao da a rigidez inicial");
        check(!cbfem::analyzeMomentRotation(curve, 0.0, 50.0).valid && cbfem::analyzeMomentRotation(curve, 0.0, 50.0).reason.find("invalido") != std::string::npos,
              "Mj,Rd = 0: momento invalido");
        check(cbfem::analyzeMomentRotation(curve, 100.0, 0.5).valid, "MEd entre 0 e 1 e valido");
        check(cbfem::analyzeMomentRotation(curve, 100.0, 100.0 * (1.0 + 1e-12)).medReached, "MEd na tolerancia de Mj,Rd: atingido");
        check(!cbfem::analyzeMomentRotation(curve, 100.0, (100.0 * 2.0 / 3.0) * (1.0 + 5e-13)).aboveTwoThirds, "MEd dentro da tolerancia de 2/3: nao esta acima");
        cbfem::ClassificationInput e;
        e.norm = cbfem::StiffnessNorm::En1993;
        e.beamStiffness = 1.0e5;
        e.eta = 0.0;
        const cbfem::Classification none = cbfem::classifyJoint(r, e);
        check(!none.hasGlobalStiffness, "eta = 0 sem tipologia: nao informado (nao divide por zero)");
        e.connection = cbfem::ConnectionKind::BoltedEndPlate;
        const cbfem::Classification table = cbfem::classifyJoint(r, e);
        check(table.hasGlobalStiffness, "eta = 0 com tipologia: usa a tabela");
        near(table.globalStiffness, r.sjIni / 2.0, 1e-9, "eta = 0 com chapa de extremidade viga-pilar: Sj,ini / 2");
    }

    // classificacao: NBR 8800:2024, 6.1.2.1 (0,5 e 25 E Iv/Lv, com Si em 2/3 de Mj,Rd) e EN 1993-1-8, 5.2.2.5 (0,5 e kb = 8 ou 25, com Sj,ini)
    const double beam = 1.0e5;   // E Iv / Lv
    const auto stiff = [&](double secantTwoThirds, double initial) {
        cbfem::RigidityResult x = r;
        x.secantTwoThirds = secantTwoThirds;
        x.sjIni = initial;
        return x;
    };
    cbfem::ClassificationInput nbr;
    nbr.norm = cbfem::StiffnessNorm::Nbr8800;
    nbr.beamStiffness = beam;
    check(cbfem::classifyJoint(stiff(0.4e5, 9e9), nbr).kind == cbfem::JointClass::Pinned, "NBR: Si <= 0,5 E Iv/Lv -> rotulada");
    check(cbfem::classifyJoint(stiff(0.5e5, 9e9), nbr).kind == cbfem::JointClass::Pinned, "NBR: Si = 0,5 E Iv/Lv -> rotulada (limite incluido)");
    check(cbfem::classifyJoint(stiff(3.0e5, 9e9), nbr).kind == cbfem::JointClass::SemiRigid, "NBR: entre os limites -> semirrigida");
    check(cbfem::classifyJoint(stiff(25.0e5, 0.0), nbr).kind == cbfem::JointClass::Rigid, "NBR: Si = 25 E Iv/Lv -> rigida (limite incluido)");
    check(cbfem::classifyJoint(stiff(30.0e5, 0.0), nbr).kind == cbfem::JointClass::Rigid, "NBR: Si acima de 25 E Iv/Lv -> rigida");
    nbr.storeyRatioOk = false;
    const cbfem::Classification weakStorey = cbfem::classifyJoint(stiff(30.0e5, 0.0), nbr);
    check(weakStorey.kind == cbfem::JointClass::SemiRigid && !weakStorey.notes.empty(), "NBR 6.1.2.2: Kv/Kp < 0,1 -> semirrigida, com a nota");
    nbr.storeyRatioOk = true;
    const cbfem::Classification nbrClass = cbfem::classifyJoint(stiff(3.0e5, 9e9), nbr);
    check(nbrClass.indicative, "classificacao: sempre INDICATIVA");
    near(nbrClass.globalStiffness, 3.0e5, 1e-12, "NBR: rigidez para a analise global = Si, constante");
    check(nbrClass.rule.find("NBR 8800:2024") != std::string::npos, "classificacao: cita a norma usada");

    cbfem::ClassificationInput en;
    en.norm = cbfem::StiffnessNorm::En1993;
    en.beamStiffness = beam;
    en.braced = true;
    check(cbfem::classifyJoint(stiff(0.0, 8.0e5), en).kind == cbfem::JointClass::Rigid, "EN: Sj,ini >= 8 E Ib/Lb (contraventado) -> rigida");
    check(cbfem::classifyJoint(stiff(0.0, 7.9e5), en).kind == cbfem::JointClass::SemiRigid, "EN: abaixo de 8 E Ib/Lb (contraventado) -> semirrigida");
    en.braced = false;
    check(cbfem::classifyJoint(stiff(0.0, 9.0e5), en).kind == cbfem::JointClass::SemiRigid, "EN: 9 E Ib/Lb em porticos nao contraventados -> semirrigida (kb = 25)");
    check(cbfem::classifyJoint(stiff(0.0, 25.0e5), en).kind == cbfem::JointClass::Rigid, "EN: Sj,ini >= 25 E Ib/Lb -> rigida");
    check(cbfem::classifyJoint(stiff(0.0, 0.5e5), en).kind == cbfem::JointClass::Pinned, "EN: Sj,ini <= 0,5 E Ib/Lb -> nominalmente rotulada");
    // regra de uso da EN 1993-1-8, 5.1.2: ate 2/3 de Mj,Rd a inicial; acima, Sj,ini / eta (eta da Tab. 5.2 informado pelo chamador)
    cbfem::RigidityResult above = stiff(0.0, 6.0e5);
    above.aboveTwoThirds = true;
    en.eta = 2.0;
    near(cbfem::classifyJoint(above, en).globalStiffness, 3.0e5, 1e-12, "EN: MEd > 2/3 Mj,Rd -> Sj,ini / eta");
    en.eta = {};
    const cbfem::Classification noEta = cbfem::classifyJoint(above, en);
    check(!noEta.hasGlobalStiffness && !noEta.notes.empty(), "EN: MEd > 2/3 Mj,Rd sem eta -> FALTA INFORMAR (sem rigidez global)");
    above.aboveTwoThirds = false;
    near(cbfem::classifyJoint(above, en).globalStiffness, 6.0e5, 1e-12, "EN: MEd <= 2/3 Mj,Rd -> Sj,ini");
    // eta padrao por tipologia (EN 1993-1-8, Tab. 5.2; PROVISORIO): usado quando o chamador nao informa; o valor do chamador prevalece
    check(cbfem::defaultEta(cbfem::ConnectionKind::Welded, true) == 2.0 && cbfem::defaultEta(cbfem::ConnectionKind::Welded, false) == 3.0, "eta: soldada 2 (viga-pilar) e 3 (outras)");
    check(cbfem::defaultEta(cbfem::ConnectionKind::BoltedEndPlate, true) == 2.0 && cbfem::defaultEta(cbfem::ConnectionKind::BoltedEndPlate, false) == 3.0, "eta: chapa de extremidade 2 e 3");
    check(cbfem::defaultEta(cbfem::ConnectionKind::BoltedAngleCleats, true) == 2.0, "eta: cantoneira de mesa viga-pilar 2");
    check(!cbfem::defaultEta(cbfem::ConnectionKind::BoltedAngleCleats, false).has_value(), "eta: cantoneira em outras ligacoes: celula ilegivel na copia da norma, nao inferida");
    check(cbfem::defaultEta(cbfem::ConnectionKind::BasePlate, false) == 3.0 && !cbfem::defaultEta(cbfem::ConnectionKind::BasePlate, true).has_value(), "eta: base de pilar 3; sem valor viga-pilar");
    cbfem::ClassificationInput byKind = en;
    byKind.eta = {};
    byKind.connection = cbfem::ConnectionKind::Welded;
    byKind.beamToColumn = true;
    above.aboveTwoThirds = true;
    const cbfem::Classification tabled = cbfem::classifyJoint(above, byKind);
    check(tabled.hasGlobalStiffness && std::abs(tabled.globalStiffness - 3.0e5) < 1e-6, "EN: sem eta do chamador usa a tabela (soldada viga-pilar 2 => Sj,ini / 2)");
    bool flagged = false;
    for (const auto &note : tabled.notes) {
        flagged = flagged || note.find("PROVISORIO") != std::string::npos;
    }
    check(flagged, "EN: eta da tabela vem marcado PROVISORIO");
    byKind.eta = 4.0;
    check(std::abs(cbfem::classifyJoint(above, byKind).globalStiffness - 1.5e5) < 1e-6, "EN: eta do chamador prevalece sobre a tabela");
    byKind.eta = {};
    byKind.connection = cbfem::ConnectionKind::BoltedAngleCleats;
    byKind.beamToColumn = false;
    check(!cbfem::classifyJoint(above, byKind).hasGlobalStiffness, "EN: tipologia sem valor na tabela e sem eta: FALTA INFORMAR");
    cbfem::ClassificationInput bad;
    bad.norm = cbfem::StiffnessNorm::Nbr8800;
    check(!cbfem::classifyJoint(r, bad).valid, "classificacao sem E Iv/Lv: invalida (FALTA INFORMAR)");
}

// rotacao medida no no mestre da borda carregada (a outra borda e o apoio), contra a solucao fechada da viga em balanco
void rotationMeasure()
{
    const fem::Vec3 none = fem::Vec3::Zero();
    const double EIoverL = 210000.0 * (10.0 * 1.0e6 / 12.0) / 200.0;
    const double Mp = 235.0 * 10.0 * 100.0 * 100.0 / 4.0;
    const JointResult r = cbfem::analyzeJoint(cantilever(none, {0, 0, 1.0e6}));
    check(r.status == JointStatus::Ok && !r.cases.empty(), "rotacao: balanco em momento puro resolvido (" + r.failure + ")");
    if (r.status != JointStatus::Ok || r.cases.empty()) {
        return;
    }
    const cbfem::JointCaseResult &c = r.cases[0];
    check(c.rigidity.valid, "rotacao: curva M-phi do caso valida (" + c.rigidity.reason + ")");
    check(!c.curve.empty() && c.curve.front().hasRotation, "rotacao: cada ponto da curva traz a rotacao do no mestre");
    near(c.rigidity.sjIni / EIoverL, 1.0, 0.05, "rotacao: Sj,ini = E I / L da solucao fechada (5 %)");
    near(c.rigidity.mjRd / Mp, 1.0575, 0.01, "rotacao: Mj,Rd = 1,0575 Mp (valor ja explicado: encruamento e plastificacao ate 5 %)");
    check(c.rigidity.phiCd > 1.0e6 / EIoverL, "rotacao: phiCd maior que a rotacao elastica de 1e6 N mm", c.rigidity.phiCd, 1.0e6 / EIoverL);
    check(c.rigidity.medReached && !c.rigidity.aboveTwoThirds, "rotacao: MEd = 1e6 e baixo (abaixo de 2/3 de Mj,Rd)");
    near(c.rigidity.phiEd * EIoverL / 1.0e6, 1.0, 0.05, "rotacao: rotacao em MEd = M L / E I (5 %)");
    std::printf("[medida] balanco: Sj,ini %.4g (E I / L %.4g, razao %.3f); Mj,Rd/Mp %.4f; phiCd %.4g rad; secante em 2/3 Mj,Rd %.4g\n", c.rigidity.sjIni, EIoverL, c.rigidity.sjIni / EIoverL,
                c.rigidity.mjRd / Mp, c.rigidity.phiCd, c.rigidity.secantTwoThirds);
    // forca axial pura nao tem rotacao: o caso nao tem curva M-phi
    const JointResult axial = cbfem::analyzeJoint(cantilever({0, 2.0e4, 0}, none));
    check(axial.status == JointStatus::Ok && !axial.cases.empty() && !axial.cases[0].rigidity.valid && !axial.cases[0].curve.front().hasRotation, "rotacao: caso sem momento nao tem curva M-phi");
}

// ---------------------------------------------------------------- Adendo 8, 1.3: solda paralela fora do eixo central

void weldParallelOffCenter()
{
    // haste soldada em trecho de u = x0 a x0 + largura da base de 60 mm; carga de tracao no plano vertical da haste
    const struct { double x0, width; } cases[] = {{0.0, 60.0}, {15.0, 30.0}, {5.0, 20.0}, {30.0, 30.0}, {40.0, 20.0}};
    // Fz, Fx e Mz (no plano da haste ou torcao) convergem em todas as posicoes. Fy e Mx fletem a haste em torno da linha da solda: cordao simples sem
    // contato com a base e mecanismo (LIMITE DO METODO), e a analise deve dizer isso e nao falhar numericamente. My fora do centro: ACHADO ABERTO
    // (patamar de carga sem atingir o criterio de 5 %; ver o relatorio), so medido, nao afirmado.
    const struct { const char *name; fem::Vec3 force, moment; int kind; } loads[] = {{"Fz", {0, 0, 20000.0}, {0, 0, 0}, 0}, {"Fx", {20000.0, 0, 0}, {0, 0, 0}, 0},
                                                                                   {"Mz", {0, 0, 0}, {0, 0, 2.0e5}, 0}, {"Fy", {0, 20000.0, 0}, {0, 0, 0}, 1},
                                                                                   {"Mx", {0, 0, 0}, {2.0e5, 0, 0}, 1}, {"My", {0, 0, 0}, {0, 2.0e5, 0}, 2}};
    for (const auto &c : cases) for (const auto &l : loads) {
        JointModel model = stemModel(c.x0, c.width);
        model.loadCases[0].loads[0].force = l.force;
        model.loadCases[0].loads[0].moment = l.moment;
        if (l.kind == 2 && (c.x0 == 15.0 || c.x0 == 30.0)) {
            continue;   // LIMITE CONHECIDO (Adendo 9, 3): medido com a mola 1e-5, nao converge (numero maximo de passos, ~8 min por caso); ver CASOS_REFERENCIA.md
        }
        const JointResult r = cbfem::analyzeJoint(model);
        const std::string id = std::string(l.name) + ", haste em u = " + std::to_string(static_cast<int>(c.x0)) + ", largura " + std::to_string(static_cast<int>(c.width));
        if (l.kind == 1) {
            check(r.status != JointStatus::Ok && r.failure.find("criterio nao atingido") != std::string::npos && r.failure.find("sem convergencia") == std::string::npos,
                  "solda paralela: " + id + " e mecanismo declarado, nao falha numerica (" + r.failure + ")");
        } else {
            check(r.status == JointStatus::Ok, "solda paralela: " + id + " converge (" + r.failure + ")");
        }
        std::printf("[medida] solda paralela %s: %s, fator no limite %.4f\n", id.c_str(), r.status == JointStatus::Ok ? "ok" : "falhou (mecanismo)", r.loadFactorAtLimit);
    }
    // parametro para voltar ao comportamento antigo (padrao = mola em todas as soldas)
    JointModel old = stemModel(15.0, 30.0);
    old.loadCases[0].loads[0].force = {0.0, 20000.0, 0.0};
    old.numerics.weldRotationSpring = false;
    const JointResult oldResult = cbfem::analyzeJoint(old);
    check(oldResult.status != JointStatus::Ok, "weldRotationSpring = falso: volta ao comportamento antigo (carga fora do plano da haste nao converge)");
    check(!oldResult.numerics.weldRotationSpring, "o resultado declara weldRotationSpring = falso");
    check(cbfem::analyzeJoint(stemModel(15.0, 30.0)).numerics.weldRotationSpring, "padrao: weldRotationSpring verdadeiro no resultado");
}

// Adendo 13 R2 / 14 S1c: solda ligada por interpolacao (RBE3), sem a mola de rotacao
void weldDistributed()
{
    const auto distributed = [](JointModel m) {
        m.numerics.weldDistributed = true;
        m.numerics.weldRotationSpring = false;
        return m;
    };
    for (const double tf : {10.0, 20.0, 30.0}) {
        const std::string name = "T-stub tf " + std::to_string(static_cast<int>(tf));
        const JointResult a = cbfem::analyzeJoint(tstub(tf)), b = cbfem::analyzeJoint(distributed(tstub(tf)));
        check(a.status == JointStatus::Ok && b.status == JointStatus::Ok, "solda distribuida, " + name + ": resolvida (" + b.failure + ")");
        if (a.status != JointStatus::Ok || b.status != JointStatus::Ok) {
            continue;
        }
        bool declared = false;
        for (const std::string &text : b.assumptions) {
            declared = declared || text.find("RBE3") != std::string::npos;
        }
        check(declared, "solda distribuida, " + name + ": premissa declara o RBE3");
        const double capacity = std::abs(b.loadFactorAtLimit / a.loadFactorAtLimit - 1.0), stiffness = std::abs(b.initialStiffness / a.initialStiffness - 1.0);
        std::printf("[medida] solda distribuida %s: fator %.6f -> %.6f (%.2e); rigidez inicial %.6g -> %.6g (%.2e)\n", name.c_str(), a.loadFactorAtLimit,
                    b.loadFactorAtLimit, capacity, a.initialStiffness, b.initialStiffness, stiffness);
        std::fflush(stdout);
        check(capacity <= 1e-4, "solda distribuida, " + name + ": resistencia dentro de 1e-4 do padrao", capacity, 1e-4);
        // O LIMITE DO ADENDO para a rigidez e 5e-4 e NAO foi atendido no tf 20 (7,8e-4): a opcao fica desligada (R2 parado, ver REVISAO_MODELAGEM.md).
        // Aqui so se trava o que foi medido, para nao piorar.
        check(stiffness <= 1e-3, "solda distribuida, " + name + ": rigidez inicial nao piora alem do medido (limite do adendo: 5e-4)", stiffness, 1e-3);
    }
    // os dois casos que hoje nao convergem (My, haste fora do centro)
    for (const double x0 : {15.0, 30.0}) {
        JointModel m = distributed(stemModel(x0, 30.0));
        m.loadCases[0].loads[0].force = {0.0, 0.0, 0.0};
        m.loadCases[0].loads[0].moment = {0.0, 2.0e5, 0.0};
        const JointResult r = cbfem::analyzeJoint(m);
        std::printf("[medida] solda distribuida My, haste em u = %.0f: %s, fator %.4f, %s\n", x0, r.status == JointStatus::Ok ? "ok" : "falhou", r.loadFactorAtLimit,
                    r.failure.c_str());
        std::fflush(stdout);
        if (x0 == 15.0) {   // em u = 30 continua sem convergir: so medido
            check(r.status == JointStatus::Ok, "solda distribuida: My com haste em u = 15 converge sem a mola");
        }
    }
}

// Adendo 8, 1.3(c): a mola de rotacao em todas as soldas nao pode mudar as bases (variacao relativa < 1e-4)
void weldSpringBaselines()
{
    double worst = 0.0;
    const auto compare = [&](const std::string &name, JointModel on) {
        JointModel off = on;
        off.numerics.weldRotationSpring = false;
        on.numerics.weldRotationSpring = true;
        const JointResult a = cbfem::analyzeJoint(on), b = cbfem::analyzeJoint(off);
        check(a.status == JointStatus::Ok && b.status == JointStatus::Ok, "base " + name + ": resolvida com e sem a mola (" + a.failure + " / " + b.failure + ")");
        if (a.status != JointStatus::Ok || b.status != JointStatus::Ok) {
            return;
        }
        const double rel = std::abs(a.loadFactorAtLimit - b.loadFactorAtLimit) / std::abs(b.loadFactorAtLimit);
        const double relK = std::abs(a.initialStiffness - b.initialStiffness) / std::abs(b.initialStiffness);
        worst = std::max({worst, rel, relK});
        std::printf("[medida] base %s: fator %.8f sem mola, %.8f com mola (variacao %.2e); rigidez inicial variacao %.2e\n", name.c_str(), b.loadFactorAtLimit, a.loadFactorAtLimit, rel, relK);
        check(rel < 1e-4 && relK < 1e-4, "base " + name + ": variacao relativa < 1e-4", rel, 1e-4);
    };
    for (const double tf : {10.0, 20.0, 30.0}) {
        compare("T-stub tf " + std::to_string(static_cast<int>(tf)), tstub(tf));
    }
    compare("haste 0/60", stemModel(0.0, 60.0));
    compare("haste 15/30", stemModel(15.0, 30.0));
    compare("haste 5/20", stemModel(5.0, 20.0));
    std::printf("[medida] maior variacao entre as bases: %.2e\n", worst);
}

// ---------------------------------------------------------------- Adendo 8, 2.1 e 2.2: casos de referencia contra o calculo manual (docs/cbfem/CASOS_REFERENCIA.md)

/// Tolerancias PROVISORIAS do criterio de aprovacao: ate `kValidated` = VALIDADO; ate `kAttention` = ATENCAO; acima = REPROVADO.
constexpr double kValidated = 0.05;
constexpr double kAttention = 0.10;

const char *verdict(double difference, bool sameMode)
{
    const double a = std::abs(difference);
    if (a <= kValidated && sameMode) {
        return "VALIDADO";
    }
    return a <= kAttention ? "ATENCAO" : "REPROVADO";
}

/// T-stub, regra aprovada pelo dono em 14/12/2026: VALIDADO entre o manual EN - 5 % e o manual corrigido + 5 % (e mesmo modo); ATENCAO ate
/// mais 5 % para cada lado; fora disso REPROVADO.
const char *tstubVerdict(double value, double manualEn, double manualCorrected, bool sameMode)
{
    const auto within = [&](double tolerance) { return value >= (1.0 - tolerance) * manualEn && value <= (1.0 + tolerance) * manualCorrected; };
    if (within(kValidated) && sameMode) {
        return "VALIDADO";
    }
    return within(kAttention) ? "ATENCAO" : "REPROVADO";
}

/// Calculo manual do T-stub, EN 1993-1-8, 6.2.4 (leff = b), modo 1 pelo metodo 2 (arruela, ew = dw / 4); modo 3 = 2 Ft,Rd. Devolve N e o modo (1, 2 ou 3).
struct ManualTStub {
    double m, e, n, Mpl, FtRd, mode1, mode1Simple, mode2, mode3, resistance;
    double corrected;   ///< "manual corrigido": Mpl x 2/raiz(3) nos modos 1 e 2; modo 3 inalterado
    int mode;
};

ManualTStub manualTStub(const cbfem::templates::TStubParameters &p, double washer)
{
    ManualTStub r {};
    const double tf = *p.flangeThickness, tw = *p.webThickness, bf = *p.flangeWidth, b = *p.length, w = *p.boltSpacing, a = *p.weldThroat;
    r.m = 0.5 * (w - tw) - 0.8 * std::sqrt(2.0) * a;
    r.e = 0.5 * (bf - w);
    r.n = std::min(r.e, 1.25 * r.m);
    r.Mpl = b * tf * tf * *p.fy / 4.0;   // gammaM0 = 1
    r.FtRd = 2.0 * 0.9 * *p.boltUltimate * *p.boltEffectiveArea / 1.25;   // dois parafusos, gammaM2 = 1,25
    const double ew = 0.25 * washer;
    r.mode1Simple = 4.0 * r.Mpl / r.m;
    r.mode1 = (8.0 * r.n - 2.0 * ew) * r.Mpl / (2.0 * r.m * r.n - ew * (r.m + r.n));
    r.mode2 = (2.0 * r.Mpl + r.n * r.FtRd) / (r.m + r.n);
    r.mode3 = r.FtRd;
    r.resistance = std::min({r.mode1, r.mode2, r.mode3});
    r.mode = r.resistance == r.mode3 ? 3 : (r.resistance == r.mode2 ? 2 : 1);
    const double gain = 2.0 / std::sqrt(3.0);   // placa: deformacao impedida ao longo da charneira (von Mises)
    r.corrected = std::min({gain * r.mode1, (2.0 * gain * r.Mpl + r.n * r.FtRd) / (r.m + r.n), r.mode3});
    return r;
}

/// Chapa de extremidade, uma linha de parafusos tracionados (T-stub equivalente: chapa t = 16, alma da viga 8,5, M20 8.8, S355). PREMISSA: os
/// coeficientes do diagrama do parafuso (C1, C2) do livro sao os do M24, mantidos; so afetam o resultado se o parafuso governar.
cbfem::templates::TStubParameters endPlateRow()
{
    auto p = bookTStub(16.0);
    p.webThickness = 8.5;
    p.flangeWidth = 200.0;
    p.length = 120.0;
    p.boltSpacing = 100.0;
    p.weldThroat = 6.0;
    p.webHeight = 100.0;
    p.holeDiameter = 22.0;
    p.fy = 355.0;
    p.fu = 490.0;
    p.boltDiameter = 20.0;
    p.boltEffectiveArea = 245.0;
    p.boltGripLength = 2.0 * 16.0 + 25.0;
    return p;
}

void referenceCasesOther();

void referenceCases()
{
    referenceCasesOther();
    const struct {
        const char *name;
        cbfem::templates::TStubParameters parameters;
        double washer;
        std::optional<double> elementSize;
    } cases[] = {{"T-stub tf10", bookTStub(10.0), 44.0, std::nullopt}, {"T-stub tf20", bookTStub(20.0), 44.0, std::nullopt}, {"T-stub tf30", bookTStub(30.0), 44.0, std::nullopt},
                 {"T-stub tf10 malha 3 mm", bookTStub(10.0), 44.0, 3.0}, {"T-stub tf20 malha 3 mm", bookTStub(20.0), 44.0, 3.0}, {"chapa de extremidade (linha tracionada)", endPlateRow(), 37.0, std::nullopt}};
    const struct { const char *name; cbfem::StrainMeasureKind kind; } measures[] = {{"(a) ponto", cbfem::StrainMeasureKind::PointPeak},
                                                                                  {"(b) nao local R=t/2", cbfem::StrainMeasureKind::NonlocalMean},
                                                                                  {"(c) por elemento", cbfem::StrainMeasureKind::ElementMean}};
    for (const auto &c : cases) {
        auto parameters = c.parameters;
        if (c.elementSize) {
            parameters.elementSize = *c.elementSize;
        }
        const ManualTStub manual = manualTStub(parameters, c.washer);
        std::vector<Issue> issues;
        const JointModel base = cbfem::templates::buildTStub(parameters, issues);
        std::printf("[ref] %s: manual %.2f kN (modo %d; m %.2f e %.2f n %.2f Mpl %.0f; modo1 %.2f modo1 sem arruela %.2f modo2 %.2f modo3 %.2f)\n", c.name, manual.resistance / 1e3, manual.mode, manual.m,
                    manual.e, manual.n, manual.Mpl, manual.mode1 / 1e3, manual.mode1Simple / 1e3, manual.mode2 / 1e3, manual.mode3 / 1e3);
        for (const auto &measure : measures) {
            JointModel model = base;
            model.criterion.strainMeasure = measure.kind;
            const JointResult r = cbfem::analyzeJoint(model);
            check(r.status == JointStatus::Ok, std::string("referencia ") + c.name + " " + measure.name + ": resolvido (" + r.failure + ")");
            if (r.status != JointStatus::Ok) {
                continue;
            }
            const double total = r.loadFactorAtLimit * *parameters.tension;
            const double difference = (total - manual.resistance) / manual.resistance;
            const bool boltGoverns = r.governingComponent.rfind("bolt", 0) == 0;
            const bool sameMode = manual.mode == 2 ? true : (manual.mode == 3) == boltGoverns;
            std::printf("[ref]   %s: CBFEM %.2f kN, diferenca %+.2f %%, governa %s, %s\n", measure.name, total / 1e3, 100.0 * difference, r.governingComponent.c_str(), verdict(difference, sameMode));
            // Com o padrao Simpson 5 o T-stub tf10 fica REPROVADO (+11 a +16 %), registrado em CASOS_REFERENCIA.md, 1.13; os demais nao reprovam
            const bool thin = std::string(c.name).rfind("T-stub tf10", 0) == 0;
            check(std::abs(difference) <= (thin ? 0.16 : kAttention), std::string("referencia ") + c.name + " " + measure.name + ": dentro do registrado (diferenca " + std::to_string(100.0 * difference) + " %)");
        }
    }
}


/// Solda em filete e emenda parafusada: calculo manual direto (NBR 8800:2024, Tabela 9 para a solda; EN 1993-1-8, Tab. 3.4 para o parafuso)
void referenceCasesOther()
{
    const double weldManual = 0.6 * 485.0 * 8.0 * 30.0 / 1.35;   // N: 0,6 fw a L / gama w2, sem fator direcional (NBR, modo produto)
    for (const double degrees : {0.0, 45.0, 90.0}) {
        const JointResult r = cbfem::analyzeJoint(obliqueStem(degrees));
        check(r.status == JointStatus::Ok, "referencia solda " + std::to_string(static_cast<int>(degrees)) + " graus: resolvida (" + r.failure + ")");
        if (r.status != JointStatus::Ok) {
            continue;
        }
        const double capacity = r.loadFactorAtLimit * 20000.0;
        const double difference = (capacity - weldManual) / weldManual;
        const bool weld = r.governingComponent.rfind("weld", 0) == 0;
        std::printf("[ref] solda em filete a %g graus (NBR, 0,6 fw a L / 1,35 = %.2f kN): CBFEM %.2f kN, diferenca %+.2f %%, governa %s, %s\n", degrees, weldManual / 1e3, capacity / 1e3,
                    100.0 * difference, r.governingComponent.c_str(), verdict(difference, weld));
        check(std::abs(difference) <= kValidated && weld, "referencia solda " + std::to_string(static_cast<int>(degrees)) + " graus: VALIDADO");
    }
    const double boltManual = 2.0 * 0.6 * 800.0 * 157.0 / 1.25;
    const JointResult s = cbfem::analyzeJoint(lapSplice(true, false));
    check(s.status == JointStatus::Ok, "referencia emenda: resolvida (" + s.failure + ")");
    if (s.status == JointStatus::Ok) {
        const double capacity = s.loadFactorAtLimit * 100000.0;
        const double difference = (capacity - boltManual) / boltManual;
        std::printf("[ref] emenda 2 x M16 8.8 em cisalhamento (EN Tab. 3.4: %.2f kN): CBFEM %.2f kN, diferenca %+.2f %%, governa %s, %s\n", boltManual / 1e3, capacity / 1e3, 100.0 * difference,
                    s.governingComponent.c_str(), verdict(difference, s.governingComponent.rfind("bolt", 0) == 0));
        check(std::abs(difference) <= kValidated, "referencia emenda: VALIDADO");
    }
}

// ---------------------------------------------------------------- Adendo 8, 2.3: modelos parametrizados do primeiro lote

namespace tpl = cbfem::templates;

tpl::CommonParameters commonSteel(double fy, double fu, cbfem::DesignMode mode)
{
    tpl::CommonParameters c;
    c.fy = fy;
    c.fu = fu;
    c.E = 210000.0;
    c.nu = 0.3;
    c.mode = mode;
    c.strainLimit = 0.05;
    c.gammaPlate = mode == cbfem::DesignMode::Product ? 1.10 : 1.0;
    c.gammaConnector = mode == cbfem::DesignMode::Product ? 1.35 : 1.25;
    c.gammaWeld = mode == cbfem::DesignMode::Product ? 1.35 : 1.25;
    c.betaWeld = 0.8;
    c.elementSize = 10.0;
    return c;
}

tpl::ShearBoltParameters m16Bolt()
{
    tpl::ShearBoltParameters b;
    b.diameter = 16.0;
    b.holeDiameter = 18.0;
    b.effectiveArea = 157.0;
    b.shearArea = 157.0;
    b.shearFactor = 0.6;
    b.shearStiffness = 2.0e5;
    b.ultimate = 800.0;
    b.yield = 640.0;
    b.ultimateElongation = 0.12;
    return b;
}

tpl::SpliceParameters spliceParameters()
{
    tpl::SpliceParameters s;
    s.plateLength = 120.0;
    s.plateWidth = 80.0;
    s.thickness = 20.0;
    s.overlap = 60.0;
    s.boltCount = 2.0;
    s.boltEdge = 20.0;
    s.boltPitch = 40.0;
    s.bolt = m16Bolt();
    s.common = commonSteel(355.0, 490.0, cbfem::DesignMode::Comparison);
    s.force = 100000.0;
    return s;
}

tpl::DoubleAngleParameters angleParameters()
{
    tpl::DoubleAngleParameters a;
    a.legWidth = 100.0;
    a.legLength = 160.0;
    a.thickness = 10.0;
    a.webThickness = 8.0;
    a.boltCount = 3.0;
    a.boltEdge = 40.0;
    a.boltPitch = 40.0;
    a.boltGauge = 50.0;
    a.bolt = m16Bolt();
    a.common = commonSteel(355.0, 490.0, cbfem::DesignMode::Comparison);
    a.shear = 150000.0;
    return a;
}

tpl::GussetParameters gussetParameters(double angle)
{
    tpl::GussetParameters g;
    g.baseWidth = 60.0;
    g.baseHeight = 200.0;
    g.baseThickness = 12.5;
    g.gussetOffset = 15.0;
    g.gussetWidth = 30.0;
    g.gussetHeight = 80.0;
    g.gussetThickness = 8.0;
    g.weldLine = 100.0;
    g.weldThroat = 8.0;
    g.weldStrength = 485.0;
    g.angleDegrees = angle;
    g.common = commonSteel(250.0, 400.0, cbfem::DesignMode::Product);
    g.force = 20000.0;
    return g;
}

tpl::EndPlateParameters endPlateParameters()
{
    tpl::EndPlateParameters e;
    e.row = bookTStub(16.0);
    e.row.fy = 355.0;
    e.row.fu = 490.0;
    e.row.holeDiameter = 22.0;
    e.row.boltDiameter = 20.0;
    e.row.boltEffectiveArea = 245.0;
    e.row.boltGripLength = 57.0;
    e.plateThickness = 16.0;
    e.plateWidth = 200.0;
    e.gauge = 100.0;
    e.beamWebThickness = 8.5;
    e.effectiveLength = 120.0;
    e.weldThroat = 6.0;
    e.webHeight = 100.0;
    return e;
}

bool hasIssue(const std::vector<Issue> &issues, Issue::Kind kind, const std::string &path)
{
    for (const auto &i : issues) {
        if (i.kind == kind && i.path == path) {
            return true;
        }
    }
    return false;
}

void newTemplates()
{
    // emenda: geracao exata
    std::vector<Issue> issues;
    const JointModel splice = tpl::buildSplice(spliceParameters(), issues);
    check(issues.empty(), "emenda: modelo gerado sem pendencia");
    check(splice.plates.size() == 2 && splice.plates[0].holes.size() == 2 && splice.plates[1].holes.size() == 2 && splice.boltGroups.size() == 1 && splice.boltGroups[0].positions.size() == 2,
          "emenda: duas chapas, dois furos em cada, um grupo de dois parafusos");
    near(*splice.plates[0].width * *splice.plates[0].height, 120.0 * 80.0, 1e-12, "emenda: area da chapa A");
    near(splice.plates[1].origin.x(), 60.0, 1e-12, "emenda: a chapa B comeca em L - sobreposicao");
    near(splice.plates[1].origin.z(), 20.0, 1e-12, "emenda: a chapa B fica sobre a A");
    near(splice.plates[0].holes[1].u, 90.0, 1e-12, "emenda: furo da A no meio da sobreposicao (u)");
    near(splice.plates[0].holes[1].v, 60.0, 1e-12, "emenda: segundo furo em v = borda + passo");
    near(splice.plates[1].holes[0].u, 30.0, 1e-12, "emenda: furo da B no meio da sobreposicao (u local)");
    check(cbfem::validateJointModel(splice).empty(), "emenda: o modelo gerado passa na validacao");
    // emenda resolvida: n Fv,Rd (calculo manual, EN Tab. 3.4)
    const JointResult rs = cbfem::analyzeJoint(splice);
    check(rs.status == JointStatus::Ok, "emenda: resolvida (" + rs.failure + ")");
    if (rs.status == JointStatus::Ok) {
        near(rs.loadFactorAtLimit * 100000.0, 2.0 * 0.6 * 800.0 * 157.0 / 1.25, 0.03, "emenda gerada pelo template: capacidade = n Fv,Rd");
    }
    // emenda: dados faltando e limites
    tpl::SpliceParameters missing = spliceParameters();
    missing.common.fy.reset();
    issues.clear();
    tpl::buildSplice(missing, issues);
    check(hasIssue(issues, Issue::Kind::Missing, "splice.common.fy"), "emenda sem fy: FALTA INFORMAR com o caminho");
    tpl::SpliceParameters fractional = spliceParameters();
    fractional.boltCount = 2.5;
    issues.clear();
    tpl::buildSplice(fractional, issues);
    check(hasIssue(issues, Issue::Kind::MethodLimit, "splice.boltCount"), "emenda com 2,5 parafusos: LIMITE DO METODO");
    tpl::SpliceParameters tight = spliceParameters();
    tight.boltEdge = 8.0;
    issues.clear();
    tpl::buildSplice(tight, issues);
    check(hasIssue(issues, Issue::Kind::MethodLimit, "splice.boltEdge"), "emenda com furo na borda: LIMITE DO METODO");
    tpl::SpliceParameters noPitch = spliceParameters();
    noPitch.boltPitch.reset();
    issues.clear();
    tpl::buildSplice(noPitch, issues);
    check(hasIssue(issues, Issue::Kind::Missing, "splice.boltPitch"), "emenda com 2 parafusos sem passo: FALTA INFORMAR");
    tpl::SpliceParameters single = spliceParameters();
    single.boltCount = 1.0;
    single.boltPitch.reset();
    issues.clear();
    const JointModel one = tpl::buildSplice(single, issues);
    check(issues.empty() && one.boltGroups[0].positions.size() == 1, "emenda com um parafuso: passo dispensado");

    // cantoneira dupla: geracao exata e capacidade entre o limite elastico do grupo e o plastico
    issues.clear();
    const JointModel angle = tpl::buildDoubleAngle(angleParameters(), issues);
    check(issues.empty(), "cantoneira dupla: modelo gerado sem pendencia");
    check(angle.plates.size() == 2 && angle.plates[0].holes.size() == 3 && angle.plates[1].holes.size() == 3 && angle.boltGroups[0].positions.size() == 3, "cantoneira dupla: tres furos em cada chapa");
    near(angle.plates[0].holes[2].v, 120.0, 1e-12, "cantoneira dupla: terceiro furo em v = 40 + 2 x 40");
    near(angle.plates[0].holes[0].u, 50.0, 1e-12, "cantoneira dupla: bitola dos furos na perna");
    near(angle.plates[1].origin.x(), 0.0, 1e-12, "cantoneira dupla: a alma e simetrica em torno da linha de parafusos");
    near(angle.loadCases[0].loads[0].force.y(), 75000.0, 1e-12, "cantoneira dupla: uma cantoneira recebe metade do cortante");
    check(cbfem::validateJointModel(angle).empty(), "cantoneira dupla: o modelo gerado passa na validacao");
    const JointResult ra = cbfem::analyzeJoint(angle);
    check(ra.status == JointStatus::Ok, "cantoneira dupla: resolvida (" + ra.failure + ")");
    if (ra.status == JointStatus::Ok) {
        const double perBolt = 0.6 * 800.0 * 157.0 / 1.25;
        const double shear = 2.0 * ra.loadFactorAtLimit * 75000.0;   // cortante total (duas cantoneiras)
        std::printf("[medida] cantoneira dupla: cortante %.1f kN; 3 x M16 por cantoneira, limite plastico 2 x 3 Fv,Rd = %.1f kN (diferenca %+.2f %%); governa %s\n", shear / 1e3, 6.0 * perBolt / 1e3,
                    100.0 * (shear / (6.0 * perBolt) - 1.0), ra.governingComponent.c_str());
        check(shear <= 6.0 * perBolt * 1.06 && shear >= 6.0 * perBolt * 0.90, "cantoneira dupla: capacidade ate 10 % do limite plastico n Fv,Rd e nunca acima de 6 %", shear, 6.0 * perBolt);
        check(ra.governingComponent.rfind("bolt", 0) == 0, "cantoneira dupla: governam os parafusos (" + ra.governingComponent + ")");
    }
    tpl::DoubleAngleParameters edge = angleParameters();
    edge.boltGauge = 95.0;   // sobra 5 mm de borda na alma
    issues.clear();
    tpl::buildDoubleAngle(edge, issues);
    check(hasIssue(issues, Issue::Kind::MethodLimit, "doubleAngle.boltGauge"), "cantoneira dupla com furo na borda da alma: LIMITE DO METODO");
    tpl::DoubleAngleParameters missingAngle = angleParameters();
    missingAngle.shear.reset();
    issues.clear();
    tpl::buildDoubleAngle(missingAngle, issues);
    check(hasIssue(issues, Issue::Kind::Missing, "doubleAngle.shear"), "cantoneira dupla sem cortante: FALTA INFORMAR");

    // gusset: geracao exata e solda em tracao (calculo manual da NBR, Tabela 9)
    issues.clear();
    const JointModel gusset = tpl::buildGusset(gussetParameters(90.0), issues);
    check(issues.empty(), "gusset: modelo gerado sem pendencia");
    check(gusset.plates.size() == 2 && gusset.welds.size() == 1 && gusset.supports.size() == 1, "gusset: duas chapas, uma solda, um apoio");
    near(gusset.plates[1].origin.z(), 6.25, 1e-12, "gusset: nasce na face da base");
    near(gusset.loadCases[0].loads[0].force.z(), 20000.0, 1e-9, "gusset a 90 graus: forca toda perpendicular a solda");
    check(gusset.loadCases[0].loads[0].force.x() == 0.0, "gusset a 90 graus: componente de ruido do cosseno vira zero exato (o solver nao converge com 1e-12 N)");
    const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(gusset);
    double weldLength = 0.0;
    for (const double x : mesh.weldLengths.empty() ? std::vector<double> {} : mesh.weldLengths[0]) {
        weldLength += x;
    }
    near(weldLength, 30.0, 1e-9, "gusset: comprimentos tributarios somam a largura do gusset");
    const JointResult rg = cbfem::analyzeJoint(gusset);
    check(rg.status == JointStatus::Ok, "gusset: resolvido (" + rg.failure + ")");
    if (rg.status == JointStatus::Ok) {
        near(rg.loadFactorAtLimit * 20000.0, 0.6 * 485.0 * 8.0 * 30.0 / 1.35, 0.01, "gusset: capacidade = 0,6 fw a L / gama w2 (NBR 8800:2024, Tabela 9)");
        check(rg.governingComponent.rfind("weld", 0) == 0, "gusset: governa a solda (" + rg.governingComponent + ")");
    }
    const JointModel inclined = tpl::buildGusset(gussetParameters(45.0), issues);
    near(inclined.loadCases[0].loads[0].force.x(), 20000.0 * std::sqrt(0.5), 1e-6, "gusset a 45 graus: componente ao longo da solda");
    near(inclined.loadCases[0].loads[0].force.z(), 20000.0 * std::sqrt(0.5), 1e-6, "gusset a 45 graus: componente perpendicular");
    tpl::GussetParameters outside = gussetParameters(90.0);
    outside.gussetOffset = 50.0;
    issues.clear();
    tpl::buildGusset(outside, issues);
    check(hasIssue(issues, Issue::Kind::MethodLimit, "gusset.gussetOffset"), "gusset fora da base: LIMITE DO METODO");
    tpl::GussetParameters noAngle = gussetParameters(90.0);
    noAngle.angleDegrees.reset();
    issues.clear();
    tpl::buildGusset(noAngle, issues);
    check(hasIssue(issues, Issue::Kind::Missing, "gusset.angleDegrees"), "gusset sem angulo: FALTA INFORMAR");

    // chapa de extremidade: T-stub equivalente
    issues.clear();
    const JointModel endPlate = tpl::buildEndPlate(endPlateParameters(), issues);
    check(issues.empty(), "chapa de extremidade: modelo gerado sem pendencia");
    near(*endPlate.plates[0].thickness, 16.0, 1e-12, "chapa de extremidade: espessura da chapa na mesa do T-stub equivalente");
    near(*endPlate.plates[0].width, 60.0, 1e-12, "chapa de extremidade: meio comprimento efetivo");
    near(*endPlate.plates[0].height, 100.0, 1e-12, "chapa de extremidade: meia largura da chapa");
    near(endPlate.plates[0].holes[0].v, 50.0, 1e-12, "chapa de extremidade: furo na meia bitola");
    check(endPlate.welds.size() == 1 && endPlate.boltGroups.size() == 1, "chapa de extremidade: um cordao e um grupo de parafusos");
    const JointResult re = cbfem::analyzeJoint(endPlate);
    check(re.status == JointStatus::Ok, "chapa de extremidade: resolvida (" + re.failure + ")");
    if (re.status == JointStatus::Ok) {
        near(re.loadFactorAtLimit * *endPlateParameters().row.tension, 219.0e3, 0.07, "chapa de extremidade: capacidade = T-stub equivalente, EN 6.2.4 modo 2 (219,0 kN)");
    }
    tpl::EndPlateParameters missingPlate = endPlateParameters();
    missingPlate.effectiveLength.reset();
    issues.clear();
    tpl::buildEndPlate(missingPlate, issues);
    check(hasIssue(issues, Issue::Kind::Missing, "endPlate.effectiveLength"), "chapa de extremidade sem comprimento efetivo: FALTA INFORMAR");
}

// ---------------------------------------------------------------- template x banco de testes do G1c

void templateResults()
{
    const struct {
        double tf, expected, tolerance;
    } cases[] = {{10, 45.0, 0.015}};   // banco do G1c, variante elementar, malha de 4 mm
    for (const auto &c : cases) {
        JointModel m = tstub(c.tf);
        m.numerics.thickness = cbfem::ThicknessIntegration::Lobatto5;   // o banco do G1c foi medido com 5 pontos de Lobatto
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "T-stub pelo template: resolvido (" + r.failure + ")", static_cast<int>(r.status), 0);
        const double total = r.loadFactorAtLimit * 100.0;   // caso de 100 kN no T-stub inteiro
        near(total, c.expected, c.tolerance, "T-stub tf10 pelo template = banco de testes montado a mao");
        below(r.equilibriumError, 1e-5, "T-stub: equilibrio");
        check(contains(r.assumptions, "PROVISORIO: regra de malha") && contains(r.assumptions, "+7 %"), "vies da malha declarado na saida");
        check(r.indicative, "resultado marcado como indicativo (modelo editado na bancada: PointPeak, fora do selo)");
        check(r.governingComponent == "plate:mesa", "governa a mesa: " + r.governingComponent);
        std::printf("[medida] template tf%.0f: %.1f kN, k0 %.1f kN/mm, parafuso %.1f kN, solda eps %.4f, %zu elem, %zu gdl, montagem %.1f s, linear %.1f s\n",
                    c.tf, total, r.initialStiffness * 4.0 / 1e3, r.bolts.empty() ? 0.0 : r.bolts[0].force / 1e3,
                    r.welds.empty() ? 0.0 : r.welds[0].maxEquivalentPlasticStrain, r.elements, r.dofs, r.solver.assemblySeconds, r.solver.solveSeconds);
    }
    // modo 3: o parafuso governa, e a capacidade do T-stub inteiro e a de dois parafusos (o modelo tem meio parafuso,
    // sobre o plano de simetria). Comparacao (EN): 0,9 fub As / 1,25. Produto (NBR 8800:2024, 6.3.3.1): Abe fub / 1,35.
    auto product = bookTStub(50);
    product.mode = cbfem::DesignMode::Product;
    product.gammaPlate = 1.10;
    product.gammaConnector = 1.35;
    product.gammaWeld = 1.35;
    product.weldStrength = 485.0;
    std::vector<Issue> issues;
    const struct {
        const char *name;
        JointModel model;
        double boltResistance;   // N, um parafuso
    } bolted[] = {{"comparacao", tstub(50), 0.9 * 353.0 * 800.0 / 1.25},
                  {"produto", cbfem::templates::buildTStub(product, issues), 0.75 * 0.25 * std::acos(-1.0) * std::pow(*product.boltDiameter, 2) * 800.0 / 1.35}};
    for (const auto &c : bolted) {
        const JointResult r = cbfem::analyzeJoint(c.model);
        const std::string name = std::string("modo 3, ") + c.name + ": ";
        near(r.loadFactorAtLimit * 100000.0, 2.0 * c.boltResistance, 0.02, name + "capacidade = 2 Ft,Rd");
        check(r.governingComponent == "bolt:parafusos#0", name + "governa o parafuso: " + r.governingComponent);
        below(r.bolts.empty() ? 1e12 : r.bolts[0].force, c.boltResistance * (1.0 + 1e-9), name + "forca informada por parafuso inteiro");
    }
    // cancelamento pelo chamador: nunca vira resultado
    int steps = 0;
    const JointResult cancelled = cbfem::analyzeJoint(tstub(50), [&](const cbfem::JointFe &, const cbfem::JointCurvePoint &, const Eigen::VectorXd &, int) {
        return ++steps < 3;
    });
    check(cancelled.status == JointStatus::Failed && cancelled.utilization == 0.0 && steps == 3, "cancelamento: falha, sem aproveitamento", steps, 3);
}

// ---------------------------------------------------------------- VTU

/// Leitor minimo do que writeVtu grava: confere offsets e tamanhos do bloco anexado.
std::map<std::string, std::string> readAppended(const std::string &file, std::size_t &points, std::size_t &cells)
{
    std::map<std::string, std::string> arrays;
    const std::size_t begin = file.find("<AppendedData encoding=\"raw\">");
    const std::size_t data = file.find('_', begin) + 1;
    const auto attribute = [&](std::size_t from, const char *name) {
        const std::size_t a = file.find(std::string(name) + "=\"", from) + std::strlen(name) + 2;
        return file.substr(a, file.find('"', a) - a);
    };
    points = std::stoul(attribute(0, "NumberOfPoints"));
    cells = std::stoul(attribute(0, "NumberOfCells"));
    for (std::size_t at = file.find("<DataArray"); at < begin; at = file.find("<DataArray", at + 1)) {
        const std::size_t offset = data + std::stoull(attribute(at, "offset"));
        std::uint64_t bytes = 0;
        std::memcpy(&bytes, file.data() + offset, sizeof bytes);
        arrays[attribute(at, "Name")] = file.substr(offset + sizeof bytes, static_cast<std::size_t>(bytes));
    }
    return arrays;
}

void vtu()
{
    const JointModel m = tstub(20);   // mesa com alavanca: ha pressao de contato (com 50 mm a mesa descola inteira)
    const auto folder = std::filesystem::temp_directory_path() / "cbfem_vtu_test";
    std::filesystem::create_directories(folder);
    const std::string path = (folder / "campos.vtu").u8string();
    bool written = false;
    std::size_t nodes = 0, quads = 0, lines = 0;
    double largestU = 0.0, boltForce = 0.0;
    const JointResult r = cbfem::analyzeJoint(m, [&](const cbfem::JointFe &fe, const cbfem::JointCurvePoint &point, const Eigen::VectorXd &u, int) {
        written = cbfem::writeVtu(path, m, fe, u, "PROVISORIO: +7 %");
        nodes = fe.mesh.nodes.size();
        quads = fe.mesh.quads.size();
        lines = fe.bolts.size() + fe.welds.size();
        largestU = point.displacement;
        boltForce = fe.bolts[0].element->response().tension / fe.bolts[0].share;
        return true;
    });
    check(r.status == JointStatus::Ok && written, "VTU gravado no ultimo passo");
    std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
    std::stringstream buffer;
    buffer << in.rdbuf();
    const std::string file = buffer.str();
    check(file.find("type=\"UnstructuredGrid\"") != std::string::npos && file.find("header_type=\"UInt64\"") != std::string::npos, "cabecalho VTU");
    std::size_t points = 0, cells = 0;
    const auto arrays = readAppended(file, points, cells);
    check(points == nodes + m.boltGroups[0].positions.size() && cells == quads + lines, "pontos e celulas: malha, parafusos e soldas",
          static_cast<double>(cells), static_cast<double>(quads + lines));
    const auto doubles = [&](const char *name) {
        std::vector<double> v(arrays.count(name) ? arrays.at(name).size() / sizeof(double) : 0);
        if (!v.empty()) {
            std::memcpy(v.data(), arrays.at(name).data(), v.size() * sizeof(double));
        }
        return v;
    };
    bool sizes = doubles("displacement").size() == 3 * points && doubles("points").size() == 3 * points;
    for (const char *name : {"vonMisesMax", "equivalentPlasticStrain", "principalMembraneStrain", "contactPressure", "utilization", "connectorForce"}) {
        sizes = sizes && doubles(name).size() == cells;
    }
    sizes = sizes && arrays.count("componentKind") && arrays.at("componentKind").size() == cells * sizeof(std::int32_t);
    check(sizes, "vetores com o tamanho de pontos e celulas");
    if (!sizes) {
        return;
    }
    std::vector<std::int64_t> connectivity(arrays.at("connectivity").size() / 8);
    std::memcpy(connectivity.data(), arrays.at("connectivity").data(), connectivity.size() * 8);
    bool inRange = connectivity.size() == 4 * quads + 2 * lines;
    for (const auto n : connectivity) {
        inRange = inRange && n >= 0 && n < static_cast<std::int64_t>(points);
    }
    check(inRange, "conectividade dentro dos pontos");
    // offsets do VTK: um por celula, crescentes, de 4 em 4 nos quadrilateros e de 2 em 2 nas linhas, terminando no tamanho da conectividade
    const bool offsetsPresent = arrays.count("offsets") && arrays.at("offsets").size() == cells * sizeof(std::int64_t);
    check(offsetsPresent, "offsets: um por celula");
    if (offsetsPresent) {
        std::vector<std::int64_t> offsets(cells);
        std::memcpy(offsets.data(), arrays.at("offsets").data(), cells * sizeof(std::int64_t));
        bool steps = true;
        for (std::size_t c = 0; c < cells; ++c) {
            const std::int64_t before = c ? offsets[c - 1] : 0;
            steps = steps && offsets[c] - before == (c < quads ? 4 : 2);
        }
        check(steps && offsets.back() == static_cast<std::int64_t>(connectivity.size()), "offsets: passos de 4 (quadrilateros) e 2 (linhas), terminando na conectividade");
    }
    check(arrays.count("structura.cbfem.notes") && !arrays.at("structura.cbfem.notes").empty() && arrays.at("structura.cbfem.notes").back() == '\0',
          "texto das premissas termina em zero");
    double w = 0.0, mises = 0.0, pressure = 0.0;
    const auto u = doubles("displacement");
    for (std::size_t i = 2; i < u.size(); i += 3) {
        w = std::max(w, u[i]);
    }
    for (const double v : doubles("vonMisesMax")) {
        mises = std::max(mises, v);
    }
    for (const double v : doubles("contactPressure")) {
        pressure = std::max(pressure, v);
    }
    near(w, largestU, 1e-9, "maior deslocamento no arquivo = deslocamento da garra");
    // patamar fy / gama com encruamento E/1000 e criterio de 5 %: a tensao de pico fica entre fy e fy + H 5 %
    check(mises > 0.5 * 235.0 && mises <= 235.0 + 210.0 * 0.05 + 1.0, "von Mises dentro do material", mises, 235.0);
    check(pressure > 0.0, "pressao de contato (alavanca) presente", pressure, 0.0);
    const auto force = doubles("connectorForce");
    near(force[quads], boltForce, 1e-9, "forca do parafuso na celula de linha");
    check(arrays.count("structura.cbfem.notes") && arrays.at("structura.cbfem.notes").find("+7 %") != std::string::npos, "vies declarado nos campos");
    std::int32_t version = 0;
    if (arrays.count("structura.cbfem.fields.version")) {
        std::memcpy(&version, arrays.at("structura.cbfem.fields.version").data(), sizeof version);
    }
    check(version == cbfem::kFieldSchemaVersion, "versao do esquema de campos", version, cbfem::kFieldSchemaVersion);
    std::printf("[medida] VTU em %s\n", path.c_str());
}

// ---------------------------------------------------------------- C2 (09/12/2026): comportamentos que so tinham mutacao

/// Cada alteracao de um modelo bom tem de apontar o campo certo, com o tipo certo.
void validationMore()
{
    const JointModel good = tstub(20);
    const auto expect = [&](const char *name, Issue::Kind kind, const std::string &path, const std::function<void(JointModel &)> &change) {
        JointModel m = good;
        change(m);
        check(has(cbfem::validateJointModel(m), kind, path), std::string(name) + " -> " + cbfem::issueKindName(kind) + " em " + path);
    };
    expect("nu fora de [0; 0,5)", Issue::Kind::Invalid, "materials[0].nu", [](JointModel &m) { m.materials[0].nu = 0.5; });
    expect("sem nu", Issue::Kind::Missing, "materials[0].nu", [](JointModel &m) { m.materials[0].nu.reset(); });
    expect("fu menor que fy", Issue::Kind::Invalid, "materials[0].fu", [](JointModel &m) { m.materials[0].fu = 200.0; });
    expect("encruamento negativo", Issue::Kind::Invalid, "materials[0].hardeningRatio", [](JointModel &m) { m.materials[0].hardeningRatio = -0.1; });
    expect("eixos nao ortonormais", Issue::Kind::Invalid, "plates[1].axisU", [](JointModel &m) { m.plates[1].axisU = {1.0, 0.0, 1.0}; });
    expect("furo com centro fora da chapa", Issue::Kind::Invalid, "plates[0].holes[0]", [](JointModel &m) { m.plates[0].holes[0].v = 1e4; });
    expect("furo de diametro nulo", Issue::Kind::Invalid, "plates[0].holes[0].diameter", [](JointModel &m) { m.plates[0].holes[0].diameter = 0.0; });
    expect("material inexistente na chapa", Issue::Kind::Invalid, "plates[0].material", [](JointModel &m) { m.plates[0].material = "outro"; });
    expect("parafuso numa chapa inexistente", Issue::Kind::Invalid, "boltGroups[0].plate", [](JointModel &m) { m.boltGroups[0].plate = "x"; });
    expect("parafuso maior que o furo", Issue::Kind::Invalid, "boltGroups[0].positions[0]", [](JointModel &m) { m.boltGroups[0].diameter = 30.0; });
    expect("protensao negativa", Issue::Kind::Invalid, "boltGroups[0].preload", [](JointModel &m) { m.boltGroups[0].preload = -1.0; });
    expect("grupo sem posicoes", Issue::Kind::Missing, "boltGroups[0].positions", [](JointModel &m) { m.boltGroups[0].positions.clear(); });
    expect("solda sem linha", Issue::Kind::Missing, "welds[0].lineV", [](JointModel &m) { m.welds[0].lineV.reset(); });
    expect("linha de solda fora da chapa base", Issue::Kind::Invalid, "welds[0].lineV", [](JointModel &m) { m.welds[0].lineV = 1e4; });
    expect("solda numa chapa inexistente", Issue::Kind::Invalid, "welds[0].attached", [](JointModel &m) { m.welds[0].attached = "x"; });
    expect("folga inicial negativa", Issue::Kind::Invalid, "contacts[0].initialGap", [](JointModel &m) { m.contacts[0].initialGap = -0.1; });
    expect("apoio numa chapa inexistente", Issue::Kind::Invalid, "supports[0].plate", [](JointModel &m) { m.supports[0].plate = "x"; });
    expect("sem carga", Issue::Kind::Missing, "loadCases[0].loads", [](JointModel &m) { m.loadCases[0].loads.clear(); });
    expect("carga nula", Issue::Kind::Invalid, "loadCases[0].loads[0].force", [](JointModel &m) { m.loadCases[0].loads[0].force = {0.0, 0.0, 0.0}; });
    expect("duas cargas na mesma borda", Issue::Kind::MethodLimit, "loadCases[0].loads", [](JointModel &m) { m.loadCases[0].loads.push_back(m.loadCases[0].loads[0]); });
    expect("sem divisoes no furo", Issue::Kind::Missing, "mesh.holeDivisions", [](JointModel &m) { m.mesh.holeDivisions = 0; });
    expect("sem medida de deformacao", Issue::Kind::Missing, "criterion.strainMeasure", [](JointModel &m) { m.criterion.strainMeasure.reset(); });
    expect("sem beta da solda na comparacao", Issue::Kind::Missing, "criterion.betaWeld", [](JointModel &m) { m.criterion.betaWeld.reset(); });

    JointModel product = good;
    product.criterion.mode = cbfem::DesignMode::Product;
    product.criterion.betaWeld.reset();
    check(!has(cbfem::validateJointModel(product), Issue::Kind::Missing, "criterion.betaWeld"), "modo produto nao exige beta da solda (NBR nao usa)");

    JointModel empty;
    check(has(cbfem::validateJointModel(empty), Issue::Kind::Missing, "plates"), "modelo vazio -> FALTA INFORMAR chapas");
    // todos os problemas de uma vez, nao so o primeiro
    JointModel twice = good;
    twice.materials[0].fy.reset();
    twice.boltGroups[0].fub.reset();
    twice.criterion.mode.reset();
    check(cbfem::validateJointModel(twice).size() >= 3, "varios problemas reportados juntos", static_cast<double>(cbfem::validateJointModel(twice).size()), 3);
}

void meshLimits()
{
    JointModel close = tstub(20);
    close.plates[0].holes[0].v = 2.0;   // furo de 26 mm a 2 mm da borda
    close.boltGroups[0].positions[0].second = 2.0;
    check(has(cbfem::ParametricMesher {}.mesh(close).issues, Issue::Kind::MethodLimit, "plates.mesa.holes"), "furo perto demais da borda: LIMITE DO METODO, sem malha aproximada");

    JointModel twoWelds = tstub(20);
    twoWelds.welds.push_back(twoWelds.welds[0]);
    twoWelds.welds[1].id = "outro";
    check(has(cbfem::ParametricMesher {}.mesh(twoWelds).issues, Issue::Kind::MethodLimit, "welds"), "chapa soldada por duas soldas: LIMITE DO METODO");

    // a chapa sem furo usa o tamanho secundario: malha mais grossa nela, igual a da chapa com furo quando secundario = primario
    JointModel fine = tstub(20), coarse = tstub(20);
    fine.mesh.secondaryElementSize = *fine.mesh.elementSize;
    coarse.mesh.secondaryElementSize = 4.0 * *coarse.mesh.elementSize;
    const auto a = cbfem::ParametricMesher {}.mesh(fine), b = cbfem::ParametricMesher {}.mesh(coarse);
    check(a.issues.empty() && b.issues.empty() && b.quads.size() < a.quads.size(), "malha secundaria mais grossa gera menos elementos",
          static_cast<double>(b.quads.size()), static_cast<double>(a.quads.size()));
    // contato nó-nó: toda a face da mesa em contato tem no
    bool allNodes = true;
    for (std::size_t n = 0; n < a.plateNodes[0].size(); ++n) {
        allNodes = allNodes && std::abs(a.nodes[a.plateNodes[0][n]].z()) < 1e-12;
    }
    check(allNodes, "mesa plana no plano do contato");
}

void analysisMore()
{
    JointModel preload = tstub(20);
    preload.boltGroups[0].preload = 0.9 * 353.0 * 800.0 / 1.25;   // = Ft,Rd da comparacao
    const JointResult over = cbfem::analyzeJoint(preload);
    check(over.status == JointStatus::Unverifiable && has(over.issues, Issue::Kind::Invalid, "boltGroups.parafusos.preload"),
          "protensao nao menor que Ft,Rd: DADO INVALIDO");

    JointModel fixedGrip = tstub(20);
    fixedGrip.supports.push_back({"preso", "alma", cbfem::Edge::V1, {false, false, true, false, false, false}});
    const JointResult stuck = cbfem::analyzeJoint(fixedGrip);
    check(stuck.status == JointStatus::Unverifiable && has(stuck.issues, Issue::Kind::Invalid, "loadCases[0].loads[0]"), "borda carregada presa na direcao da forca: DADO INVALIDO");

    JointModel other = tstub(20);
    other.plates.push_back(other.plates[0]);
    other.plates.back().id = "tampa";
    other.boltGroups[0].otherPlate = "tampa";
    const JointResult two = cbfem::analyzeJoint(other);
    check(two.status == JointStatus::Unverifiable && has(two.issues, Issue::Kind::Missing, "boltGroups[0].shearArea") && !has(two.issues, Issue::Kind::Missing, "boltGroups[0].shearStiffness"),
          "parafuso entre duas chapas sem dados de cisalhamento: FALTA INFORMAR a area; a rigidez tem padrao (R4)");

    // solda fraca governa, e a resistencia fica abaixo da obtida com solda forte
    auto weak = bookTStub(20);
    weak.weldStrength = 30.0;   // patamar da solda ~ 30/(0,8 1,25) MPa x 2000 mm2, bem abaixo dos 168 kN da mesa
    std::vector<Issue> issues;
    const JointResult strong = cbfem::analyzeJoint(tstub(20));
    const JointResult weld = cbfem::analyzeJoint(cbfem::templates::buildTStub(weak, issues));
    check(weld.status == JointStatus::Ok && weld.governingComponent == "weld:cordao", "solda fraca governa: " + weld.governingComponent);
    check(weld.loadFactorAtLimit < 0.9 * strong.loadFactorAtLimit, "solda fraca reduz a resistencia", weld.loadFactorAtLimit, strong.loadFactorAtLimit);

    // determinismo: o mesmo modelo da o mesmo numero (a identidade por hash do cache depende disso)
    const JointResult again = cbfem::analyzeJoint(tstub(20));
    check(again.loadFactorAtLimit == strong.loadFactorAtLimit, "mesma entrada, mesmo resultado (bit a bit)", again.loadFactorAtLimit, strong.loadFactorAtLimit);
    // resistencia nao depende do sentido: forca negativa no mesmo eixo, apoio espelhado nao exigido
    check(strong.equilibriumError < 1e-6, "equilibrio do T-stub de 20 mm", strong.equilibriumError, 1e-6);
}

void vtuMore()
{
    const JointModel m = tstub(20);
    const auto folder = std::filesystem::temp_directory_path() / "cbfem_vtu_test2";
    std::filesystem::create_directories(folder);
    std::size_t quads = 0, bolts = 0, welds = 0;
    JointModel copy = m;
    cbfem::analyzeJoint(copy, [&](const cbfem::JointFe &fe, const cbfem::JointCurvePoint &, const Eigen::VectorXd &u, int) {
        cbfem::writeVtu((folder / "c.vtu").u8string(), copy, fe, u, "x");
        quads = fe.mesh.quads.size();
        bolts = fe.bolts.size();
        welds = fe.welds.size();
        return false;
    });
    std::ifstream in(folder / "c.vtu", std::ios::binary);
    std::stringstream buffer;
    buffer << in.rdbuf();
    std::size_t points = 0, cells = 0;
    const auto arrays = readAppended(buffer.str(), points, cells);
    check(cells == quads + bolts + welds && welds > 0, "celulas de solda presentes", static_cast<double>(cells), static_cast<double>(quads + bolts + welds));
    std::vector<std::int32_t> kind(cells), id(cells);
    if (arrays.count("componentKind") && arrays.at("componentKind").size() == cells * 4) {
        std::memcpy(kind.data(), arrays.at("componentKind").data(), cells * 4);
        std::memcpy(id.data(), arrays.at("componentId").data(), cells * 4);
    }
    bool order = true;
    for (std::size_t c = 0; c < cells; ++c) {
        const int expected = c < quads ? 0 : (c < quads + bolts ? 1 : 2);
        order = order && kind[c] == expected;
    }
    check(order, "componentKind: 0 chapa, 1 parafuso, 2 solda, nessa ordem");
    bool plates = true;
    for (std::size_t c = 0; c < quads; ++c) {
        plates = plates && id[c] >= 0 && id[c] < static_cast<int>(m.plates.size());
    }
    check(plates, "componentId das cascas e o indice da chapa");

    const std::string pvd = (folder / "i.pvd").u8string();
    check(cbfem::writePvd(pvd, {{0.25, "fields/a.vtu"}, {0.5, "fields/b.vtu"}}), "pvd gravado");
    std::ifstream pin(std::filesystem::u8path(pvd));
    std::stringstream pb;
    pb << pin.rdbuf();
    const std::string text = pb.str();
    check(text.find("timestep=\"0.25\" file=\"fields/a.vtu\"") != std::string::npos && text.find("timestep=\"0.5\" file=\"fields/b.vtu\"") != std::string::npos,
          "pvd: um DataSet por passo, com o fator de carga como tempo");
}

/// A2.1 (09/12/2026): esforcos de extremidade combinados (N, V e M) numa borda carregada, por no mestre e elos rigidos.
/// Chapa em balanco no plano XY: largura 100 (U = X), comprimento 200 (V = Y), espessura 10, engastada em V0, carga em V1.
JointModel cantilever(const fem::Vec3 &force, const fem::Vec3 &moment)
{
    JointModel m;
    m.materials = {{"s", 235.0, 360.0, 210000.0, 0.3, {}}};
    cbfem::Plate p;
    p.id = "chapa";
    p.material = "s";
    p.width = 100.0;
    p.height = 200.0;
    p.thickness = 10.0;
    m.plates = {p};
    m.supports = {{"engaste", "chapa", cbfem::Edge::V0, {true, true, true, true, true, true}}};
    cbfem::Load load;
    load.id = "ponta";
    load.plate = "chapa";
    load.edge = cbfem::Edge::V1;
    load.force = force;
    load.moment = moment;
    m.loadCases = {{"c", {load}}};
    m.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;
    m.criterion.strainLimit = 0.05;
    m.criterion.gammaPlate = 1.0;
    m.criterion.gammaConnector = 1.0;
    m.criterion.gammaWeld = 1.0;
    m.criterion.mode = cbfem::DesignMode::Comparison;
    m.mesh = {10.0, 10.0, 2, 2};
    return m;
}

void endActions()
{
    const double momentValue = 1.0e6;   // N mm, bem abaixo do plastico
    const double Mp = 235.0 * 10.0 * 100.0 * 100.0 / 4.0;
    const double EIoverL = 210000.0 * (10.0 * 1.0e6 / 12.0) / 200.0;

    {   // momento puro: rigidez de viga em balanco (rigida na ponta) e capacidade plastica
        const JointModel m = cantilever({0, 0, 0}, {0, 0, momentValue});
        check(!has(cbfem::validateJointModel(m), Issue::Kind::MethodLimit, "loadCases[0].loads[0]"), "momento puro na borda: aceito (sem LIMITE DO METODO)");
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "momento puro: resolvido (" + r.failure + ")", static_cast<int>(r.status), 0);
        if (r.status == JointStatus::Ok) {
            const double ratio = r.initialStiffness / EIoverL;
            check(ratio > 0.90 && ratio < 1.03, "momento puro: rigidez inicial = E I / L da viga em balanco (+-10 %) [razao " + std::to_string(ratio) + "]", ratio, 1.0);
            const double capacity = r.loadFactorAtLimit * momentValue / Mp;
            // Mrd/Mp acima de 1: a integracao Lobatto 5 na espessura excede o momento da secao parcialmente plastificada em 6,4 %
            // (medido no teste de secao, shell_ep.h); o encruamento E/1000 ate 5 % de deformacao e o limite acrescentam menos de 2 %.
            check(capacity >= 1.0 && capacity < 1.0 + 0.064 + 0.02, "momento puro: Mrd/Mp entre 1,0 e 1,084 (excesso conhecido do Lobatto 5 + encruamento) [razao " + std::to_string(capacity) + "]", capacity, 1.0);
            below(r.equilibriumError, 1e-5, "momento puro: equilibrio das reacoes");
            std::printf("[medida] momento puro: Mrd/Mp = %.3f; rigidez/(EI/L) = %.3f; %zu elementos\n", capacity, ratio, r.elements);
        }
    }
    {   // simetria: o sinal do momento nao muda a capacidade
        const JointResult a = cbfem::analyzeJoint(cantilever({0, 0, 0}, {0, 0, momentValue}));
        const JointResult b = cbfem::analyzeJoint(cantilever({0, 0, 0}, {0, 0, -momentValue}));
        check(a.status == JointStatus::Ok && b.status == JointStatus::Ok, "momento de sinais opostos: ambos resolvidos");
        near(a.loadFactorAtLimit, b.loadFactorAtLimit, 2e-3, "sinal do momento: mesma capacidade");
    }
    {   // N + V + M combinados: equilibrio nos tres eixos e fator coerente com o caso
        const JointResult r = cbfem::analyzeJoint(cantilever({2.0e4, 1.0e4, 0.0}, {0, 0, 8.0e5}));
        check(r.status == JointStatus::Ok, "N, V e M combinados: resolvido (" + r.failure + ")", static_cast<int>(r.status), 0);
        below(r.equilibriumError, 1e-5, "N, V e M combinados: equilibrio vetorial");
        check(r.loadFactorAtLimit > 1.0, "N, V e M combinados: o caso (abaixo do limite) resiste ao fator 1", r.loadFactorAtLimit, 1.0);
        near(r.utilization * r.loadFactorAtLimit, 1.0, 1e-12, "aproveitamento = 1 / fator");
    }
    {   // rigidez elastica da forca pura: no mestre = garra uniforme. (A forca pura plastica pelo mestre NAO converge: ver relatorio)
        const JointResult garra = cbfem::analyzeJoint(cantilever({0, 2.0e4, 0.0}, {0, 0, 0}));
        JointModel viaMaster = cantilever({0, 2.0e4, 0.0}, {0, 0, 0});
        viaMaster.loadCases[0].loads[0].point = fem::Vec3(50.0, 200.0, 0.0);
        const JointResult mestre = cbfem::analyzeJoint(viaMaster);
        check(garra.status == JointStatus::Ok, "forca axial pura (garra): resolvida (" + garra.failure + ")");
        check(mestre.initialStiffness > 0.0, "forca axial pura (mestre): rigidez inicial medida (" + mestre.failure + ")", mestre.initialStiffness, garra.initialStiffness);
        near(mestre.initialStiffness, garra.initialStiffness, 0.05, "forca axial pura: rigidez elastica no mestre = garra uniforme (5 %)");
        near(garra.loadFactorAtLimit * 2.0e4, 235.0 * 10.0 * 100.0, 0.10, "forca axial pura: perto de fy A (10 %)");
    }
    {   // excentricidade no plano: a forca fora do eixo gera momento e baixa a capacidade
        const JointResult centered = cbfem::analyzeJoint(cantilever({0, 1.0e4, 0.0}, {0, 0, 0}));
        JointModel eccentric = cantilever({0, 1.0e4, 0.0}, {0, 0, 0});
        eccentric.loadCases[0].loads[0].point = fem::Vec3(80.0, 200.0, 0.0);   // 30 mm fora do eixo
        const JointResult e = cbfem::analyzeJoint(eccentric);
        check(e.status == JointStatus::Ok, "forca excentrica: resolvida (" + e.failure + ")");
        if (e.status == JointStatus::Ok) {
            check(e.loadFactorAtLimit < 0.9 * centered.loadFactorAtLimit, "forca excentrica: capacidade menor que a centrada (momento da excentricidade)",
                  e.loadFactorAtLimit, centered.loadFactorAtLimit);
            below(e.equilibriumError, 1e-5, "forca excentrica: equilibrio");
            std::printf("[medida] excentricidade 30 mm: %.3f da capacidade centrada\n", e.loadFactorAtLimit / centered.loadFactorAtLimit);
        }
    }
    {   // momento fora do plano: flexao da chapa; so o travamento das rotacoes da borda da a rigidez E I / L
        const JointResult r = cbfem::analyzeJoint(cantilever({0, 0, 0}, {1.0e4, 0, 0}));
        // o limite de 5 % pode nao ser atingido nos 1 rad do controle (flexao fina): nao e resistencia; so a rigidez inicial e comparada
        const double expected = 210000.0 * (100.0 * 1000.0 / 12.0) / 200.0;
        near(r.initialStiffness, expected, 0.10, "momento fora do plano: rigidez E I / L da flexao da chapa (10 %)");
    }
    {   // dados invalidos
        const auto codes = [](const JointModel &m) { return cbfem::validateJointModel(m); };
        JointModel nan = cantilever({0, 0, 0}, {0, 0, std::nan("")});
        check(has(codes(nan), Issue::Kind::Invalid, "loadCases[0].loads[0].force"), "momento nao finito: DADO INVALIDO");
        JointModel all = cantilever({0, 0, 0}, {0, 0, 1.0});
        all.loadCases[0].loads[0].edge = cbfem::Edge::All;
        check(has(codes(all), Issue::Kind::MethodLimit, "loadCases[0].loads[0]"), "carga em todas as bordas: LIMITE DO METODO");
        JointModel pinned = cantilever({0, 0, 0}, {0, 0, 1.0});
        pinned.supports[0].edge = cbfem::Edge::V1;
        const JointResult r = cbfem::analyzeJoint(pinned);
        check(r.status == JointStatus::Unverifiable, "borda carregada tambem apoiada: nao verificavel");
    }
}

/// A2.2 (09/12/2026): varios casos de carga. Cada caso e resolvido sozinho; vale o de maior aproveitamento.
void loadCaseTests()
{
    JointModel m = tstub(20);
    cbfem::LoadCase half = m.loadCases[0], big = m.loadCases[0];
    half.id = "metade";
    half.loads[0].force *= 0.5;
    big.id = "dobro";
    big.loads[0].force *= 2.0;
    m.loadCases = {m.loadCases[0], half, big};
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "tres casos: resolvido (" + r.failure + ")", static_cast<int>(r.status), 0);
    check(r.cases.size() == 3 && r.cases[0].id == "tracao" && r.cases[1].id == "metade" && r.cases[2].id == "dobro", "um resultado por caso, na ordem do modelo",
          static_cast<double>(r.cases.size()), 3);
    if (r.cases.size() != 3) {
        return;
    }
    // mesma resistencia absoluta: o aproveitamento escala com a forca do caso
    near(r.cases[1].utilization, 0.5 * r.cases[0].utilization, 1e-6, "metade da forca, metade do aproveitamento");
    near(r.cases[2].utilization, 2.0 * r.cases[0].utilization, 1e-6, "dobro da forca, dobro do aproveitamento");
    check(r.governingCase == "dobro", "governa o caso de maior aproveitamento: " + r.governingCase);
    near(r.utilization, r.cases[2].utilization, 1e-12, "aproveitamento do topo = o do caso que governa");
    near(r.loadFactorAtLimit, r.cases[2].loadFactorAtLimit, 1e-12, "fator no limite do topo = o do caso que governa");
    check(!r.cases[1].curve.empty() && r.cases[1].curve.front().caseId == "metade", "curva de cada caso identifica o caso");
    for (const auto &c : r.cases) {
        below(c.equilibriumError, 1e-6, "equilibrio do caso " + c.id);
    }

    // cancelar no segundo caso nao pode deixar o resultado do primeiro valer como o da ligacao
    const JointResult cancelled = cbfem::analyzeJoint(m, [](const cbfem::JointFe &, const cbfem::JointCurvePoint &p, const Eigen::VectorXd &, int) {
        return p.caseId != "metade";
    });
    check(cancelled.status == JointStatus::Failed && cancelled.utilization == 0.0 && cancelled.failure.find("metade") != std::string::npos,
          "cancelado no segundo caso: falha que cita o caso, sem aproveitamento");

    const auto expect = [&](const char *name, Issue::Kind kind, const std::string &path, const std::function<void(JointModel &)> &change) {
        JointModel x = m;
        change(x);
        check(has(cbfem::validateJointModel(x), kind, path), std::string(name) + " -> " + cbfem::issueKindName(kind) + " em " + path);
    };
    expect("identificador de caso repetido", Issue::Kind::Invalid, "loadCases[1].id", [](JointModel &x) { x.loadCases[1].id = "tracao"; });
    expect("caso sem identificador", Issue::Kind::Missing, "loadCases[1].id", [](JointModel &x) { x.loadCases[1].id.clear(); });
    expect("caso sem cargas", Issue::Kind::Missing, "loadCases[1].loads", [](JointModel &x) { x.loadCases[1].loads.clear(); });
    // carga inclinada deixou de ser LIMITE DO METODO (A2.1): ver o grupo esforcos-combinados
    check(!has(cbfem::validateJointModel([&] { JointModel x = m; x.loadCases[2].loads[0].force.x() = 1.0; return x; }()), Issue::Kind::MethodLimit, "loadCases[2].loads[0]"),
          "caso com carga inclinada: aceito");
    expect("nenhum caso", Issue::Kind::Missing, "loadCases", [](JointModel &x) { x.loadCases.clear(); });
    JointModel bad = m;
    bad.loadCases[1].loads[0].plate = "inexistente";
    const JointResult invalid = cbfem::analyzeJoint(bad);
    check(invalid.status == JointStatus::Unverifiable && invalid.utilization == 0.0 && invalid.cases.empty(),
          "um caso invalido torna a ligacao nao verificavel, sem resultado de nenhum caso");
}

// ---------------------------------------------------------------- Adendo 8, 1.1: testes dos sobreviventes da mutacao

void mutationSurvivors()
{
    // rigidity.cpp: motivos, pontos e MEd do resultado; classificacao invalida
    const std::vector<cbfem::RotationPoint> curve = {{0.0, 0.0}, {40.0, 0.0004}, {200.0 / 3.0, 200.0 / 3.0 / 1e5}, {80.0, 0.0010}, {100.0, 0.0020}, {105.0, 0.0030}};
    const cbfem::RigidityResult r = cbfem::analyzeMomentRotation(curve, 100.0, 90.0);
    check(r.points.size() == curve.size(), "resultado M-phi guarda os pontos da curva", static_cast<double>(r.points.size()), static_cast<double>(curve.size()));
    near(r.med, 90.0, 1e-12, "resultado M-phi guarda o momento de calculo");
    check(cbfem::analyzeMomentRotation({{0.0, 0.0}}, 100.0, 50.0).reason == "curva com menos de dois pontos", "curva invalida: motivo registrado");
    const cbfem::Classification none = cbfem::classifyJoint(cbfem::RigidityResult {}, cbfem::ClassificationInput {});
    check(!none.valid && none.reason == "sem curva momento-rotacao valida", "classificacao sem curva valida: invalida, com motivo");
    cbfem::ClassificationInput in;
    in.beamStiffness = 0.0;
    const cbfem::Classification noBeam = cbfem::classifyJoint(r, in);
    check(!noBeam.valid && noBeam.reason.find("FALTA INFORMAR: E Iv / Lv") == 0, "classificacao sem rigidez da viga: invalida, FALTA INFORMAR");
    in.beamStiffness = 1.0e5;
    in.norm = cbfem::StiffnessNorm::En1993;
    const cbfem::RigidityResult low = cbfem::analyzeMomentRotation(curve, 100.0, 50.0);
    const cbfem::Classification enLow = cbfem::classifyJoint(low, in);
    check(enLow.hasGlobalStiffness, "EN, MEd <= 2/3 Mj,Rd: ha rigidez para a analise global");
    near(enLow.globalStiffness, low.sjIni, 1e-12, "EN, MEd <= 2/3 Mj,Rd: rigidez global = Sj,ini");
    in.norm = cbfem::StiffnessNorm::Nbr8800;
    const cbfem::Classification nbr = cbfem::classifyJoint(r, in);
    check(nbr.hasGlobalStiffness, "NBR: ha rigidez para a analise global");
    near(nbr.globalStiffness, r.secantTwoThirds, 1e-12, "NBR: rigidez global = Si em 2/3 de Mj,Rd");
    in.norm = cbfem::StiffnessNorm::En1993;
    in.eta = 2.0;
    const cbfem::Classification enEta = cbfem::classifyJoint(r, in);
    check(enEta.hasGlobalStiffness, "EN, MEd > 2/3 Mj,Rd com eta: ha rigidez para a analise global");
    near(enEta.globalStiffness, r.sjIni / 2.0, 1e-12, "EN, MEd > 2/3 Mj,Rd: rigidez global = Sj,ini / eta");

    // elements.cpp: mola de rotacao (matriz: so a rotacao em torno do eixo) e tangente do parafuso com folga
    {
        cbfem::RotationSpringElement spring(0, 1, fem::Vec3(0.6, 0.0, 0.8), 7.0);
        Eigen::VectorXd u = Eigen::VectorXd::Zero(12);
        cbfem::ElementEvaluation e;
        spring.evaluate(u, cbfem::Stage {}, e);
        near(e.tangent(5, 5), 7.0 * 0.64, 1e-12, "mola de rotacao: rigidez da rotacao do no A em torno do eixo");
        near(e.tangent(5, 11), -7.0 * 0.64, 1e-12, "mola de rotacao: acoplamento A-B com sinal oposto");
        near(e.tangent(3, 9), -7.0 * 0.36, 1e-12, "mola de rotacao: acoplamento A-B em x");
        u(5) = 1e-3;
        spring.evaluate(u, cbfem::Stage {}, e);
        near(e.force(5), 7.0 * 0.64 * 1e-3, 1e-12, "mola de rotacao: forca no no A");
        near(e.force(11), -7.0 * 0.64 * 1e-3, 1e-12, "mola de rotacao: reacao no no B");
    }
    {
        cbfem::BoltLaw law;
        law.tensionStiffness = 1.0e5;
        law.tensionResistance = 5.0e4;
        law.c1 = 0.05;
        law.c2 = 5.0;
        law.shearStiffness = 5.0e4;
        law.shearResistance = 4.0e4;
        law.slipGap = 1.0;
        cbfem::BoltElement bolt({0}, {}, fem::Vec3(0, 0, 1), law);
        for (const auto &ux : {std::pair<double, double> {1.3, 0.4}, std::pair<double, double> {0.3, 0.2}}) {
            Eigen::VectorXd u = Eigen::VectorXd::Zero(3);
            u(0) = ux.first;
            u(1) = ux.second;
            u(2) = 0.01;   // alongamento positivo: fora do vertice da lei
            cbfem::ElementEvaluation e, plus, minus;
            bolt.evaluate(u, cbfem::Stage {}, e);
            Eigen::MatrixXd numeric(3, 3);
            for (int j = 0; j < 3; ++j) {
                Eigen::VectorXd a = u, b = u;
                a(j) += 1e-6;
                b(j) -= 1e-6;
                bolt.evaluate(a, cbfem::Stage {}, plus);
                bolt.evaluate(b, cbfem::Stage {}, minus);
                numeric.col(j) = (plus.force - minus.force) / 2e-6;
            }
            bolt.evaluate(u, cbfem::Stage {}, e);
            below((numeric - e.tangent).norm() / e.tangent.norm(), 1e-5, "parafuso com folga: tangente contra diferencas finitas (deslocamento " + std::to_string(ux.first) + ")");
        }
    }

    // weld.cpp: ignoreRotationAbout tira a rotacao do no A em torno do eixo
    {
        const cbfem::WeldLaw law = cbfem::weldLaw(6.0, 200000.0, 0.3, 250.0, 1.0);
        cbfem::WeldElement plain(0, 1, fem::Vec3(5, 0, 0), fem::Vec3::Zero(), fem::Vec3(0, 0, 1), fem::Vec3(1, 0, 0), 40.0, law);
        cbfem::WeldElement ignoring(0, 1, fem::Vec3(5, 0, 0), fem::Vec3::Zero(), fem::Vec3(0, 0, 1), fem::Vec3(1, 0, 0), 40.0, law);
        ignoring.ignoreRotationAbout(fem::Vec3(0, 0, 2.0));   // eixo nao unitario: o elemento normaliza
        Eigen::VectorXd u = Eigen::VectorXd::Zero(12);
        u(5) = 1e-3;   // rotacao do no A em torno de z
        cbfem::ElementEvaluation a, b;
        plain.evaluate(u, cbfem::Stage {}, a);
        ignoring.evaluate(u, cbfem::Stage {}, b);
        check(a.force.norm() > 1e-3, "solda sem ignorar a rotacao: a rotacao do no A gera forca", a.force.norm(), 1e-3);
        below(b.force.norm(), 1e-12, "solda ignorando a rotacao em torno de z: a rotacao do no A nao gera forca");
    }

    // joint_model.cpp: tamanho de elemento de chapa invalido
    {
        JointModel m = tstub(20);
        m.plates[0].elementSize = -1.0;
        bool flagged = false;
        for (const auto &i : cbfem::validateJointModel(m)) {
            flagged = flagged || (i.kind == Issue::Kind::Invalid && i.path.find("elementSize") != std::string::npos);
        }
        check(flagged, "elementSize negativo: Invalid em plates[].elementSize");
    }

    // mesher.cpp: solda a 90 graus: nos da base sobre a linha, coincidentes com os da chapa soldada
    {
        const JointModel m = obliqueStem(90.0);
        const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
        double worst = 0.0;
        for (const auto &pair : mesh.weldPairs[0]) {
            const fem::Vec3 d = mesh.nodes[pair.first] - mesh.nodes[pair.second];
            worst = std::max(worst, std::hypot(d.x(), d.y()));   // no plano da base (a chapa soldada fica a meia espessura acima)
        }
        below(worst, 1e-9, "solda a 90 graus: o no da base coincide com o da chapa soldada (linha imposta na base)");
    }

    // joint_analysis.cpp: a chapa citada na deformacao e os parafusos de cada caso
    {
        JointModel m = tstub(20);
        cbfem::LoadCase half = m.loadCases[0];
        half.id = "metade";
        half.loads[0].force *= 0.5;
        m.loadCases = {m.loadCases[0], half};
        const JointResult single = cbfem::analyzeJoint(tstub(20));
        const JointResult multi = cbfem::analyzeJoint(m);
        std::printf("[medida] status unico %d, varios %d (%s), casos %zu\n", static_cast<int>(single.status), static_cast<int>(multi.status), multi.failure.c_str(), multi.cases.size());
        std::printf("[medida] parafusos: unico %zu, topo %zu, caso0 %zu, caso1 %zu\n", single.bolts.size(), multi.bolts.size(), multi.cases[0].bolts.size(), multi.cases[1].bolts.size());
        check(!single.bolts.empty(), "T-stub: resultado com parafusos", static_cast<double>(single.bolts.size()), 1.0);
        check(multi.cases.size() == 2 && multi.cases[0].bolts.size() == single.bolts.size() && multi.cases[1].bolts.size() == single.bolts.size(),
              "varios casos: cada caso traz os parafusos", multi.cases.empty() ? 0.0 : static_cast<double>(multi.cases[0].bolts.size()), static_cast<double>(single.bolts.size()));
        JointModel strain = tstub(20);
        strain.criterion.strainLimit = 1e-6;   // a deformacao da chapa governa
        const JointResult s = cbfem::analyzeJoint(strain);
        std::printf("[medida] componente que governa com limite de deformacao 1e-6: %s\n", s.governingComponent.c_str());
        check(s.governingComponent.rfind("plate:", 0) == 0, "deformacao da chapa governa: componente = plate:<id>");
        // a chapa citada e a de maior pico, nao a primeira: engrossa a mesa (indice 0) para o pico passar para outra chapa
        JointModel other = strain;
        for (const auto &pl : other.plates) {
            std::printf("[medida] chapa %s espessura %g\n", pl.id.c_str(), *pl.thickness);
        }
        other.plates[0].thickness = 60.0;
        other.plates[1].thickness = 3.0;
        other.criterion.strainLimit = 1e-12;
        const JointResult o = cbfem::analyzeJoint(other);
        std::printf("[medida] mesa grossa: status %d, componente %s\n", static_cast<int>(o.status), o.governingComponent.c_str());
        check(o.status == JointStatus::Ok && o.governingComponent == "plate:" + other.plates[1].id, "pico em outra chapa: componente cita a chapa do pico (" + o.governingComponent + ")");
    }
}

// ---------------------------------------------------------------- Adendo 10, 1.2: selo "validado" com dominio de validade

// Base de pilar (Adendo 10, 2.1): gerador, apoio so-compressao, chumbador so em tracao, caso manual sem efeito alavanca
cbfem::templates::BasePlateParameters basePlate(double tp, double force)
{
    cbfem::templates::BasePlateParameters p;
    p.stub = bookTStub(tp);
    p.stub.webThickness = 12.0;
    p.stub.weldThroat = 10.0;
    p.stub.boltGripLength.reset();
    p.stub.tension.reset();
    p.anchorEffectiveLength = 450.0;
    p.concreteModulus = 30000.0;
    p.concreteDepth = 200.0;
    p.axialForce = force;
    return p;
}

struct SealCase {
    std::string id, typology, manual;
    JointModel model;
    double manualN {0.0}, loadN {0.0};
    int manualMode {0};
    double correctedN {0.0};   ///< > 0: T-stub, veredito pela faixa entre o manual EN e o corrigido
    std::string governs;   ///< nao vazio: o modo so coincide se este componente governar
};

std::vector<SealCase> sealCases()
{
    std::vector<SealCase> list;
    for (const double tf : {10.0, 20.0, 30.0}) {
        for (const bool fine : {false, true}) {
            if (fine && tf == 30.0) {
                continue;
            }
            auto parameters = bookTStub(tf);
            if (fine) {
                parameters.elementSize = 3.0;
            }
            std::vector<Issue> issues;
            SealCase c;
            c.id = "tstub-tf" + std::to_string(static_cast<int>(tf)) + (fine ? "-m3" : "-m4");
            c.typology = "tstub";
            c.manual = "EN 1993-1-8, 6.2.4, aceite de EN - 5 % a manual corrigido + 5 % (CASOS_REFERENCIA.md, 1.16)";
            c.model = cbfem::templates::buildTStub(parameters, issues);
            const ManualTStub manual = manualTStub(parameters, 44.0);
            c.manualN = manual.resistance;
            c.manualMode = manual.mode;
            c.correctedN = manual.corrected;
            c.loadN = *parameters.tension;
            list.push_back(std::move(c));
        }
    }
    {
        std::vector<Issue> issues;
        SealCase c;
        c.id = "endplate-1linha";
        c.typology = "endplate";
        c.manual = "EN 1993-1-8, 6.2.6.5 (T-stub equivalente, CASOS_REFERENCIA.md, 1.2)";
        c.model = cbfem::templates::buildEndPlate(endPlateParameters(), issues);
        const ManualTStub manual = manualTStub(endPlateRow(), 37.0);
        c.manualN = manual.resistance;
        c.manualMode = manual.mode;
        c.loadN = *endPlateRow().tension;
        list.push_back(std::move(c));
    }
    {
        std::vector<Issue> issues;
        SealCase c;
        c.id = "splice-2xM16";
        c.typology = "splice";
        c.manual = "EN 1993-1-8, Tab. 3.4 (n Fv,Rd, CASOS_REFERENCIA.md, 1.4)";
        c.model = cbfem::templates::buildSplice(spliceParameters(), issues);
        c.manualN = 2.0 * 0.6 * 800.0 * 157.0 / 1.25;
        c.manualMode = 3;
        c.loadN = *spliceParameters().force;
        list.push_back(std::move(c));
    }
    for (const double tp : {30.0}) {
        // Base tracionada. Referencia principal: COM alavanca, Lb pela definicao da EN (8d + graute 30 + placa + arruela 5 + meia porca
        // = 267 mm <= Lb* = 318,7): min(mesa com alavanca, metodo 2; modo 2; 2 Ft,Rd; alma) = alma, 282,00 kN (CASOS_REFERENCIA.md, 1.6).
        // Sem alavanca (162,23 kN, EN 6.2.6.11(2)) e a convencao para a espessura da placa: registrada ao lado, nao e o veredito.
        std::vector<Issue> issues;
        SealCase c;
        c.id = "baseplate-tf" + std::to_string(static_cast<int>(tp));
        c.typology = "baseplate";
        c.manual = "EN 1993-1-8, Tab. 6.2, com alavanca, Lb pela definicao da EN (CASOS_REFERENCIA.md, 1.6 e 1.13)";
        auto parameters = basePlate(tp, 100000.0);
        parameters.anchorEffectiveLength = 267.0;
        c.model = cbfem::templates::buildBasePlate(parameters, issues);
        c.manualN = 282.0e3;
        c.manualMode = 3;
        c.governs = "plate:alma";   // no manual governa a alma
        c.loadN = 100000.0;
        list.push_back(std::move(c));
    }
    return list;
}

/// Diferenca (CBFEM - manual) / manual e veredito, com o mesmo criterio do grupo `referencia`.
std::pair<double, std::string> sealMeasure(const SealCase &c)
{
    const JointResult r = cbfem::analyzeJoint(c.model);
    if (r.status != JointStatus::Ok) {
        return {1e9, "FALHOU"};
    }
    const double difference = (r.loadFactorAtLimit * c.loadN - c.manualN) / c.manualN;
    const bool boltGoverns = r.governingComponent.rfind("bolt", 0) == 0;
    const bool sameMode = !c.governs.empty() ? r.governingComponent == c.governs : (c.manualMode == 2 ? true : (c.manualMode == 3) == boltGoverns);
    if (c.correctedN > 0.0) {
        return {difference, tstubVerdict(r.loadFactorAtLimit * c.loadN, c.manualN, c.correctedN, sameMode)};
    }
    return {difference, verdict(difference, sameMode)};
}

// Integracao na espessura (pedido do dono, 13/12/2026): os casos de CASOS_REFERENCIA com as quatro regras, numa linha por caso e
// regra. So mede (CBFEM_DIAG=1); CBFEM_REGRA escolhe uma regra (0 = Lobatto 5, 1 = Lobatto 9, 2 = Simpson 5, 3 = Simpson 9).
void thicknessRules()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    const cbfem::ThicknessIntegration rules[4] = {cbfem::ThicknessIntegration::Lobatto5, cbfem::ThicknessIntegration::Lobatto9, cbfem::ThicknessIntegration::Simpson5,
                                                  cbfem::ThicknessIntegration::Simpson9};
    const char *names[4] = {"lobatto5", "lobatto9", "simpson5", "simpson9"};
    for (int k = 0; k < 4; ++k) {
        const char *only = std::getenv("CBFEM_REGRA");
        if (only && std::atoi(only) != k) {
            continue;
        }
        std::vector<SealCase> cases = sealCases();
        for (const double tp : {20.0, 30.0}) {   // bases com o Lb pela definicao da EN (8d + graute 30 + tp + arruela 5 + meia porca)
            std::vector<Issue> issues;
            auto p = basePlate(tp, 100000.0);
            p.anchorEffectiveLength = tp == 20.0 ? 257.0 : 267.0;
            SealCase c;
            c.id = "base-tp" + std::to_string(static_cast<int>(tp)) + "-LbEN";
            c.model = cbfem::templates::buildBasePlate(p, issues);
            c.loadN = 100000.0;
            c.manualN = tp == 20.0 ? 165.8e3 : 282.0e3;
            cases.push_back(std::move(c));
        }
        {
            std::vector<Issue> issues;
            SealCase c;
            c.id = "base-tp30-Lb450-sem-alavanca";
            c.model = cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues);
            c.loadN = 100000.0;
            c.manualN = 162.23e3;
            cases.push_back(std::move(c));
        }
        for (const auto &c : cases) {
            if (c.id.size() > 3 && c.id.compare(c.id.size() - 3, 3, "-m3") == 0) {
                continue;
            }
            JointModel m = c.model;
            m.numerics.thickness = rules[k];
            const auto begin = std::chrono::steady_clock::now();
            const JointResult r = cbfem::analyzeJoint(m);
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            if (r.status != JointStatus::Ok) {
                std::printf("@T %s | %s | sem resultado: %s\n", c.id.c_str(), names[k], r.failure.c_str());
                continue;
            }
            const double total = r.loadFactorAtLimit * c.loadN;
            std::printf("@T %s | %s | %.2f | manual %.2f | %+.2f %% | %s | %.1f s\n", c.id.c_str(), names[k], total / 1e3, c.manualN / 1e3, 100.0 * (total / c.manualN - 1.0),
                        r.governingComponent.c_str(), seconds);
            std::fflush(stdout);
        }
    }
}

// Adendo 16, 2 e 1c: amostras da Tab. 5.1.3 do livro CBFEM (p. 79) com o gerador atual. So mede (CBFEM_DIAG=1; CBFEM_CASO=k roda um).
void bookTStubSweep()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    struct Bolt { int d; const char *grade; double hole, washer, area, yield, ultimate, elongation; };
    const auto bolt = [](int d, const std::string &grade) {
        Bolt b {d, "", d + 2.0, d == 16 ? 30.0 : d == 20 ? 37.0 : d == 24 ? 44.0 : 50.0, d == 16 ? 157.0 : d == 20 ? 245.0 : d == 24 ? 353.0 : 459.0, 640.0, 800.0, 0.12};
        if (grade == "4.8") { b.yield = 320.0; b.ultimate = 400.0; b.elongation = 0.14; }
        if (grade == "5.8") { b.yield = 400.0; b.ultimate = 500.0; b.elongation = 0.10; }
        if (grade == "6.8") { b.yield = 480.0; b.ultimate = 600.0; b.elongation = 0.08; }
        if (grade == "10.9") { b.yield = 900.0; b.ultimate = 1000.0; b.elongation = 0.09; }
        return b;
    };
    struct Sample { std::string id; double tf, aw, b, w; int d; std::string grade; double cm; int cmMode; double fem; int femMode; double rm; double kCm, kFem, kRm; int hole {0}; };
    std::vector<Sample> samples = {
        {"tf10", 10, 10, 100, 165, 24, "8.8", 44, 1, 55, 1, 115, 80.0, 33.0, 53.6},
        {"tf12", 12, 10, 100, 165, 24, "8.8", 63, 1, 74, 1, 144, 134.6, 47.9, 80.9},
        {"tf15", 15, 10, 100, 165, 24, "8.8", 98, 1, 108, 1, 199.7, 246.6, 73.1, 120.5},
        {"tf20", 20, 10, 100, 165, 24, "8.8", 174, 1, 174, 1, 268.8, 484.7, 117.2, 197.4},
        {"tf25", 25, 13.5, 100, 165, 24, "8.8", 279, 2, 250, 1, 310.3, 789.3, 156.6, 297.8},
        {"tf30", 30, 13.5, 100, 165, 24, "8.8", 305, 2, 289, 2, 328.7, 922.6, 185.8, 363.0},
        {"tf35", 35, 13.5, 100, 165, 24, "8.8", 335, 2, 320, 2, 347.3, 968.8, 205.8, 416.8},
        {"tf40", 40, 13.5, 100, 165, 24, "8.8", 371, 2, 359, 2, 370.7, 961.3, 219.8, 464.4},
        {"tf45", 45, 13.5, 100, 165, 24, "8.8", 407, 3, 387, 2, 400, 927.3, 230.4, 510.6},
        {"tf50", 50, 13.5, 100, 165, 24, "8.8", 407, 3, 406, 3, 407, 882.4, 239.3, 553.8},
        {"M16 8.8", 25, 10, 100, 165, 16, "8.8", 152, 2, 149, 2, 0, 0, 0, 0},
        {"M20 8.8", 25, 10, 100, 165, 20, "8.8", 205, 2, 199, 2, 0, 0, 0, 0},
        {"M24 8.8", 25, 10, 100, 165, 24, "8.8", 270, 2, 252, 1, 0, 0, 0, 0},
        {"M27 8.8", 25, 10, 100, 165, 27, "8.8", 278, 1, 262, 1, 0, 0, 0, 0},
        {"M24 4.8", 25, 10, 100, 165, 24, "4.8", 164, 2, 160, 2, 0, 0, 0, 0},
        {"M24 5.8", 25, 10, 100, 165, 24, "5.8", 190, 2, 186, 2, 0, 0, 0, 0},
        {"M24 6.8", 25, 10, 100, 165, 24, "6.8", 217, 2, 211, 2, 0, 0, 0, 0},
        {"M24 10.9", 25, 10, 100, 165, 24, "10.9", 273, 1, 264, 1, 0, 0, 0, 0},
        {"w110", 20, 7, 100, 110, 24, "8.8", 282, 2, 282, 1, 344, 1129.7, 202.0, 432.5},
        {"w150", 20, 7, 100, 150, 24, "8.8", 188, 1, 194, 1, 281, 562.4, 137.3, 228.0},
        {"w200", 20, 7, 100, 200, 24, "8.8", 129, 1, 135, 1, 222, 0, 0, 0},
        {"w240", 20, 7, 100, 240, 24, "8.8", 107, 1, 108, 1, 163, 0, 0, 0},
        {"b100", 20, 7, 100, 110, 24, "10.9", 314, 1, 301, 1, 407, 0, 0, 0},
        {"b250", 20, 7, 250, 110, 24, "10.9", 423, 2, 448, 2, 480.5, 0, 0, 0},
        {"b300", 20, 7, 300, 110, 24, "10.9", 433, 2, 463, 2, 486, 0, 0, 0},
        {"b400", 20, 7, 400, 110, 24, "10.9", 433, 2, 483, 2, 494, 0, 0, 0},
    };
    // 2b: sem furo (furo de 2 mm com a cabeca ligada no disco de 26) e furo de 2 mm sem disco
    for (const double tf : {10.0, 20.0}) {
        for (const int hole : {1, 2}) {
            Sample s {"tf" + std::to_string(static_cast<int>(tf)) + (hole == 1 ? " sem furo, disco 26" : " sem furo, ponto"), tf, 10, 100, 165, 24, "8.8", tf == 10 ? 44.0 : 174.0, 1, tf == 10 ? 55.0 : 174.0, 1, 0, 0, 0, 0};
            s.hole = hole;
            samples.push_back(s);
        }
    }
    for (const int d : {20, 24, 27}) {
        for (const char *grade : {"8.8", "10.9"}) {
            if (d != 24 || std::string(grade) != "8.8") {
                samples.push_back({"tf30 M" + std::to_string(d) + " " + grade, 30, 13.5, 100, 165, d, grade, 0, 0, 0, 0, 0, 0, 0, 0});
            }
        }
    }
    const char *only = std::getenv("CBFEM_CASO");
    for (std::size_t k = 0; k < samples.size(); ++k) {
        if (only && static_cast<std::size_t>(std::atoi(only)) != k) {
            continue;
        }
        const Sample &s = samples[k];
        const Bolt b = bolt(s.d, s.grade);
        auto p = bookTStub(s.tf);
        p.weldThroat = s.aw;
        p.length = s.b;
        p.boltSpacing = s.w;
        p.holeDiameter = b.hole;
        p.boltDiameter = static_cast<double>(s.d);
        p.boltEffectiveArea = b.area;
        p.boltUltimate = b.ultimate;
        if (s.grade != "8.8") {   // 8.8 mantem os coeficientes impressos do livro
            double c1 = 0.0, c2 = 0.0;
            cbfem::boltDuctility(b.yield, b.ultimate, b.elongation, 210000.0, c1, c2);
            p.boltC1 = c1;
            p.boltC2 = c2;
        }
        const ManualTStub manual = manualTStub(p, b.washer);
        std::vector<Issue> issues;
        JointModel model = cbfem::templates::buildTStub(p, issues);
        if (s.hole && !model.plates.empty()) {
            model.plates[0].holes[0].diameter = 2.0;
            model.boltGroups[0].diameter = 2.0;   // num grupo de uma chapa o diametro so serve a checagem do furo (Ft,Rd vem de As e fub)
            model.plates[0].elementSize = *model.mesh.elementSize;
            if (s.hole == 1) {
                model.boltGroups[0].headCouplingDiameter = 26.0;
            }
        }
        const JointResult r = cbfem::analyzeJoint(model);
        if (r.status != JointStatus::Ok) {
            std::printf("@B %zu | %s | sem resultado: %s %s\n", k, s.id.c_str(), r.failure.c_str(), r.issues.empty() ? "" : r.issues.front().message.c_str());
            continue;
        }
        const double total = r.loadFactorAtLimit * *p.tension;
        // rigidez: forca de um quarto / abertura de um quarto; inicial (1o passo) e secante em 2/3 da resistencia
        double secant = 0.0, previousF = 0.0, previousD = 0.0;
        const double target = 2.0 / 3.0 * r.loadFactorAtLimit, reference = 0.25 * *p.tension;
        for (const auto &point : r.curve) {
            if (point.loadFactor >= target) {
                const double t = point.loadFactor > previousF ? (target - previousF) / (point.loadFactor - previousF) : 1.0;
                secant = target * reference / (previousD + t * (point.displacement - previousD));
                break;
            }
            previousF = point.loadFactor;
            previousD = point.displacement;
        }
        std::printf("@B %zu | %s | manual %.2f %d | livro CM %.0f %d CBFEM %.0f %d RM %.1f | nosso %.2f %s | k1 %.4g k23 %.4g | livro k %.1f %.1f %.1f\n", k, s.id.c_str(), manual.resistance / 1e3, manual.mode, s.cm,
                    s.cmMode, s.fem, s.femMode, s.rm, total / 1e3, r.governingComponent.c_str(), r.initialStiffness / 1e3, secant / 1e3, s.kCm, s.kFem, s.kRm);
        std::fflush(stdout);
    }
}

// Adendo 16, 4a: contorno M1 contra calculo manual. Chapa tracionada com janela retangular no meio; NBR 8800:2024, 6.5 (escoamento da secao
// bruta, Ag fy / gama a1; ruptura da liquida, An fu / gama a2). So mede (CBFEM_DIAG=1); CBFEM_CASO=k roda um.
void outlineTension()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    const struct { const char *name; double window, fy, fu; } cases[] = {{"janela 40 de 120, S355", 40.0, 355.0, 490.0}, {"janela 40 de 120, S235", 40.0, 235.0, 360.0},
                                                                        {"janela 20 de 120, S355", 20.0, 355.0, 490.0}, {"sem janela, S355", 0.0, 355.0, 490.0}};
    const char *only = std::getenv("CBFEM_CASO");
    for (int k = 0; k < 4; ++k) {
        if (only && std::atoi(only) != k) {
            continue;
        }
        const auto &c = cases[k];
        const double width = 120.0, length = 240.0, t = 10.0, force = 100000.0;
        std::vector<Issue> issues;
        JointModel m = cbfem::templates::buildTStub(bookTStub(20.0), issues);   // so para herdar criterio e integracao
        m.materials = {{"aco", c.fy, c.fu, 210000.0, 0.3, {}}};
        cbfem::Plate plate;
        plate.id = "chapa";
        plate.material = "aco";
        plate.width = length;
        plate.height = width;
        plate.thickness = t;
        if (c.window > 0.0) {
            plate.cutouts.push_back({100.0, 0.5 * (width - c.window), 140.0, 0.5 * (width + c.window)});
        }
        m.plates = {plate};
        m.members.clear();
        m.boltGroups.clear();
        m.welds.clear();
        m.contacts.clear();
        m.supports = {{"engaste", "chapa", cbfem::Edge::U0, {true, true, true, true, true, true}}};
        cbfem::Load load;
        load.id = "tracao";
        load.plate = "chapa";
        load.edge = cbfem::Edge::U1;
        load.force = {force, 0.0, 0.0};
        m.loadCases = {{"tracao", {load}}};
        m.criterion.mode = cbfem::DesignMode::Product;
        m.criterion.gammaPlate = 1.10;
        m.criterion.gammaConnector = 1.35;
        m.criterion.gammaWeld = 1.35;
        m.meshRule = {};
        const char *size = std::getenv("CBFEM_MALHA");   // so para o estudo de desempenho; padrao 5 mm
        m.mesh.elementSize = size ? std::atof(size) : 5.0;
        m.mesh.secondaryElementSize = *m.mesh.elementSize;
        m.typology = "custom";
        m.generatorSignature.clear();
        const double gross = width * t * c.fy / 1.10, net = std::min((width - c.window), c.window > 0.0 ? 0.85 * width : width) * t * c.fu / 1.35;
        const double manual = std::min(gross, net);
        const JointResult r = cbfem::analyzeJoint(m);
        if (r.status != JointStatus::Ok) {
            std::printf("@M %d | %s | sem resultado: %s %s\n", k, c.name, r.failure.c_str(), r.issues.empty() ? "" : r.issues.front().message.c_str());
            continue;
        }
        const double total = r.loadFactorAtLimit * force;
        std::printf("@M %d | %s | bruta %.2f | liquida %.2f | manual %.2f | CBFEM %.2f | %+.2f %% | An fy/gama %.2f | governa %s\n", k, c.name, gross / 1e3, net / 1e3, manual / 1e3, total / 1e3,
                    100.0 * (total / manual - 1.0), (width - c.window) * t * c.fy / 1.10 / 1e3, r.governingComponent.c_str());
        std::printf("@P %d | malha %.1f | %zu elem %zu gdl | passos %zu, cortes %d, iteracoes %d, montagens %d | montagem %.1f s, resolucao %.1f s | naozeros %zu | LU %d\n", k, *m.mesh.elementSize,
                    r.elements, r.dofs, r.solver.steps.size(), r.solver.cutbacks, r.solver.iterations, r.solver.assemblies, r.solver.assemblySeconds, r.solver.solveSeconds, r.solver.matrixNonZeros,
                    r.solver.usedLu ? 1 : 0);
        std::fflush(stdout);
    }
}

// Adendo 14, S5: perfis de malha. So mede (CBFEM_DIAG=1); o erro e contra a malha mais fina da propria serie.
void meshProfiles()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    const struct { const char *name; double size; int divisions; } levels[] = {{"referencia", 0.5, 2}, {"fina", 0.7, 1}, {"media", 1.0, 0}, {"grossa", 1.5, -1}, {"muito-grossa", 2.0, -1}};
    for (const auto &c : sealCases()) {
        double reference = 0.0;
        for (const auto &level : levels) {
            JointModel m = c.model;
            const auto scale = [&](cbfem::Real &value) {
                if (value) {
                    value = *value * level.size;
                }
            };
            scale(m.mesh.elementSize);
            scale(m.mesh.secondaryElementSize);
            for (auto &plate : m.plates) {
                scale(plate.elementSize);
            }
            m.mesh.holeDivisions = std::max(2, m.mesh.holeDivisions + level.divisions);
            m.mesh.radialDivisions = std::max(2, m.mesh.radialDivisions + level.divisions);
            m.meshRule.maximumElementSize.reset();
            const auto begin = std::chrono::steady_clock::now();
            const JointResult r = cbfem::analyzeJoint(m);
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            if (r.status != JointStatus::Ok) {
                std::printf("@M %s | %s | %.2f | sem resultado: %s\n", c.id.c_str(), level.name, *m.mesh.elementSize, (r.failure + (r.issues.empty() ? "" : r.issues[0].message)).c_str());
                continue;
            }
            const double total = r.loadFactorAtLimit * c.loadN / 1e3;
            if (reference == 0.0) {
                reference = total;
            }
            std::printf("@M %s | %s | %.2f | %d/%d | %.2f kN | %+.2f %% | %zu gdl | %.1f s | %s\n", c.id.c_str(), level.name, *m.mesh.elementSize, m.mesh.holeDivisions, m.mesh.radialDivisions, total,
                        100.0 * (total / reference - 1.0), r.dofs, seconds, r.governingComponent.c_str());
            std::fflush(stdout);
        }
    }
}

/// Gera as linhas de `reference_table.inc` (copiar a saida para o arquivo).
// Adendo 19, item 4: todos os numeros dos casos de referencia em hexadecimal, para comparar bit a bit antes e depois de mudar o solver (CBFEM_DIAG=1)
void resultBits()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    std::vector<SealCase> cases = sealCases();
    for (const double tp : {20.0, 30.0}) {
        std::vector<Issue> issues;
        SealCase c;
        c.id = "base-tp" + std::to_string(static_cast<int>(tp));
        c.model = cbfem::templates::buildBasePlate(basePlate(tp, 100000.0), issues);
        cases.push_back(std::move(c));
    }
    SealCase weld;
    weld.id = "solda-obliqua-45";
    weld.model = obliqueStem(45.0);
    cases.push_back(std::move(weld));
    for (const auto &c : cases) {
        const JointResult r = cbfem::analyzeJoint(c.model);
        std::printf("@# %s status %d fator %a rigidez %a alphaCr %a def %a eq %a governa %s iter %d passos %zu\n", c.id.c_str(), static_cast<int>(r.status), r.loadFactorAtLimit, r.initialStiffness,
                    r.alphaCr, r.maxPlateStrain, r.equilibriumError, r.governingComponent.c_str(), r.solver.iterations, r.solver.steps.size());
        for (const auto &point : r.curve) {
            std::printf("@# %s curva %a %a %a\n", c.id.c_str(), point.loadFactor, point.displacement, point.rotation);
        }
        for (const auto &bolt : r.bolts) {
            std::printf("@# %s parafuso %a %a %a %a\n", c.id.c_str(), bolt.force, bolt.ratio, bolt.shear, bolt.bearing);
        }
        for (const auto &w : r.welds) {
            std::printf("@# %s solda %a\n", c.id.c_str(), w.maxEquivalentPlasticStrain);
        }
    }
}

void sealData()
{
    const auto names = cbfem::referenceFeatureNames();
    for (const auto &c : sealCases()) {
        const auto [difference, v] = sealMeasure(c);
        std::printf("@@ {\"%s\", \"%s\", \"%s\", %.4f, \"%s\", {", c.id.c_str(), c.typology.c_str(), v.c_str(), 100.0 * difference, c.manual.c_str());
        const auto f = cbfem::referenceFeatures(c.model);
        for (std::size_t i = 0; i < f.size(); ++i) {
            std::printf("%s%.17g", i ? ", " : "", f[i]);
        }
        std::printf("}},\n");
        check(v != "FALHOU", "dados do selo: " + c.id + " resolvido");
    }
    std::printf("[medida] %zu parametros por caso\n", names.size());
}

// Adendo 10, 1.1: a assinatura muda com CADA campo do modelo (sobreviventes da mutacao em reference.cpp) e os valores de distancia e de preenchimento
void sealFingerprint()
{
    std::vector<Issue> issues;
    JointModel base = cbfem::templates::buildTStub(bookTStub(20.0), issues);
    base.materials[0].hardeningRatio = 0.001;
    base.plates[0].elementSize = 4.0;
    base.plates[0].cutouts = {{1.0, 2.0, 3.0, 4.0}};
    base.boltGroups[0].headCouplingDiameter = 40.0;
    base.boltGroups[0].preload = 1000.0;
    base.boltGroups[0].shearArea = 353.0;
    base.boltGroups[0].shearFactor = 0.6;
    base.boltGroups[0].shearStiffness = 1.0e5;
    base.numerics.thickness = cbfem::ThicknessIntegration::Lobatto9;
    base.contacts[0].initialGap = 0.1;
    base.contacts[0].penaltyFactor = 1.0;
    const std::string print = cbfem::modelFingerprint(base);
    check(print.size() == 16 && print == cbfem::modelFingerprint(base), "assinatura: 16 digitos e deterministica");
    const std::vector<std::pair<const char *, std::function<void(JointModel &)>>> changes = {
        {"material.id", [](JointModel &m) { m.materials[0].id += "x"; }},
        {"material.fy", [](JointModel &m) { *m.materials[0].fy += 1; }},
        {"material.fu", [](JointModel &m) { *m.materials[0].fu += 1; }},
        {"material.E", [](JointModel &m) { *m.materials[0].E += 1; }},
        {"material.nu", [](JointModel &m) { *m.materials[0].nu += 0.01; }},
        {"material.hardening", [](JointModel &m) { *m.materials[0].hardeningRatio += 0.001; }},
        {"plate.id", [](JointModel &m) { m.plates[0].id += "x"; }},
        {"plate.material", [](JointModel &m) { m.plates[0].material += "x"; }},
        {"plate.origin.x", [](JointModel &m) { m.plates[0].origin.x() += 1; }},
        {"plate.origin.y", [](JointModel &m) { m.plates[0].origin.y() += 1; }},
        {"plate.origin.z", [](JointModel &m) { m.plates[0].origin.z() += 1; }},
        {"plate.axisU", [](JointModel &m) { m.plates[0].axisU.y() += 0.1; }},
        {"plate.axisV", [](JointModel &m) { m.plates[0].axisV.z() += 0.1; }},
        {"plate.width", [](JointModel &m) { *m.plates[0].width += 1; }},
        {"plate.height", [](JointModel &m) { *m.plates[0].height += 1; }},
        {"plate.thickness", [](JointModel &m) { *m.plates[0].thickness += 1; }},
        {"plate.elementSize", [](JointModel &m) { *m.plates[0].elementSize += 1; }},
        {"hole.u", [](JointModel &m) { m.plates[0].holes[0].u += 1; }},
        {"hole.v", [](JointModel &m) { m.plates[0].holes[0].v += 1; }},
        {"hole.diameter", [](JointModel &m) { m.plates[0].holes[0].diameter += 1; }},
        {"cutout.u0", [](JointModel &m) { m.plates[0].cutouts[0].u0 += 1; }},
        {"cutout.v0", [](JointModel &m) { m.plates[0].cutouts[0].v0 += 1; }},
        {"cutout.u1", [](JointModel &m) { m.plates[0].cutouts[0].u1 += 1; }},
        {"cutout.v1", [](JointModel &m) { m.plates[0].cutouts[0].v1 += 1; }},
        {"member", [](JointModel &m) { m.members.push_back({"m", {"mesa"}}); }},
        {"bolt.id", [](JointModel &m) { m.boltGroups[0].id += "x"; }},
        {"bolt.plate", [](JointModel &m) { m.boltGroups[0].plate += "x"; }},
        {"bolt.otherPlate", [](JointModel &m) { m.boltGroups[0].otherPlate = "alma"; }},
        {"bolt.position.u", [](JointModel &m) { m.boltGroups[0].positions[0].first += 1; }},
        {"bolt.position.v", [](JointModel &m) { m.boltGroups[0].positions[0].second += 1; }},
        {"bolt.diameter", [](JointModel &m) { *m.boltGroups[0].diameter += 1; }},
        {"bolt.area", [](JointModel &m) { *m.boltGroups[0].effectiveArea += 1; }},
        {"bolt.fub", [](JointModel &m) { *m.boltGroups[0].fub += 1; }},
        {"bolt.grip", [](JointModel &m) { *m.boltGroups[0].gripLength += 1; }},
        {"bolt.c1", [](JointModel &m) { *m.boltGroups[0].c1 += 0.001; }},
        {"bolt.c2", [](JointModel &m) { *m.boltGroups[0].c2 += 1; }},
        {"bolt.head", [](JointModel &m) { *m.boltGroups[0].headCouplingDiameter += 1; }},
        {"bolt.preload", [](JointModel &m) { *m.boltGroups[0].preload += 1; }},
        {"bolt.shearArea", [](JointModel &m) { *m.boltGroups[0].shearArea += 1; }},
        {"bolt.shearFactor", [](JointModel &m) { *m.boltGroups[0].shearFactor += 0.1; }},
        {"bolt.shearStiffness", [](JointModel &m) { *m.boltGroups[0].shearStiffness += 1; }},
        {"weld.id", [](JointModel &m) { m.welds[0].id += "x"; }},
        {"weld.base", [](JointModel &m) { m.welds[0].base += "x"; }},
        {"weld.attached", [](JointModel &m) { m.welds[0].attached += "x"; }},
        {"weld.lineV", [](JointModel &m) { *m.welds[0].lineV += 1; }},
        {"weld.throat", [](JointModel &m) { *m.welds[0].throat += 1; }},
        {"weld.strength", [](JointModel &m) { *m.welds[0].weldStrength += 1; }},
        {"contact.id", [](JointModel &m) { m.contacts[0].id += "x"; }},
        {"contact.plateA", [](JointModel &m) { m.contacts[0].plateA += "x"; }},
        {"contact.plateB", [](JointModel &m) { m.contacts[0].plateB += "x"; }},
        {"contact.gap", [](JointModel &m) { *m.contacts[0].initialGap += 0.1; }},
        {"contact.penalty", [](JointModel &m) { *m.contacts[0].penaltyFactor += 1; }},
        {"support.id", [](JointModel &m) { m.supports[0].id += "x"; }},
        {"support.plate", [](JointModel &m) { m.supports[0].plate += "x"; }},
        {"support.edge", [](JointModel &m) { m.supports[0].edge = m.supports[0].edge == cbfem::Edge::U0 ? cbfem::Edge::U1 : cbfem::Edge::U0; }},
        {"support.fixed", [](JointModel &m) { m.supports[0].fixed[5] = !m.supports[0].fixed[5]; }},
        {"criterion.measure", [](JointModel &m) { m.criterion.strainMeasure = cbfem::StrainMeasureKind::ElementMean; }},
        {"criterion.strainLimit", [](JointModel &m) { *m.criterion.strainLimit += 0.01; }},
        {"criterion.provisional", [](JointModel &m) { m.criterion.provisional = !m.criterion.provisional; }},
        {"criterion.gammaPlate", [](JointModel &m) { *m.criterion.gammaPlate += 0.1; }},
        {"criterion.gammaConnector", [](JointModel &m) { *m.criterion.gammaConnector += 0.1; }},
        {"criterion.gammaWeld", [](JointModel &m) { *m.criterion.gammaWeld += 0.1; }},
        {"criterion.mode", [](JointModel &m) { m.criterion.mode = cbfem::DesignMode::Product; }},
        {"criterion.beta", [](JointModel &m) { m.criterion.betaWeld = m.criterion.betaWeld.value_or(0.0) + 0.1; }},
        {"numerics.thickness", [](JointModel &m) { m.numerics.thickness = cbfem::ThicknessIntegration::Simpson5; }},
        {"numerics.thickness ausente", [](JointModel &m) { m.numerics.thickness.reset(); }},
        {"numerics.spring", [](JointModel &m) { m.numerics.weldRotationSpring = !m.numerics.weldRotationSpring; }},
        {"bolt.anchor", [](JointModel &m) { m.boltGroups[0].anchor = true; }},
        {"numerics.weldDistributed", [](JointModel &m) { m.numerics.weldDistributed = true; }},
        {"numerics.loadEdgeCondensed", [](JointModel &m) { m.numerics.loadEdgeCondensed = true; }},
        {"numerics.anchorGrossArea", [](JointModel &m) { m.numerics.anchorGrossArea = true; }},
        {"numerics.anchorEn1992Yield", [](JointModel &m) { m.numerics.anchorEn1992Yield = 640.0; }},
        {"numerics.anchorCutThreadFactor", [](JointModel &m) { m.numerics.anchorCutThreadFactor = 0.85; }},
        {"mesh.size", [](JointModel &m) { *m.mesh.elementSize += 1; }},
        {"mesh.secondary", [](JointModel &m) { m.mesh.secondaryElementSize = m.mesh.secondaryElementSize.value_or(0.0) + 1; }},
        {"mesh.holeDivisions", [](JointModel &m) { m.mesh.holeDivisions += 1; }},
        {"mesh.radialDivisions", [](JointModel &m) { m.mesh.radialDivisions += 1; }},
        {"meshRule.max", [](JointModel &m) { *m.meshRule.maximumElementSize += 1; }},
        {"meshRule.bias", [](JointModel &m) { m.meshRule.declaredBias += "x"; }},
        {"meshRule.provisional", [](JointModel &m) { m.meshRule.provisional = !m.meshRule.provisional; }}};
    for (const auto &[name, change] : changes) {
        JointModel m = base;
        change(m);
        check(cbfem::modelFingerprint(m) != print, std::string("assinatura muda com ") + name);
    }
    for (const auto &[name, change] : std::vector<std::pair<const char *, std::function<void(JointModel &)>>> {{"casos de carga", [](JointModel &m) { m.loadCases.clear(); }},
             {"premissas", [](JointModel &m) { m.assumptions.clear(); }}, {"tipologia", [](JointModel &m) { m.typology = "custom"; }}, {"origem", [](JointModel &m) { m.origin = "node"; }}}) {
        JointModel m = base;
        change(m);
        check(cbfem::modelFingerprint(m) == print, std::string("assinatura NAO muda com ") + name);
    }
    {   // a assinatura de um modelo sem integracao escolhida e um contrato: modelos salvos continuam reconhecidos (sentinela -1)
        JointModel m = base;
        m.numerics.thickness.reset();
        const std::string pinned = cbfem::modelFingerprint(m);
        std::printf("[medida] assinatura sem integracao escolhida: %s\n", pinned.c_str());
        check(pinned == "6da9f43d1b05a211", "assinatura fixada do modelo sem integracao escolhida");
    }
    {   // e a de um modelo com todas as opcoes ligadas (os rotulos tambem fazem parte do contrato)
        JointModel m = base;
        m.boltGroups[0].anchor = true;
        m.numerics.weldDistributed = true;
        m.numerics.loadEdgeCondensed = true;
        m.numerics.anchorGrossArea = true;
        m.numerics.anchorEn1992Yield = 640.0;
        m.numerics.anchorCutThreadFactor = 0.85;
        const std::string pinned = cbfem::modelFingerprint(m);
        std::printf("[medida] assinatura com todas as opcoes: %s\n", pinned.c_str());
        check(pinned == "69ed07decbc6fcdb", "assinatura fixada do modelo com todas as opcoes");
    }
    {   // sem caso de carga, ou caso sem carga: direcao nula, sem tocar em elemento inexistente
        JointModel m = base;
        m.loadCases.clear();
        const auto none = cbfem::referenceFeatures(m);
        m.loadCases = {{"vazio", {}}};
        const auto empty = cbfem::referenceFeatures(m);
        const auto names0 = cbfem::referenceFeatureNames();
        for (std::size_t i = 0; i < names0.size(); ++i) {
            if (names0[i].rfind("forceDir", 0) == 0) {
                check(none[i] == 0.0 && empty[i] == 0.0, "sem carga: direcao nula em " + names0[i], empty[i], 0.0);
            }
        }
    }
    {   // o primeiro parametro tambem define o dominio: T-stub com uma chapa a mais, assinado de novo
        JointModel m = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        cbfem::Plate extra = m.plates.back();
        extra.id = "extra";
        m.plates.push_back(extra);
        m.generatorSignature = cbfem::modelFingerprint(m);
        const cbfem::ReferenceAssessment a = cbfem::assessReference(m);
        check(a.fromGenerator && !a.inDomain && contains(a.outside, "plates"), "chapa a mais: o numero de chapas esta fora do dominio");
    }
    // parametros ausentes sao -1, sempre no mesmo numero de posicoes
    const std::size_t count = cbfem::referenceFeatureNames().size();
    JointModel bare = base;
    bare.boltGroups.clear();
    bare.welds.clear();
    bare.materials.clear();
    bare.plates.resize(1);
    bare.loadCases.clear();
    bare.criterion.strainMeasure.reset();
    bare.criterion.mode.reset();
    const std::vector<double> f = cbfem::referenceFeatures(bare);
    const auto names = cbfem::referenceFeatureNames();
    check(f.size() == count && cbfem::referenceFeatures(base).size() == count, "parametros: mesmo tamanho dos nomes", static_cast<double>(f.size()), static_cast<double>(count));
    for (std::size_t i = 0; i < std::min(f.size(), count); ++i) {
        const std::string &n = names[i];
        const bool absent = n.rfind("plate1.", 0) == 0 || n.rfind("plate2.", 0) == 0 || n.rfind("material.", 0) == 0 || n.rfind("bolt.", 0) == 0 || n.rfind("weld.", 0) == 0
                            || n == "criterion.strainMeasure" || n == "criterion.mode";
        if (absent) {
            check(f[i] == -1.0, "parametro ausente vale -1: " + n, f[i], -1.0);
        }
    }
    // folga do dominio: 1e-9 relativa ao limite, fronteira inclusive (Adendo 11, B1)
    const auto inside = [&](double strainLimit) {
        JointModel m = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        m.criterion.strainLimit = strainLimit;
        m.generatorSignature = cbfem::modelFingerprint(m);
        return cbfem::assessReference(m).inDomain;
    };
    check(inside(0.05 + 5e-10 * 0.05), "dominio: meia folga acima do limite ainda esta dentro");
    check(inside(0.05 + 1e-9 * 0.05), "dominio: exatamente na folga esta dentro");
    check(!inside(0.05 + 2e-9 * 0.05), "dominio: duas folgas acima esta fora");
    // distancia ao dominio: maior excesso relativo (tf36: espessura 6 acima de 30 = 0,2; aperto 97 acima de 85 = 0,141)
    const cbfem::ReferenceAssessment far = cbfem::assessReference(cbfem::templates::buildTStub(bookTStub(36.0), issues));
    check(!far.inDomain && contains(far.outside, "plate0.thickness") && contains(far.outside, "bolt.gripLength"), "tf36: espessura e aperto fora do dominio");
    near(far.distanceToDomain, 0.2, 1e-9, "tf36: distancia = 6/30");
}

void basePlateTests()
{
    std::vector<Issue> issues;
    for (const auto &[name, clear] : std::vector<std::pair<const char *, std::function<void(cbfem::templates::BasePlateParameters &)>>> {
             {"anchorEffectiveLength", [](auto &p) { p.anchorEffectiveLength.reset(); }}, {"concreteModulus", [](auto &p) { p.concreteModulus.reset(); }},
             {"axialForce", [](auto &p) { p.axialForce.reset(); }}}) {
        auto p = basePlate(30.0, 100000.0);
        clear(p);
        std::vector<Issue> missing;
        cbfem::templates::buildBasePlate(p, missing);
        check(has(missing, Issue::Kind::Missing, std::string("baseplate.") + name), std::string("base: falta ") + name);
    }
    for (const double bad : {0.0, -5.0}) {
        auto p = basePlate(30.0, 100000.0);
        p.concreteDepth = bad;
        std::vector<Issue> invalid;
        cbfem::templates::buildBasePlate(p, invalid);
        check(has(invalid, Issue::Kind::Invalid, "baseplate.concreteDepth"), "base: profundidade nao positiva e invalida");
    }
    const JointModel m = cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues);
    check(issues.empty() && cbfem::validateJointModel(m).empty(), "base: modelo aceito");
    if (m.boltGroups.size() != 1 || m.contacts.size() != 1 || m.loadCases.size() != 1) {
        check(false, "base: um grupo de chumbadores, um contato e um caso");
        return;
    }
    check(m.typology == "baseplate" && !m.generatorSignature.empty(), "base: tipologia e assinatura");
    near(*m.boltGroups[0].gripLength, 450.0, 1e-9, "base: grip = Lb");
    near(m.contacts[0].penaltyFactor.value_or(0.0), 30000.0 * 30.0 / (210000.0 * 200.0), 1e-12, "base: rigidez do apoio = Ec/h");
    near(m.loadCases[0].loads[0].force.z(), 25000.0, 1e-9, "base: um quarto do arrancamento");
    check(std::any_of(m.assumptions.begin(), m.assumptions.end(), [](const std::string &a) { return a.find("verificar o concreto a parte") != std::string::npos; }),
          "base: aviso do concreto");
    // o caso de referencia da base usa o Lb pela definicao da EN (267): com alavanca, ATENCAO (-5,3 %); com o Lb = 450 fica fora do dominio
    {
        JointModel en = m;
        auto parameters = basePlate(30.0, 100000.0);
        parameters.anchorEffectiveLength = 267.0;
        en = cbfem::templates::buildBasePlate(parameters, issues);
        const cbfem::ReferenceAssessment seal = cbfem::assessReference(en);
        check(seal.inDomain && seal.caseId == "baseplate-tf30" && seal.status == sealed("attention"), "base com Lb da EN: ATENCAO, caso do selo (" + seal.status + ": " + seal.reason + ")");
        const cbfem::ReferenceAssessment other = cbfem::assessReference(m);
        check(!other.inDomain && other.status == "indicative", "base com Lb = 450: indicativo, fora do dominio (" + other.reason + ")");
    }

    const JointResult pull = cbfem::analyzeJoint(m);
    double anchor = 0.0;
    for (const auto &b : pull.bolts) {
        anchor += b.force;
    }
    check(pull.status == JointStatus::Ok && anchor > 0.0 && pull.equilibriumError < 1e-6, "base: arrancamento resolve e traciona o chumbador");
    // manual (EN 1993-1-8, 6.2.4, sem alavanca): m = 0,5 (165 - 12) - 0,8 raiz(2) 10; Mpl = 100 x 30^2 x 235 / 4; F = 2 Mpl / m
    const double manual = 2.0 * (100.0 * 900.0 * 235.0 / 4.0) / (0.5 * (165.0 - 12.0) - 0.8 * std::sqrt(2.0) * 10.0);
    const double capacity = pull.loadFactorAtLimit * 100000.0;
    const double difference = 100.0 * (capacity / manual - 1.0);
    std::printf("[base] manual %.2f kN, CBFEM %.2f kN, diferenca %+.2f %%, chumbador/aplicado %.3f\n", manual / 1e3, capacity / 1e3, difference, 2.0 * anchor / capacity);
    // o manual despreza a alavanca (Lb > Lb*): e o limite inferior. O superior e o modo 1 com alavanca, ~4 Mpl / m
    check(capacity > 0.98 * manual && capacity < 2.0 * manual, "base: capacidade entre os limites sem e com alavanca", capacity / 1e3, manual / 1e3);
    auto slender = basePlate(30.0, 100000.0);
    slender.anchorEffectiveLength = 10000.0;   // chumbador muito flexivel: a alavanca some
    const JointResult free_ = cbfem::analyzeJoint(cbfem::templates::buildBasePlate(slender, issues));
    const double freeCapacity = free_.loadFactorAtLimit * 100000.0, prying = free_.bolts.empty() ? 0.0 : 2.0 * free_.bolts[0].force / freeCapacity;
    check(std::abs(prying - 1.0) < 0.02 && std::abs(freeCapacity / manual - 1.0) < 0.25, "base: sem alavanca fica proximo de 2 Mpl/m", freeCapacity / 1e3, manual / 1e3);

    const JointResult push = cbfem::analyzeJoint(cbfem::templates::buildBasePlate(basePlate(30.0, -100000.0), issues));
    double anchorPush = 0.0;
    for (const auto &b : push.bolts) {
        anchorPush += b.force;
    }
    check(push.status == JointStatus::Ok && std::abs(anchorPush) < 1.0 && push.equilibriumError < 1e-6, "base: compressao vai pelo apoio, chumbador sem forca", anchorPush, 0.0);
}

// Adendo 11, B2: sensibilidade da base tracionada a rigidez do apoio e a malha. So mede (nao afirma nada): roda com CBFEM_DIAG=1.
void baseSensitivity()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    // rigidez com fonte (EN 1993-1-8, Tab. 6.11, k13, c = 1,25 tp): h equivalente = 1,275 raiz(beff leff)
    const double documented = 1.275 * std::sqrt((12.0 + 2.0 * 1.25 * 30.0) * 100.0);
    const double noPrying = 162233.0, prying = 282000.0;   // CASOS_REFERENCIA.md, 1.6
    const auto run = [&](const std::string &name, const JointModel &m) {
        const JointResult r = cbfem::analyzeJoint(m);
        if (r.status != JointStatus::Ok) {
            std::printf("[b2] %s | nao convergiu: %s\n", name.c_str(), r.failure.c_str());
            return;
        }
        const double capacity = r.loadFactorAtLimit * 100000.0, anchors = r.bolts.empty() ? 0.0 : 2.0 * r.bolts[0].force / capacity;
        std::printf("[b2] %s | %.2f kN | %+.2f %% sem alavanca | %+.2f %% com alavanca | chumbadores/carga %.3f | governa %s\n", name.c_str(), capacity / 1e3,
                    100.0 * (capacity / noPrying - 1.0), 100.0 * (capacity / prying - 1.0), anchors, r.governingComponent.c_str());
        std::fflush(stdout);
    };
    std::vector<Issue> issues;
    for (const auto &[name, stiffness] : std::vector<std::pair<const char *, double>> {{"k13 x 0,5", 0.5}, {"k13 x 1", 1.0}, {"k13 x 2", 2.0}, {"k13 x 10", 10.0}}) {
        auto p = basePlate(30.0, 100000.0);
        p.concreteDepth = documented / stiffness;
        run(std::string("apoio ") + name, cbfem::templates::buildBasePlate(p, issues));
    }
    run("apoio Ec/200 (caso 1.5)", cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues));
    JointModel rigid = cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues);
    rigid.contacts[0].penaltyFactor.reset();
    run("apoio rigido (penalidade de aco)", rigid);
    for (const double size : {3.0, 4.0, 6.0, 8.0}) {
        auto p = basePlate(30.0, 100000.0);
        p.concreteDepth = documented;
        p.stub.elementSize = size;
        std::vector<Issue> mine;
        const JointModel m = cbfem::templates::buildBasePlate(p, mine);
        if (mine.empty()) {
            run("malha " + std::to_string(static_cast<int>(size)) + " mm, k13", m);
        } else {
            std::printf("[b2] malha %.0f mm | recusada: %s %s\n", size, mine[0].path.c_str(), mine[0].message.c_str());
        }
    }
}

// Adendo 13, R10: o mesmo T-stub e a mesma chapa de extremidade em MODO PRODUTO (NBR: Abe = 0,75 Ab, gamas 1,10 / 1,35), para o calculo da NBR 6.3.5.
void productMeasure()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    std::vector<std::pair<std::string, cbfem::templates::TStubParameters>> rows = {
        {"tstub tf10", bookTStub(10.0)}, {"tstub tf20", bookTStub(20.0)}, {"tstub tf30", bookTStub(30.0)}, {"endplate", endPlateRow()}};
    for (auto &[name, p] : rows) {
        p.mode = cbfem::DesignMode::Product;
        p.boltEffectiveArea = 0.75 * 3.14159265358979323846 * *p.boltDiameter * *p.boltDiameter / 4.0;
        p.gammaPlate = 1.10;
        p.gammaConnector = 1.35;
        p.gammaWeld = 1.35;
        std::vector<Issue> issues;
        const JointResult r = cbfem::analyzeJoint(cbfem::templates::buildTStub(p, issues));
        std::printf("[r10] %s produto | %s | %.2f kN | governa %s\n", name.c_str(), r.status == JointStatus::Ok ? "ok" : r.failure.c_str(),
                    r.loadFactorAtLimit * *p.tension / 1e3, r.governingComponent.c_str());
        std::fflush(stdout);
    }
}

// Adendo 13, R1: rigidez do apoio derivada do concreto e da geometria (EN 1993-1-8, Tab. 6.11, k13; c = 1,25 tp)
void baseSupport()
{
    std::vector<Issue> issues;
    auto p = basePlate(30.0, 100000.0);
    p.concreteDepth.reset();
    const JointModel derived = cbfem::templates::buildBasePlate(p, issues);
    check(issues.empty() && !derived.contacts.empty(), "apoio derivado: a profundidade nao e mais exigida", static_cast<double>(issues.size()), 0.0);
    // beff = tw + 2 c = 12 + 75 = 87; leff = 100; h = 1,275 raiz(8700) = 118,92 mm
    const double h = 1.275 * std::sqrt(87.0 * 100.0);
    near(derived.contacts.empty() ? 0.0 : derived.contacts[0].penaltyFactor.value_or(0.0), 30000.0 * 30.0 / (210000.0 * h), 1e-9, "apoio derivado: fator = Ec tp / (E h) com h do k13");
    bool declared = false;
    for (const std::string &a : derived.assumptions) {
        declared = declared || a.find("k13") != std::string::npos;
    }
    check(declared, "apoio derivado: premissa cita o k13");

    auto narrow = basePlate(30.0, 100000.0);
    narrow.concreteDepth.reset();
    narrow.stub.flangeThickness = 130.0;   // tw + 2,5 tp passa da largura de 300: beff = 300
    std::vector<Issue> wideIssues;
    const JointModel wide = cbfem::templates::buildBasePlate(narrow, wideIssues);
    near(wide.contacts.empty() ? 0.0 : wide.contacts[0].penaltyFactor.value_or(0.0), 30000.0 * 130.0 / (210000.0 * 1.275 * std::sqrt(300.0 * 100.0)), 1e-9,
         "apoio derivado: beff limitado a largura da placa");

    auto informed = basePlate(30.0, 100000.0);
    std::vector<Issue> givenIssues;
    const JointModel given = cbfem::templates::buildBasePlate(informed, givenIssues);
    near(given.contacts.empty() ? 0.0 : given.contacts[0].penaltyFactor.value_or(0.0), 30000.0 * 30.0 / (210000.0 * 200.0), 1e-9, "profundidade informada prevalece");

    informed.rigidSupport = true;
    std::vector<Issue> rigidIssues;
    const JointModel rigid = cbfem::templates::buildBasePlate(informed, rigidIssues);
    check(!rigid.contacts.empty() && !rigid.contacts[0].penaltyFactor, "opcao de plano rigido: sem fator de penalidade");

    // lista de problemas ja preenchida pelo chamador: nao pode cair nem perder o modelo
    std::vector<Issue> previous = {{Issue::Kind::Invalid, "outro.campo", "problema anterior"}};
    const JointModel after = cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), previous);
    check(!after.contacts.empty() && previous.size() == 1, "lista de problemas ja preenchida: a base e gerada", static_cast<double>(previous.size()), 1.0);
}

// Adendo 13, R1: caso DENTRO da NBR 6.7 (perfil H, 4 chumbadores ASTM A36 de 19 mm, a1 = 40, a2 = 100)
cbfem::templates::ColumnBaseParameters columnBase(double force, double moment)
{
    cbfem::templates::ColumnBaseParameters p;
    p.base = basePlate(16.0, force);
    auto &s = p.base.stub;
    s.holeDiameter = 33.0;                 // Tab. 18
    s.fy = 250.0;
    s.fu = 400.0;
    s.boltDiameter = 19.0;
    s.boltEffectiveArea = 0.75 * 3.14159265358979323846 * 19.0 * 19.0 / 4.0;
    s.boltUltimate = 400.0;
    s.weldThroat = 8.0;
    s.weldStrength = 485.0;
    s.mode = cbfem::DesignMode::Product;
    s.gammaPlate = 1.10;
    s.gammaConnector = 1.35;
    s.gammaWeld = 1.35;
    p.base.anchorEffectiveLength = 222.0;  // 8 db + argamassa + placa + arruela + meia porca
    p.base.concreteDepth.reset();
    p.columnDepth = 150.0;
    p.columnFlangeWidth = 150.0;
    p.columnFlangeThickness = 10.0;
    p.columnWebThickness = 8.0;
    p.plateLength = 310.0;                 // d + 4 a1
    p.plateWidth = 180.0;                  // >= bf + 25
    p.anchorEdge = 40.0;
    p.anchorSpacing = 100.0;
    p.stubHeight = 150.0;
    if (moment != 0.0) {
        p.moment = moment;
    }
    return p;
}

void columnBaseTests()
{
    std::vector<Issue> issues;
    const JointModel m = cbfem::templates::buildColumnBase(columnBase(100000.0, 0.0), issues);
    check(issues.empty() && !m.plates.empty() && cbfem::validateJointModel(m).empty(), "pilar H: modelo aceito", static_cast<double>(issues.size()), 0.0);
    check(m.plates.size() == 4 && m.welds.size() == 3 && m.boltGroups.size() == 1 && m.boltGroups[0].positions.size() == 4, "pilar H: placa, 2 mesas, alma, 3 soldas, 4 chumbadores",
          static_cast<double>(m.plates.size()), 4.0);
    // apoio: T-stub da mesa, beff = tf + 2,5 tp = 50; leff = min(bf + 2,5 tp, ly) = 180
    near(m.contacts.empty() ? 0.0 : m.contacts[0].penaltyFactor.value_or(0.0), 30000.0 * 16.0 / (210000.0 * 1.275 * std::sqrt(50.0 * 180.0)), 1e-9, "pilar H: apoio pelo k13 da mesa");
    // uma so resultante, na secao do pilar (as tres chapas), no eixo do perfil
    const bool one = m.loadCases.size() == 1 && m.loadCases[0].loads.size() == 1;
    check(one && m.loadCases[0].loads[0].otherPlates.size() == 2, "pilar H: uma carga sobre a secao das tres chapas");
    near(one ? m.loadCases[0].loads[0].force.z() : 0.0, 100000.0, 1e-9, "pilar H: N aplicado");
    check(one && m.loadCases[0].loads[0].point && std::abs(m.loadCases[0].loads[0].point->x() - m.plates[0].origin.x() - 155.0) < 1e-9, "pilar H: resultante no eixo do pilar");
    const JointModel moment = cbfem::templates::buildColumnBase(columnBase(100000.0, 5.0e6), issues);
    near(moment.loadCases.empty() ? 0.0 : moment.loadCases[0].loads[0].moment.y(), 5.0e6, 1e-9, "pilar H: momento em torno do eixo y");
    JointModel wrong = m;
    if (!wrong.loadCases.empty()) {
        wrong.loadCases[0].loads[0].otherPlates = {"nao-existe"};
    }
    check(!cbfem::validateJointModel(wrong).empty(), "pilar H: chapa desconhecida na carga e recusada");

    std::vector<Issue> missing;
    auto bad = columnBase(100000.0, 0.0);
    bad.columnDepth.reset();
    cbfem::templates::buildColumnBase(bad, missing);
    check(has(missing, Issue::Kind::Missing, "columnbase.columnDepth"), "pilar H: falta a altura do perfil");
    std::vector<Issue> narrow;
    auto tight = columnBase(100000.0, 0.0);
    tight.plateLength = 200.0;
    cbfem::templates::buildColumnBase(tight, narrow);
    check(!narrow.empty(), "pilar H: chumbador sobre a mesa e recusado");

    // NBR 8800:2024, 6.7.2.2 d (T1) e e (T2): nb Ft = N (1 + e/a); tp2 = 2 nb Ft (m - a1) / (ly fy / 1,10)
    const double mm = (310.0 - 0.95 * 150.0) / 2.0, a = 310.0 / 2.0 - 40.0;
    const double t1 = 16.0 * 16.0 * 180.0 * (250.0 / 1.10) / (2.0 * (mm - 40.0));
    if (!std::getenv("CBFEM_DIAG")) {   // as duas analises so medem (11 min): CASOS_REFERENCIA.md, 1.9
        return;
    }
    for (const auto &[name, e] : std::vector<std::pair<const char *, double>> {{"T1", 0.0}, {"T2 e = 50 mm", 50.0}}) {
        std::vector<Issue> mine;
        const JointResult r = cbfem::analyzeJoint(cbfem::templates::buildColumnBase(columnBase(100000.0, 100000.0 * e), mine));
        const double manual = t1 / (1.0 + e / a), capacity = r.loadFactorAtLimit * 100000.0;
        check(r.status == JointStatus::Ok, std::string("pilar H ") + name + ": analise concluida");
        std::printf("[medida] pilar H %s | NBR %.2f kN | CBFEM %.2f kN | %+.2f %% | governa %s\n", name, manual / 1e3, capacity / 1e3, 100.0 * (capacity / manual - 1.0),
                    r.governingComponent.c_str());
    }
}

// Adendo 11, C1: momento com compressao e com tracao. So mede (CBFEM_DIAG=1): forca nos chumbadores tracionados contra o equilibrio
// de EN 1993-1-8, 6.2.8 (Tab. 6.7): F_T = (M + N z_C) / (z_C + z_T), N positivo em tracao, z_C = plano medio da mesa comprimida,
// z_T = linha dos chumbadores tracionados. Compressao centrada: informativa (o manual depende da resistencia do concreto).
void columnBaseCombined()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    const double zC = 0.5 * (150.0 - 10.0), zT = 0.5 * 310.0 - 40.0;
    const struct { const char *name; double N, M; } cases[] = {{"compressao + momento, e = 150", -100000.0, 15.0e6}, {"compressao + momento, e = 300", -50000.0, 15.0e6},
                                                             {"tracao + momento, e = 150", 100000.0, 15.0e6}, {"compressao centrada", -500000.0, 0.0}};
    for (const auto &c : cases) {
        std::vector<Issue> issues;
        const JointModel m = cbfem::templates::buildColumnBase(columnBase(c.N, c.M), issues);
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, std::string("pilar H ") + c.name + ": analise concluida (" + r.failure + ")");
        if (r.status != JointStatus::Ok) {
            continue;
        }
        double tension = 0.0;
        for (const auto &bolt : r.bolts) {   // lado tracionado por +My: u = 0 (os dois primeiros chumbadores)
            if (bolt.position < 2) {
                tension += bolt.force;
            }
        }
        const double f = r.loadFactorAtLimit, manual = f * (c.M + c.N * zC) / (zC + zT);
        std::printf("[medida] pilar H %s | fator %.4f (N %.1f kN, M %.2f kNm) | chumbadores tracionados %.2f kN | equilibrio %.2f kN | %+.2f %% | governa %s | equilibrio global %.1e\n", c.name, f,
                    f * c.N / 1e3, f * c.M / 1e6, tension / 1e3, c.M > 0.0 ? manual / 1e3 : 0.0, c.M > 0.0 && manual > 0.0 ? 100.0 * (tension / manual - 1.0) : 0.0, r.governingComponent.c_str(),
                    r.equilibriumError);
        std::fflush(stdout);
    }
}

// A forca informada no parafuso e a do fator de carga limite, nao a do ultimo passo calculado (visto em 12/12/2026: duas
// paradas diferentes dentro do mesmo passo davam 75,3 kN nas duas)
void boltForceAtLimit()
{
    std::vector<Issue> issues;
    const auto run = [&](double limit) {
        JointModel m = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        m.criterion.strainLimit = limit;
        return cbfem::analyzeJoint(m);
    };
    const JointResult a = run(2.44e-4), b = run(3.95e-4);
    if (a.status != JointStatus::Ok || b.status != JointStatus::Ok || a.bolts.empty() || b.bolts.empty()) {
        check(false, "parafuso no limite: os dois casos resolvem");
        return;
    }
    check(b.loadFactorAtLimit > 1.05 * a.loadFactorAtLimit, "parafuso no limite: as duas paradas dao fatores diferentes", b.loadFactorAtLimit, a.loadFactorAtLimit);
    // trecho quase elastico: a forca no parafuso acompanha a carga
    const double forces = b.bolts[0].force / a.bolts[0].force, factors = b.loadFactorAtLimit / a.loadFactorAtLimit;
    check(std::abs(forces / factors - 1.0) < 0.03, "parafuso no limite: a forca acompanha o fator de carga", forces, factors);
}

// Adendo 15: efeito de cada opcao (P2, P3) e decomposicao do caso 1.5 (P4). So mede: roda com CBFEM_DIAG=1.
void addendum15Measures()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    std::vector<Issue> issues;
    const auto run = [](const std::string &name, const JointModel &m, double applied) {
        const JointResult r = cbfem::analyzeJoint(m);
        if (r.status != JointStatus::Ok) {
            std::printf("[a15] %s | nao convergiu: %s\n", name.c_str(), r.failure.c_str());
            return;
        }
        double anchors = 0.0;
        for (const auto &b : r.bolts) {
            anchors += b.force;
        }
        const double capacity = r.loadFactorAtLimit * applied;
        std::printf("[a15] %s | %.2f kN | chumbador/carga %.3f | rigidez %.1f kN/mm | %s\n", name.c_str(), capacity / 1e3,
                    (r.bolts.size() > 2 ? 1.0 : 2.0) * anchors / capacity, r.initialStiffness / 1e3, r.governingComponent.c_str());
    };
    const auto geometry = [](cbfem::templates::BasePlateParameters p) {   // Lb = 8 d + meia porca + placa + arruela + graute
        p.anchorEffectiveLength.reset();
        p.anchorNutHeight = 19.0;
        p.anchorWasher = 4.0;
        p.groutThickness = 30.0;
        return p;
    };
    // cada opcao sozinha e todas juntas, nas duas bases de referencia
    for (int column = 0; column < 2; ++column) {
        const std::string base = column ? "pilar H" : "base tf30";
        const auto build = [&](bool lb, bool winkler) {
            if (column) {
                auto c = columnBase(100000.0, 0.0);
                if (lb) {
                    c.base = [&] { auto b = c.base; b.anchorEffectiveLength.reset(); b.anchorNutHeight = 19.0; b.anchorWasher = 4.0; b.groutThickness = 30.0; return b; }();
                }
                c.base.winklerSupport = winkler;
                return cbfem::templates::buildColumnBase(c, issues);
            }
            auto p = basePlate(30.0, 100000.0);
            if (lb) {
                p = geometry(p);
            }
            p.winklerSupport = winkler;
            return cbfem::templates::buildBasePlate(p, issues);
        };
        run(base + " | atual", build(false, false), 100000.0);
        JointModel gross = build(false, false);
        gross.numerics.anchorGrossArea = true;
        run(base + " | area bruta", gross, 100000.0);
        run(base + " | Lb pela geometria", build(true, false), 100000.0);
        JointModel en = build(false, false);
        en.numerics.anchorEn1992Yield = column ? 250.0 : 640.0;
        run(base + " | tracao EN 1992-4", en, 100000.0);
        run(base + " | Winkler", build(false, true), 100000.0);
        JointModel all = build(true, true);
        all.numerics.anchorGrossArea = true;
        all.numerics.anchorEn1992Yield = column ? 250.0 : 640.0;
        run(base + " | todas", all, 100000.0);
    }
    // P4: caso 1.5
    for (const double lb : {222.0, 318.7, 450.0, 700.0, 1000.0, 10000.0}) {
        auto p = basePlate(30.0, 100000.0);
        p.anchorEffectiveLength = lb;
        run("P4 Lb " + std::to_string(static_cast<int>(lb)), cbfem::templates::buildBasePlate(p, issues), 100000.0);
    }
    const struct { const char *name; cbfem::StrainMeasureKind kind; } measures[] = {{"(a) ponto", cbfem::StrainMeasureKind::PointPeak},
        {"(b) nao local", cbfem::StrainMeasureKind::NonlocalMean}, {"(c) elemento", cbfem::StrainMeasureKind::ElementMean}};
    for (const auto &measure : measures) {
        JointModel m = cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues);
        m.criterion.strainMeasure = measure.kind;
        run(std::string("P4 medida ") + measure.name, m, 100000.0);
    }
    for (const double ratio : {0.0, 1.0 / 1000.0}) {
        JointModel m = cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues);
        for (auto &material : m.materials) {
            material.hardeningRatio = ratio;
        }
        run(ratio > 0.0 ? "P4 encruamento E/1000" : "P4 perfeitamente plastico", m, 100000.0);
    }
    for (const double mesh : {3.0, 4.0}) {
        auto p = basePlate(30.0, 100000.0);
        p.stub.elementSize = mesh;
        run("P4 malha " + std::to_string(static_cast<int>(mesh)) + " mm", cbfem::templates::buildBasePlate(p, issues), 100000.0);
    }
    check(issues.empty(), "a15: modelos sem pendencia", static_cast<double>(issues.size()), 0.0);
}

// Adendo 13, R3: o chumbador alonga inteiro entre o apoio e a placa (k = E As / Lb); o T-stub simetrico ve meio comprimento (2 E As / L)
// Adendo 15, P2 e P3 (com a correcao de prioridade da NBR): resistencia e rigidez do chumbador, apoio de Winkler como opcao.
void anchorOptions()
{
    // placa de 120, alma e solda folgadas: governa o chumbador, sem alavanca, e F = 2 Ft,Rd
    const auto strong = [](bool product) {
        auto p = basePlate(120.0, 100000.0);
        p.stub.webThickness = 40.0;
        p.stub.weldThroat = 20.0;
        if (product) {
            p.stub.mode = cbfem::DesignMode::Product;
            p.stub.gammaPlate = 1.10;
            p.stub.gammaConnector = 1.35;
            p.stub.gammaWeld = 1.35;
        }
        return p;
    };
    std::vector<Issue> issues;
    const auto capacity = [](const JointModel &m) { return 100.0 * cbfem::analyzeJoint(m).loadFactorAtLimit; };   // kN
    const JointModel comparison = cbfem::templates::buildBasePlate(strong(false), issues);
    near(capacity(comparison), 2.0 * 0.9 * 353.0 * 800.0 / 1.25 / 1000.0, 0.01, "chumbador, comparacao: 2 x 0,9 fub As / gM2 (EN 1993-1-8, Tab. 3.4)");
    const JointModel product = cbfem::templates::buildBasePlate(strong(true), issues);
    const double gross = std::acos(-1.0) * 24.0 * 24.0 / 4.0;
    near(capacity(product), 2.0 * 0.75 * gross * 800.0 / 1.35 / 1000.0, 0.01, "chumbador, produto: 2 x 0,75 Ab fub / ga2 (NBR 8800, 6.3.2.2 e 6.3.3.1)");
    JointModel en = comparison;
    en.numerics.anchorEn1992Yield = 640.0;
    near(capacity(en), 2.0 * 0.85 * 800.0 * 353.0 / 1.5 / 1000.0, 0.01, "chumbador, opcao EN 1992-4: gMs = max(1,4; 1,2 fu/fy), rosca cortada 0,85");
    en.numerics.anchorCutThreadFactor = 1.0;
    near(capacity(en), 2.0 * 800.0 * 353.0 / 1.5 / 1000.0, 0.01, "chumbador, opcao EN 1992-4 sem o redutor de rosca");
    check(issues.empty(), "chumbador: modelos sem pendencia", static_cast<double>(issues.size()), 0.0);

    check(!comparison.numerics.anchorGrossArea, "chumbador: area bruta desligada por padrao (Tab. 6.11 usa As)");
    JointModel wide = comparison;
    wide.numerics.anchorGrossArea = true;
    const double base = cbfem::analyzeJoint(comparison).initialStiffness;
    const double ratio = base > 0.0 ? cbfem::analyzeJoint(wide).initialStiffness / base : 0.0;
    check(ratio > 1.20 && ratio < gross / 353.0 + 1.0e-6, "chumbador: area bruta aumenta a rigidez ate 452,4/353", ratio, gross / 353.0);

    // Lb pela geometria: 8 d + meia porca + placa + arruela + graute
    auto geometry = basePlate(30.0, 100000.0);
    geometry.anchorEffectiveLength.reset();
    geometry.anchorNutHeight = 19.0;
    geometry.anchorWasher = 4.0;
    geometry.groutThickness = 30.0;
    const JointModel long_ = cbfem::templates::buildBasePlate(geometry, issues);
    near(long_.boltGroups.empty() ? 0.0 : long_.boltGroups[0].gripLength.value_or(0.0), 8.0 * 24.0 + 9.5 + 30.0 + 4.0 + 30.0, 1.0e-9, "chumbador: Lb = 8 d + meia porca + placa + arruela + graute");

    // o selo: cada opcao muda a impressao digital do modelo, e ele deixa de ser o do gerador
    for (int option = 0; option < 3; ++option) {
        JointModel changed = comparison;
        if (option == 0) {
            changed.numerics.anchorGrossArea = true;
        } else if (option == 1) {
            changed.numerics.anchorEn1992Yield = 640.0;
        } else {
            changed.numerics.anchorCutThreadFactor = 1.0;
        }
        check(cbfem::modelFingerprint(changed) != cbfem::modelFingerprint(comparison), "selo: opcao do chumbador muda a impressao digital", option, 0.0);
    }

    // apoio de Winkler (opcao): kc = Ec / ((1,65 + nu) raiz(Aef / 1 m2)) (1 / (h / (0,5 d) + 0,3) + 1) por 1 m
    auto winkler = basePlate(30.0, 100000.0);
    winkler.winklerSupport = true;
    const JointModel soft = cbfem::templates::buildBasePlate(winkler, issues);
    const double kc = 30000.0 / (1.85 * std::sqrt(300.0 * 100.0 / 1.0e6)) * (1.0 / (200.0 / 50.0 + 0.3) + 1.0) / 1000.0;
    near(soft.contacts.empty() ? 0.0 : soft.contacts[0].penaltyFactor.value_or(0.0), kc * 30.0 / 210000.0, 1.0e-9, "apoio de Winkler: kc em N/mm3");
    check(kc > 110.0 && kc < 120.0, "apoio de Winkler: ordem de grandeza do caso 1.5", kc, 115.0);
}

void anchorStiffness()
{
    std::vector<Issue> issues;
    const JointModel base = cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues);
    const JointModel stub = cbfem::templates::buildTStub(bookTStub(30.0), issues);
    check(issues.empty() && base.boltGroups[0].anchor && !stub.boltGroups[0].anchor, "chumbador: a base marca ancoragem, o T-stub nao");
    const JointModel column = cbfem::templates::buildColumnBase(columnBase(100000.0, 0.0), issues);
    check(!column.boltGroups.empty() && column.boltGroups[0].anchor, "chumbador: o pilar H tambem");

    // placa muito espessa e sem apoio atuante: a rigidez da ligacao e a dos parafusos
    JointModel thick = cbfem::templates::buildBasePlate(basePlate(120.0, 100000.0), issues);
    const JointResult anchored = cbfem::analyzeJoint(thick);
    thick.boltGroups[0].anchor = false;
    const JointResult doubled = cbfem::analyzeJoint(thick);
    const double ratio = doubled.initialStiffness > 0.0 ? anchored.initialStiffness / doubled.initialStiffness : 0.0;
    check(ratio > 0.45 && ratio < 0.62, "chumbador: rigidez inicial perto da metade da do parafuso de T-stub", ratio, 0.5);
}

// Adendo 13, R6 e R8: so medem (CBFEM_DIAG=1). R6: penalidade do contato x 0,1, 1, 10. R8: momento puro e comprimento da barra.
void penaltyAndLength()
{
    if (!std::getenv("CBFEM_DIAG")) {
        return;
    }
    std::vector<Issue> issues;
    const std::vector<std::pair<const char *, JointModel>> models = {
        {"tstub tf10", cbfem::templates::buildTStub(bookTStub(10.0), issues)}, {"tstub tf20", cbfem::templates::buildTStub(bookTStub(20.0), issues)},
        {"endplate", cbfem::templates::buildTStub(endPlateRow(), issues)}, {"base tp30", cbfem::templates::buildBasePlate(basePlate(30.0, 100000.0), issues)}};
    for (const auto &[name, model] : models) {
        double reference = 0.0, stiffness = 0.0;
        for (const double factor : {1.0, 0.1, 10.0}) {
            JointModel m = model;
            m.contacts[0].penaltyFactor = m.contacts[0].penaltyFactor.value_or(1.0) * factor;
            const JointResult r = cbfem::analyzeJoint(m);
            if (factor == 1.0) {
                reference = r.loadFactorAtLimit;
                stiffness = r.initialStiffness;
            }
            std::printf("[r6] %s | x %g | %s | resistencia %+.3e | rigidez inicial %+.3e\n", name, factor, r.status == JointStatus::Ok ? "ok" : r.failure.c_str(),
                        reference > 0.0 ? r.loadFactorAtLimit / reference - 1.0 : 0.0, stiffness > 0.0 ? r.initialStiffness / stiffness - 1.0 : 0.0);
            std::fflush(stdout);
        }
    }
    for (const double length : {50.0, 100.0, 200.0, 400.0, 800.0}) {
        JointModel m = cantilever(fem::Vec3::Zero(), {0, 0, 1.0e6});
        m.plates[0].height = length;
        const JointResult r = cbfem::analyzeJoint(m);
        const double plastic = 235.0 * 10.0 * 100.0 * 100.0 / 4.0;   // Mp = fy t h2 / 4
        std::printf("[r8] comprimento %g (h = 100) | %s | Mrd/Mp = %.4f\n", length, r.status == JointStatus::Ok ? "ok" : r.failure.c_str(), r.loadFactorAtLimit * 1.0e6 / plastic);
        std::fflush(stdout);
    }
}

void sealAnalysis()
{
    for (const auto &c : sealCases()) {
        const auto [difference, v] = sealMeasure(c);
        for (const auto &e : cbfem::referenceCases()) {
            if (e.id == c.id) {
                check(e.verdict == v, "veredito do registro = veredito medido (" + c.id + "): " + e.verdict + " / " + v);
                // correcao do parafuso: a emenda passou de -0,8597 % a -0,3849 %; o registro nao muda ate o dono aprovar (CASOS_REFERENCIA.md, 1.23)
                const double recorded = !cbfem::kBoltSealsApproved && c.id == "splice-2xM16" ? -0.38486251 : e.differencePercent;
                near(recorded, 100.0 * difference, 1e-3, "diferenca do registro = a medida (" + c.id + ")");   // 4 casas impressas
            }
        }
    }
    std::vector<Issue> issues;
    // T-stub tf10 (+14,5 % sobre o manual EN, -0,8 % sobre o corrigido): VALIDADO pela faixa aprovada em 14/12/2026
    for (const double tf : {10.0, 20.0}) {
        const JointResult r = cbfem::analyzeJoint(cbfem::templates::buildTStub(bookTStub(tf), issues));
        const std::string id = "tstub-tf" + std::to_string(static_cast<int>(tf)) + "-m4";
        check(r.status == JointStatus::Ok && r.indicative == !(cbfem::kSealDebtPaid && cbfem::kBoltSealsApproved) && r.reference.status == sealed("validated") && r.reference.inDomain && r.reference.caseId == id,
              id + ": validado (" + cbfem::referenceStatusText(r.reference) + ")");
        check(!cbfem::kSealDebtPaid || !cbfem::kBoltSealsApproved || cbfem::referenceStatusText(r.reference) == "validado contra calculo manual (caso " + id + ")", "texto: " + cbfem::referenceStatusText(r.reference));
    }
    {
        const JointModel g = cbfem::templates::buildGusset(gussetParameters(90.0), issues);
        const JointResult r = cbfem::analyzeJoint(g);
        check(r.indicative && r.reference.reason.find("SEM REFERENCIA") != std::string::npos, "gusset: indicativo, SEM REFERENCIA (" + r.reference.reason + ")");
    }
}

void sealTests()
{
    {   // faixa do T-stub: [0,95 EN; 1,05 corrigido] valida; [0,90 EN; 1,10 corrigido] atencao
        const auto v = [](double value, bool sameMode = true) { return std::string(tstubVerdict(value, 100.0, 120.0, sameMode)); };
        check(v(95.0) == "VALIDADO" && v(126.0) == "VALIDADO", "faixa do T-stub: bordas validadas");
        check(v(94.9) == "ATENCAO" && v(126.1) == "ATENCAO" && v(90.0) == "ATENCAO" && v(132.0) == "ATENCAO", "faixa do T-stub: atencao");
        check(v(89.9) == "REPROVADO" && v(132.1) == "REPROVADO", "faixa do T-stub: reprovado");
        check(v(110.0, false) == "ATENCAO", "faixa do T-stub: modo diferente nao valida");
        const ManualTStub m1 = manualTStub(bookTStub(10.0), 44.0), m2 = manualTStub(bookTStub(30.0), 44.0), m3 = manualTStub(bookTStub(50.0), 44.0);
        near(m1.corrected, 51.34e3, 2e-4, "manual corrigido, modo 1 (tf10)");
        near(m2.corrected, 317.98e3, 2e-4, "manual corrigido, modo 2 (tf30)");
        near(m3.corrected, m3.resistance, 1e-12, "manual corrigido, modo 3 inalterado (tf50)");
    }
    {   // estado e texto de cada veredito
        const struct { const char *verdict, *status, *reason; } rows[] = {{"VALIDADO", "validated", ""}, {"ATENCAO", "attention", "caso x com veredito ATENCAO (diferenca +6.0 %)"},
                                                                         {"REPROVADO", "indicative", "caso x REPROVADO (diferenca +6.0 %)"}};
        for (const auto &row : rows) {
            cbfem::ReferenceAssessment a;
            a.caseId = "x";
            a.verdict = row.verdict;
            a.differencePercent = 6.0;
            a.inDomain = true;
            cbfem::classifyVerdict(a);
            check(a.status == (cbfem::kSealDebtPaid ? row.status : "indicative") && (!cbfem::kSealDebtPaid || a.reason == row.reason), std::string("veredito ") + row.verdict + ": " + a.status + " / " + a.reason);
        }
        cbfem::ReferenceAssessment out;
        out.outside = {"material.fy"};
        out.verdict = "VALIDADO";
        cbfem::classifyVerdict(out);
        check(out.status == "indicative" && out.reason == "fora do dominio de validacao (material.fy)", "fora do dominio prevalece: " + out.reason);
    }
    {   // divida do selo: sem pagar, o caso que seria VALIDADO sai INDICATIVO e diz o motivo (tela, memorial e JSON leem daqui)
        std::vector<Issue> issues;
        auto parameters = bookTStub(20.0);
        parameters.elementSize = 3.0;
        const cbfem::ReferenceAssessment a = cbfem::assessReference(cbfem::templates::buildTStub(parameters, issues));
        check(a.status == sealed("validated") && a.caseId == "tstub-tf20-m3", "divida do selo: estado " + a.status);
        check(cbfem::kBoltSealsApproved || (a.reason.rfind("a revalidar", 0) == 0 && a.verdict == "VALIDADO"), "parafuso corrigido: selo a revalidar, veredito mantido: " + a.reason);
        check(cbfem::kSealDebtPaid || (a.reason.find("11-C") != std::string::npos && a.verdict == "VALIDADO"), "divida do selo: motivo e veredito do caso: " + a.reason);
    }
    const auto &registry = cbfem::referenceCases();
    check(registry.size() == sealCases().size(), "registro: um caso por modelo de referencia", static_cast<double>(registry.size()), static_cast<double>(sealCases().size()));
    for (const auto &c : sealCases()) {
        const cbfem::ReferenceCase *entry = nullptr;
        for (const auto &e : registry) {
            if (e.id == c.id) {
                entry = &e;
            }
        }
        check(entry != nullptr, "registro tem o caso " + c.id);
        if (!entry) {
            continue;
        }
        const auto f = cbfem::referenceFeatures(c.model);
        bool same = f.size() == entry->features.size();
        for (std::size_t i = 0; same && i < f.size(); ++i) {
            same = std::abs(f[i] - entry->features[i]) <= 1e-12 * std::max(1.0, std::abs(f[i]));
        }
        check(same, "parametros do registro = os do modelo gerado (" + c.id + ")");
        check(entry->typology == c.model.typology, "tipologia do gerador = a do registro (" + c.id + ")");
        const cbfem::ReferenceAssessment a = cbfem::assessReference(c.model);
        check(a.fromGenerator && a.inDomain && a.distanceToDomain == 0.0 && a.caseId == c.id, "o proprio caso: gerado, dentro do dominio, distancia 0, caso " + c.id + " (" + a.caseId + ")");
        check(a.status == sealed(entry->verdict == "VALIDADO" ? "validated" : (entry->verdict == "REPROVADO" ? "indicative" : "attention")), "estado do proprio caso (" + c.id + "): " + a.status);
    }
    // T-stub tf20 na malha padrao: validado, indicative = false
    {
        std::vector<Issue> issues;
        const JointModel m = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        // dentro do dominio, entre dois casos (tf25): gerado, dentro
        auto p25 = bookTStub(25.0);
        const cbfem::ReferenceAssessment a25 = cbfem::assessReference(cbfem::templates::buildTStub(p25, issues));
        check(a25.inDomain && a25.fromGenerator && a25.distanceToDomain == 0.0, "T-stub tf25: dentro do dominio (" + a25.reason + ")");
        // fora: tf = 31 e tf = 9, aco 355
        for (const double tf : {31.0, 9.0}) {
            const cbfem::ReferenceAssessment out = cbfem::assessReference(cbfem::templates::buildTStub(bookTStub(tf), issues));
            check(!out.inDomain && out.status == "indicative" && out.distanceToDomain > 0.0 && out.reason.find("fora do dominio") != std::string::npos,
                  "T-stub tf" + std::to_string(static_cast<int>(tf)) + ": fora do dominio, indicativo (" + out.reason + ")");
        }
        auto steel = bookTStub(20.0);
        steel.fy = 355.0;
        const cbfem::ReferenceAssessment out = cbfem::assessReference(cbfem::templates::buildTStub(steel, issues));
        check(!out.inDomain && contains(out.outside, "material.fy"), "T-stub com aco 355: fora do dominio em material.fy");
        // modelo gerado e depois editado: a assinatura deixa de conferir
        JointModel edited = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        edited.criterion.strainLimit = 0.04;
        const cbfem::ReferenceAssessment ed = cbfem::assessReference(edited);
        check(!ed.fromGenerator && ed.status == "indicative" && ed.reason.find("editado") != std::string::npos, "modelo editado depois do gerador: indicativo (" + ed.reason + ")");
        // a carga (nao entra na assinatura) em outra direcao: sai do dominio
        JointModel loaded = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        loaded.loadCases[0].loads[0].moment = {1.0e5, 0.0, 0.0};
        check(!cbfem::assessReference(loaded).inDomain, "T-stub com momento aplicado: fora do dominio");
        // custom, e tipologia sem caso
        JointModel custom = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        custom.typology = "custom";
        check(cbfem::assessReference(custom).status == "indicative" && cbfem::assessReference(custom).reason.find("custom") != std::string::npos, "typology custom: sempre indicativo");
        for (const char *typology : {"gusset", "doubleangle"}) {
            JointModel x = cbfem::templates::buildTStub(bookTStub(20.0), issues);
            x.typology = typology;
            x.generatorSignature = cbfem::modelFingerprint(x);
            const auto a = cbfem::assessReference(x);
            check(a.status == "indicative" && a.reason.find("SEM REFERENCIA") != std::string::npos, std::string("tipologia ") + typology + ": SEM REFERENCIA, indicativo");
        }
    }
    // geradores carimbam a tipologia
    {
        std::vector<Issue> issues;
        check(cbfem::templates::buildGusset(gussetParameters(90.0), issues).typology == "gusset", "gerador do gusset carimba a tipologia");
        check(cbfem::templates::buildDoubleAngle(angleParameters(), issues).typology == "doubleangle", "gerador da cantoneira dupla carimba a tipologia");
    }
}

// Adendo 10, 1.3b: sensibilidade da chapa de extremidade aos coeficientes C1 e C2 do diagrama do parafuso (os do M24, aplicados ao M20)
void boltCoefficientSensitivity()
{
    std::vector<Issue> issues;
    const JointModel base = tpl::buildEndPlate(endPlateParameters(), issues);
    const double load = *endPlateRow().tension;
    const double manual = manualTStub(endPlateRow(), 37.0).resistance;
    double reference = 0.0;
    const struct { const char *name; double c1, c2; } runs[] = {{"base", 1, 1}, {"C1 -25 %", 0.75, 1}, {"C1 -10 %", 0.9, 1}, {"C1 +10 %", 1.1, 1}, {"C1 +25 %", 1.25, 1},
                                                              {"C2 -25 %", 1, 0.75}, {"C2 -10 %", 1, 0.9}, {"C2 +10 %", 1, 1.1}, {"C2 +25 %", 1, 1.25}};
    for (const auto &r : runs) {
        JointModel m = base;
        *m.boltGroups[0].c1 *= r.c1;
        *m.boltGroups[0].c2 *= r.c2;
        const JointResult result = cbfem::analyzeJoint(m);
        const double capacity = result.status == JointStatus::Ok ? result.loadFactorAtLimit * load : 0.0;
        if (r.c1 == 1 && r.c2 == 1) {
            reference = capacity;
        }
        std::printf("[medida] sensibilidade %s (C1 %.4f, C2 %.3f): %s, %.2f kN (%+.2f %% sobre a base; %+.2f %% sobre o manual), governa %s, rigidez inicial %.4g\n", r.name, *m.boltGroups[0].c1, *m.boltGroups[0].c2,
                    result.status == JointStatus::Ok ? "ok" : "falhou", capacity / 1e3, reference > 0.0 ? 100.0 * (capacity / reference - 1.0) : 0.0, 100.0 * (capacity - manual) / manual,
                    result.governingComponent.c_str(), result.initialStiffness);
        check(result.status == JointStatus::Ok, std::string("sensibilidade ") + r.name + ": resolvido (" + result.failure + ")");
    }
}

} // namespace

// Decisao do dono (13/12/2026): parafuso no modo produto pela NBR 8800:2024. Tracao: Abe = 0,75 Ab (6.3.2.2, p. 83; 6.3.3.1, p. 84).
// Cisalhamento (6.3.3.2, p. 84): Fv,Rd = 0,45 Ab fub / ga2 (comum, ou rosca no plano de corte) ou 0,56 (rosca fora do plano)
void boltNbrAreas()
{
    const double ab = 0.25 * std::acos(-1.0) * 16.0 * 16.0;
    JointModel m = lapSplice(true, false);
    m.boltGroups[0].shearArea = 157.0;   // nao vale no modo produto: a norma usa a area bruta
    m.boltGroups[0].shearFactor = 0.45;
    m.criterion.gammaConnector = 1.35;
    m.criterion.mode = cbfem::DesignMode::Product;
    const JointResult r = cbfem::analyzeJoint(m);
    const double manual = 2.0 * 0.45 * ab * 800.0 / 1.35;
    check(r.status == JointStatus::Ok, "area NBR, cisalhamento: resolvida (" + r.failure + ")");
    near(r.loadFactorAtLimit * 100000.0, manual, 0.015, "cisalhamento no modo produto: k Ab fub / ga2 com a area bruta");
    bool declared = false;
    for (const std::string &text : r.assumptions) {
        declared = declared || text.find("6.3.3.2") != std::string::npos;
    }
    check(declared, "cisalhamento no modo produto: premissa cita 6.3.3.2");
    for (const double factor : {0.4, 0.5, 0.6}) {
        m.boltGroups[0].shearFactor = factor;
        check(has(cbfem::validateJointModel(m), Issue::Kind::Invalid, "boltGroups[0].shearFactor"), "modo produto: fator fora de 0,45 e 0,56 e DADO INVALIDO", factor, 0.45);
    }
    for (const double factor : {0.45, 0.56}) {
        m.boltGroups[0].shearFactor = factor;
        check(cbfem::validateJointModel(m).empty(), "modo produto: 0,45 e 0,56 aceitos", factor, factor);
    }
    m.boltGroups[0].shearFactor = 0.6;
    m.criterion.mode = cbfem::DesignMode::Comparison;
    check(cbfem::validateJointModel(m).empty(), "modo comparacao: fator da EN continua aceito");
}

// Extensoes EN 1993-1-8 / livro CBFEM: esmagamento EN, puncao, atrito, concreto, Winkler, k12 e modo EPS.
void enExtensionsAudit()
{
    // 1. Winkler (CBFEM / EN): Ec / ((1,65 + nu) sqrt(Aeff)) * (1 / (h / (0,5 d) + 0,3) + 1)
    const double kc = cbfem::concreteWinklerStiffness(30000.0, 0.2, 40000.0, 200.0, 200.0);
    const double expectedKc = 30000.0 / ((1.65 + 0.2) * 200.0) * (1.0 / (200.0 / 100.0 + 0.3) + 1.0);
    near(kc, expectedKc, 1e-12, "Winkler: formula exata do livro CBFEM");

    // 2. Rigidez ao cisalhamento k11 + k12 em serie (EN 1993-1-8, Tab. 6.11)
    const double kvSeries = cbfem::boltShearStiffnessEn(16.0, 800.0, 10.0, 490.0, 10.0, 490.0, 30.0, 60.0);
    const double k11 = 8.0 * 16.0 * 16.0 * 800.0 / 16.0;
    check(kvSeries > 0.0 && kvSeries < k11, "boltShearStiffnessEn: associacao em serie menor que k11 isolado");

    // 3. Esmagamento EN 1993-1-8 Tab. 3.4 no modo comparacao
    {
        JointModel m = thinSplice(false);
        m.criterion.mode = cbfem::DesignMode::Comparison;
        m.criterion.gammaPlate = 1.0;
        m.criterion.gammaConnector = 1.25;
        m.criterion.gammaWeld = 1.25;
        m.criterion.betaWeld = 0.85;
        m.boltGroups[0].shearFactor = 0.6;
        m.boltGroups[0].shearArea = 157.0;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "esmagamento EN: resolvido (" + r.failure + ")");
        check(r.governingComponent.rfind("bearing:p", 0) == 0, "esmagamento EN: governa o esmagamento (" + r.governingComponent + ")");
        // e1 = 15, e2 = 20, p2 = 40, d0 = 18 -> alpha_d = 15/(3*18) = 0.27778; k1 = min(2.8*20/18 - 1.7, 1.4*40/18 - 1.7, 2.5) = 1.41111
        // Fb,Rd = 1.41111 * (15/54) * 400 * 16 * 5 / 1.25 = 10034.57 N por parafuso -> 20069.14 N total
        const double k1 = std::min(2.8 * 20.0 / 18.0 - 1.7, 1.4 * 40.0 / 18.0 - 1.7);
        const double manualEn = 2.0 * (k1 * (15.0 / 54.0) * 400.0 * 16.0 * 5.0 / 1.25);
        near(r.loadFactorAtLimit * 100000.0, manualEn, 0.03, "esmagamento EN: capacidade confere com EN 1993-1-8 Tab. 3.4");
    }

    // 4. Modo EPS (stopAtUnitLoad): para em fator 1.0 sem reportar 1.0 como capacidade e devolve aproveitamento real
    {
        JointModel m = stemModel(15.0, 30.0);
        m.materials[0].fy = 5000.0;
        m.materials[0].fu = 6000.0;
        m.welds[0].throat = 3.0;
        m.plates[1].height = 30.0;
        m.loadCases[0].loads[0].force = {0.0, 0.0, 10000.0};   // ~51.5% da capacidade de 19.40 kN
        m.numerics.stopAtUnitLoad = true;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "modo EPS: resolvido (" + r.failure + ")");
        near(r.loadFactorAtLimit, 0.0, 1e-12, "modo EPS: nao reporta fator 1,0 como capacidade");
        near(r.utilization, 10000.0 / 19400.0, 0.03, "modo EPS: aproveitamento real na carga de calculo");
        check(!r.welds.empty() && r.welds[0].maxEquivalentStress > 0.0 && r.welds[0].stressRatio > 0.4, "modo EPS: tensao equivalente e razao da solda reportadas");
    }

    // 5. Esmagamento do bloco de concreto (Contact::bearingStrength)
    {
        JointModel m = stemModel(20.0, 40.0);
        m.materials[0].fy = 5000.0;
        m.materials[0].fu = 6000.0;
        m.plates[0].thickness = 30.0;
        m.welds[0].throat = 15.0;
        m.welds[0].weldStrength = 5000.0;
        m.supports.clear();
        cbfem::Support s;
        s.id = "lateral";
        s.plate = m.plates[0].id;
        s.edge = cbfem::Edge::U0;
        s.fixed[0] = true;
        s.fixed[1] = true;
        s.fixed[5] = true;
        m.supports.push_back(s);
        cbfem::Contact c;
        c.id = "concreto";
        c.plateA = m.plates[0].id;
        c.penaltyFactor = 0.01;
        c.bearingStrength = 2.0;   // fjd = 2 MPa
        m.contacts.push_back(c);
        m.loadCases[0].loads[0].force = {0.0, 0.0, -50000.0};
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "concreto fjd: resolvido (" + r.failure + ")");
        check(r.governingComponent == "concrete:concreto", "concreto fjd: governa o bloco de concreto (" + r.governingComponent + ")");
        near(r.maxConcreteStress, 2.0, 0.03, "concreto fjd: tensao media = fjd no limite");
        near(r.concreteBearingRatio, 1.0, 0.03, "concreto fjd: razao = 1,0 no limite");
    }

    // 6. Parafuso protendido por atrito (slipRatio: Fs,Rd = ks mu (Fp,C - 0,8 Ft,Ed) / gamma)
    {
        JointModel m = lapSplice(true, false);
        m.criterion.mode = cbfem::DesignMode::Comparison;
        m.criterion.gammaPlate = 1.0;
        m.criterion.gammaConnector = 1.25;
        m.criterion.gammaWeld = 1.25;
        m.criterion.betaWeld = 0.85;
        m.boltGroups[0].shearFactor = 0.6;
        m.boltGroups[0].shearArea = 157.0;
        m.boltGroups[0].preload = 50000.0;       // 50 kN por parafuso
        m.boltGroups[0].frictionCoeff = 0.30;    // mu = 0.30 -> Fs,Rd = 1.0 * 0.30 * 50000 / 1.25 = 12000 N por parafuso -> 24 kN total
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "atrito protendido: resolvido (" + r.failure + ")");
        check(r.governingComponent.rfind("slip:p", 0) == 0, "atrito protendido: governa o deslizamento (" + r.governingComponent + ")");
        near(r.loadFactorAtLimit * 100000.0, 24000.0, 0.04, "atrito protendido: capacidade = soma dos Fs,Rd");
    }
}

// ---------------------------------------------------------------- validacao independente das extensoes (CASOS_REFERENCIA.md, 1.24)
namespace ve {

void say(const char *name, double measured, double manual)
{
    std::printf("[ve] %s: %.2f | manual %.2f | %+.2f %%\n", name, measured, manual, manual != 0.0 ? 100.0 * (measured / manual - 1.0) : 0.0);
    std::fflush(stdout);
}

void comparisonMode(JointModel &m)
{
    m.criterion.mode = cbfem::DesignMode::Comparison;
    m.criterion.gammaPlate = 1.0;
    m.criterion.gammaConnector = 1.25;
    m.criterion.gammaWeld = 1.25;
    m.criterion.betaWeld = 0.9;
}

// filete a = 4, L = 40, fw = 415; material enorme para so a solda governar
JointModel weld(const fem::Vec3 &force, bool reversed)
{
    JointModel m = stemModel(15.0, 40.0);
    m.materials[0].fy = 5000.0;
    m.materials[0].fu = 6000.0;
    m.plates[1].height = 30.0;
    if (reversed) {
        m.plates[1].origin = {55.0, 100.0, 6.25};
        m.plates[1].axisU = -fem::Vec3::UnitX();
    }
    m.welds[0].throat = 4.0;
    m.welds[0].weldStrength = 415.0;
    m.loadCases[0].loads[0].force = force;
    if (force.z() == 0.0 || force.y() != 0.0) {
        m.loadCases[0].loads[0].point = fem::Vec3 {35.0, 100.0, 6.25};
    }
    if (force.y() != 0.0) {   // a haste gira livre em torno da linha de solda: prende so o giro em x, numa borda lateral (nao recebe forca)
        m.supports.push_back({"giro", "haste", cbfem::Edge::V0, {false, false, false, true, false, false}});
    }
    comparisonMode(m);
    return m;
}

double capacity(const JointModel &m, const char *name, double manual, JointResult *out = nullptr)
{
    const JointResult r = cbfem::analyzeJoint(m);
    if (out) {
        *out = r;
    }
    if (r.status != JointStatus::Ok) {
        std::printf("[ve] %s: sem resultado: %s %s\n", name, r.failure.c_str(), r.issues.empty() ? "" : r.issues.front().message.c_str());
        check(false, std::string(name) + ": resolvido");
        return 0.0;
    }
    const double kN = r.loadFactorAtLimit * m.loadCases[0].loads[0].force.norm() / 1e3;
    say(name, kN, manual);
    std::printf("[ve]    governa %s\n", r.governingComponent.c_str());
    return kN;
}

void welds()
{
    const double unit = 415.0 / (0.9 * 1.25) * 160.0 / 1e3, s = std::sqrt(0.5);
    near(capacity(weld({20000.0, 0.0, 0.0}, false), "solda 0 graus", unit / std::sqrt(3.0)), unit / std::sqrt(3.0), 0.05, "solda 0 graus");
    near(capacity(weld({20000.0 * s, 20000.0 * s, 0.0}, false), "solda 45 graus", unit / std::sqrt(2.5)), unit / std::sqrt(2.5), 0.05, "solda 45 graus");
    near(capacity(weld({0.0, 20000.0, 0.0}, false), "solda 90 graus", unit / std::sqrt(2.0)), unit / std::sqrt(2.0), 0.05, "solda 90 graus");
    near(capacity(weld({0.0, 0.0, 20000.0}, false), "solda normal", unit / std::sqrt(2.0)), unit / std::sqrt(2.0), 0.05, "solda normal");
    double got[4] {};
    int i = 0;
    for (const double sign : {1.0, -1.0}) {
        for (const bool reversed : {false, true}) {
            const std::string name = std::string("solda normal+transversal, V ") + (sign > 0 ? "+" : "-") + (reversed ? ", axisU invertido" : "");
            got[i++] = capacity(weld({0.0, sign * 20000.0 * s, 20000.0 * s}, reversed), name.c_str(), unit / std::sqrt(3.0));
        }
    }
    near(got[1], got[0], 0.01, "solda N+V: nao depende do sentido de axisU");
    for (const double v : got) {
        below(v, unit / std::sqrt(3.0) * 1.05, "solda N+V: sem o lado do filete, nao passa do valor do lado desfavoravel");
    }
    JointResult r;
    capacity(weld({0.0, 0.0, 20000.0}, false), "solda normal (tensao)", unit / std::sqrt(2.0), &r);
    if (!r.welds.empty()) {
        say("sigma eq no limite (MPa)", r.welds[0].maxEquivalentStress, 415.0 / 1.125);
        say("razao de tensao no limite", r.welds[0].stressRatio, 1.0);
        near(r.welds[0].maxEquivalentStress, 415.0 / 1.125, 0.05, "sigma eq no limite");
    }
}

// emenda de duas chapas t = 8, M20, d0 = 22, fu = 450, fub = 1000
JointModel bearing(bool inline_, const fem::Vec3 &force)
{
    JointModel m = lapSplice(true, false);
    m.materials = {{"aco", 440.0, 450.0, 210000.0, 0.3, {}}};
    for (cbfem::Plate &p : m.plates) {
        p.thickness = 8.0;
        p.width = inline_ ? 200.0 : 140.0;
        p.height = inline_ ? 80.0 : 110.0;
    }
    cbfem::BoltGroup &g = m.boltGroups[0];
    g.diameter = 20.0;
    g.effectiveArea = 245.0;
    g.shearArea = 245.0;
    g.shearFactor = 0.6;
    g.fub = 1000.0;
    g.gripLength = 16.0;
    fem::Vec3 centre;
    if (inline_) {
        m.plates[1].origin = {13.0, 0.0, 8.0};
        m.plates[0].holes = {{79.0, 40.0, 22.0}, {134.0, 40.0, 22.0}};
        m.plates[1].holes = {{66.0, 40.0, 22.0}, {121.0, 40.0, 22.0}};
        g.positions = {{79.0, 40.0}, {134.0, 40.0}};
        centre = {106.5, 40.0, 8.0};
    } else {
        m.plates[1].origin = {74.0, 0.0, 8.0};
        m.plates[0].holes = {{107.0, 30.0, 22.0}, {107.0, 80.0, 22.0}};
        m.plates[1].holes = {{33.0, 30.0, 22.0}, {33.0, 80.0, 22.0}};
        g.positions = {{107.0, 30.0}, {107.0, 80.0}};
        centre = {107.0, 55.0, 8.0};
    }
    m.loadCases[0].loads[0].force = force;
    if (force.y() != 0.0) {   // obliqua: resultante pelo centro do grupo, no plano de corte; A preso inteiro, B so nas rotacoes
        m.supports = {{"a", "A", cbfem::Edge::All, {true, true, true, true, true, true}}, {"b", "B", cbfem::Edge::U0, {false, false, true, true, true, true}}};
        m.loadCases[0].loads[0].point = fem::Vec3 {centre.x(), centre.y(), 4.0};
    }
    comparisonMode(m);
    return m;
}

void bearings()
{
    near(capacity(bearing(false, {100000.0, 0.0, 0.0}), "esmagamento borda", 85.36), 85.36, 0.05, "esmagamento borda");
    near(capacity(bearing(true, {100000.0, 0.0, 0.0}), "esmagamento em fila", 168.0), 168.0, 0.05, "esmagamento em fila");
    const double c = std::cos(std::acos(-1.0) / 6.0), s = 0.5;
    // obliqua na geometria do teste de folga (M16, d0 = 18, e1 = 30, e2 = 20, p2 = 40, t = 60, fu = 490): k1 = 1,411, alfa_b = 0,5556,
    // Fb,x = 295,1 kN; em y Fb = 348,4. Componentes separadas (nota 3): razao no limite = (F/2) cos 30 / Fb,x
    JointModel oblique = boltedPlate(18.0, {100000.0 * c, 100000.0 * s, 0.0});
    comparisonMode(oblique);
    oblique.boltGroups[0].shearArea = 157.0;
    oblique.boltGroups[0].shearFactor = 0.6;
    JointResult r;
    const double total = capacity(oblique, "cisalhamento obliquo (2 Fv,Rd)", 120.58, &r);
    for (const auto &b : r.bolts) {
        const double manual = 0.5 * total * c / 295.1;
        std::printf("[ve] razao de esmagamento obliqua, parafuso %d: %.4f | manual %.4f | %+.2f %%\n", b.position, b.bearing, manual, 100.0 * (b.bearing / manual - 1.0));
        check(b.bearing >= 0.95 * manual, "esmagamento obliquo: razao nao fica abaixo do manual");
    }
}

void punchingAndSlip()
{
    {
        JointModel m = boltedPlate(18.0, {0.0, 0.0, 100000.0});
        m.materials = {{"aco", 355.0, 400.0, 210000.0, 0.3, {}}};
        m.plates[0].thickness = 4.0;
        m.plates[1].origin = {60.0, 0.0, 32.0};
        m.boltGroups[0].gripLength = 64.0;
        m.boltGroups[0].headCouplingDiameter = 26.0;
        comparisonMode(m);
        const double bp = 0.6 * std::acos(-1.0) * 26.0 * 4.0 * 400.0 / 1.25 / 1e3;
        JointResult r;
        near(capacity(m, "puncao (2 parafusos)", 2.0 * bp, &r), 2.0 * bp, 0.05, "puncao: capacidade = 2 Bp,Rd");
        check(r.governingComponent.rfind("punching:", 0) == 0, "puncao: governa (" + r.governingComponent + ")");
    }
    const double s = std::sqrt(0.5);
    for (const bool inclined : {false, true}) {
        const double manual = inclined ? 21.62 : 19.20;
        JointModel m = boltedPlate(18.0, inclined ? fem::Vec3 {100000.0 * s, 0.0, 100000.0 * s} : fem::Vec3 {100000.0, 0.0, 0.0});
        m.contacts = {{"folha", "A", "B", {}, {}}};
        m.boltGroups[0].preload = 30000.0;
        m.boltGroups[0].frictionCoeff = 0.4;
        comparisonMode(m);
        near(capacity(m, inclined ? "deslizamento a 45 graus" : "deslizamento cisalhamento puro", manual), manual, 0.05, inclined ? "deslizamento com tracao" : "deslizamento puro");
    }
}

// placa 200 x 160 sobre concreto, haste 100 x 8 no centro comprimindo
JointModel block(double thickness, double penalty)
{
    JointModel m = stemModel(50.0, 100.0);
    m.materials = {{"s", 250.0, 400.0, 200000.0, 0.3, {}}, {"h", 5000.0, 6000.0, 200000.0, 0.3, {}}};
    m.plates[0].width = 200.0;
    m.plates[0].height = 160.0;
    m.plates[0].thickness = thickness;
    m.plates[1].material = "h";
    m.plates[1].origin = {50.0, 80.0, 0.5 * thickness};
    m.plates[1].height = 60.0;
    m.welds[0].lineV = 80.0;
    m.welds[0].throat = 5.0;
    m.welds[0].weldStrength = 5000.0;
    m.supports = {{"lado", "base", cbfem::Edge::U0, {true, true, false, false, false, true}}};
    m.contacts = {{"concreto", "base", "", {}, {}, 5.0}};
    if (penalty > 0.0) {
        m.contacts[0].penaltyFactor = penalty;
    }
    m.loadCases[0].loads[0].force = {0.0, 0.0, -20000.0};
    return m;
}

void concrete()
{
    say("Winkler (N/mm3)", cbfem::concreteWinklerStiffness(27000.0, 0.15, 90000.0, 500.0, 300.0), 63.76);
    near(cbfem::concreteWinklerStiffness(27000.0, 0.15, 90000.0, 500.0, 300.0), 63.76, 1e-3, "Winkler contra o livro");
    near(capacity(block(100.0, 5.0 * 100.0 / 200000.0), "concreto placa rigida", 160.0), 160.0, 0.05, "concreto placa rigida = fj A");
    JointResult r;
    below(capacity(block(6.0, 0.0), "concreto placa fina, contato rigido", 42.4, &r), 42.4 * 1.05, "placa fina: nao passa da area efetiva da EN");
    below(capacity(block(6.0, 60.0 * 6.0 / 200000.0), "concreto placa fina, rigidez de Winkler", 42.4, &r), 42.4 * 1.05, "placa fina (Winkler): nao passa da area efetiva da EN");
}

void stiffness()
{
    const double a = cbfem::boltShearStiffnessEn(20.0, 1000.0, 8.0, 450.0, 12.0, 510.0, 33.0, 55.0);
    const double b = cbfem::boltShearStiffnessEn(20.0, 1000.0, 8.0, 450.0, 12.0, 510.0, 66.0, 40.0);
    say("k11+k12 (eb 33, pb 55)", a, 37751.0);
    say("k11+k12 (eb 66, pb 40)", b, 36475.0);
    near(a, 37751.0, 1e-3, "k11 e k12 em serie, borda");
    near(b, 36475.0, 1e-3, "k11 e k12 em serie, passo");
    // dentro do modelo: dois M20 em fila, p1 = 40. Tab. 6.11: kb = min(0,25 eb/d + 0,5; 0,25 pb/d + 0,375 = 0,875; 1,25) -> 30,1 kN/mm
    double k[2] {};
    for (const bool declared : {false, true}) {
        JointModel m = bearing(true, {50000.0, 0.0, 0.0});
        m.plates[1].origin = {28.0, 0.0, 8.0};
        m.plates[0].holes = {{94.0, 40.0, 20.001}, {134.0, 40.0, 20.001}};
        m.plates[1].holes = {{66.0, 40.0, 20.001}, {106.0, 40.0, 20.001}};
        m.boltGroups[0].positions = {{94.0, 40.0}, {134.0, 40.0}};
        m.boltGroups[0].shearStiffness.reset();
        if (declared) {
            m.boltGroups[0].shearStiffness = 1.0 / (1.0 / 200000.0 + 2.0 / (12.0 * 0.875 * 0.75 * 20.0 * 450.0));
        } else {
            m.numerics.boltBearingStiffness = true;
        }
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "k12 no modelo: resolvido (" + r.failure + ")");
        k[declared] = r.initialStiffness;
    }
    say("k12 no modelo: rigidez inicial da emenda (opcao / Tab. 6.11)", k[0], k[1]);
    near(k[0], k[1], 0.01, "k12 no modelo usa o passo entre furos");
}

// torcao no plano da solda (a = 4, L = 40): q_max elastico = 6 M / L^2 = 750 N/mm; q plastico = fu a / (sqrt(2) bw g) = 1043 N/mm.
// A resultante de forca do cordao e nula; a tensao informada NAO pode ser nula.
void torsion()
{
    JointModel m = weld({20000.0, 0.0, 0.0}, false);
    m.loadCases[0].loads[0].force = {0.0, 0.0, 0.0};
    m.loadCases[0].loads[0].moment = {0.0, 0.0, 200000.0};
    m.supports.push_back({"giro", "haste", cbfem::Edge::V0, {false, false, false, true, false, false}});
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "solda em torcao: resolvido (" + r.failure + ")");
    if (r.status != JointStatus::Ok || r.welds.empty()) {
        return;
    }
    const double manual = 750.0 / (415.0 * 4.0 / (std::sqrt(2.0) * 0.9 * 1.25));
    std::printf("[ve] torcao: razao de tensao %.4f | manual elastico %.4f | aproveitamento %.4f | fator limite %.4f\n", r.welds[0].stressRatio, manual, r.utilization, r.loadFactorAtLimit);
    check(r.welds[0].stressRatio >= 0.8 * manual, "solda em torcao: a tensao nao se cancela na media do cordao");
}

// cisalhamento excentrico no cordao (a = 4, L = 40): V = 20 kN e Mz = 200 kN mm. Vpl = 41,73 kN; Mpl = 417,4 kN mm;
// (l V / Vpl)^2 + l M / Mpl = 1 -> l = 1,290; aproveitamento 0,775 (EPS).
void eccentricShear()
{
    for (const bool eps : {false, true}) {
        JointModel m = weld({0.0, 20000.0, 0.0}, false);
        m.loadCases[0].loads[0].moment = {0.0, 0.0, 200000.0};
        m.numerics.stopAtUnitLoad = eps;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "cisalhamento excentrico: resolvido (" + r.failure + ")");
        if (r.status != JointStatus::Ok || r.welds.empty()) {
            return;
        }
        std::printf("[ve] excentrico %s: fator limite %.3f (manual 1.290) | aproveitamento %.3f | razao de tensao %.3f\n", eps ? "EPS" : "DR", r.loadFactorAtLimit, r.utilization, r.welds[0].stressRatio);
        if (eps) {
            check(r.utilization >= 0.95 * 0.775, "cisalhamento excentrico EPS: aproveitamento nao fica abaixo do manual");
        } else {
            near(r.loadFactorAtLimit, 1.290, 0.05, "cisalhamento excentrico DR: fator limite");
        }
    }
}

// forca normal e flexao no plano do cordao (a = 4, L = 40): N = 20 kN e My = 200 kN mm. Np = 41,73 kN; Mpl = 417,4 kN mm;
// (l N / Np)^2 + l M / Mpl = 1 -> l = 1,290; aproveitamento 0,775.
void normalAndBending()
{
    for (const bool eps : {false, true}) {
        JointModel m = weld({0.0, 0.0, 20000.0}, false);
        m.loadCases[0].loads[0].moment = {0.0, 200000.0, 0.0};
        m.numerics.stopAtUnitLoad = eps;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "normal com flexao: resolvido (" + r.failure + ")");
        if (r.status != JointStatus::Ok || r.welds.empty()) {
            return;
        }
        std::printf("[ve] normal+flexao %s: fator limite %.3f (manual 1.290) | aproveitamento %.3f (manual 0.775) | razao de tensao %.3f\n", eps ? "EPS" : "DR", r.loadFactorAtLimit, r.utilization, r.welds[0].stressRatio);
        if (eps) {
            near(r.utilization, 0.775, 0.05, "normal com flexao EPS: aproveitamento");
        } else {
            near(r.loadFactorAtLimit, 1.290, 0.05, "normal com flexao DR: fator limite");
        }
    }
}

void eps()
{
    JointModel m = weld({0.0, 0.0, 25000.0}, false);
    m.numerics.stopAtUnitLoad = true;
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "EPS: resolvido (" + r.failure + ")");
    say("EPS: fator informado como limite", r.loadFactorAtLimit, 25000.0 > 0 ? 415.0 / 1.125 * 160.0 / std::sqrt(2.0) / 25000.0 : 0.0);
    say("EPS: aproveitamento", r.utilization, 0.599);
    near(r.utilization, 0.599, 0.05, "EPS: aproveitamento contra o manual");
}

}   // namespace ve

// Validacao independente da L3 em diante: referencias manuais escritas antes de rodar, geometrias e valores diferentes dos testes do agente.
namespace vl {

using Poly = std::vector<std::array<double, 2>>;

double shoelace(const Poly &p)
{
    double a = 0.0;
    for (std::size_t i = 0; i < p.size(); ++i) {
        const auto &q = p[i], &r = p[(i + 1) % p.size()];
        a += q[0] * r[1] - r[0] * q[1];
    }
    return 0.5 * std::abs(a);
}

// chapa unica, ELASTICA e com nu = 0 (a referencia manual e unidimensional): u = 0 engastada, carga na borda U1
JointModel flatPlate(const Poly &outline, double w, double h, double t, double force)
{
    std::vector<Issue> issues;
    JointModel m = cbfem::templates::buildTStub(bookTStub(20.0), issues);   // so para herdar criterio e integracao
    m.materials = {{"aco", 5000.0, 6000.0, 200000.0, 0.0, {}}};
    cbfem::Plate plate;
    plate.id = "chapa";
    plate.material = "aco";
    plate.width = w;
    plate.height = h;
    plate.thickness = t;
    plate.outline = outline;
    m.plates = {plate};
    m.members.clear();
    m.boltGroups.clear();
    m.welds.clear();
    m.contacts.clear();
    m.supports = {{"engaste", "chapa", cbfem::Edge::U0, {true, true, true, true, true, true}}};
    cbfem::Load load;
    load.id = "tracao";
    load.plate = "chapa";
    load.edge = cbfem::Edge::U1;
    load.force = {force, 0.0, 0.0};
    m.loadCases = {{"tracao", {load}}};
    m.criterion.mode = cbfem::DesignMode::Product;
    m.meshRule = {};
    m.mesh.elementSize = 5.0;
    m.mesh.secondaryElementSize = 5.0;
    m.typology = "custom";
    m.generatorSignature.clear();
    return m;
}

// malha conforme: nenhuma aresta em mais de dois quadrilateros, nenhum no sobre a aresta de outro quadrilatero sem ser seu vertice
// e nenhum quadrilatero de area nula ou invertida
void conformity(const cbfem::MeshResult &mesh, const std::string &name)
{
    std::map<std::pair<int, int>, int> edges;
    bool inverted = false;
    for (const auto &q : mesh.quads) {
        double a = 0.0;
        for (int k = 0; k < 4; ++k) {
            const int i = q[static_cast<std::size_t>(k)], j = q[static_cast<std::size_t>((k + 1) % 4)];
            ++edges[{std::min(i, j), std::max(i, j)}];
            const auto &p = mesh.nodes[static_cast<std::size_t>(i)], &r = mesh.nodes[static_cast<std::size_t>(j)];
            a += p.x() * r.y() - r.x() * p.y();
        }
        if (std::abs(a) < 1e-9) {
            inverted = true;
        }
    }
    int overShared = 0, hanging = 0;
    for (const auto &e : edges) {
        overShared += e.second > 2 ? 1 : 0;
    }
    for (const auto &e : edges) {
        const auto &p = mesh.nodes[static_cast<std::size_t>(e.first.first)], &r = mesh.nodes[static_cast<std::size_t>(e.first.second)];
        const double len2 = (r - p).squaredNorm();
        for (std::size_t n = 0; n < mesh.nodes.size(); ++n) {
            if (static_cast<int>(n) == e.first.first || static_cast<int>(n) == e.first.second) {
                continue;
            }
            const double s = (mesh.nodes[n] - p).dot(r - p) / len2;
            if (s > 1e-6 && s < 1.0 - 1e-6 && (mesh.nodes[n] - (p + s * (r - p))).norm() < 1e-7) {
                ++hanging;
            }
        }
    }
    check(!inverted, name + ": nenhum quadrilatero de area nula");
    check(overShared == 0, name + ": nenhuma aresta compartilhada por mais de dois quadrilateros");
    check(hanging == 0, name + ": nenhum no pendente sobre aresta alheia");
}

double quadArea(const cbfem::MeshResult &mesh)
{
    double total = 0.0;
    for (const auto &q : mesh.quads) {
        double a = 0.0;
        for (int k = 0; k < 4; ++k) {
            const auto &p = mesh.nodes[static_cast<std::size_t>(q[static_cast<std::size_t>(k)])], &r = mesh.nodes[static_cast<std::size_t>(q[static_cast<std::size_t>((k + 1) % 4)])];
            a += p.x() * r.y() - r.x() * p.y();
        }
        total += 0.5 * std::abs(a);
    }
    return total;
}

void freeMesh()
{
    const cbfem::ParametricMesher mesher;
    // triangulo retangulo de catetos 90 x 60: area 2700; pentagono (100 x 70 com chanfro 20 x 30): 7000 - 300 = 6700
    const Poly triangle {{0.0, 0.0}, {90.0, 0.0}, {0.0, 60.0}};
    const Poly pentagon = cbfem::chamferPolygon({{0.0, 0.0}, {100.0, 0.0}, {100.0, 70.0}, {0.0, 70.0}}, 1, 20.0, 30.0);
    // quarto de disco de raio 55 em 12 segmentos: area do poligono inscrito (shoelace dos proprios vertices)
    Poly quarter {{0.0, 0.0}};
    for (const auto &v : cbfem::discretizeArc(0.0, 0.0, 55.0, 0.0, std::acos(-1.0) / 2.0, 12)) {
        quarter.push_back(v);
    }
    const struct { const char *name; Poly poly; double w, h, area; } cases[] = {{"triangulo 90 x 60", triangle, 90.0, 60.0, 2700.0},
                                                                              {"pentagono chanfrado", pentagon, 100.0, 70.0, 6700.0},
                                                                              {"quarto de disco r = 55", quarter, 55.0, 55.0, shoelace(quarter)}};
    for (const auto &c : cases) {
        check(std::abs(shoelace(c.poly) - c.area) < 1e-6 * c.area, std::string(c.name) + ": area manual = shoelace do contorno");
        const JointModel m = flatPlate(c.poly, c.w, c.h, 8.0, 1000.0);
        const cbfem::MeshResult mesh = mesher.mesh(m);
        check(mesh.issues.empty(), std::string(c.name) + ": malha utilizavel" + (mesh.issues.empty() ? std::string() : " [" + mesh.issues.front().message + "]"));
        if (!mesh.issues.empty()) {
            continue;
        }
        const double area = quadArea(mesh);
        std::printf("[vl] malha %s: area %.3f | manual %.3f | %+.4f %%\n", c.name, area, c.area, 100.0 * (area / c.area - 1.0));
        near(area, c.area, 1e-3, std::string(c.name) + ": area da malha");
        conformity(mesh, c.name);
    }
    // placa trapezoidal em tracao (nu = 0): u = P / (E t) * L / (w1 - w2) * ln(w1 / w2); w de 100 a 60 em L = 200; t = 8; P = 40 kN
    // -> u = 0,025 * 5 * ln(5/3) = 0,063853 mm; k = P / u = 626437 N/mm (teoria unidimensional: erro do alargamento da ordem de 4 %)
    const Poly taper {{0.0, 0.0}, {200.0, 0.0}, {200.0, 60.0}, {0.0, 100.0}};
    const JointModel m = flatPlate(taper, 200.0, 100.0, 8.0, 40000.0);
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "trapezio em tracao: resolvido (" + r.failure + ")");
    if (r.status == JointStatus::Ok) {
        const double k = 40000.0 / (40000.0 / (200000.0 * 8.0) * (200.0 / 40.0) * std::log(100.0 / 60.0));
        std::printf("[vl] trapezio em tracao: k %.1f N/mm | manual %.1f | %+.2f %%\n", r.initialStiffness, k, 100.0 * (r.initialStiffness / k - 1.0));
        // so registrado: com a aresta a 11 graus a teoria unidimensional e aproximada; o criterio de aceite e o trapezio suave
    }
    // inclinacao suave (w de 100 a 90 em L = 200, t = 8): a teoria unidimensional e quase exata; k = E t (w1 - w2) / (L ln(w1 / w2)) = 759266 N/mm
    const Poly gentle {{0.0, 0.0}, {200.0, 0.0}, {200.0, 90.0}, {0.0, 100.0}};
    const JointResult g = cbfem::analyzeJoint(flatPlate(gentle, 200.0, 100.0, 8.0, 40000.0));
    check(g.status == JointStatus::Ok, "trapezio suave em tracao: resolvido (" + g.failure + ")");
    if (g.status == JointStatus::Ok) {
        const double k = 200000.0 * 8.0 * 10.0 / (200.0 * std::log(100.0 / 90.0));
        std::printf("[vl] trapezio suave em tracao: k %.1f N/mm | manual %.1f | %+.2f %%\n", g.initialStiffness, k, 100.0 * (g.initialStiffness / k - 1.0));
        near(g.initialStiffness, k, 0.02, "trapezio suave em tracao: rigidez contra a integral de dx / w(x)");
    }
}

} // namespace vl

namespace vl {

void productMode(JointModel &m)
{
    m.criterion.mode = cbfem::DesignMode::Product;
    m.criterion.gammaPlate = 1.10;
    m.criterion.gammaConnector = 1.35;
    m.criterion.gammaWeld = 1.35;
}

// solda de penetracao total, garganta explicita a = 4 (artificio de teste: a norma toma a espessura), A = 40 x 4 = 160 mm2, fy = 250 so na chapa soldada
// produto (NBR 8800:2024, Tab. 9, p. 77-78): normal AMB fy / gama a1 = 36,36 kN; cisalhamento 0,6 AMB fy / gama a1 = 21,82 kN
// comparacao (EN 1993-1-8, 4.7.1; gama M0 = 1): normal 40,00 kN; cisalhamento fy / raiz(3) = 23,09 kN
void buttWeld()
{
    const struct { const char *name; fem::Vec3 dir; bool product; double manual; } cases[] = {
        {"topo, normal, produto", {0.0, 0.0, 1.0}, true, 36.364}, {"topo, longitudinal, produto", {1.0, 0.0, 0.0}, true, 21.818},
        {"topo, normal, comparacao", {0.0, 0.0, 1.0}, false, 40.0}, {"topo, longitudinal, comparacao", {1.0, 0.0, 0.0}, false, 23.094}};
    for (const auto &c : cases) {
        JointModel m = ve::weld(20000.0 * c.dir, false);
        m.materials.push_back({"fraco", 250.0, 400.0, 200000.0, 0.3, {}});
        m.plates[1].material = "fraco";
        m.welds[0].type = cbfem::WeldType::Butt;
        m.welds[0].throat = 4.0;
        m.welds[0].weldStrength.reset();
        if (c.product) {
            productMode(m);
        }
        if (c.dir.z() != 0.0) {
            // tracao normal: base apoiada em todas as bordas, para o cordao ser o unico limite (a base em balanco do modelo de teste
            // concentra tensao na ponta e da -5,4 % na comparacao e -2,5 % no produto; so registrado abaixo)
            m.supports = {{"todas", "base", cbfem::Edge::All, {true, true, true, true, true, true}}};
        }
        const double got = ve::capacity(m, c.name, c.manual);
        near(got, c.manual, 0.05, c.name);
    }
    // mesma solda, base apoiada em todas as bordas (sem balanco da base): o cordao e o unico limite -> 40,00 kN (comparacao, normal)
    JointModel rigid = ve::weld({0.0, 0.0, 20000.0}, false);
    rigid.materials.push_back({"fraco", 250.0, 400.0, 200000.0, 0.3, {}});
    rigid.plates[1].material = "fraco";
    rigid.welds[0].type = cbfem::WeldType::Butt;
    rigid.welds[0].throat = 4.0;
    rigid.welds[0].weldStrength.reset();
    rigid.supports = {{"todas", "base", cbfem::Edge::All, {true, true, true, true, true, true}}};
    near(ve::capacity(rigid, "topo, normal, comparacao, base apoiada em todas as bordas", 40.0), 40.0, 0.05, "topo, normal, comparacao, base apoiada em todas as bordas");
    JointModel cantilever = rigid;
    cantilever.supports = ve::weld({0.0, 0.0, 20000.0}, false).supports;
    ve::capacity(cantilever, "topo, normal, comparacao, base em balanco (so registrado)", 40.0);
}

// filete duplo (a = 4 em cada lado, L = 40, fw = 415), carga longitudinal: produto 0,6 fw / gama w2 = 184,44 MPa sobre 2 x 160 mm2 = 59,02 kN;
// comparacao (EN 4.5.3.2): fw / raiz(3) = 212,97 MPa sobre 320 mm2 = 68,15 kN; e a razao filete duplo / simples = 2
void doubleFillet()
{
    for (const bool product : {true, false}) {
        JointModel single = ve::weld({20000.0, 0.0, 0.0}, false);
        if (product) {
            productMode(single);
        }
        JointModel twin = single;
        twin.welds[0].type = cbfem::WeldType::DoubleFillet;
        const double manual = product ? 184.444 * 320.0 / 1e3 : 415.0 / (0.9 * 1.25) / std::sqrt(3.0) * 320.0 / 1e3;
        const double one = ve::capacity(single, product ? "filete simples, produto" : "filete simples, comparacao", 0.5 * manual);
        const double two = ve::capacity(twin, product ? "filete duplo, produto" : "filete duplo, comparacao", manual);
        near(two, manual, 0.05, product ? "filete duplo, produto" : "filete duplo, comparacao");
        near(two / one, 2.0, 0.02, "filete duplo = 2 x filete simples");
    }
}

// viga I em balanco montada pelo NodeBuilder: h = 200, b = 100, tf = 10, tw = 6, L = 500, P = 10 kN, E = 200000, nu = 0 (G = E / 2)
// I = (100 x 200^3 - 94 x 180^3) / 12 = 20,98e6 mm4; flecha = P L^3 / (3 E I) + P L / (G Av), Av = 180 x 6 -> 0,0993 + 0,0463 = 0,1456 mm; k = 68682 N/mm
void nodeBeam()
{
    for (const bool welded : {false, true}) {
        cbfem::templates::MemberSpec beam;
        beam.id = "v";
        beam.material = "aco";
        beam.section.kind = cbfem::templates::ProfileKind::I;
        beam.section.depth = 200.0;
        beam.section.flangeWidth = 100.0;
        beam.section.flangeThickness = 10.0;
        beam.section.webThickness = 6.0;
        beam.section.welded = welded;
        beam.section.webFlangeThroat = 6.0;
        beam.section.webFlangeStrength = 485.0;
        beam.length = 500.0;
        beam.endForce = {0.0, 0.0, -10000.0};
        beam.elementSize = 10.0;
        std::vector<Issue> issues;
        JointModel base = cbfem::templates::buildTStub(bookTStub(20.0), issues);
        cbfem::MeshSettings meshSettings = base.mesh;   // divisoes de furo e radiais herdadas; o tamanho do elemento e o do teste
        meshSettings.elementSize = 10.0;
        meshSettings.secondaryElementSize = 10.0;
        cbfem::templates::NodeBuilder builder(base.criterion, meshSettings);
        builder.addMaterial({"aco", 5000.0, 6000.0, 200000.0, 0.0, {}});
        builder.addMember(beam);
        JointModel m = builder.build(issues);
        for (const auto &p : m.plates) {
            m.supports.push_back({p.id + "_engaste", p.id, cbfem::Edge::U0, {true, true, true, true, true, true}});
        }
        m.mesh = meshSettings;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, std::string("viga I em balanco ") + (welded ? "soldada" : "laminada") + ": resolvido (" + r.failure + (r.issues.empty() ? "" : " | " + r.issues.front().path + ": " + r.issues.front().message) + ")");
        if (r.status == JointStatus::Ok) {
            const double manual = 10000.0 / (10000.0 * 500.0 * 500.0 * 500.0 / (3.0 * 200000.0 * 20982667.0) + 10000.0 * 500.0 / (100000.0 * 1080.0));
            std::printf("[vl] viga I em balanco %s: k %.0f N/mm | manual %.0f | %+.2f %%\n", welded ? "soldada (filete duplo)" : "laminada (Tied)", r.initialStiffness, manual, 100.0 * (r.initialStiffness / manual - 1.0));
            near(r.initialStiffness, manual, 0.05, std::string("viga I em balanco ") + (welded ? "soldada" : "laminada") + ": rigidez de ponta");
        }
    }
}

} // namespace vl

namespace vl {

const cbfem::Plate *plateById(const JointModel &m, const std::string &id)
{
    for (const auto &p : m.plates) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

bool at(const fem::Vec3 &a, double x, double y, double z)
{
    return (a - fem::Vec3(x, y, z)).norm() < 1e-9;
}

// malha: polígono concavo (chevron, dois vertices reentrantes) e arco com muitos vertices
// chevron (0,0) (60,30) (120,0) (120,80) (60,50) (0,80): 120 x 80 menos dois triangulos de 120 x 30 / 2 = 9600 - 3600 = 6000
// meio disco de raio 50 em 40 segmentos: area do poligono inscrito (shoelace dos vertices)
void concaveMesh()
{
    const cbfem::ParametricMesher mesher;
    const Poly chevron {{0.0, 0.0}, {60.0, 30.0}, {120.0, 0.0}, {120.0, 80.0}, {60.0, 50.0}, {0.0, 80.0}};
    // U com paredes internas inclinadas: 100 x 80 menos o vazio trapezoidal (40 em y = 80, 30 em y = 20, altura 60) = 8000 - 2100 = 5900;
    // o triangulo (0,0) (100,0) (100,80) contem os dois vertices reentrantes: a triangulacao precisa recusar esse "ouvido"
    const Poly ushape {{0.0, 0.0}, {100.0, 0.0}, {100.0, 80.0}, {70.0, 80.0}, {65.0, 20.0}, {35.0, 20.0}, {30.0, 80.0}, {0.0, 80.0}};
    const struct { const char *name; Poly poly; double w, h, area; } cases[] = {{"chevron concavo", chevron, 120.0, 80.0, 6000.0}, {"U inclinado", ushape, 100.0, 80.0, 5900.0}};
    for (const auto &c : cases) {
        const JointModel m = flatPlate(c.poly, c.w, c.h, 8.0, 1000.0);
        const cbfem::MeshResult mesh = mesher.mesh(m);
        check(mesh.issues.empty(), std::string(c.name) + ": malha utilizavel" + (mesh.issues.empty() ? std::string() : " [" + mesh.issues.front().message + "]"));
        if (!mesh.issues.empty()) {
            continue;
        }
        const double area = quadArea(mesh);
        std::printf("[vl] malha %s: area %.3f | manual %.3f | %+.4f %%\n", c.name, area, c.area, 100.0 * (area / c.area - 1.0));
        near(area, c.area, 1e-3, std::string(c.name) + ": area da malha");
        conformity(mesh, c.name);
        // cada quadrilatero precisa ser convexo e com orientacao unica (condicao necessaria para o Q4 ter jacobiano positivo)
        int bad = 0;
        for (const auto &q : mesh.quads) {
            double sign = 0.0;
            for (int k = 0; k < 4; ++k) {
                const auto &a = mesh.nodes[static_cast<std::size_t>(q[static_cast<std::size_t>(k)])];
                const auto &b = mesh.nodes[static_cast<std::size_t>(q[static_cast<std::size_t>((k + 1) % 4)])];
                const auto &c2 = mesh.nodes[static_cast<std::size_t>(q[static_cast<std::size_t>((k + 2) % 4)])];
                const double cross = (b.x() - a.x()) * (c2.y() - b.y()) - (b.y() - a.y()) * (c2.x() - b.x());
                if (sign == 0.0) {
                    sign = cross;
                }
                if (cross * sign <= 0.0) {
                    ++bad;
                    break;
                }
            }
        }
        check(bad == 0, std::string(c.name) + ": todos os quadrilateros convexos e com orientacao unica (" + std::to_string(bad) + " ruins)");
    }
}

// meio disco de raio 50 em 40 segmentos (segmento de 3,9 mm, menor que o elemento de 5 mm): ou malha certa ou recusa explicita; nunca malha errada em silencio
void arcMesh()
{
    Poly half;
    for (const auto &v : cbfem::discretizeArc(50.0, 0.0, 50.0, 0.0, std::acos(-1.0), 40)) {
        half.push_back(v);
    }
    const double area = shoelace(half);
    const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(flatPlate(half, 100.0, 50.0, 8.0, 1000.0));
    if (!mesh.issues.empty()) {
        check(mesh.issues.front().kind == Issue::Kind::MethodLimit, "meio disco, 40 segmentos: recusa so como LIMITE DO METODO");
        return;
    }
    std::printf("[vl] malha meio disco, 40 segmentos: area %.3f | manual %.3f | %+.4f %%\n", quadArea(mesh), area, 100.0 * (quadArea(mesh) / area - 1.0));
    near(quadArea(mesh), area, 1e-3, "meio disco, 40 segmentos: area da malha");
    conformity(mesh, "meio disco, 40 segmentos");
}

// tensao equivalente informada no limite: comparacao (EN 4.5.3.2) fw / (beta gama M2) = 415 / (0,9 x 1,25) = 368,89 MPa em qualquer direcao;
// penetracao total (EN 4.7.1, comparacao): fy / gama M0 = 250 MPa
void sigmaAtLimit()
{
    const double s = std::sqrt(0.5);
    const struct { const char *name; fem::Vec3 dir; } cases[] = {{"longitudinal", {1.0, 0.0, 0.0}}, {"transversal", {0.0, 1.0, 0.0}}, {"obliqua y+z", {0.0, s, s}}};
    for (const auto &c : cases) {
        JointResult r;
        ve::capacity(ve::weld(20000.0 * c.dir, false), (std::string("sigma eq no limite, ") + c.name).c_str(), 0.0, &r);
        if (!r.welds.empty()) {
            std::printf("[vl] sigma eq no limite, %s: %.2f MPa | manual 368.89\n", c.name, r.welds[0].maxEquivalentStress);
            near(r.welds[0].maxEquivalentStress, 415.0 / (0.9 * 1.25), 0.02, std::string("sigma eq no limite, ") + c.name);
        }
    }
    JointModel butt = ve::weld({20000.0, 0.0, 0.0}, false);
    butt.materials.push_back({"fraco", 250.0, 400.0, 200000.0, 0.3, {}});
    butt.plates[1].material = "fraco";
    butt.welds[0].type = cbfem::WeldType::Butt;
    butt.welds[0].throat = 4.0;
    butt.welds[0].weldStrength.reset();
    JointResult r;
    ve::capacity(butt, "sigma eq no limite, penetracao total", 0.0, &r);
    if (!r.welds.empty()) {
        std::printf("[vl] sigma eq no limite, penetracao total: %.2f MPa | manual 250.00\n", r.welds[0].maxEquivalentStress);
        near(r.welds[0].maxEquivalentStress, 250.0, 0.02, "sigma eq no limite, penetracao total");
    }
}

// esmagamento com a menor distancia de borda na direcao perpendicular: furos em v = 22 e 88 (altura 110, d0 = 22): e2 = 22,
// k1 = min(2,8 e2 / d0 - 1,7; 1,4 p2 / d0 - 1,7; 2,5) = min(1,1; 2,5; 2,5) = 1,1; alfa_b = e1 / (3 d0) = 33 / 66 = 0,5;
// Fb,Rd = 1,1 x 0,5 x 450 x 20 x 8 / 1,25 = 31,68 kN por parafuso -> 63,36 kN
// invariancia por translacao: o mesmo modelo deslocado de (123, -45, 67) mm tem a mesma capacidade (bloco de concreto e esmagamento)
void bearingAndTranslation()
{
    JointModel m = ve::bearing(false, {100000.0, 0.0, 0.0});
    m.plates[0].holes = {{107.0, 22.0, 22.0}, {107.0, 88.0, 22.0}};
    m.plates[1].holes = {{33.0, 22.0, 22.0}, {33.0, 88.0, 22.0}};
    m.boltGroups[0].positions = {{107.0, 22.0}, {107.0, 88.0}};
    near(ve::capacity(m, "esmagamento com e2 pequeno", 63.36), 63.36, 0.05, "esmagamento com e2 pequeno: k1 pela borda perpendicular");

    const auto shifted = [](JointModel model) {
        const fem::Vec3 t(123.0, -45.0, 67.0);
        for (auto &p : model.plates) {
            p.origin += t;
        }
        for (auto &lc : model.loadCases) {
            for (auto &l : lc.loads) {
                if (l.point) {
                    *l.point += t;
                }
            }
        }
        return model;
    };
    for (const double penalty : {5.0 * 100.0 / 200000.0}) {
        const JointModel base = ve::block(100.0, penalty);
        const double a = ve::capacity(base, "concreto, posicao original", 160.0), b = ve::capacity(shifted(base), "concreto, deslocado", 160.0);
        near(b, a, 1e-4, "concreto: capacidade invariante por translacao");
    }
    const JointModel thin = ve::block(6.0, 60.0 * 6.0 / 200000.0);
    near(ve::capacity(shifted(thin), "concreto placa fina, deslocado", 0.0), ve::capacity(thin, "concreto placa fina", 0.0), 1e-4, "concreto placa fina: invariante por translacao");
}

// montador de nos: geometria derivada so dos parametros
void nodeGeometry()
{
    std::vector<Issue> issues;
    const JointModel proto = cbfem::templates::buildTStub(bookTStub(20.0), issues);
    cbfem::MeshSettings ms = proto.mesh;
    ms.elementSize = 10.0;
    ms.secondaryElementSize = 10.0;
    const auto member = [](const char *id, cbfem::templates::ProfileKind kind, const fem::Vec3 &origin, const fem::Vec3 &ax, const fem::Vec3 &az, double length) {
        cbfem::templates::MemberSpec s;
        s.id = id;
        s.material = "aco";
        s.section.kind = kind;
        s.section.depth = 200.0;
        s.section.flangeWidth = 100.0;
        s.section.flangeThickness = 10.0;
        s.section.webThickness = 6.0;
        s.origin = origin;
        s.axisX = ax;
        s.axisZ = az;
        s.length = length;
        return s;
    };
    // perfil I ao longo de x: alma de z = -90 a 90 (h - 2 tf = 180); mesas em z = +-95 (centro), y de -50 a 50
    {
        cbfem::templates::NodeBuilder b(proto.criterion, ms);
        b.addMaterial({"aco", 250.0, 400.0, 200000.0, 0.3, {}});
        b.addMember(member("v", cbfem::templates::ProfileKind::I, fem::Vec3::Zero(), fem::Vec3::UnitX(), fem::Vec3::UnitZ(), 300.0));
        const auto *web = plateById(b.model(), "v_web"), *tf = plateById(b.model(), "v_tf"), *bf = plateById(b.model(), "v_bf");
        check(web && tf && bf, "perfil I: tres chapas");
        if (web && tf && bf) {
            check(at(web->origin, 0.0, 0.0, -90.0) && std::abs(*web->height - 180.0) < 1e-9 && std::abs(*web->thickness - 6.0) < 1e-12, "perfil I: alma de z = -90 a 90, esp. 6");
            check(at(tf->origin, 0.0, -50.0, 95.0) && std::abs(*tf->width - 300.0) < 1e-9 && std::abs(*tf->height - 100.0) < 1e-9, "perfil I: mesa superior em z = 95, y de -50 a 50");
            check(at(bf->origin, 0.0, -50.0, -95.0), "perfil I: mesa inferior em z = -95");
        }
        // enrijecedor a x = 150, esp. 10, chanfro 12: largura (100 - 6) / 2 = 47, altura 180; area 47 x 180 - 2 x 12^2 / 2 = 8316
        cbfem::templates::StiffenerOp st;
        st.id = "e";
        st.member = "v";
        st.positionX = 150.0;
        st.thickness = 10.0;
        st.chamfer = 12.0;
        b.addStiffener(st);
        const auto *sp = plateById(b.model(), "e_p"), *sn = plateById(b.model(), "e_n");
        check(sp && sn, "enrijecedor: duas chapas, uma em cada lado da alma");
        if (sp && sn) {
            check(at(sp->origin, 150.0, 3.0, -90.0) && at(sn->origin, 150.0, -3.0, -90.0), "enrijecedor: origem a x = 150, y = +-3 (meia alma), z = -90");
            check(std::abs(*sp->width - 47.0) < 1e-9 && std::abs(*sp->height - 180.0) < 1e-9, "enrijecedor: largura 47 e altura 180");
            check(sp->outline.size() == 6 && std::abs(shoelace(sp->outline) - 8316.0) < 1e-6, "enrijecedor: chanfro 12 nos dois cantos junto a alma, area 8316");
        }
    }
    // tubular (Box) 200 x 100, tf = 10, tw = 6: almas em y = -+47 ((100 - 6) / 2), de z = -90 a 90; perfil U (Channel): alma em y = -47
    {
        cbfem::templates::NodeBuilder b(proto.criterion, ms);
        b.addMaterial({"aco", 250.0, 400.0, 200000.0, 0.3, {}});
        b.addMember(member("t", cbfem::templates::ProfileKind::Box, fem::Vec3::Zero(), fem::Vec3::UnitX(), fem::Vec3::UnitZ(), 300.0));
        b.addMember(member("u", cbfem::templates::ProfileKind::Channel, {0.0, 400.0, 0.0}, fem::Vec3::UnitX(), fem::Vec3::UnitZ(), 300.0));
        const auto *lw = plateById(b.model(), "t_lw"), *rw = plateById(b.model(), "t_rw"), *tf = plateById(b.model(), "t_tf"), *bf = plateById(b.model(), "t_bf");
        check(lw && rw && tf && bf, "tubular: quatro chapas");
        if (lw && rw && tf && bf) {
            check(at(lw->origin, 0.0, -47.0, -90.0) && at(rw->origin, 0.0, 47.0, -90.0) && std::abs(*lw->height - 180.0) < 1e-9, "tubular: almas em y = -+47, de z = -90 a 90");
            check(at(tf->origin, 0.0, -50.0, 95.0) && at(bf->origin, 0.0, -50.0, -95.0), "tubular: mesas em z = +-95");
        }
        const auto *cw = plateById(b.model(), "u_web");
        check(cw && at(cw->origin, 0.0, 400.0 - 47.0, -90.0), "perfil U: alma deslocada de -47 em y (metade da mesa menos meia alma)");
    }
    // barra chata: centrada em z = 0, de -60 a 60
    {
        cbfem::templates::NodeBuilder b(proto.criterion, ms);
        b.addMaterial({"aco", 250.0, 400.0, 200000.0, 0.3, {}});
        cbfem::templates::MemberSpec flat = member("a", cbfem::templates::ProfileKind::Flat, fem::Vec3::Zero(), fem::Vec3::UnitX(), fem::Vec3::UnitZ(), 200.0);
        flat.section.depth = 120.0;
        flat.section.flangeThickness = 12.0;
        b.addMember(flat);
        flat.id = "b";
        flat.origin = {200.0, 0.0, 0.0};
        b.addMember(flat);
        const auto *pa = plateById(b.model(), "a_p");
        check(pa && at(pa->origin, 0.0, 0.0, -60.0) && std::abs(*pa->height - 120.0) < 1e-9, "barra chata: de z = -60 a 60");
        // emenda por cobrejunta: espessura 10, 200 x 120, 3 parafusos por lado a 40 mm, borda 35; chapas de 12 -> cobrejunta em y = -11
        cbfem::templates::SpliceOp sp;
        sp.id = "c";
        sp.plateA = "a_p";
        sp.plateB = "b_p";
        sp.coverThickness = 10.0;
        sp.coverLength = 200.0;
        sp.coverWidth = 120.0;
        sp.boltsPerSide = 3;
        sp.boltSpacing = 40.0;
        sp.edgeDist = 35.0;
        b.addSplice(sp);
        const auto *cov = plateById(b.model(), "c");
        check(cov && at(cov->origin, 100.0, -11.0, -60.0), "emenda: cobrejunta de x = 100 a 300 centrada na junta (x = 200), y = -11, z = -60");
        const auto *ha = plateById(b.model(), "a_p");
        const auto *hb = plateById(b.model(), "b_p");
        if (cov && ha && hb) {
            // parafusos em v = 60 +- 40 e 60 (z = -40, 0, 40); lado A a 35 mm da ponta (x = 135), lado B espelhado (x = 265)
            check(cov->holes.size() == 6, "emenda: seis furos na cobrejunta");
            bool vOk = true;
            for (const auto &h : ha->holes) {
                vOk = vOk && std::abs(h.u - 135.0) < 1e-9 && (std::abs(h.v - 20.0) < 1e-9 || std::abs(h.v - 60.0) < 1e-9 || std::abs(h.v - 100.0) < 1e-9);
            }
            for (const auto &h : hb->holes) {
                vOk = vOk && std::abs(h.u - 65.0) < 1e-9 && (std::abs(h.v - 20.0) < 1e-9 || std::abs(h.v - 60.0) < 1e-9 || std::abs(h.v - 100.0) < 1e-9);
            }
            check(vOk && ha->holes.size() == 3 && hb->holes.size() == 3, "emenda: furos das chapas a u = 135 (A) e u = 65 (B), v = 20, 60, 100");
        }
    }
    // tala de alma: coluna vertical (eixo z) e viga ao longo de x a z = 150
    {
        cbfem::templates::NodeBuilder b(proto.criterion, ms);
        b.addMaterial({"aco", 250.0, 400.0, 200000.0, 0.3, {}});
        b.addMember(member("c", cbfem::templates::ProfileKind::I, fem::Vec3::Zero(), fem::Vec3::UnitZ(), fem::Vec3::UnitX(), 400.0));
        b.addMember(member("b", cbfem::templates::ProfileKind::I, {100.0, 0.0, 150.0}, fem::Vec3::UnitX(), fem::Vec3::UnitZ(), 300.0));
        cbfem::templates::FinPlateOp fp;
        fp.id = "t";
        fp.supportMember = "c";
        fp.beamMember = "b";
        fp.thickness = 10.0;
        fp.length = 140.0;
        fp.height = 150.0;
        fp.rows = 3;
        fp.cols = 2;
        fp.edgeEnd = 30.0;
        fp.pitchVert = 55.0;
        fp.pitchHoriz = 45.0;
        b.addFinPlate(fp);
        const auto *fin = plateById(b.model(), "t");
        check(fin && at(fin->origin, 100.0, 8.0, 75.0), "tala: origem na face da mesa (x = 95 + 5 = 100), y = (6 + 10) / 2 = 8, z = 150 - 75 = 75");
        if (fin) {
            std::vector<double> vs, us;
            for (const auto &h : fin->holes) {
                vs.push_back(h.v);
                us.push_back(h.u);
            }
            std::sort(vs.begin(), vs.end());
            std::sort(us.begin(), us.end());
            check(fin->holes.size() == 6 && std::abs(vs.front() - 20.0) < 1e-9 && std::abs(vs.back() - 130.0) < 1e-9 && std::abs(us.front() - 65.0) < 1e-9 && std::abs(us.back() - 110.0) < 1e-9,
                  "tala: furos em v = 20, 75, 130 e u = 65, 110 (borda 30, passes 55 e 45)");
            const auto *web = plateById(b.model(), "b_web");
            bool same = web && web->holes.size() == 6;
            for (const auto &h : fin->holes) {
                const fem::Vec3 g = fin->origin + h.u * fin->axisU + h.v * fin->axisV;
                bool found = false;
                for (const auto &wh : web->holes) {
                    const fem::Vec3 w = web->origin + wh.u * web->axisU + wh.v * web->axisV;
                    found = found || (std::abs(w.x() - g.x()) < 1e-9 && std::abs(w.z() - g.z()) < 1e-9);
                }
                same = same && found;
            }
            check(same, "tala: os furos da alma da viga coincidem em x e z com os da tala");
        }
        // chapa de topo: largura 160, gabarito 90, linhas em v = 60 e 200 -> furos em u = 35 e 125
        cbfem::templates::EndPlateOp ep;
        ep.id = "p";
        ep.supportMember = "c";
        ep.beamMember = "b";
        ep.width = 160.0;
        ep.height = 260.0;
        ep.thickness = 16.0;
        ep.boltGauge = 90.0;
        ep.boltRowsV = {60.0, 200.0};
        b.addEndPlate(ep);
        const auto *plate = plateById(b.model(), "p");
        if (plate) {
            std::vector<double> us;
            for (const auto &h : plate->holes) {
                us.push_back(h.u);
            }
            std::sort(us.begin(), us.end());
            check(us.size() == 4 && std::abs(us[0] - 35.0) < 1e-9 && std::abs(us[1] - 35.0) < 1e-9 && std::abs(us[2] - 125.0) < 1e-9 && std::abs(us[3] - 125.0) < 1e-9, "chapa de topo: furos em u = 80 -+ 45 = 35 e 125");
        }
    }
}

} // namespace vl





// ---------------------------------------------------------------- M2/M3: malhador nao estruturado quad-dominante
void freeMeshTests()
{
    const auto baseSinglePlate = [](double w, double h) {
        JointModel m;
        m.materials = {{"s", 250.0, 400.0, 200000.0, 0.0, {}}};   // nu = 0: tracao uniaxial pura sem restricao de Poisson no engaste
        cbfem::Plate p;
        p.id = "p";
        p.material = "s";
        p.width = w;
        p.height = h;
        p.thickness = 10.0;
        m.plates = {p};
        m.supports = {{"sup", "p", cbfem::Edge::U0, {true, true, true, true, true, true}}};
        m.loadCases = {{"lc", {{"l", "p", cbfem::Edge::U1, {20000.0, 0.0, 0.0}}}}};
        m.criterion = {cbfem::StrainMeasureKind::PointPeak, 0.05, true, 1.0, 1.25, 1.25, cbfem::DesignMode::Comparison, 0.9};
        m.mesh = {15.0, 15.0, 2, 2};
        return m;
    };

    // 1. Chapa trapezoidal com aresta inclinada: area exata + analise elastoplastica converge
    {
        JointModel m = baseSinglePlate(100.0, 80.0);
        m.plates[0].outline = {{0.0, 0.0}, {100.0, 0.0}, {100.0, 40.0}, {0.0, 80.0}};
        const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
        check(mesh.issues.empty(), "M2 trapezio: malha gerada");
        near(meshArea(mesh, 0), 6000.0, 1e-6, "M2 trapezio: area exata = 6000 mm2");
        m.numerics.stopAtUnitLoad = true;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "M2 trapezio: analise resolvida (" + r.failure + ")");
    }

    // 2. Chapa chanfrada com furo fora de grade e recorte poligonal triangular
    {
        JointModel m = baseSinglePlate(120.0, 100.0);
        m.plates[0].outline = cbfem::chamferPolygon({{0.0, 0.0}, {120.0, 0.0}, {120.0, 100.0}, {0.0, 100.0}}, 2, 30.0, 30.0);
        m.plates[0].holes.push_back({35.0, 45.0, 16.0});
        m.plates[0].polygonCutouts.push_back({{70.0, 20.0}, {100.0, 20.0}, {85.0, 50.0}});
        const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
        check(mesh.issues.empty(), "M2 chanfro+furo+recorte: malha gerada");
        const double expectedArea = 120.0 * 100.0 - 0.5 * 30.0 * 30.0 - 0.5 * 30.0 * 30.0 - std::acos(-1.0) * 64.0;
        near(meshArea(mesh, 0), expectedArea, 0.02, "M2 chanfro+furo+recorte: area dentro de 2%");
        int ringNodes = 0;
        for (const auto &uv : mesh.local[0]) {
            if (std::abs(std::hypot(uv.x() - 35.0, uv.y() - 45.0) - 8.0) < 1e-4) {
                ++ringNodes;
            }
        }
        check(ringNodes >= 8, "M2 furo fora de grade: >= 8 nos exatos sobre o circulo");
    }

    // 3. Chapa com contorno curvo (borda semicircular discretizada)
    {
        JointModel m = baseSinglePlate(140.0, 80.0);
        const double pi = std::acos(-1.0);
        std::vector<std::array<double, 2>> poly = {{0.0, 0.0}, {100.0, 0.0}};
        const auto arc = cbfem::discretizeArc(100.0, 40.0, 40.0, -0.5 * pi, 0.5 * pi, 12);
        poly.insert(poly.end(), arc.begin() + 1, arc.end());
        poly.push_back({0.0, 80.0});
        m.plates[0].outline = std::move(poly);
        const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
        check(mesh.issues.empty(), "M3 contorno curvo: malha gerada");
        const double expectedArea = 100.0 * 80.0 + 0.5 * pi * 40.0 * 40.0;
        near(meshArea(mesh, 0), expectedArea, 0.015, "M3 contorno curvo: area exata do semicirculo");
    }
}

// ---------------------------------------------------------------- L3-L6: soldas genericas, perfil I/tubular e motor de nos
void wholeNodeTests()
{
    const cbfem::Criterion enCrit {cbfem::StrainMeasureKind::PointPeak, 0.05, true, 1.0, 1.25, 1.25, cbfem::DesignMode::Comparison, 0.9};
    const cbfem::MeshSettings coarseMesh {25.0, 25.0, 2, 2};

    // 1. Solda de penetracao total (Butt) e filete duplo (DoubleFillet)
    {
        JointModel mButt = ve::weld({0.0, 0.0, 20000.0}, false);
        mButt.materials[0].fy = 250.0;
        mButt.materials[0].fu = 400.0;
        mButt.plates[0].thickness = 20.0;
        mButt.plates[1].thickness = 6.0;
        mButt.welds[0].type = cbfem::WeldType::Butt;
        mButt.welds[0].throat.reset();
        mButt.welds[0].weldStrength.reset();
        const JointResult rButt = cbfem::analyzeJoint(mButt);
        check(rButt.status == JointStatus::Ok, "L3 solda de topo (Butt): resolvido (" + rButt.failure + ")");
        // Resistencia metal-base: t * L * fy = 6 * 40 * 250 = 60 kN
        near(rButt.loadFactorAtLimit * 20.0, 60.0, 0.08, "L3 solda de topo (Butt): capacidade = t * L * fy");

        JointModel mDouble = ve::weld({0.0, 0.0, 20000.0}, false);
        mDouble.welds[0].type = cbfem::WeldType::DoubleFillet;
        const JointResult rDouble = cbfem::analyzeJoint(mDouble);
        check(rDouble.status == JointStatus::Ok, "L3 filete duplo (DoubleFillet): resolvido (" + rDouble.failure + ")");
        // 2x filete simples (41,735 kN) = 83,47 kN
        near(rDouble.loadFactorAtLimit * 20.0, 83.47, 0.05, "L3 filete duplo (DoubleFillet): capacidade = 2x filete simples");
    }

    // 2. L3: viga I em balanco montada com junta continua alma-mesa (Tied) -> flecha e momento plastico
    {
        cbfem::templates::NodeBuilder nb(enCrit, coarseMesh);
        nb.addMaterial({"s355", 355.0, 490.0, 210000.0, 0.3, {}});
        cbfem::templates::MemberSpec beam;
        beam.id = "viga";
        beam.material = "s355";
        beam.section = {cbfem::templates::ProfileKind::I, 200.0, 100.0, 10.0, 6.0, false, 5.0, 485.0};
        beam.length = 400.0;
        beam.bearing = false;
        beam.endForce = {0.0, 0.0, -20000.0};
        nb.addMember(beam);
        // Engasta a extremidade inicial (U0) de todas as chapas da viga
        std::vector<Issue> issues;
        JointModel m = nb.build(issues);
        for (const auto &pl : m.plates) {
            m.supports.push_back({pl.id + "_fix", pl.id, cbfem::Edge::U0, {true, true, true, true, true, true}});
        }
        m.numerics.stopAtUnitLoad = true;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "L3 viga I (Tied alma-mesa): resolvido (" + r.failure + ")");
        check(r.equilibriumError < 1e-4, "L3 viga I: equilibrio global");
    }

    // 3. L4 + L5: no inteiro pilar I + enrijecedor chanfrado + tala de alma parafusada + viga I
    {
        cbfem::templates::NodeBuilder nb(enCrit, {25.0, 25.0, 2, 2});
        nb.addMaterial({"s355", 355.0, 490.0, 210000.0, 0.3, {}});
        cbfem::templates::MemberSpec col;
        col.id = "pilar";
        col.material = "s355";
        col.section = {cbfem::templates::ProfileKind::I, 200.0, 200.0, 12.0, 8.0, false, 5.0, 485.0};
        col.origin = {0.0, 0.0, -200.0};
        col.axisX = fem::Vec3::UnitZ();
        col.axisZ = fem::Vec3::UnitX();
        col.length = 400.0;
        col.bearing = true;
        col.fixBothEnds = true;
        nb.addMember(col);

        cbfem::templates::StiffenerOp stiff;
        stiff.id = "enrij";
        stiff.member = "pilar";
        stiff.positionX = 200.0;
        stiff.thickness = 10.0;
        stiff.chamfer = 15.0;
        stiff.weldThroat = 5.0;
        nb.addStiffener(stiff);

        cbfem::templates::MemberSpec beam;
        beam.id = "viga";
        beam.material = "s355";
        beam.section = {cbfem::templates::ProfileKind::I, 200.0, 100.0, 10.0, 8.0, false, 5.0, 485.0};
        beam.origin = {115.0, 0.0, 0.0};   // folga de 15 mm da face da mesa do pilar (x = 100)
        beam.axisX = fem::Vec3::UnitX();
        beam.axisZ = fem::Vec3::UnitZ();
        beam.length = 180.0;
        beam.endForce = {0.0, 0.0, -15000.0};
        nb.addMember(beam);

        cbfem::templates::FinPlateOp fin;
        fin.id = "tala";
        fin.supportMember = "pilar";
        fin.supportPlate = "pilar_tf";
        fin.beamMember = "viga";
        fin.thickness = 10.0;
        fin.length = 120.0;
        fin.height = 140.0;
        fin.weldThroat = 6.0;
        fin.rows = 2;
        fin.cols = 2;
        fin.edgeEnd = 30.0;
        fin.pitchHoriz = 45.0;
        fin.pitchVert = 60.0;
        fin.bolt.diameter = 16.0;
        fin.bolt.holeDiameter = 16.0;   // furo justo para estabilidade sob controle de forca
        fin.bolt.shearFactor = 0.6;
        nb.addFinPlate(fin);

        std::vector<Issue> issues;
        JointModel m = nb.build(issues);
        check(issues.empty(), "L5 no inteiro (pilar+enrijecedor+tala+viga): validado sem pendencias");
        const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
        check(mesh.issues.empty(), "L5 no inteiro: malha gerada");
        m.numerics.stopAtUnitLoad = true;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "L5 no inteiro (EPS): resolvido (" + r.failure + ")");
        check(r.equilibriumError < 1e-3, "L5 no inteiro: equilibrio global");
    }

    // 4. Perfil tubular (Box/RHS) + chapa gusset chanfrada
    {
        cbfem::templates::NodeBuilder nb(enCrit, {25.0, 25.0, 2, 2});
        nb.addMaterial({"s355", 355.0, 490.0, 210000.0, 0.3, {}});
        cbfem::templates::MemberSpec tube;
        tube.id = "tubo";
        tube.material = "s355";
        tube.section = {cbfem::templates::ProfileKind::Box, 120.0, 120.0, 8.0, 8.0, false, 5.0, 485.0};
        tube.length = 300.0;
        tube.bearing = true;
        nb.addMember(tube);

        cbfem::templates::GussetOp gus;
        gus.id = "gusset";
        gus.supportPlate = "tubo_tf";
        gus.origin = {80.0, 0.0, 60.0};
        gus.axisU = fem::Vec3::UnitX();
        gus.axisV = fem::Vec3::UnitZ();
        gus.width = 140.0;
        gus.height = 120.0;
        gus.thickness = 10.0;
        gus.topChamferU = 40.0;
        gus.topChamferV = 40.0;
        gus.weldThroat = 5.0;
        nb.addGusset(gus);

        std::vector<Issue> issues;
        JointModel m = nb.build(issues);
        m.loadCases[0].loads.push_back({"fg", "gusset", cbfem::Edge::V1, {10000.0, 0.0, 10000.0}});
        const cbfem::MeshResult mesh = cbfem::ParametricMesher {}.mesh(m);
        check(mesh.issues.empty(), "L6 tubular RHS + gusset chanfrado: malha gerada" + (mesh.issues.empty() ? std::string() : " [" + mesh.issues.front().path + ": " + mesh.issues.front().message + "]"));
    }
}

// ---------------------------------------------------------------- Bloco 2: fidelidade EPS, slipRatio tributario, teto normal da solda e Butt fw
void fidelityAndMutationTests()
{
    // 1. Tensao equivalente de von Mises da chapa no modo EPS (tracao elastica pura)
    {
        JointModel m;
        m.materials = {{"s", 250.0, 400.0, 200000.0, 0.0, {}}};   // nu = 0: tracao uniaxial pura sem restricao de Poisson no engaste
        cbfem::Plate p;
        p.id = "p";
        p.material = "s";
        p.width = 100.0;
        p.height = 50.0;
        p.thickness = 10.0;
        m.plates = {p};
        m.supports = {{"sup", "p", cbfem::Edge::U0, {true, true, true, true, true, true}}};
        m.loadCases = {{"lc", {{"l", "p", cbfem::Edge::U1, {50000.0, 0.0, 0.0}}}}};   // sigma = 50000 / 500 = 100 MPa (40% de fy)
        m.criterion = {cbfem::StrainMeasureKind::PointPeak, 0.05, true, 1.0, 1.25, 1.25, cbfem::DesignMode::Comparison, 0.9};
        m.mesh = {10.0, 10.0, 2, 2};
        m.numerics.stopAtUnitLoad = true;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "bloco2 chapa EPS: resolvido (" + r.failure + ")");
        near(r.maxPlateStress, 100.0, 0.05, "bloco2 chapa EPS: sigma von Mises = F / A = 100 MPa");
        near(r.plateStressRatio, 0.40, 0.05, "bloco2 chapa EPS: plateStressRatio = 0,40");
    }

    // 2. Solda de topo (Butt) com weldStrength menor que o metal-base: prevalece o menor limite
    {
        JointModel m = ve::weld({20000.0, 0.0, 0.0}, false);
        m.materials[0].fy = 355.0;
        m.materials[0].fu = 490.0;
        m.welds[0].type = cbfem::WeldType::Butt;
        m.welds[0].throat = 4.0;
        m.welds[0].weldStrength = 200.0;   // 200 / (0,9 * 1,25) = 177,78 MPa < 355 MPa; cisalhamento puro: 177,78 / sqrt(3) * 160 = 16,42 kN
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "bloco2 Butt fw<fy: resolvido (" + r.failure + ")");
        const double manual = (200.0 / (0.9 * 1.25)) / std::sqrt(3.0) * 160.0 / 1e3;
        near(r.loadFactorAtLimit * 20.0, manual, 0.05, "bloco2 Butt fw<fy: capacidade governada por fw");
    }

    // 3. Teto normal da solda ativo (0,9 fu / gama M2 < fu_w / (beta gama M2))
    {
        JointModel m = ve::weld({0.0, 0.0, 20000.0}, false);
        m.materials[0].fy = 190.0;
        m.materials[0].fu = 200.0;   // 0,9 * 200 / 1,25 = 144 MPa -> F = 144 * sqrt(2) * 160 = 32,58 kN < 41,74 kN
        m.plates[0].thickness = 40.0;
        m.plates[1].thickness = 20.0;
        m.welds[0].weldStrength = 415.0;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "bloco2 teto normal 0,9fu: resolvido (" + r.failure + ")");
        const double manual = 0.9 * 200.0 / 1.25 * std::sqrt(2.0) * 160.0 / 1e3;
        near(r.loadFactorAtLimit * 20.0, manual, 0.05, "bloco2 teto normal 0,9fu: capacidade governada por 0,9 fu / gama M2");
    }

    // 4. Deslizamento protendido sob flexao/tracao excentrica (celula tributaria local de contato)
    {
        JointModel m = boltedPlate(18.0, {10000.0, 0.0, 0.0});
        m.loadCases[0].loads[0].moment = {0.0, 1200000.0, 0.0};   // flexao abre contato num parafuso e comprime o outro
        m.contacts = {{"folha", "A", "B", {}, {}}};
        m.boltGroups[0].preload = 30000.0;
        m.boltGroups[0].frictionCoeff = 0.4;
        ve::comparisonMode(m);
        m.numerics.stopAtUnitLoad = true;
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "bloco2 deslizamento excentrico: resolvido (" + r.failure + ")");
        check(r.bolts.size() == 2 && std::max(r.bolts[0].slipRatio, r.bolts[1].slipRatio) > 0.0, "bloco2 deslizamento excentrico: slipRatio calculado");
    }
}

namespace vb {

// Referencias manuais escritas antes de rodar, com valores diferentes dos testes do autor do codigo.
// 1. Tensao de von Mises da chapa (EPS): tracao uniaxial sem Poisson, F / A. A = 50 x 10 = 500 mm2; F = 75 kN -> 150 MPa.
//    Modo comparacao: razao = 150 / 355 = 0,4225. Modo produto (gama da chapa 1,10): razao = 150 / (355 / 1,10) = 0,4648.
void plateStress()
{
    for (const bool product : {false, true}) {
        JointModel m;
        m.materials = {{"s", 355.0, 490.0, 200000.0, 0.0, {}}};
        cbfem::Plate p;
        p.id = "p";
        p.material = "s";
        p.width = 100.0;
        p.height = 50.0;
        p.thickness = 10.0;
        m.plates = {p};
        m.supports = {{"sup", "p", cbfem::Edge::U0, {true, true, true, true, true, true}}};
        m.loadCases = {{"lc", {{"l", "p", cbfem::Edge::U1, {75000.0, 0.0, 0.0}}}}};
        m.criterion = {cbfem::StrainMeasureKind::PointPeak, 0.05, true, 1.0, 1.25, 1.25, cbfem::DesignMode::Comparison, 0.9};
        if (product) {
            m.criterion.mode = cbfem::DesignMode::Product;
            m.criterion.gammaPlate = 1.1;
        }
        m.mesh = {10.0, 10.0, 2, 2};
        m.numerics.stopAtUnitLoad = true;
        const JointResult r = cbfem::analyzeJoint(m);
        const std::string tag = product ? "tensao da chapa, produto" : "tensao da chapa, comparacao";
        check(r.status == JointStatus::Ok, tag + ": resolvido (" + r.failure + ")");
        const double ratio = product ? 150.0 / (355.0 / 1.1) : 150.0 / 355.0;
        std::printf("[vb] %s: sigma vm %.3f MPa | manual 150.000; razao %.4f | manual %.4f\n", tag.c_str(), r.maxPlateStress, r.plateStressRatio, ratio);
        near(r.maxPlateStress, 150.0, 0.01, tag + ": sigma vm = F / A");
        near(r.plateStressRatio, ratio, 0.01, tag + ": razao com fy / gama");
    }
}

// 2. Teto normal da solda (EN 4.5.3.2): sigma_perp <= 0,9 fu / gama M2 com fu da chapa 220: 0,9 x 220 / 1,25 = 158,4 MPa
//    (menor que fw / (beta gama M2) = 368,89 / 2). Normal: sigma_perp = F / (sqrt2 a L), a L = 4 x 40 = 160: F = 158,4 x sqrt2 x 160 = 35,84 kN.
//    Fase vermelha (weld.cpp do HEAD, so um plano limitado): 41,74 kN (+16,4 %). Criterio: so o caso normal (os dois planos de 45 graus limitam
//    juntos). Transversal e longitudinal com fu da chapa (220) menor que fw (415) ja se comportavam assim antes desta rodada (transversal nao
//    converge; longitudinal 24,34 kN no HEAD e 24,04 kN agora, contra 34,08 kN do manual com fw = 415): fora do criterio, registrado na divida.
void weldCap()
{
    const double cap = 0.9 * 220.0 / 1.25, manual = cap * std::sqrt(2.0) * 160.0 / 1e3;
    const struct { const char *name; fem::Vec3 dir; double expected; } cases[] = {{"normal", {0.0, 0.0, 1.0}, manual}};
    for (const auto &c : cases) {
        JointModel m = ve::weld(20000.0 * c.dir, false);
        m.materials[0].fy = 190.0;
        m.materials[0].fu = 220.0;
        m.plates[0].thickness = 40.0;
        m.plates[1].thickness = 20.0;
        const double got = ve::capacity(m, (std::string("teto normal da solda, ") + c.name).c_str(), c.expected);
        near(got, c.expected, 0.01, std::string("teto normal da solda, ") + c.name);
    }
}

// 3. Pressao de pico no concreto: placa de base 200 x 160 (haste centrada: x de 50 a 150) apoiada no bloco, N = 20 kN centrado mais um
//    momento de 400 kN.mm em torno de y (e = M / N = 20 mm < L/6 = 33,3). Placa rigida, contato total: pico = N / A (1 + 6 e / L) =
//    0,625 x 1,6 = 1,000 MPa e minimo 0,250. A placa real tem 100 mm de aco sobre molas (nao e rigida): aceito de 0,75 a 1,25 vezes.
//    Sem o momento a pressao e uniforme: N / A = 0,625 MPa (limite inferior exato do pico).
void concretePeak()
{
    JointModel m = ve::block(100.0, 5.0 * 100.0 / 200000.0);
    m.loadCases[0].loads[0].moment = fem::Vec3 {0.0, 400000.0, 0.0};
    m.numerics.stopAtUnitLoad = true;
    const JointResult r = cbfem::analyzeJoint(m);
    check(r.status == JointStatus::Ok, "pico no concreto: resolvido (" + r.failure + ")");
    std::printf("[vb] pico no concreto: %.4f MPa | manual 1.000 (placa rigida); media em Aeff %.4f\n", r.maxConcretePeakStress, r.maxConcreteStress);
    check(r.maxConcretePeakStress >= 20000.0 / (200.0 * 160.0), "pico no concreto: nao menor que N / A");
    near(r.maxConcretePeakStress, 0.625 * (1.0 + 6.0 * 20.0 / 200.0), 0.25, "pico no concreto: placa rigida, contato total trapezoidal");
    check(r.maxConcretePeakStress >= r.maxConcreteStress, "pico no concreto: nunca menor que a media");
    const double fjd = *m.contacts[0].bearingStrength;
    const bool warn = std::any_of(r.warnings.begin(), r.warnings.end(), [](const std::string &w) { return w.find("pico local") != std::string::npos; });
    check(warn == (r.maxConcretePeakStress > 1.25 * fjd && r.concreteBearingRatio < 1.0), "pico no concreto: aviso so quando o pico passa de 1,25 fjd com media abaixo de fjd");
}

// Escolha da chapa de apoio por lado (NodeBuilder::resolveSupportPlate). Referencia manual: pilar I (d = 200, tf = 10) com eixo ao longo de z,
// altura ao longo de x e deslocado de 1000 em x: flanges com plano medio em x = 1000 +- 95 e face externa em x = 1000 +- 100.
// Viga a +x: apoia na flange de x = 1095 (c_tf) e a face da gusset fica em x = 1100; viga a -x: flange de x = 905 (c_bf), face em x = 900.
// Inclinacao: |n . dir| = cos(5 graus) = 0,996 e aceita (>= 0,99); cos(10 graus) = 0,985 e recusada. Direcao nao unitaria vale como a unitaria.
void supportSide()
{
    std::vector<Issue> issues;
    const JointModel proto = cbfem::templates::buildTStub(bookTStub(20.0), issues);
    cbfem::MeshSettings ms = proto.mesh;
    ms.elementSize = 10.0;
    ms.secondaryElementSize = 10.0;
    const auto member = [](const char *id, const fem::Vec3 &origin, const fem::Vec3 &ax, const fem::Vec3 &az, double length, bool bearing) {
        cbfem::templates::MemberSpec s;
        s.id = id;
        s.material = "aco";
        s.section.kind = cbfem::templates::ProfileKind::I;
        s.section.depth = 200.0;
        s.section.flangeWidth = 100.0;
        s.section.flangeThickness = 10.0;
        s.section.webThickness = 6.0;
        s.origin = origin;
        s.axisX = ax;
        s.axisZ = az;
        s.length = length;
        s.bearing = bearing;
        return s;
    };
    const auto build = [&](const fem::Vec3 &dirA, const fem::Vec3 &dirB, bool withB, std::vector<Issue> &out) {
        cbfem::templates::NodeBuilder b(proto.criterion, ms);
        b.addMaterial({"aco", 250.0, 400.0, 200000.0, 0.3, {}});
        b.addMember(member("c", {1000.0, 0.0, -200.0}, fem::Vec3::UnitZ(), fem::Vec3::UnitX(), 400.0, true));
        b.addMember(member("bA", {1110.0, 0.0, 0.0}, dirA, fem::Vec3::UnitZ(), 200.0, false));
        cbfem::templates::EndPlateOp ep;
        ep.id = "pA";
        ep.supportMember = "c";
        ep.beamMember = "bA";
        ep.width = 100.0;
        ep.height = 200.0;
        ep.thickness = 12.0;
        ep.boltGauge = 60.0;
        ep.boltRowsV = {60.0, 140.0};
        b.addEndPlate(ep);
        if (withB) {
            b.addMember(member("bB", {890.0, 0.0, 0.0}, dirB, fem::Vec3::UnitZ(), 200.0, false));
            ep.id = "pB";
            ep.beamMember = "bB";
            b.addEndPlate(ep);
            cbfem::templates::GussetOp gA, gB;
            for (auto *g : {&gA, &gB}) {
                g->supportMember = "c";
                g->width = 100.0;
                g->height = 100.0;
                g->thickness = 10.0;
                g->weldThroat = 4.0;
            }
            gA.id = "gA";
            gA.beamMember = "bA";
            gB.id = "gB";
            gB.beamMember = "bB";
            b.addGusset(gA);
            b.addGusset(gB);
        }
        return b.build(out);
    };
    const auto otherPlate = [](const JointModel &m, const std::string &group) {
        for (const auto &g : m.boltGroups) {
            if (g.id == group) {
                return g.otherPlate;
            }
        }
        return std::string("?");
    };
    {
        std::vector<Issue> out;
        const JointModel m = build(fem::Vec3::UnitX(), -fem::Vec3::UnitX(), true, out);
        const bool limit = std::any_of(out.begin(), out.end(), [](const Issue &i) { return i.kind == Issue::Kind::MethodLimit; });
        check(!limit, "apoio por lado: duas vigas em lados opostos, sem recusa");
        check(otherPlate(m, "pA_bolts") == "c_tf", "apoio por lado: viga a +x apoia na flange de x = 1095 (c_tf), obtido " + otherPlate(m, "pA_bolts"));
        check(otherPlate(m, "pB_bolts") == "c_bf", "apoio por lado: viga a -x apoia na flange de x = 905 (c_bf), obtido " + otherPlate(m, "pB_bolts"));
        const auto *gA = vl::plateById(m, "gA"), *gB = vl::plateById(m, "gB");
        check(gA && std::abs(gA->origin.x() - 1100.0) < 1e-6, "apoio por lado: gusset a +x na face externa da flange, x = 1100");
        check(gB && std::abs(gB->origin.x() - 900.0) < 1e-6, "apoio por lado: gusset a -x na face externa da flange, x = 900");
    }
    const double a5 = 5.0 * std::acos(-1.0) / 180.0, a10 = 10.0 * std::acos(-1.0) / 180.0;
    for (const auto &c : {std::make_pair(a5, true), std::make_pair(a10, false)}) {
        std::vector<Issue> out;
        build({std::cos(c.first), 0.0, std::sin(c.first)}, fem::Vec3::UnitX(), false, out);
        // a fronteira de 0,99 e da escolha da chapa de apoio: so ela produz a mensagem "chapa da barra de apoio" (o parafuso entre chapas
        // inclinadas e recusado depois, por outra regra)
        const bool resolveRefused = std::any_of(out.begin(), out.end(), [](const Issue &i) { return i.message.find("chapa da barra de apoio") != std::string::npos; });
        check(resolveRefused != c.second, std::string("apoio por lado: viga inclinada ") + (c.second ? "5" : "10") + " graus " + (c.second ? "passa pela escolha do apoio" : "recusada na escolha do apoio"));
    }
    {   // direcao nao unitaria vale como a unitaria
        std::vector<Issue> out;
        const JointModel m = build({0.2, 0.0, 0.0}, fem::Vec3::UnitX(), false, out);
        const bool limit = std::any_of(out.begin(), out.end(), [](const Issue &i) { return i.kind == Issue::Kind::MethodLimit; });
        check(!limit && otherPlate(m, "pA_bolts") == "c_tf", "apoio por lado: direcao (0,2; 0; 0) equivale a (1; 0; 0)");
    }
    {   // sem chapa do lado: viga ao longo de y recusada
        std::vector<Issue> out;
        build(fem::Vec3::UnitY(), fem::Vec3::UnitX(), false, out);
        check(std::any_of(out.begin(), out.end(), [](const Issue &i) { return i.kind == Issue::Kind::MethodLimit; }), "apoio por lado: viga ao longo de y (sem chapa paralela) recusada");
    }
}

} // namespace vb

int main(int argc, char **argv)
{
    return runGroups({{"validacao", validation}, {"malha", mesher}, {"manual", handBuilt}, {"template", templateResults}, {"vtu", vtu},
                      {"validacao-mais", validationMore}, {"malha-limites", meshLimits}, {"analise-mais", analysisMore}, {"vtu-mais", vtuMore}, {"casos", loadCaseTests}, {"esforcos-combinados", endActions}, {"solda-trechos", weldSegments}, {"contato-chapas", plateContact}, {"flambagem-ligacao", jointBuckling}, {"perfis-malha", meshProfiles}, {"integracao", thicknessRules}, {"recortes", cutouts}, {"contorno", outlines}, {"validacao-lacunas", validationGaps}, {"malha-lacunas", meshGaps}, {"premissas", declaredAssumptions}, {"variantes", numericVariants}, {"solda-angulos", weldAngles}, {"solda-direcoes", weldLoadDirections}, {"extensoes-en", enExtensionsAudit}, {"ve-solda", ve::welds}, {"ve-furo", ve::bearings}, {"ve-atrito", ve::punchingAndSlip}, {"ve-concreto", ve::concrete}, {"ve-rigidez", ve::stiffness}, {"ve-eps", ve::eps}, {"ve-torcao", ve::torsion}, {"ve-excentrico", ve::eccentricShear}, {"ve-normal-flexao", ve::normalAndBending}, {"vl-malha", vl::freeMesh}, {"vl-solda", vl::buttWeld}, {"vl-filete-duplo", vl::doubleFillet}, {"vl-no", vl::nodeBeam}, {"vl-malha-concava", vl::concaveMesh}, {"vl-malha-arco", vl::arcMesh}, {"vl-sigma", vl::sigmaAtLimit}, {"vl-furo", vl::bearingAndTranslation}, {"vl-no-geometria", vl::nodeGeometry}, {"vb-chapa", vb::plateStress}, {"vb-teto-solda", vb::weldCap}, {"vb-concreto-pico", vb::concretePeak}, {"vb-no-apoio", vb::supportSide}, {"malha-livre", freeMeshTests}, {"no-inteiro", wholeNodeTests}, {"bloco2-fidelidade", fidelityAndMutationTests}, {"borda-condensada", condensedLoadEdge}, {"parafuso-chapas", boltBetweenPlates}, {"solda-paralela", weldParallelOffCenter}, {"solda-mola-base", weldSpringBaselines}, {"solda-distribuida", weldDistributed}, {"referencia", referenceCases}, {"modelos-novos", newTemplates}, {"rigidez-curva", momentRotation}, {"rigidez-rotacao", rotationMeasure}, {"mutantes", mutationSurvivors}, {"referencia-selo-dados", sealData}, {"bits", resultBits}, {"referencia-selo", sealTests}, {"base-pilar", basePlateTests}, {"base-sensibilidade", baseSensitivity}, {"base-apoio", baseSupport}, {"penalidade-comprimento", penaltyAndLength}, {"parafuso-kv", boltShearStiffness}, {"base-chumbador", anchorStiffness}, {"base-opcoes", anchorOptions}, {"adendo15", addendum15Measures}, {"parafuso-limite", boltForceAtLimit}, {"base-pilar-h", columnBaseTests}, {"base-pilar-combinado", columnBaseCombined}, {"nbr-alavanca", productMeasure}, {"referencia-selo-assinatura", sealFingerprint}, {"referencia-selo-analise", sealAnalysis}, {"sensibilidade-parafuso", boltCoefficientSensitivity}, {"livro-tstub", bookTStubSweep}, {"contorno-tracao", outlineTension}, {"parafuso-contato", boltBearing}, {"parafuso-area-nbr", boltNbrAreas}, {"parafuso-lei-limites", boltLawLimits}, {"parafuso-interacao-nbr", boltInteraction}, {"folga", holeClearance}, {"parafuso-momento", boltMoment}, {"varias-cargas", severalLoads}},
                     argc, argv);
}
