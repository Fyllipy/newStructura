// Verificacao do G1c: solda como interface, malha com furo e T-stub em tracao (elementar e livro CBFEM 5.1).
// Uso: cbfem_tstub_tests [grupo]        grupos lentos (so quando pedidos): sensibilidade, livro
#include "cbfem/analysis.h"
#include "cbfem/elements.h"
#include "cbfem/plate_mesh.h"
#include "cbfem/strain_measure.h"
#include "cbfem/weld.h"
#include "cbfem_test_util.h"

#include <algorithm>
#include <map>
#include <random>

using namespace testutil;
using cbfem::AnalysisModel;
using cbfem::AnalysisResult;
using cbfem::AnalysisStatus;
using cbfem::SolverSettings;

namespace {

// ---------------------------------------------------------------- solda

/// Forca no ponto de solda (no sobre apoio rigido) para um deslocamento imposto; normal = z, cordao = x.
struct WeldPoint {
    cbfem::WeldLaw law;
    double length {100.0};
    Eigen::Vector3d force(const fem::Vec3 &displacement, double *strain = nullptr) const
    {
        cbfem::WeldElement w(-1, 0, fem::Vec3::Zero(), fem::Vec3::Zero(), fem::Vec3(0, 0, 1), fem::Vec3(1, 0, 0), length, law);
        Eigen::VectorXd u = Eigen::VectorXd::Zero(6);
        u.head<3>() = displacement;
        cbfem::ElementEvaluation e;
        w.evaluate(u, cbfem::Stage {}, e);
        if (strain) {
            w.commit();
            *strain = w.equivalentPlasticStrain();
        }
        return e.force.head<3>();
    }
};

void weldResistance()
{
    const double a = 5.0, L = 100.0, fw = 485.0, gw2 = 1.35;
    // modo produto: NBR 8800:2024, Tabela 9
    const WeldPoint nbr {cbfem::weldLaw(a, 200000.0, 0.3, 0.6 * fw / gw2, 1.0), L};
    const double Rd = 0.6 * a * L * fw / gw2;
    near(nbr.force({0, 0, 1.0}).z(), Rd, 5e-3, "NBR: tracao normal na garganta = 0,6 Aw fw / gw2");
    near(nbr.force({1.0, 0, 0}).x(), Rd, 5e-3, "NBR: cisalhamento longitudinal");
    near(nbr.force({0, 1.0, 0}).y(), Rd, 5e-3, "NBR: cisalhamento transversal");
    near(nbr.force({0.4, -0.7, 0.9}).norm(), Rd, 5e-3, "NBR: combinacao, resultante vetorial");
    // modo comparacao: EN 1993-1-8, metodo direcional
    const double fu = 510.0, beta = 0.9, gM2 = 1.25, Y = fu / (beta * gM2);
    const WeldPoint en {cbfem::weldLaw(a, 210000.0, 0.3, Y, 3.0), L};
    near(en.force({0, 0, 1.0}).z(), Y * a * L, 5e-3, "EN: tensao normal na garganta");
    near(en.force({1.0, 0, 0}).x(), Y * a * L / std::sqrt(3.0), 5e-3, "EN: cisalhamento longitudinal");
    // elastico abaixo do limite, com a rigidez provisoria E/a
    near(nbr.force({0, 0, 1e-4}).z(), 200000.0 / a * 1e-4 * a * L, 1e-9, "regime elastico: rigidez E/a vezes a area");
    // deformacao plastica: depois de escoar, u = elastico + plastico, com deformacao = parcela plastica / a
    double strain = 0.0;
    nbr.force({0, 0, 0.5}, &strain);
    near(strain, (0.5 - 0.6 * fw / gw2 / (200000.0 / a)) / a, 1e-6, "deformacao plastica equivalente = deslocamento plastico / a");
    // descarga: depois de escoar e voltar um pouco, a forca cai pela rigidez elastica (a parcela plastica fica guardada)
    cbfem::WeldElement w(-1, 0, fem::Vec3::Zero(), fem::Vec3::Zero(), fem::Vec3(0, 0, 1), fem::Vec3(1, 0, 0), L, nbr.law);
    Eigen::VectorXd u = Eigen::VectorXd::Zero(6);
    cbfem::ElementEvaluation e;
    u(2) = 0.5;
    w.evaluate(u, cbfem::Stage {}, e);
    w.commit();
    const double back = 0.002;
    u(2) -= back;
    w.evaluate(u, cbfem::Stage {}, e);
    near(e.force(2), Rd - 200000.0 / a * back * a * L, 1e-6, "descarga: reta elastica a partir do ponto escoado");
}

void weldTangentAndOffsets()
{
    std::mt19937 gen(9);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    double worst = 0.0;
    int plastic = 0;
    for (const double hardening : {0.0, 3000.0}) {
        for (const double factor : {1.0, 3.0}) {
            cbfem::WeldLaw law = cbfem::weldLaw(6.0, 200000.0, 0.3, 250.0, factor);
            law.hardening = hardening;
            cbfem::WeldElement w(0, 1, fem::Vec3(0, 0, 8), fem::Vec3(0, 6, 0), fem::Vec3(0, 1, 1), fem::Vec3(1, 0, 0), 40.0, law);
            for (int sample = 0; sample < 50; ++sample) {
                Eigen::VectorXd u(12);
                for (int i = 0; i < 12; ++i) {
                    u(i) = (i % 6 < 3 ? 0.02 : 0.002) * unit(gen);
                }
                cbfem::ElementEvaluation e, p, m;
                w.evaluate(u, cbfem::Stage {}, e);
                plastic += w.stress().norm() > 0.0 && e.limitRatio > 0.0;
                Eigen::MatrixXd numeric(12, 12);
                const double h = 1e-8;
                for (int j = 0; j < 12; ++j) {
                    Eigen::VectorXd a = u, b = u;
                    a(j) += h;
                    b(j) -= h;
                    w.evaluate(a, cbfem::Stage {}, p);
                    w.evaluate(b, cbfem::Stage {}, m);
                    numeric.col(j) = (p.force - m.force) / (2.0 * h);
                }
                worst = std::max(worst, (numeric - e.tangent).norm() / e.tangent.norm());
                // equilibrio com os bracos: soma das forcas nula e soma dos momentos nula
                const fem::Vec3 xa(0, 0, 0), xb(0, -6, 8);   // nos: ponto do cordao = xa + (0,0,8) = xb + (0,6,0)
                const fem::Vec3 fa = e.force.segment<3>(0), fb = e.force.segment<3>(6);
                const fem::Vec3 moment = xa.cross(fa) + xb.cross(fb) + e.force.segment<3>(3) + e.force.segment<3>(9);
                worst = std::max(worst, (fa + fb).norm() / (fa.norm() + 1.0));
                worst = std::max(worst, moment.norm() / (10.0 * fa.norm() + 1.0));
            }
        }
    }
    check(plastic > 50, "solda: amostras plasticas suficientes", plastic, 50);
    below(worst, 1e-5, "solda: tangente contra diferencas finitas e equilibrio com os bracos");
}

/// Cordao longitudinal comprido entre uma chapa elastica flexivel e um apoio rigido: pico elastico nas pontas,
/// e capacidade plastica igual a soma de todos os trechos.
void weldRedistribution()
{
    const double L = 600.0, B = 20.0, t = 5.0, a = 3.0, Y = 200.0;
    const int n = 30;
    cbfem::J2Material steel {200000.0, 0.0, 1e30, 0.0};
    const double capacity = Y * a * L;
    double elasticPeak = 0.0;
    for (const double ratio : {0.05, 0.98, 1.03}) {
        AnalysisModel m;
        m.nodeCount = 2 * (n + 1);
        std::vector<cbfem::WeldElement *> welds;
        for (int i = 0; i < n; ++i) {
            const double x0 = L * i / n, x1 = L * (i + 1) / n;
            m.elements.push_back(std::make_unique<cbfem::ShellElement>(
                std::array<int, 4> {i, i + 1, n + 1 + i + 1, n + 1 + i},
                std::array<fem::Vec3, 4> {fem::Vec3(x0, 0, 0), fem::Vec3(x1, 0, 0), fem::Vec3(x1, B, 0), fem::Vec3(x0, B, 0)},
                cbfem::ShellEpSection {steel, t}));
        }
        for (int i = 0; i <= n; ++i) {
            auto w = std::make_unique<cbfem::WeldElement>(-1, i, fem::Vec3::Zero(), fem::Vec3::Zero(), fem::Vec3(0, 0, 1), fem::Vec3(1, 0, 0),
                                                          (i == 0 || i == n ? 0.5 : 1.0) * L / n, cbfem::weldLaw(a, 200000.0, 0.3, Y, 1.0));
            welds.push_back(w.get());
            m.elements.push_back(std::move(w));
        }
        for (int i = 0; i < m.nodeCount; ++i) {
            for (int d : {1, 2, 3, 4}) {
                m.prescribed.emplace_back(6 * i + d, 0.0);
            }
        }
        m.load = Eigen::VectorXd::Zero(6 * m.nodeCount);
        m.load(6 * n) = 0.5 * ratio * capacity;
        m.load(6 * (2 * n + 1)) = 0.5 * ratio * capacity;
        const AnalysisResult r = cbfem::analyze(m, SolverSettings {});
        double sum = 0.0, peak = 0.0;
        int yielded = 0;
        for (int i = 0; i <= n; ++i) {
            sum += welds[i]->stress().z() * a * (i == 0 || i == n ? 0.5 : 1.0) * L / n;
            peak = std::max(peak, std::abs(welds[i]->stress().z()));
            yielded += std::abs(welds[i]->stress().z()) > 0.999 * Y;
        }
        if (ratio < 0.5) {
            check(r.status == AnalysisStatus::Completed, "cordao longo, elastico: completa");
            elasticPeak = peak / (ratio * capacity / (a * L));
            check(elasticPeak > 2.0, "cordao longo, elastico: pico na ponta carregada acima do dobro da media", elasticPeak, 2.0);
        } else if (ratio < 1.0) {
            check(r.status == AnalysisStatus::Completed, "cordao longo, 98 % da capacidade total: redistribui e completa", static_cast<int>(r.status), 0);
            near(sum, ratio * capacity, 1e-5, "cordao longo: equilibrio");
            below(peak, Y * (1.0 + 1e-9), "cordao longo: nenhum trecho acima do limite");
            // os 2 % que faltam para a capacidade ficam no ultimo trecho
            check(yielded >= n - 1, "cordao longo: quase todos os trechos escoaram", yielded, n - 1);
        } else {
            check(r.status == AnalysisStatus::StoppedNoConvergence, "cordao longo, 103 %: nao ha equilibrio", static_cast<int>(r.status), 2);
        }
    }
    measure("cordao longo: pico elastico / media", elasticPeak);
}

// ---------------------------------------------------------------- malha

void meshChecks()
{
    const struct {
        const char *name;
        double w, h;
        std::vector<cbfem::PlateHole> holes;
    } cases[] = {{"furo interno", 200, 160, {{{100, 80}, 13, 30}}},
                 {"meio furo na borda esquerda", 50, 150, {{{0, 80}, 13, 30}}},
                 {"meio furo na borda direita", 50, 150, {{{50, 80}, 13, 30}}},
                 {"dois furos", 300, 100, {{{60, 50}, 11, 25}, {{200, 50}, 11, 25}}}};
    for (const auto &c : cases) {
        const cbfem::PlateMesh m = cbfem::meshPlate(c.w, c.h, c.holes, {10.0, 3, 3, {}});
        check(m.error.empty(), std::string(c.name) + ": malha gerada");
        double area = 0.0, smallest = 1e30;
        std::map<std::pair<int, int>, int> edges;
        for (const auto &q : m.quads) {
            double a = 0.0;
            for (int i = 0; i < 4; ++i) {
                const auto &p = m.nodes[q[i]], &n = m.nodes[q[(i + 1) % 4]];
                a += 0.5 * (p.x() * n.y() - n.x() * p.y());
                ++edges[std::minmax(q[i], q[(i + 1) % 4])];
            }
            area += a;
            smallest = std::min(smallest, a);
        }
        check(smallest > 0.0, std::string(c.name) + ": todos os elementos com area positiva", smallest, 0.0);
        double expected = c.w * c.h, boundary = 0.0, perimeter = 2.0 * (c.w + c.h);
        const double pi = std::acos(-1.0);
        for (std::size_t i = 0; i < c.holes.size(); ++i) {
            const auto &h = c.holes[i];
            const bool half = h.center.x() < 1e-9 || h.center.x() > c.w - 1e-9;
            expected -= (half ? 0.5 : 1.0) * pi * h.radius * h.radius;
            perimeter += half ? pi * h.radius - 2.0 * h.radius : 2.0 * pi * h.radius;
            double off = 0.0;
            for (int n : m.holeRings[i]) {
                off = std::max(off, std::abs((m.nodes[n] - h.center).norm() - h.radius));
            }
            below(off, 1e-9, std::string(c.name) + ": nos do bordo sobre o circulo");
        }
        near(area, expected, 2e-3, std::string(c.name) + ": area (furo poligonal)");
        bool conforming = true;
        for (const auto &[edge, count] : edges) {
            conforming = conforming && count <= 2;
            if (count == 1) {
                boundary += (m.nodes[edge.first] - m.nodes[edge.second]).norm();
            }
        }
        check(conforming, std::string(c.name) + ": nenhuma aresta com mais de dois elementos");
        near(boundary, perimeter, 5e-3, std::string(c.name) + ": contorno = bordas + furos, sem fendas internas");
    }
    const cbfem::PlateMesh forced = cbfem::meshPlate(50, 150, {{{0, 80}, 13, 30}}, {10.0, 2, 2, {21.31}});
    int onLine = 0;
    for (const auto &p : forced.nodes) {
        onLine += std::abs(p.y() - 21.31) < 1e-9 && p.x() >= 0.0;
    }
    check(forced.error.empty() && onLine >= 2, "linha de nos pedida existe na malha", onLine, 2);
    check(!cbfem::meshPlate(100, 100, {{{10, 50}, 8, 20}}, {}).error.empty(), "bloco atravessando a borda: erro, nunca malha aproximada");
    check(!cbfem::meshPlate(100, 100, {{{40, 50}, 8, 20}, {{60, 50}, 8, 20}}, {}).error.empty(), "blocos sobrepostos: erro");
}

// ---------------------------------------------------------------- T-stub

/// Geometria no padrao do livro CBFEM 5.1 (um T-stub com dois parafusos; o modelo e um quarto, apoiado no plano de simetria).
/// Estudo das medidas de deformacao: numa so analise, a capacidade segundo cada medida (ou o parafuso, o que vier antes).
/// Comprimentos fixados ANTES de rodar, sem ajuste: raio t/2 e t; exclusao de t/4 em volta do bordo do furo e da linha engastada.
constexpr int kMeasures = 5;
const char *const kMeasureName[kMeasures] = {"(a) pico por ponto", "(b) media r=t/2", "(b) media r=t", "(b) media r=t/2 sem singulares",
                                             "(c) media no elemento e na espessura"};
struct Study {
    cbfem::StrainField half, full, trimmed;
    double capacity[kMeasures] {};          // N
    bool byBolt[kMeasures] {};
    double previousValue[kMeasures] {};
    double previousBolt {0}, previousForce {0};
    /// devolve false quando todas as medidas ja tem capacidade
    bool step(double force, double boltRatio, double limit)
    {
        const double value[kMeasures] = {half.pointPeak(), half.nonlocalPeak(), full.nonlocalPeak(), trimmed.nonlocalPeak(), half.elementAveragePeak()};
        bool pending = false;
        for (int i = 0; i < kMeasures; ++i) {
            if (capacity[i] > 0.0) {
                continue;
            }
            const double now = std::max(value[i] / limit, boltRatio);
            const double before = std::max(previousValue[i] / limit, previousBolt);
            if (now >= 1.0) {
                const double f = (1.0 - before) / std::max(now - before, 1e-12);
                capacity[i] = previousForce + f * (force - previousForce);
                byBolt[i] = boltRatio >= value[i] / limit;
            } else {
                pending = true;
            }
            previousValue[i] = value[i];
        }
        previousBolt = boltRatio;
        previousForce = force;
        return pending;
    }
};

struct TStub {
    double tf {20}, tw {20}, bf {300}, aw {10}, b {100}, w {165};
    double d {24}, As {353}, fub {800}, c1 {0.030}, c2 {9.5};
    double fy {235}, E {210000};
    // premissas NAO impressas no livro
    double d0 {26}, dw {44}, gammaM0 {1.0}, gammaM2 {1.25};
    double gripExtra {25};   // Lb = 2 tf + arruelas + metade da cabeca e da porca
    double webHeight {100};
    double hardeningRatio {1.0 / 1000.0};
    bool web {false};        // false: T-stub elementar (mesa engastada na linha a m do parafuso); true: com alma e solda
    // malha e numerica
    double elementSize {8};
    int holeDivisions {2}, radialDivisions {2};
    int layers {5};
    cbfem::ThicknessRule rule {cbfem::kDefaultThicknessRule};
    double penaltyFactor {1.0};
    double headCouplingDiameter {0};   // 0 = so o bordo do furo
    double strainLimit {0.05};
    double increment {1.0};            // limite do incremento de deformacao (ey)
    double openingFactor {1.0};
    Study *study {nullptr};

    double m() const { return 0.5 * (w - tw) - 0.8 * std::sqrt(2.0) * aw; }
    double e() const { return 0.5 * (bf - w); }
    double n() const { return std::min(e(), 1.25 * m()); }
    double Mpl() const { return b * tf * tf * fy / (4.0 * gammaM0); }
    double boltRd() const { return 0.9 * fub * As / gammaM2; }
};

/// Metodo dos componentes (EN 1993-1-8, 6.2.4) com leff = b; modo 1 pelo metodo 2 (arruela).
struct Analytic {
    double mode1, mode1Simple, mode2, mode3;
    double resistance() const { return std::min({mode1, mode2, mode3}); }
    int mode() const { return resistance() == mode3 ? 3 : (resistance() == mode2 ? 2 : 1); }
};

Analytic analytic(const TStub &t)
{
    const double m = t.m(), n = t.n(), ew = 0.25 * t.dw, Ft = 2.0 * t.boltRd(), M = t.Mpl();
    Analytic a;
    a.mode1Simple = 4.0 * M / m;
    a.mode1 = (8.0 * n - 2.0 * ew) * M / (2.0 * m * n - ew * (m + n));
    a.mode2 = (2.0 * M + n * Ft) / (m + n);
    a.mode3 = Ft;
    return a;
}

struct TStubResult {
    bool ok {false};
    std::string stop;
    double resistance {0};       // N, T-stub completo
    int mode {0};
    double displacement {0};     // abertura no criterio (um lado)
    double initialStiffness {0}; // N/mm (um lado)
    double boltForce {0};        // N por parafuso inteiro
    double boltRatio {0}, plateStrain {0}, weldStrain {0};
    std::size_t elements {0}, dofs {0}, nonZeros {0};
    int steps {0}, cutbacks {0}, assemblies {0};
    double assemblySeconds {0}, solveSeconds {0};
    bool usedLu {false};
};

TStubResult runTStub(const TStub &t, cbfem::LinearSolver linear = cbfem::LinearSolver::Auto)
{
    TStubResult out;
    const double webLine = t.web ? 0.5 * t.tw + 0.8 * std::sqrt(2.0) * t.aw : 0.0;
    const double boltY = t.web ? 0.5 * t.w : t.m();
    const double width = t.web ? 0.5 * t.bf : t.m() + t.n();
    const double halfBlock = std::min({0.9 * (boltY - webLine), 0.9 * (width - boltY), 0.5 * t.b * 0.9, std::max(t.d0, t.dw * 0.5 + 4.0)});
    cbfem::PlateMesh mesh = cbfem::meshPlate(0.5 * t.b, width, {{{0.0, boltY}, 0.5 * t.d0, halfBlock}},
                                             {t.elementSize, t.holeDivisions, t.radialDivisions,
                                              t.web ? std::vector<double> {webLine} : std::vector<double> {}});
    if (!mesh.error.empty()) {
        out.stop = mesh.error;
        return out;
    }
    cbfem::J2Material steel {t.E, 0.3, t.fy / t.gammaM0, t.E * t.hardeningRatio};
    AnalysisModel model;
    model.nodeCount = static_cast<int>(mesh.nodes.size());
    std::vector<cbfem::ShellElement *> shells;
    const auto addShell = [&](const std::array<int, 4> &q, const std::array<fem::Vec3, 4> &x, double thickness) {
        auto s = std::make_unique<cbfem::ShellElement>(q, x, cbfem::ShellEpSection {steel, thickness, 5.0 / 6.0, t.layers, t.rule});
        shells.push_back(s.get());
        model.elements.push_back(std::move(s));
    };
    std::vector<double> tributary(mesh.nodes.size(), 0.0);
    const auto point = [&](int n) { return fem::Vec3(mesh.nodes[n].x(), mesh.nodes[n].y(), 0.0); };
    for (const auto &q : mesh.quads) {
        const std::array<fem::Vec3, 4> x {point(q[0]), point(q[1]), point(q[2]), point(q[3])};
        addShell(q, x, t.tf);
        const double area = 0.5 * ((x[2] - x[0]).cross(x[3] - x[1])).norm();
        for (int n : q) {
            tributary[n] += 0.25 * area;
        }
    }
    const std::size_t flangeElements = shells.size();

    // apoio so-compressao no plano de simetria entre as duas mesas
    std::vector<cbfem::ContactElement *> contacts;
    for (std::size_t n = 0; n < mesh.nodes.size(); ++n) {
        auto c = std::make_unique<cbfem::ContactElement>(-1, static_cast<int>(n), fem::Vec3(0, 0, 1), 0.0,
                                                         t.penaltyFactor * t.E * tributary[n] / t.tf);
        contacts.push_back(c.get());
        model.elements.push_back(std::move(c));
    }
    // meio parafuso (simetria em x): metade da rigidez e da resistencia de um parafuso inteiro entre as duas mesas
    std::vector<int> head;
    for (std::size_t n = 0; n < mesh.nodes.size(); ++n) {
        const double r = (mesh.nodes[n] - Eigen::Vector2d(0.0, boltY)).norm();
        const bool onRing = std::abs(r - 0.5 * t.d0) < 1e-6;
        if (onRing || (t.headCouplingDiameter > 0.0 && r <= 0.5 * t.headCouplingDiameter + 1e-6)) {
            head.push_back(static_cast<int>(n));
        }
    }
    cbfem::BoltLaw law;
    law.tensionStiffness = t.E * t.As / (2.0 * t.tf + t.gripExtra);   // (k do parafuso inteiro x 2 por mesa) / 2 por simetria
    law.tensionResistance = 0.5 * t.boltRd();
    law.c1 = t.c1;
    law.c2 = t.c2;
    auto boltOwner = std::make_unique<cbfem::BoltElement>(head, std::vector<int> {}, fem::Vec3(0, 0, 1), law);
    cbfem::BoltElement *bolt = boltOwner.get();
    model.elements.push_back(std::move(boltOwner));

    const double opening = t.openingFactor * std::max(2.0, 0.25 * t.m() * std::min(1.0, 20.0 / t.tf));   // deslocamento final imposto
    std::vector<int> loaded;   // nos onde a forca e lida
    std::vector<cbfem::WeldElement *> welds;
    const auto fix = [&](int node, int d, double value = 0.0) { model.prescribed.emplace_back(6 * node + d, value); };
    std::vector<int> weldLine;
    for (std::size_t n = 0; n < mesh.nodes.size(); ++n) {
        const int node = static_cast<int>(n);
        const double x = mesh.nodes[n].x(), y = mesh.nodes[n].y();
        const bool clamped = !t.web && y < 1e-9;
        if (x < 1e-9 && !clamped) {   // simetria em x
            fix(node, 0);
            fix(node, 4);
        }
        if (clamped) {
            for (int d : {0, 1, 3, 4, 5}) {
                fix(node, d);
            }
            fix(node, 2, opening);
            loaded.push_back(node);
        }
        if (t.web && y < 1e-9) {      // simetria em y (plano da alma)
            fix(node, 1);
            fix(node, 3);
        }
        if (t.web && std::abs(y - webLine) < 1e-6) {
            weldLine.push_back(node);
        }
    }
    if (t.web) {
        // meia alma no plano de simetria y = 0, de tf/2 para cima, tracionada no topo
        std::sort(weldLine.begin(), weldLine.end(), [&](int a, int b) { return mesh.nodes[a].x() < mesh.nodes[b].x(); });
        if (weldLine.size() < 2) {
            out.stop = "sem linha de nos para a solda";
            return out;
        }
        const int columns = static_cast<int>(weldLine.size());
        const int rows = std::max(2, static_cast<int>(std::ceil(t.webHeight / (2.0 * t.elementSize))));
        const int first = model.nodeCount;
        model.nodeCount += columns * (rows + 1);
        const auto id = [&](int i, int j) { return first + j * columns + i; };
        const auto at = [&](int i, int j) {
            return fem::Vec3(mesh.nodes[weldLine[i]].x(), 0.0, 0.5 * t.tf + t.webHeight * j / rows);
        };
        for (int j = 0; j < rows; ++j) {
            for (int i = 0; i + 1 < columns; ++i) {
                addShell({id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)}, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)},
                         0.5 * t.tw);
            }
        }
        for (int j = 0; j <= rows; ++j) {
            for (int i = 0; i < columns; ++i) {
                fix(id(i, j), 1);
                fix(id(i, j), 3);
                fix(id(i, j), 5);
                if (i == 0) {
                    fix(id(i, j), 0);
                    fix(id(i, j), 4);
                }
                if (j == rows) {
                    fix(id(i, j), 2, opening);
                    loaded.push_back(id(i, j));
                }
            }
        }
        // um cordao (o outro e o simetrico); ponto do cordao na face da mesa, a m do parafuso
        const double fu = 360.0, beta = 0.8;
        const cbfem::WeldLaw weld = cbfem::weldLaw(t.aw, t.E, 0.3, fu / (beta * t.gammaM2), 3.0);   // metal da solda: premissa
        for (int i = 0; i < columns; ++i) {
            const double left = i > 0 ? mesh.nodes[weldLine[i]].x() - mesh.nodes[weldLine[i - 1]].x() : 0.0;
            const double right = i + 1 < columns ? mesh.nodes[weldLine[i + 1]].x() - mesh.nodes[weldLine[i]].x() : 0.0;
            auto element = std::make_unique<cbfem::WeldElement>(weldLine[i], id(i, 0), fem::Vec3(0, 0, 0.5 * t.tf), fem::Vec3(0, webLine, 0),
                                                                fem::Vec3(0, 0, 1), fem::Vec3(1, 0, 0), 0.5 * (left + right), weld);
            welds.push_back(element.get());
            model.elements.push_back(std::move(element));
        }
    }

    if (t.study) {
        const auto singular = [&](const fem::Vec3 &p) {
            const double hole = std::abs(std::hypot(p.x(), p.y() - boltY) - 0.5 * t.d0);
            return hole < 0.25 * t.tf || std::abs(p.y() - webLine) < 0.25 * t.tf;
        };
        for (std::size_t i = 0; i < flangeElements; ++i) {
            const auto &q = mesh.quads[i];
            const std::array<fem::Vec3, 4> x {point(q[0]), point(q[1]), point(q[2]), point(q[3])};
            t.study->half.add(shells[i], x, 0);
            t.study->full.add(shells[i], x, 0);
            t.study->trimmed.add(shells[i], x, 0);
        }
        t.study->half.prepare(0.5 * t.tf);
        t.study->full.prepare(t.tf);
        t.study->trimmed.prepare(0.5 * t.tf, singular);
    }

    SolverSettings s;
    s.initialIncrement = 0.005 / t.openingFactor;
    s.maximumIncrement = 0.05 / t.openingFactor;
    s.minimumIncrement = 1e-7;
    s.maximumIterations = 40;
    s.maximumStrainIncrementRatio = t.increment;
    s.linearSolver = linear;
    s.characteristicLength = t.tf;
    double previousForce = 0.0, previousRatio = 0.0, previousOpening = 0.0;
    bool reached = false;
    const AnalysisResult r = cbfem::analyze(model, s, [&](const cbfem::StepRecord &step, const Eigen::VectorXd &, const Eigen::VectorXd &internal) {
        double force = 0.0;
        for (int node : loaded) {
            force += internal(6 * node + 2);
        }
        force *= 4.0;   // quarto de modelo
        double plate = 0.0;
        for (const auto *shell : shells) {
            plate = std::max(plate, shell->maxEquivalentPlasticStrain());
        }
        double weldStrain = 0.0;
        for (const auto *w : welds) {
            weldStrain = std::max(weldStrain, w->equivalentPlasticStrain());
        }
        const double boltRatio = bolt->response().deformationRatio;
        const double ratio = std::max({plate / t.strainLimit, boltRatio, weldStrain / t.strainLimit});
        const double now = step.factor * opening;
        if (step.factor > 0.0 && out.initialStiffness == 0.0) {
            out.initialStiffness = force / now;
        }
        out.plateStrain = plate;
        out.weldStrain = weldStrain;
        out.boltRatio = boltRatio;
        out.boltForce = 2.0 * bolt->response().tension;
        if (t.study) {
            if (t.study->step(force, boltRatio, t.strainLimit)) {
                return true;
            }
            reached = true;
            out.resistance = t.study->capacity[0];
            return false;
        }
        if (ratio >= 1.0) {   // interpola o ponto em que o criterio e atingido
            const double f = (1.0 - previousRatio) / std::max(ratio - previousRatio, 1e-12);
            out.resistance = previousForce + f * (force - previousForce);
            out.displacement = previousOpening + f * (now - previousOpening);
            out.mode = boltRatio >= std::max(plate, weldStrain) / t.strainLimit ? (plate < 0.002 ? 3 : 2) : 1;
            reached = true;
            return false;
        }
        previousForce = force;
        previousRatio = ratio;
        previousOpening = now;
        return true;
    });
    out.ok = reached && r.status == AnalysisStatus::StoppedByCallback;
    if (!out.ok) {
        out.stop = r.status == AnalysisStatus::Completed ? "criterio nao atingido no deslocamento maximo" : r.message;
        out.resistance = previousForce;
    }
    out.elements = flangeElements + (shells.size() - flangeElements);
    out.dofs = static_cast<std::size_t>(6 * model.nodeCount);
    out.nonZeros = r.matrixNonZeros;
    out.steps = static_cast<int>(r.steps.size());
    out.cutbacks = r.cutbacks;
    out.assemblies = r.assemblies;
    out.assemblySeconds = r.assemblySeconds;
    out.solveSeconds = r.solveSeconds;
    out.usedLu = r.usedLu;
    return out;
}

void report(const std::string &name, const TStub &t, const TStubResult &r)
{
    const Analytic a = analytic(t);
    std::printf("[t-stub] %s: %s; FE %.1f kN modo %d; analitico %.1f kN modo %d (m1=%.1f m1simples=%.1f m2=%.1f m3=%.1f); FE/analitico %.3f; "
                "abertura %.2f mm; k0 %.1f kN/mm; parafuso %.0f kN; eps chapa %.4f; %zu elem, %zu gdl, %d passos, %d cortes, montagem %.2f s, linear %.2f s\n",
                name.c_str(), r.ok ? "ok" : r.stop.c_str(), r.resistance / 1e3, r.mode, a.resistance() / 1e3, a.mode(), a.mode1 / 1e3,
                a.mode1Simple / 1e3, a.mode2 / 1e3, a.mode3 / 1e3, r.resistance / a.resistance(), r.displacement, r.initialStiffness / 1e3,
                r.boltForce / 1e3, r.plateStrain, r.elements, r.dofs, r.steps, r.cutbacks, r.assemblySeconds, r.solveSeconds);
    std::fflush(stdout);
}

/// Regra de malha PROVISORIA do dono (09/12/2026): ate 4 mm na mesa; vies de cerca de 7 % contra a malha de 2 mm.
TStub ruleMesh(TStub t)
{
    t.elementSize = 4.0;
    t.holeDivisions = t.radialDivisions = 4;
    return t;
}

/// Amostras que levam a cada um dos tres modos. Malha de 8 mm (fora da regra provisoria): verifica so os tres mecanismos.
TStub elementary(double tf)
{
    TStub t;
    t.tf = tf;
    t.aw = tf >= 25 ? 13.5 : 10.0;
    return t;
}

void tstubThreeModes()
{
    const struct {
        double tf;
        int mode;
    } cases[] = {{10, 1}, {30, 2}, {50, 3}};
    for (const auto &c : cases) {
        const TStub t = elementary(c.tf);
        const TStubResult r = runTStub(t);
        const std::string name = "elementar tf" + std::to_string(static_cast<int>(c.tf));
        report(name, t, r);
        check(analytic(t).mode() == c.mode, name + ": modo analitico esperado", analytic(t).mode(), c.mode);
        check(r.ok, name + ": a analise chega ao criterio");
        check(r.mode == c.mode, name + ": mesmo modo de colapso do mecanismo", r.mode, c.mode);
        // o mecanismo plastico e referencia, sem meta de ajuste (PLANO_VALIDACAO); so a faixa de seguranca e criterio
        below(r.resistance / analytic(t).resistance(), 1.20, name + ": nao supera o mecanismo em mais de 20 % (parada obrigatoria)");
        check(r.resistance > 0.7 * analytic(t).resistance(), name + ": nao fica abaixo de 70 % do mecanismo", r.resistance / analytic(t).resistance(), 0.7);
    }
}

void tstubMeshStudy()
{
    for (const double tf : {10.0, 25.0, 30.0}) {
        double finest = 0.0;
        for (const auto &[size, hole, radial] : {std::tuple {2.0, 8, 8}, std::tuple {3.0, 6, 6}, std::tuple {4.0, 4, 4}, std::tuple {6.0, 3, 3}, std::tuple {8.0, 2, 2}, std::tuple {16.0, 1, 1}}) {
            TStub t = elementary(tf);
            t.elementSize = size;
            t.holeDivisions = hole;
            t.radialDivisions = radial;
            const TStubResult r = runTStub(t);
            const std::string name = "malha " + std::to_string(static_cast<int>(size)) + " mm, tf" + std::to_string(static_cast<int>(tf));
            report(name, t, r);
            check(r.ok, name + ": chega ao criterio");
            if (size == 2.0) {
                finest = r.resistance;
            } else {
                std::printf("[medida] %s: diferenca para a malha de 2 mm = %.2f %%\n", name.c_str(), 100.0 * (r.resistance / finest - 1.0));
            }
        }
    }
}

/// C1 (09/12/2026): a referencia de 2 mm ainda converge? Malhas de 3, 2 e 1,5 mm no T-stub de 10, 25 e 30 mm. Lento (label `lento`).
void fineMeshStudy()
{
    for (const double tf : {10.0, 25.0, 30.0}) {
        double previous = 0.0;
        for (const auto &[size, hole] : {std::pair {3.0, 6}, std::pair {2.0, 8}, std::pair {1.5, 8}}) {
            TStub t = elementary(tf);
            t.elementSize = size;
            t.holeDivisions = t.radialDivisions = hole;
            const TStubResult r = runTStub(t);
            char label[64];
            std::snprintf(label, sizeof label, "malha fina %.1f mm, tf%.0f", size, tf);
            report(label, t, r);
            check(r.ok, std::string(label) + ": chega ao criterio");
            if (previous > 0.0) {
                std::printf("[medida] %s: diferenca para a malha anterior = %.2f %%\n", label, 100.0 * (r.resistance / previous - 1.0));
            }
            previous = r.resistance;
        }
    }
}

/// C1b (09/12/2026): dependencia de malha das medidas (a), (b) e (c) nas malhas de 3, 2 e 1,5 mm. So numeros; sem escolher. Lento.
void fineMeasureStudy()
{
    for (const double tf : {10.0, 25.0, 30.0}) {
        double previous[kMeasures] {};
        for (const auto &[size, hole] : {std::pair {3.0, 6}, std::pair {2.0, 8}, std::pair {1.5, 8}}) {
            Study study;
            TStub t = elementary(tf);
            t.elementSize = size;
            t.holeDivisions = t.radialDivisions = hole;
            t.openingFactor = 4.0;
            t.study = &study;
            const TStubResult r = runTStub(t);
            check(r.ok, "medida fina: todas as medidas atingem o limite ou o parafuso, tf" + std::to_string(static_cast<int>(tf)) + " malha " + std::to_string(size));
            for (int i = 0; i < kMeasures; ++i) {
                const double value = study.capacity[i] / 1e3;
                std::printf("[medida-fina] tf%.0f; malha %.1f mm; %s; %.1f kN; governa %s; contra a malha anterior %s%s\n", tf, size, kMeasureName[i], value,
                            study.byBolt[i] ? "parafuso" : "deformacao",
                            previous[i] > 0.0 ? (std::to_string(100.0 * (value / previous[i] - 1.0)) + " %").c_str() : "-", value > 0.0 ? "" : " [NAO ATINGIU]");
                previous[i] = value;
            }
            std::fflush(stdout);
        }
    }
}

void tstubSolvers()
{
    for (const auto solver : {cbfem::LinearSolver::Ldlt, cbfem::LinearSolver::Lu}) {
        TStub t = elementary(30.0);
        t.elementSize = 4.0;
        t.holeDivisions = t.radialDivisions = 4;
        const TStubResult r = runTStub(t, solver);
        report(r.usedLu ? "D5 SparseLU" : "D5 SimplicialLDLT", t, r);
        std::printf("[medida] D5 %s: %zu gdl, %zu nao-zeros, %d montagens, montagem %.3f s, solucao linear %.3f s\n",
                    r.usedLu ? "SparseLU" : "SimplicialLDLT", r.dofs, r.nonZeros, r.assemblies, r.assemblySeconds, r.solveSeconds);
        check(r.ok, "D5: chega ao criterio");
    }
}

/// Item 2 do dono: dependencia de malha de cada medida e comparacao com o livro (nao ha ensaio impresso no 5.1).
void measureStudy()
{
    const struct {
        double tf, cbfem, rm;
    } cases[] = {{10, 55, 115}, {25, 250, 310.3}};
    for (const auto &c : cases) {
        double finest[kMeasures] {};
        for (const auto &[size, hole] : {std::pair {2.0, 8}, std::pair {4.0, 4}, std::pair {8.0, 2}, std::pair {16.0, 1}}) {
            Study study;
            TStub t = elementary(c.tf);
            t.elementSize = size;
            t.holeDivisions = t.radialDivisions = hole;
            t.openingFactor = 4.0;
            t.study = &study;
            const TStubResult r = runTStub(t);
            check(r.ok, "estudo de medida: todas as medidas atingem o limite ou o parafuso, tf" + std::to_string(static_cast<int>(c.tf)) + " malha "
                      + std::to_string(static_cast<int>(size)));
            for (int i = 0; i < kMeasures; ++i) {
                const double value = study.capacity[i] / 1e3;
                if (size == 2.0) {
                    finest[i] = value;
                }
                std::printf("[medida-def] tf%.0f; malha %.0f mm; %s; %.1f kN; governa %s; contra a malha de 2 mm %+.1f %%; /CBFEM do livro %.3f; /RM %.3f%s\n",
                            c.tf, size, kMeasureName[i], value, study.byBolt[i] ? "parafuso" : "deformacao",
                            100.0 * (value / finest[i] - 1.0), value / c.cbfem, value / c.rm, value > 0.0 ? "" : " [NAO ATINGIU]");
            }
            std::fflush(stdout);
        }
    }
}

/// Item 3 do dono: integracao na espessura no T-stub, malha de 4 mm, Lobatto 9 como referencia.
void thicknessStudy()
{
    const struct {
        const char *name;
        cbfem::ThicknessRule rule;
        int layers;
    } rules[] = {{"Lobatto 9", cbfem::ThicknessRule::Lobatto, 9},
                 {"Lobatto 5", cbfem::ThicknessRule::Lobatto, 5},
                 {"Simpson 5", cbfem::ThicknessRule::SimpsonHalves, 5},
                 {"Lobatto 7", cbfem::ThicknessRule::Lobatto, 7},
                 {"ponto medio 6", cbfem::ThicknessRule::Midpoint, 6}};
    for (const double tf : {10.0, 25.0}) {
        double reference = 0.0;
        for (const auto &rule : rules) {
            TStub t = elementary(tf);
            t.elementSize = 4.0;
            t.holeDivisions = t.radialDivisions = 4;
            t.rule = rule.rule;
            t.layers = rule.layers;
            const TStubResult r = runTStub(t);
            check(r.ok, std::string("espessura: ") + rule.name + " chega ao criterio, tf" + std::to_string(static_cast<int>(tf)));
            if (reference == 0.0) {
                reference = r.resistance;
            }
            std::printf("[espessura] tf%.0f; %s: %.1f kN (%+.2f %% contra Lobatto 9), modo %d, montagem %.1f s\n", tf, rule.name, r.resistance / 1e3,
                        100.0 * (r.resistance / reference - 1.0), r.mode, r.assemblySeconds);
            std::fflush(stdout);
        }
    }
}

/// Estudo de sensibilidade da D13 e das premissas numericas, sobre a amostra tf20 do livro.
void sensitivity()
{
    for (const bool web : {false, true}) {
        TStub base = ruleMesh(elementary(20.0));
        base.web = web;
        const TStubResult reference = runTStub(base);
        report(std::string("base tf20, ") + (web ? "com alma e solda" : "elementar"), base, reference);
        check(reference.ok, "base chega ao criterio");
        const struct {
            const char *name;
            void (*change)(TStub &);
        } changes[] = {
            {"furo 25 mm", [](TStub &t) { t.d0 = 25; }},
            {"furo 27 mm", [](TStub &t) { t.d0 = 27; }},
            {"arruela: acoplamento ate 44 mm", [](TStub &t) { t.headCouplingDiameter = 44; }},
            {"arruela: acoplamento ate 37 mm", [](TStub &t) { t.headCouplingDiameter = 37; }},
            {"gamaM0 1,10", [](TStub &t) { t.gammaM0 = 1.10; }},
            {"gamaM2 1,35", [](TStub &t) { t.gammaM2 = 1.35; }},
            {"comprimento do parafuso +15 mm", [](TStub &t) { t.gripExtra += 15; }},
            {"altura da alma 200 mm", [](TStub &t) { t.webHeight = 200; }},
            {"altura da alma 50 mm", [](TStub &t) { t.webHeight = 50; }},
            {"garganta da solda 13,5 mm (muda m)", [](TStub &t) { t.aw = 13.5; }},
            {"encruamento E/10000", [](TStub &t) { t.hardeningRatio = 1e-4; }},
            {"deformacao limite 2 %", [](TStub &t) { t.strainLimit = 0.02; }},
            {"deformacao limite 8 %", [](TStub &t) { t.strainLimit = 0.08; }},
            {"penalidade de contato x10", [](TStub &t) { t.penaltyFactor = 10; }},
            {"penalidade de contato /10", [](TStub &t) { t.penaltyFactor = 0.1; }},
            {"incremento 0,25 ey", [](TStub &t) { t.increment = 0.25; }},
            {"incremento 4 ey", [](TStub &t) { t.increment = 4; }},
            {"Simpson 5", [](TStub &t) { t.rule = cbfem::ThicknessRule::SimpsonHalves; }},
            {"Lobatto 9", [](TStub &t) { t.layers = 9; }},
            {"ponto medio 6", [](TStub &t) { t.rule = cbfem::ThicknessRule::Midpoint; t.layers = 6; }},
        };
        for (const auto &c : changes) {
            const std::string name = c.name;
            if (!web && name.rfind("altura", 0) == 0) {
                continue;
            }
            TStub t = base;
            c.change(t);
            const TStubResult r = runTStub(t);
            std::printf("[sens]   %s; %s: %.1f kN (%+.2f %%), modo %d, k0 %.1f kN/mm%s\n", web ? "com alma" : "elementar", c.name, r.resistance / 1e3,
                        100.0 * (r.resistance / reference.resistance - 1.0), r.mode, r.initialStiffness / 1e3, r.ok ? "" : " [NAO CHEGOU AO CRITERIO]");
            std::fflush(stdout);
        }
    }
}

/// Tabela 5.1.3 do livro (parametro: espessura da mesa): CM, CBFEM e modelo de pesquisa (RM). Comparacao, sem calibrar.
void bookTable()
{
    const struct {
        double tf, cm, cbfem, rm;
        int cbfemMode;
    } rows[] = {{10, 44, 55, 115, 1},     {12, 63, 74, 144, 1},     {15, 98, 108, 199.7, 1},  {20, 174, 174, 268.8, 1}, {25, 279, 250, 310.3, 1},
                {30, 305, 289, 328.7, 2}, {35, 335, 320, 347.3, 2}, {40, 371, 359, 370.7, 2}, {45, 407, 387, 400, 2},   {50, 407, 406, 407, 3}};
    for (const bool web : {false, true}) {
        for (const auto &row : rows) {
            TStub t = ruleMesh(elementary(row.tf));
            t.web = web;
            const TStubResult r = runTStub(t);
            std::printf("[livro]  tf%.0f; %s; FE %.1f kN modo %d; livro CM %.0f, CBFEM %.0f (modo %d), RM %.1f; FE/CBFEM %.3f; FE/CM %.3f; FE/RM %.3f%s\n",
                        row.tf, web ? "com alma e solda" : "elementar", r.resistance / 1e3, r.mode, row.cm, row.cbfem, row.cbfemMode, row.rm,
                        r.resistance / 1e3 / row.cbfem, r.resistance / 1e3 / row.cm, r.resistance / 1e3 / row.rm, r.ok ? "" : " [NAO CHEGOU AO CRITERIO]");
            std::fflush(stdout);
            check(r.ok, std::string("livro tf") + std::to_string(static_cast<int>(row.tf)) + (web ? " com alma" : " elementar") + ": chega ao criterio");
            below(r.resistance / 1e3 / row.rm, 1.20, std::string("livro tf") + std::to_string(static_cast<int>(row.tf))
                      + ": nao supera o modelo de pesquisa em mais de 20 %");
        }
    }
}

} // namespace

int main(int argc, char **argv)
{
    std::vector<std::pair<const char *, void (*)()>> groups = {
        {"solda", weldResistance},          {"solda-tangente", weldTangentAndOffsets}, {"solda-longa", weldRedistribution},
        {"malha", meshChecks},              {"tres-modos", tstubThreeModes},
    };
    if (argc > 1) {   // lentos: so quando pedidos
        groups.insert(groups.end(), {{"malha-tstub", tstubMeshStudy}, {"d5", tstubSolvers}, {"sensibilidade", sensitivity}, {"livro", bookTable}, {"medida", measureStudy}, {"espessura", thicknessStudy}, {"malha-fina", fineMeshStudy}, {"medida-fina", fineMeasureStudy}});
    }
    return runGroups(groups, argc, argv);
}
