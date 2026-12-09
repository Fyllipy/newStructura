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
    expect("momento", Issue::Kind::MethodLimit, "loadCase.loads[0]", [](JointModel &m) { m.loadCase.loads[0].moment.x() = 1.0; });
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
    m.loadCase = {"t", {load}};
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

} // namespace

int main(int argc, char **argv)
{
    return runGroups({{"validacao", validation}, {"malha", mesher}, {"manual", handBuilt}, {"template", templateResults}, {"vtu", vtu}}, argc, argv);
}
