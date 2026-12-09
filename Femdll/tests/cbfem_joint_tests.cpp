// M2: modelo generico, validacao, malha, template do T-stub, analise e campos VTU.
#include "cbfem/joint_analysis.h"
#include "cbfem/vtu.h"
#include "cbfem/templates/tstub_template.h"
#include "cbfem_test_util.h"
#include "tstub_book.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>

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

JointModel tstub(double tf)
{
    std::vector<Issue> issues;
    return cbfem::templates::buildTStub(bookTStub(tf), issues);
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
    // NBR 8800:2024, 6.3.3.1: Ft,Rd = Abe fub / gama a2; o parafuso nao passa disso
    below(r.bolts.empty() ? 1e9 : r.bolts[0].force, 157.0 * 825.0 / 1.35 * (1.0 + 1e-9), "tracao no parafuso limitada por Abe fub / gama a2");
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
    check(shifted.status == JointStatus::Unverifiable && has(shifted.issues, Issue::Kind::MethodLimit, "contacts.entre"),
          "malhas sem nos coincidentes: LIMITE DO METODO");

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
    expect("carga em todas as bordas", Issue::Kind::MethodLimit, "loadCases[0].loads[0]", [](JointModel &m) { m.loadCases[0].loads[0].edge = cbfem::Edge::All; });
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
    chain.welds.push_back({"c2", "haste", "terceira", 40.0, 8.0, 485.0, cbfem::WeldType::SingleFillet});
    check(has(cbfem::ParametricMesher {}.mesh(chain).issues, Issue::Kind::MethodLimit, "welds"), "chapa que e base de uma solda e soldada em outra: LIMITE DO METODO");

    JointModel holed = stemModel(0.0, 60.0);
    holed.plates[1].holes.push_back({30.0, 40.0, 10.0});
    check(has(cbfem::ParametricMesher {}.mesh(holed).issues, Issue::Kind::MethodLimit, "plates.haste"), "chapa soldada com furo: LIMITE DO METODO");

    JointModel turned = stemModel(0.0, 60.0);
    turned.plates[1].axisU = fem::Vec3::UnitY();   // largura da chapa soldada perpendicular a linha de solda
    const auto turnedIssues = cbfem::ParametricMesher {}.mesh(turned).issues;
    std::string seen;
    for (const auto &x : turnedIssues) {
        seen += " [" + std::string(cbfem::issueKindName(x.kind)) + " " + x.path + ": " + x.message + "]";
    }
    check(has(turnedIssues, Issue::Kind::MethodLimit, "welds.c"), "chapa soldada nao paralela a linha de solda: LIMITE DO METODO (obtido:" + seen + ")");
    check(!turnedIssues.empty() && turnedIssues[0].message.find("paralela ao eixo u") != std::string::npos, "chapa soldada nao paralela: a mensagem diz o motivo");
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
    explicitDefault.numerics.thickness = cbfem::ThicknessIntegration::Lobatto5;
    explicitDefault.criterion.strainMeasure = cbfem::StrainMeasureKind::PointPeak;
    const JointResult same = cbfem::analyzeJoint(explicitDefault);
    check(base.status == JointStatus::Ok && same.status == JointStatus::Ok, "variantes: caso base resolvido (" + base.failure + ")");
    check(base.loadFactorAtLimit == same.loadFactorAtLimit && base.curve.size() == same.curve.size() && base.initialStiffness == same.initialStiffness,
          "padrao explicito = padrao implicito, bit a bit", base.loadFactorAtLimit, same.loadFactorAtLimit);
    check(base.numerics.thicknessRule == "lobatto5" && base.numerics.strainMeasure == "equivalentPlasticPointPeak" && base.numerics.strainLimit == 0.05,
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
    const JointResult out5 = cbfem::analyzeJoint(stackedPlates(false, -5000.0, 0.0));
    JointModel l9 = stackedPlates(false, -5000.0, 0.0);
    l9.numerics.thickness = cbfem::ThicknessIntegration::Lobatto9;
    JointModel s5 = stackedPlates(false, -5000.0, 0.0);
    s5.numerics.thickness = cbfem::ThicknessIntegration::Simpson5;
    const JointResult out9 = cbfem::analyzeJoint(l9), outS = cbfem::analyzeJoint(s5);
    check(out5.status == JointStatus::Ok && out9.status == JointStatus::Ok && outS.status == JointStatus::Ok,
          "regras de espessura: as tres resolvem (" + out5.failure + "|" + out9.failure + "|" + outS.failure + ")");
    check(std::abs(out9.loadFactorAtLimit / out5.loadFactorAtLimit - 1.0) > 0.002 && std::abs(outS.loadFactorAtLimit / out5.loadFactorAtLimit - 1.0) > 0.002,
          "regras de espessura: Lobatto 9 e Simpson 5 mudam a flexao fora do plano", out9.loadFactorAtLimit, out5.loadFactorAtLimit);
    check(out9.numerics.thicknessRule == "lobatto9" && outS.numerics.thicknessRule == "simpson5", "regras de espessura: declaradas no resultado");
    check(contains(out9.assumptions, "Lobatto de 9 pontos") && contains(outS.assumptions, "Simpson de 5 pontos") && contains(out5.assumptions, "Lobatto de 5 pontos"),
          "regras de espessura: premissa de integracao com a regra usada");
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

// ---------------------------------------------------------------- template x banco de testes do G1c

void templateResults()
{
    const struct {
        double tf, expected, tolerance;
    } cases[] = {{10, 45.0, 0.015}};   // banco do G1c, variante elementar, malha de 4 mm
    for (const auto &c : cases) {
        const JointModel m = tstub(c.tf);
        const JointResult r = cbfem::analyzeJoint(m);
        check(r.status == JointStatus::Ok, "T-stub pelo template: resolvido (" + r.failure + ")", static_cast<int>(r.status), 0);
        const double total = r.loadFactorAtLimit * 100.0;   // caso de 100 kN no T-stub inteiro
        near(total, c.expected, c.tolerance, "T-stub tf10 pelo template = banco de testes montado a mao");
        below(r.equilibriumError, 1e-5, "T-stub: equilibrio");
        check(contains(r.assumptions, "PROVISORIO: regra de malha") && contains(r.assumptions, "+7 %"), "vies da malha declarado na saida");
        check(r.indicative, "resultado marcado como indicativo enquanto a regra e provisoria");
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
                  {"produto", cbfem::templates::buildTStub(product, issues), 353.0 * 800.0 / 1.35}};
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
    expect("duas cargas", Issue::Kind::MethodLimit, "loadCases[0].loads", [](JointModel &m) { m.loadCases[0].loads.push_back(m.loadCases[0].loads[0]); });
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
    check(two.status == JointStatus::Unverifiable && has(two.issues, Issue::Kind::MethodLimit, "boltGroups.parafusos.otherPlate"),
          "parafuso entre duas chapas malhadas: LIMITE DO METODO");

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

} // namespace

int main(int argc, char **argv)
{
    return runGroups({{"validacao", validation}, {"malha", mesher}, {"manual", handBuilt}, {"template", templateResults}, {"vtu", vtu},
                      {"validacao-mais", validationMore}, {"malha-limites", meshLimits}, {"analise-mais", analysisMore}, {"vtu-mais", vtuMore}, {"casos", loadCaseTests}, {"esforcos-combinados", endActions}, {"solda-trechos", weldSegments}, {"contato-chapas", plateContact}, {"recortes", cutouts}, {"validacao-lacunas", validationGaps}, {"malha-lacunas", meshGaps}, {"premissas", declaredAssumptions}, {"variantes", numericVariants}},
                     argc, argv);
}
