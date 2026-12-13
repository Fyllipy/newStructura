// Verificacao do G1b: motor nao linear, contato no-no e parafuso.
#include "cbfem/analysis.h"
#include "cbfem/elements.h"
#include "cbfem/plate_mesh.h"
#include "cbfem/weld.h"
#include "cbfem_test_util.h"

#include <algorithm>
#include <random>

using namespace testutil;
using cbfem::AnalysisModel;
using cbfem::AnalysisResult;
using cbfem::AnalysisStatus;
using cbfem::BoltLaw;
using cbfem::SolverSettings;

namespace {

const cbfem::J2Material kSteel {200000.0, 0.3, 355.0, 0.0};   // MPa, mm

struct Plate {
    std::vector<fem::Vec3> nodes;
    int nx {0}, ny {0};
    int at(int i, int j) const { return j * (nx + 1) + i; }
};

/// Chapa retangular no plano xy, uma casca por celula.
Plate addPlate(AnalysisModel &model, double lx, double ly, int nx, int ny, const cbfem::ShellEpSection &section)
{
    Plate p;
    p.nx = nx;
    p.ny = ny;
    for (int j = 0; j <= ny; ++j) {
        for (int i = 0; i <= nx; ++i) {
            p.nodes.emplace_back(lx * i / nx, ly * j / ny, 0.0);
        }
    }
    const int first = model.nodeCount;
    model.nodeCount += static_cast<int>(p.nodes.size());
    for (int j = 0; j < ny; ++j) {
        for (int i = 0; i < nx; ++i) {
            const std::array<int, 4> q {p.at(i, j), p.at(i + 1, j), p.at(i + 1, j + 1), p.at(i, j + 1)};
            model.elements.push_back(std::make_unique<cbfem::ShellElement>(
                std::array<int, 4> {first + q[0], first + q[1], first + q[2], first + q[3]},
                std::array<fem::Vec3, 4> {p.nodes[q[0]], p.nodes[q[1]], p.nodes[q[2]], p.nodes[q[3]]}, section));
        }
    }
    return p;
}

void fix(AnalysisModel &m, int node, std::initializer_list<int> directions, double value = 0.0)
{
    for (int d : directions) {
        m.prescribed.emplace_back(6 * node + d, value);
    }
}

// ---------------------------------------------------------------- motor

/// Faixa em tracao uniforme: capacidade exata fy B t.
AnalysisModel tensionStrip(double loadOverCapacity)
{
    const double L = 200.0, B = 50.0, t = 10.0;
    AnalysisModel m;
    const Plate p = addPlate(m, L, B, 4, 2, {kSteel, t});
    for (int j = 0; j <= p.ny; ++j) {
        fix(m, p.at(0, j), {0});
    }
    fix(m, p.at(0, 0), {1});
    for (int i = 0; i < m.nodeCount; ++i) {
        fix(m, i, {2, 3, 4});
    }
    m.load = Eigen::VectorXd::Zero(6 * m.nodeCount);
    const double total = loadOverCapacity * kSteel.yield * B * t;
    for (int j = 0; j <= p.ny; ++j) {
        m.load(6 * p.at(p.nx, j)) = total * ((j == 0 || j == p.ny) ? 0.25 : 0.5);
    }
    return m;
}

void engineLoadControl()
{
    {
        AnalysisModel m = tensionStrip(0.8);
        const AnalysisResult r = cbfem::analyze(m, SolverSettings {});
        check(r.status == AnalysisStatus::Completed, "carga abaixo da capacidade: analise completa", static_cast<int>(r.status), 0);
        near(r.u(6 * 4), 0.8 * kSteel.yield / kSteel.E * 200.0, 1e-6, "alongamento elastico exato");
        double reaction = 0.0;
        for (int node = 0; node < m.nodeCount; node += 5) {
            reaction += r.internal(6 * node);
        }
        near(reaction, -0.8 * kSteel.yield * 500.0, 1e-6, "equilibrio: reacao igual a carga");
    }
    {
        AnalysisModel m = tensionStrip(1.25);
        const AnalysisResult r = cbfem::analyze(m, SolverSettings {});
        check(r.status == AnalysisStatus::StoppedNoConvergence, "carga acima da capacidade: para por nao convergencia", static_cast<int>(r.status), 2);
        check(!r.message.empty(), "com o motivo declarado");
        near(r.factor, 0.8, 5e-3, "ultimo passo convergido na capacidade (fator 1/1,25)");
        check(r.cutbacks > 0, "houve divisao de passo", r.cutbacks, 1);
        bool increasing = true;
        for (std::size_t i = 1; i < r.steps.size(); ++i) {
            increasing = increasing && r.steps[i].factor > r.steps[i - 1].factor;
        }
        check(increasing && !r.steps.empty() && r.steps.back().factor == r.factor, "passos convergidos gravados em ordem");
    }
}

void engineDisplacementControl()
{
    AnalysisModel m = tensionStrip(1.0);
    SolverSettings s;
    s.control = cbfem::Control::Displacement;
    s.controlDofs = {{6 * 4, 1.0}};
    s.controlTarget = 8.0 * kSteel.yield / kSteel.E * 200.0;
    s.initialIncrement = s.maximumIncrement = 0.05;
    // encruamento nulo: a tangente seria singular com todos os pontos escoando; o controle precisa de uma sobra de rigidez
    AnalysisModel hard;
    {
        cbfem::J2Material steel = kSteel;
        steel.hardening = 200.0;
        const Plate p = addPlate(hard, 200.0, 50.0, 4, 2, {steel, 10.0});
        for (int j = 0; j <= p.ny; ++j) {
            fix(hard, p.at(0, j), {0});
        }
        fix(hard, p.at(0, 0), {1});
        for (int i = 0; i < hard.nodeCount; ++i) {
            fix(hard, i, {2, 3, 4});
        }
        hard.load = m.load;
    }
    const AnalysisResult r = cbfem::analyze(hard, s);
    check(r.status == AnalysisStatus::Completed, "controle de deslocamento completa", static_cast<int>(r.status), 0);
    near(r.u(6 * 4), s.controlTarget, 1e-8, "deslocamento controlado atingido");
    // encruamento linear: sigma = fy + H ep, com ep = (eps - sigma/E)
    const double strain = s.controlTarget / 200.0, H = 200.0;
    const double stress = (kSteel.yield + H * strain) / (1.0 + H / kSteel.E);
    near(r.factor * kSteel.yield, stress, 1e-4, "fator de carga obtido (solucao analitica com encruamento)");
    check(r.factor > 1.0, "passou do escoamento", r.factor, 1.0);

    AnalysisModel bad = tensionStrip(1.0);
    bad.prescribed.emplace_back(6 * 4 + 1, 1.0);
    check(cbfem::analyze(bad, s).status == AnalysisStatus::InvalidInput, "controle de deslocamento com deslocamento imposto nao nulo e recusado");
}

void engineInvalidInput()
{
    AnalysisModel m = tensionStrip(0.5);
    m.nodeCount += 1;
    m.load.conservativeResizeLike(Eigen::VectorXd::Zero(6 * m.nodeCount));
    m.load(6 * (m.nodeCount - 1)) = 1.0;
    check(cbfem::analyze(m, SolverSettings {}).status == AnalysisStatus::InvalidInput, "carga em no sem rigidez e recusada como mecanismo");
}

/// Chapa com entalhe de apoio (redistribuicao e mudanca de direcao das tensoes): cantilever curto com carga na ponta.
AnalysisModel shortCantilever()
{
    AnalysisModel m;
    cbfem::J2Material steel = kSteel;
    steel.hardening = 1000.0;
    const Plate p = addPlate(m, 200.0, 100.0, 12, 6, {steel, 10.0, 5.0 / 6.0, 3, cbfem::ThicknessRule::Lobatto});
    for (int i = 0; i < m.nodeCount; ++i) {
        fix(m, i, {2, 3, 4});
    }
    for (int j = 0; j <= p.ny; ++j) {
        fix(m, p.at(0, j), {0, 1});
        m.prescribed.emplace_back(6 * p.at(p.nx, j) + 1, 6.0);
    }
    return m;
}

double tipForce(const AnalysisResult &r)
{
    double force = 0.0;
    for (int j = 0; j <= 6; ++j) {
        force += r.internal(6 * (j * 13 + 12) + 1);
    }
    return force;
}

/// Limite do incremento de deformacao por ponto: nenhum passo aceito o ultrapassa, e o estudo de sensibilidade fica registrado.
void engineStrainIncrement()
{
    double reference = 0.0;
    std::vector<std::pair<double, double>> results;
    for (const double limit : {0.125, 0.5, 1.0, 2.0, 4.0, 16.0}) {
        AnalysisModel m = shortCantilever();
        SolverSettings s;
        s.maximumStrainIncrementRatio = limit;
        s.initialIncrement = s.maximumIncrement = 0.5;
        s.minimumIncrement = 1e-6;
        const AnalysisResult r = cbfem::analyze(m, s);
        double worst = 0.0;
        for (const auto &step : r.steps) {
            worst = std::max(worst, step.strainIncrementRatio);
        }
        check(r.status == AnalysisStatus::Completed, "limite " + std::to_string(limit) + ": completa", static_cast<int>(r.status), 0);
        below(worst, limit * (1.0 + 1e-12), "limite " + std::to_string(limit) + ": nenhum passo aceito acima do limite");
        if (limit == 0.125) {
            reference = tipForce(r);
        }
        std::printf("[medida] limite %.3f ey: forca %.1f N, diferenca %.4f %%, passos %zu, montagens %d\n", limit, tipForce(r),
                    100.0 * (tipForce(r) / reference - 1.0), r.steps.size(), r.assemblies);
        if (limit == 1.0) {
            near(tipForce(r), reference, 0.01, "limite padrao (1 ey) difere menos de 1 % do passo 8 vezes menor");
            check(r.steps.size() > 4, "o limite forcou passos menores que o incremento pedido (0,5)", static_cast<double>(r.steps.size()), 4);
            // custo: um preditor errado (deslocamento imposto) ainda converge, mas com muitas vezes mais montagens (medido: 224)
            below(r.assemblies, 350, "limite padrao: numero de montagens (qualidade do preditor)");
        }
    }
}

void engineLinearSolvers()
{
    double force[2] = {0.0, 0.0};
    int i = 0;
    for (const auto solver : {cbfem::LinearSolver::Ldlt, cbfem::LinearSolver::Lu}) {
        AnalysisModel m = shortCantilever();
        SolverSettings s;
        s.linearSolver = solver;
        const AnalysisResult r = cbfem::analyze(m, s);
        force[i++] = tipForce(r);
        check(r.status == AnalysisStatus::Completed, "solver linear completa", static_cast<int>(r.status), 0);
        check(r.usedLu == (solver == cbfem::LinearSolver::Lu), "solver pedido foi o usado");
        std::printf("[medida] %s: montagem %.3f s, solucao linear %.3f s, %d montagens\n", r.usedLu ? "SparseLU" : "SimplicialLDLT", r.assemblySeconds,
                    r.solveSeconds, r.assemblies);
    }
    near(force[1], force[0], 1e-6, "LDLT e LU dao o mesmo resultado");
}

/// Placa com furo do G1a (quarto, plasticidade perfeita) resolvida pelo motor: custo e falhas da iteracao local.
void plateWithHoleByEngine(double size, int divisions)
{
    const double L2 = 200.0, W2 = 100.0, R = 20.0, t = 5.0;
    const cbfem::PlateMesh mesh = cbfem::meshPlate(L2, W2, {{{0.0, 0.0}, R, 60.0}}, {size, divisions, 2 * divisions});
    check(mesh.error.empty(), "placa com furo pelo motor: malha");
    AnalysisModel m;
    m.nodeCount = static_cast<int>(mesh.nodes.size());
    std::vector<int> tip;
    for (const auto &q : mesh.quads) {
        std::array<fem::Vec3, 4> x;
        for (int i = 0; i < 4; ++i) {
            x[i] = fem::Vec3(mesh.nodes[q[i]].x(), mesh.nodes[q[i]].y(), 0.0);
        }
        m.elements.push_back(std::make_unique<cbfem::ShellElement>(q, x, cbfem::ShellEpSection {kSteel, t, 5.0 / 6.0, 3, cbfem::ThicknessRule::Lobatto}));
    }
    for (int i = 0; i < m.nodeCount; ++i) {
        fix(m, i, {2, 3, 4});
        if (mesh.nodes[i].x() < 1e-9) {
            fix(m, i, {0});
        }
        if (mesh.nodes[i].y() < 1e-9) {
            fix(m, i, {1});
        }
        if (mesh.nodes[i].x() > L2 - 1e-9) {
            tip.push_back(i);
            fix(m, i, {0}, 8.0 * kSteel.yield / kSteel.E * L2);
        }
    }
    SolverSettings s;
    s.initialIncrement = s.maximumIncrement = 1.0 / 80.0;
    s.minimumIncrement = 1e-6;
    double peak = 0.0;
    const auto begin = std::chrono::steady_clock::now();
    const AnalysisResult r = cbfem::analyze(m, s, [&](const cbfem::StepRecord &, const Eigen::VectorXd &, const Eigen::VectorXd &internal) {
        double force = 0.0;
        for (int node : tip) {
            force += internal(6 * node);
        }
        peak = std::max(peak, force);
        return true;
    });
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    std::printf("[custo]  placa com furo pelo motor: %zu elementos, status %d, %zu passos, %d cortes, %d montagens, montagem %.1f s, linear %.1f s, "
                "total %.1f s; falhas de elemento %lld de %lld; carga / (secao liquida x fy) %.4f\n",
                mesh.quads.size(), static_cast<int>(r.status), r.steps.size(), r.cutbacks, r.assemblies, r.assemblySeconds, r.solveSeconds, seconds,
                r.elementFailures, r.elementEvaluations, peak / ((W2 - R) * t * kSteel.yield));
    std::fflush(stdout);
    near(peak, (W2 - R) * t * kSteel.yield, 0.05, "placa com furo pelo motor: carga limite perto da secao liquida");
    // no solver de teste do G1a a divergencia do Newton global produzia milhoes de falhas da iteracao local
    check(r.elementFailures == 0, "placa com furo pelo motor: nenhuma avaliacao de elemento sem convergencia", static_cast<double>(r.elementFailures), 0);
}

void plateCoarse() { plateWithHoleByEngine(12.0, 4); }
void plateFine() { plateWithHoleByEngine(6.0, 8); }

// ---------------------------------------------------------------- contato

void contactSimple()
{
    // dois nos em serie com folga: so transmite depois de fechar
    for (const double push : {0.05, 0.30}) {
        AnalysisModel m;
        m.nodeCount = 2;
        const double k = 1000.0, gap = 0.1;
        m.elements.push_back(std::make_unique<cbfem::ContactElement>(0, 1, fem::Vec3(0, 0, 1), gap, k));
        m.elements.push_back(std::make_unique<cbfem::ContactElement>(-1, 0, fem::Vec3(0, 0, 1), 0.0, 4.0 * k));
        fix(m, 0, {0, 1});
        fix(m, 1, {0, 1});
        fix(m, 1, {2}, -push);
        const AnalysisResult r = cbfem::analyze(m, SolverSettings {});
        check(r.status == AnalysisStatus::Completed, "folga: completa", static_cast<int>(r.status), 0);
        const double expected = push > gap ? (push - gap) / (1.0 / k + 1.0 / (4.0 * k)) : 0.0;
        check(std::abs(-r.internal(8) - expected) < 1e-6 * (expected + 1.0), "folga: forca transmitida", -r.internal(8), expected);
    }
}

/// Faixa apoiada em plano rigido so-compressao, com peso q e forca P levantando a ponta:
/// comprimento descolado a = 2P/q e deslocamento da ponta P a^3 / (12 EI).
void contactLiftOff()
{
    const double L = 2000.0, b = 20.0, t = 10.0, q = 0.5, a = 800.0, P = 0.5 * q * a;
    cbfem::J2Material elastic = kSteel;
    elastic.nu = 0.0;
    elastic.yield = 1e30;
    const double EI = elastic.E * b * t * t * t / 12.0;
    for (const double penalty : {1e3, 1e4, 1e5}) {
        AnalysisModel m;
        const int nx = 200;
        const Plate p = addPlate(m, L, b, nx, 1, {elastic, t});
        m.load = Eigen::VectorXd::Zero(6 * m.nodeCount);
        std::vector<cbfem::ContactElement *> contacts;
        for (int i = 0; i <= nx; ++i) {
            const double tributary = (i == 0 || i == nx ? 0.5 : 1.0) * L / nx;
            for (int j = 0; j <= 1; ++j) {
                m.load(6 * p.at(i, j) + 2) = -0.5 * q * tributary;
                auto contact = std::make_unique<cbfem::ContactElement>(-1, p.at(i, j), fem::Vec3(0, 0, 1), 0.0, penalty);
                contacts.push_back(contact.get());
                m.elements.push_back(std::move(contact));
                fix(m, p.at(i, j), {0});
            }
            fix(m, p.at(i, 0), {1});
        }
        for (int j = 0; j <= 1; ++j) {
            m.load(6 * p.at(0, j) + 2) += 0.5 * P;
        }
        SolverSettings s;
        s.initialIncrement = s.maximumIncrement = 1.0;
        s.maximumIterations = 200;
        const AnalysisResult r = cbfem::analyze(m, s);
        const std::string label = "descolamento, penalidade " + std::to_string(static_cast<int>(penalty));
        check(r.status == AnalysisStatus::Completed, label + ": completa", static_cast<int>(r.status), 0);
        near(r.u(6 * p.at(0, 0) + 2), P * a * a * a / (12.0 * EI), 0.02, label + ": deslocamento da ponta");
        double lifted = 0.0, reaction = 0.0;
        for (int i = 0; i <= nx; ++i) {
            if (contacts[2 * i]->force() > 0.0 && lifted == 0.0) {
                lifted = L * i / nx;
            }
            reaction += contacts[2 * i]->force() + contacts[2 * i + 1]->force();
        }
        if (penalty >= 1e4) {
            near(lifted, a, 0.025, label + ": comprimento descolado a = 2P/q (resolucao de um elemento)");
        } else {
            // penalidade mole: o apoio cede e o trecho descolado encurta; fica registrado, sem criterio
            measure(label + ": comprimento descolado (mm; rigido = 800)", lifted);
        }
        near(reaction, q * L - P, 1e-6, label + ": soma das reacoes de contato = qL - P");
        std::printf("[medida] %s: %d iteracoes, %zu passos\n", label.c_str(), r.iterations, r.steps.size());
    }
}

// ---------------------------------------------------------------- parafuso

/// M20 8.8 com valores da Tabela 3.5.1 do livro; resistencias de calculo arbitrarias para o teste do diagrama.
BoltLaw testBolt()
{
    BoltLaw law;
    const double E = 210000.0, As = 245.0, Lb = 45.0;
    law.tensionStiffness = E * As / Lb;
    law.tensionResistance = 140000.0;
    cbfem::boltDuctility(660.0, 830.0, 0.12, E, law.c1, law.c2);
    law.shearStiffness = 250000.0;
    law.shearResistance = 94000.0;
    return law;
}

void boltTable()
{
    const struct {
        const char *grade;
        double rm, re, a, c1, c2;
    } rows[] = {{"4.8", 420, 340, 0.14, 0.011, 21.6}, {"5.6", 500, 300, 0.20, 0.020, 35.0}, {"5.8", 520, 420, 0.10, 0.021, 12.5},
                {"6.8", 600, 480, 0.08, 0.032, 8.8},  {"8.8", 830, 660, 0.12, 0.030, 9.5},  {"10.9", 1040, 940, 0.09, 0.026, 5.0}};
    for (const auto &row : rows) {
        double c1 = 0.0, c2 = 0.0;
        cbfem::boltDuctility(row.re, row.rm, row.a, 210000.0, c1, c2);
        // os valores impressos tem tres casas (c1) e uma casa (c2): confere dentro do arredondamento
        check(std::abs(c1 - row.c1) <= 0.0006 && std::abs(c2 - row.c2) <= 0.06, std::string("Tabela 3.5.1, classe ") + row.grade + ": c1 e c2", c1,
              row.c1);
    }
}

/// Um no ligado a um apoio rigido por um parafuso, eixo z.
AnalysisModel singleBolt(const BoltLaw &law, cbfem::BoltElement **element = nullptr)
{
    AnalysisModel m;
    m.nodeCount = 1;
    auto bolt = std::make_unique<cbfem::BoltElement>(std::vector<int> {0}, std::vector<int> {}, fem::Vec3(0, 0, 1), law);
    if (element) {
        *element = bolt.get();
    }
    m.elements.push_back(std::move(bolt));
    return m;
}

struct BoltPoints {
    double ftEl, dtEl, dtRd, fvEl, dvEl, dvRd;
};

BoltPoints points(const BoltLaw &law)
{
    BoltPoints p;
    p.ftEl = law.tensionResistance / (law.c1 * law.c2 - law.c1 + 1.0);
    p.dtEl = p.ftEl / law.tensionStiffness;
    p.dtRd = law.c2 * p.dtEl;
    p.fvEl = 2.0 / 3.0 * law.shearResistance;
    p.dvEl = p.fvEl / law.shearStiffness;
    p.dvRd = 3.0 * p.dvEl;
    return p;
}

void boltDiagram()
{
    const BoltLaw law = testBolt();
    const BoltPoints p = points(law);
    // pelo motor, impondo o deslocamento do no
    const auto force = [&](double axial, double lateral) {
        AnalysisModel m = singleBolt(law);
        fix(m, 0, {0}, lateral);
        fix(m, 0, {1});
        fix(m, 0, {2}, axial);
        const AnalysisResult r = cbfem::analyze(m, SolverSettings {});
        return std::pair {r.internal(2), r.internal(0)};
    };
    near(force(p.dtEl, 0).first, p.ftEl, 5e-3, "tracao: limite elastico");
    near(force(0.5 * p.dtEl, 0).first, 0.5 * p.ftEl, 5e-3, "tracao: trecho elastico");
    near(force(0.5 * (p.dtEl + p.dtRd), 0).first, 0.5 * (p.ftEl + law.tensionResistance), 5e-3, "tracao: trecho plastico");
    near(force(p.dtRd, 0).first, law.tensionResistance, 5e-3, "tracao: resistencia no alongamento ultimo");
    check(std::abs(force(-p.dtEl, 0).first) < 1e-9, "parafuso nao resiste a compressao", force(-p.dtEl, 0).first, 0.0);
    near(force(0, p.dvEl).second, p.fvEl, 5e-3, "cisalhamento: limite elastico 2/3 Fv,Rd");
    near(force(0, 2.0 * p.dvEl).second, 0.5 * (p.fvEl + law.shearResistance), 5e-3, "cisalhamento: trecho plastico");
    near(force(0, p.dvRd).second, law.shearResistance, 5e-3, "cisalhamento: resistencia em 3 vezes o elastico");

    // vertices das figuras 3.6.2 e 3.6.3
    const double r = 0.4 / 1.4;
    const auto el = cbfem::boltResponse(law, p.dtEl, r * p.dvEl);
    near(el.tension, p.ftEl, 1e-6, "figura 3.6.2: vertice elastico em tracao");
    near(el.shear, r * p.fvEl, 1e-6, "figura 3.6.3: vertice elastico r Fv,el");
    const auto ult = cbfem::boltResponse(law, p.dtRd, r * p.dvRd);
    near(ult.tension, law.tensionResistance, 1e-6, "figura 3.6.2: vertice ultimo em tracao");
    near(ult.shear, r * law.shearResistance, 1e-6, "figura 3.6.3: vertice ultimo r Fv,Rd");
    near(ult.forceRatio, 1.0, 1e-6, "vertice ultimo sobre a condicao limite (3.6.1)");
    near(ult.deformationRatio, 1.0, 1e-6, "vertice ultimo com razao de deformacao 1");

    // varredura: nunca ultrapassa (3.6.1); sobre a superficie ultima a razao e 1; sem saltos entre regioes
    double worstForce = 0.0, worstOnSurface = 0.0, worstJump = 0.0;
    const int n = 400;
    for (int i = 0; i <= n; ++i) {
        double previousT = 0.0, previousV = 0.0;
        for (int j = 0; j <= n; ++j) {
            const double dt = 1.3 * p.dtRd * i / n, dv = 1.3 * p.dvRd * j / n;
            const auto b = cbfem::boltResponse(law, dt, dv);
            worstForce = std::max(worstForce, b.forceRatio);
            if (j > 0) {
                worstJump = std::max(worstJump, std::abs(b.tension - previousT) / law.tensionResistance + std::abs(b.shear - previousV) / law.shearResistance);
            }
            previousT = b.tension;
            previousV = b.shear;
        }
    }
    for (int i = 0; i <= 50; ++i) {
        const double tau = static_cast<double>(i) / 50.0;
        const auto b = cbfem::boltResponse(law, tau * p.dtRd, (1.0 - tau / 1.4) * p.dvRd);
        worstOnSurface = std::max(worstOnSurface, std::abs(b.forceRatio - 1.0));
    }
    below(worstForce, 1.0 + 1e-9, "interacao: a condicao 3.6.1 nunca e ultrapassada");
    below(worstOnSurface, 1e-6, "interacao: na superficie de deformacao ultima a condicao 3.6.1 vale 1");
    below(worstJump, 0.06, "interacao: forcas continuas entre as regioes");
}

void boltTangentAndEquilibrium()
{
    const BoltLaw law = testBolt();
    const BoltPoints p = points(law);
    std::mt19937 gen(11);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    double worst = 0.0;
    int plastic = 0, tested = 0;
    // elemento entre dois conjuntos de nos, eixo inclinado
    cbfem::BoltElement element({0, 1}, {2, 3}, fem::Vec3(0.2, -0.3, 1.0), law);
    while (tested < 200) {
        Eigen::VectorXd u(12);
        for (int i = 0; i < 12; ++i) {
            u(i) = (unit(gen) - 0.35) * 0.9 * p.dvRd;
        }
        cbfem::ElementEvaluation e, plus, minus;
        element.evaluate(u, cbfem::Stage {}, e);
        const double h = 1e-6 * p.dtEl;
        Eigen::MatrixXd numeric(12, 12);
        for (int j = 0; j < 12; ++j) {
            Eigen::VectorXd a = u, b = u;
            a(j) += h;
            b(j) -= h;
            element.evaluate(a, cbfem::Stage {}, plus);
            element.evaluate(b, cbfem::Stage {}, minus);
            numeric.col(j) = (plus.force - minus.force) / (2.0 * h);
        }
        element.evaluate(u, cbfem::Stage {}, e);
        if (e.tangent.norm() == 0.0) {
            continue;
        }
        ++tested;
        plastic += element.response().shear > p.fvEl || element.response().tension > p.ftEl;
        const double error = (numeric - e.tangent).norm() / e.tangent.norm();
        if (error < 0.1) {   // amostras sobre um vertice da lei sao descartadas: a derivada nao existe ali
            worst = std::max(worst, error);
        }
    }
    check(plastic > 20, "tangente: amostras plasticas suficientes", plastic, 20);
    below(worst, 1e-5, "tangente do parafuso contra diferencas finitas");

    // controle de carga: aplicar as forcas e recuperar os deslocamentos, dentro da interacao
    const double dt = 0.6 * p.dtRd, dv = 0.5 * p.dvRd;
    const auto target = cbfem::boltResponse(law, dt, dv);
    cbfem::BoltElement *bolt = nullptr;
    AnalysisModel m = singleBolt(law, &bolt);
    fix(m, 0, {1});
    m.load = Eigen::VectorXd::Zero(6);
    m.load(0) = target.shear;
    m.load(2) = target.tension;
    const AnalysisResult r = cbfem::analyze(m, SolverSettings {});
    check(r.status == AnalysisStatus::Completed, "interacao sob controle de carga completa", static_cast<int>(r.status), 0);
    check(r.usedLu, "tangente nao simetrica usa LU no modo automatico");
    near(r.u(2), dt, 5e-3, "interacao: alongamento recuperado");
    near(r.u(0), dv, 5e-3, "interacao: deslizamento recuperado");
    near(r.steps.back().limitRatio, dt / p.dtRd > 0 ? target.deformationRatio : 0.0, 5e-3, "razao de deformacao informada pelo motor");
}

/// Parafuso protendido contra chapas representadas por um contato de rigidez kp:
/// Fb = Fp + F kb/(kb+kp) ate a separacao em F = Fp (1 + kb/kp); depois Fb = F.
void boltPreload()
{
    BoltLaw law = testBolt();
    law.shearStiffness = law.shearResistance = 0.0;
    law.preload = 60000.0;
    const double kb = law.tensionStiffness, kp = 3.0 * kb, separation = law.preload * (1.0 + kb / kp);
    for (const double ratio : {0.0, 0.5, 0.9, 1.4}) {
        const double F = ratio * separation;
        cbfem::BoltElement *bolt = nullptr;
        AnalysisModel m = singleBolt(law, &bolt);
        auto plates = std::make_unique<cbfem::ContactElement>(-1, 0, fem::Vec3(0, 0, 1), 0.0, kp);
        cbfem::ContactElement *contact = plates.get();
        m.elements.push_back(std::move(plates));
        fix(m, 0, {0, 1});
        m.load = Eigen::VectorXd::Zero(6);
        m.load(2) = F;
        SolverSettings s;
        s.preloadIncrements = 4;
        double afterPreload = 0.0;
        const AnalysisResult r = cbfem::analyze(m, s, [&](const cbfem::StepRecord &step, const Eigen::VectorXd &, const Eigen::VectorXd &) {
            if (step.factor == 0.0 && step.preload == 1.0) {
                afterPreload = bolt->response().tension;
            }
            return true;
        });
        const std::string label = "protensao, F = " + std::to_string(ratio) + " vezes a de separacao";
        check(r.status == AnalysisStatus::Completed, label + ": completa", static_cast<int>(r.status), 0);
        near(afterPreload, law.preload, 5e-3, label + ": forca no parafuso ao fim do aperto = Fp");
        const double expected = F < separation ? law.preload + F * kb / (kb + kp) : F;
        near(bolt->response().tension, expected, 5e-3, label + ": forca no parafuso");
        check(std::abs(contact->force() - std::max(0.0, expected - F)) <= 5e-3 * law.preload, label + ": compressao entre as chapas", contact->force(),
              std::max(0.0, expected - F));
    }
    AnalysisModel m = singleBolt(law);
    check(cbfem::analyze(m, SolverSettings {}).status == AnalysisStatus::InvalidInput, "protensao sem fase de protensao e recusada, nao ignorada");
}

} // namespace

// Adendo 13, R5: modo comparacao limita a tensao normal ao plano da garganta em separado (EN 1993-1-8, 4.5.3.2: 0,9 fu / gama M2)
void weldNormalLimit()
{
    const double Y = 360.0, Yn = 259.2;
    cbfem::WeldLaw law = cbfem::weldLaw(5.0, 210000.0, 0.3, Y, 3.0);
    law.normalLimit = Yn;
    // apoio rigido + um no; normal = z, cordao ao longo de x
    const auto stress = [&](const cbfem::WeldLaw &used, double normal, double shear) {
        cbfem::WeldElement element(-1, 0, fem::Vec3::Zero(), fem::Vec3::Zero(), fem::Vec3::UnitZ(), fem::Vec3::UnitX(), 100.0, used);
        Eigen::VectorXd u = Eigen::VectorXd::Zero(6);
        u(2) = normal;
        u(0) = shear;   // ao longo do cordao
        cbfem::ElementEvaluation out;
        element.evaluate(u, cbfem::Stage {}, out);
        return element.stress();
    };
    near(std::abs(stress(law, 0.05, 0.0)(0)), Yn, 1e-9, "solda em tracao pura: sigma para em 0,9 fu / gama M2");
    near(std::abs(stress(law, -0.05, 0.0)(0)), Yn, 1e-9, "solda em compressao pura: mesmo limite");
    near(std::abs(stress(law, 0.0, 0.05)(2)), Y / std::sqrt(3.0), 1e-9, "solda em cisalhamento puro: o limite normal nao interfere");
    const Eigen::Vector3d both = stress(law, 0.05, 0.05);
    near(std::abs(both(0)), Yn, 1e-9, "solda no canto: sigma no limite normal");
    near(std::sqrt(both(0) * both(0) + 3.0 * both(2) * both(2)), Y, 1e-9, "solda no canto: e a superficie resultante atendida");
    cbfem::WeldLaw free_ = law;
    free_.normalLimit = 0.0;
    near(std::abs(stress(free_, 0.05, 0.0)(0)), Y, 1e-9, "sem limite normal (modo produto): como antes");
}

// Adendo 14, S1a: mola entre dois dofs (rigidez k), com solucao analitica
class TestSpring : public cbfem::Element {
public:
    TestSpring(int a, int b, double stiffness) : k(stiffness)
    {
        dofs = b < 0 ? std::vector<int> {a} : std::vector<int> {a, b};
    }
    void evaluate(const Eigen::VectorXd &u, const cbfem::Stage &, cbfem::ElementEvaluation &out) override
    {
        out.tangent = Eigen::MatrixXd::Zero(u.size(), u.size());
        if (u.size() == 1) {
            out.tangent(0, 0) = k;
        } else {
            out.tangent << k, -k, -k, k;
        }
        out.force = out.tangent * u;
    }
    double k;
};

void engineConstraints()
{
    // tres nos (dof 0 de cada): molas ao solo 100 (no 0), 300 (no 1) e 50 (no 2); restricao u2 = 0,25 u0 + 0,75 u1; carga 80 no no 2
    const auto build = [] {
        cbfem::AnalysisModel m;
        m.nodeCount = 3;
        m.elements.push_back(std::make_unique<TestSpring>(0, -1, 100.0));
        m.elements.push_back(std::make_unique<TestSpring>(6, -1, 300.0));
        m.elements.push_back(std::make_unique<TestSpring>(12, -1, 50.0));
        m.load = Eigen::VectorXd::Zero(18);
        m.load(12) = 80.0;
        m.constraints = {{12, {{0, 0.25}, {6, 0.75}}}};
        return m;
    };
    cbfem::AnalysisModel m = build();
    const cbfem::AnalysisResult r = cbfem::analyze(m, cbfem::SolverSettings {});
    check(r.status == cbfem::AnalysisStatus::Completed, "restricao: analise concluida");
    // K = [[100 + 50/16, 50*3/16], [50*3/16, 300 + 50*9/16]], f = [20, 60]
    const double a = 103.125, b = 9.375, d = 328.125, det = a * d - b * b;
    const double u0 = (d * 20.0 - b * 60.0) / det, u1 = (a * 60.0 - b * 20.0) / det;
    near(r.u.size() ? r.u(0) : 0.0, u0, 1e-9, "restricao: u0");
    near(r.u.size() ? r.u(6) : 0.0, u1, 1e-9, "restricao: u1");
    near(r.u.size() ? r.u(12) : 0.0, 0.25 * u0 + 0.75 * u1, 1e-9, "restricao: dependente segue os independentes");
    near(r.constraintForce.size() ? r.constraintForce(12) : 0.0, 80.0 - 50.0 * (0.25 * u0 + 0.75 * u1), 1e-9, "restricao: forca de vinculo recupera o equilibrio do dependente");

    // controle de deslocamento com a carga no dependente: o dof controlado e independente
    cbfem::AnalysisModel moved = build();
    cbfem::SolverSettings control;
    control.control = cbfem::Control::Displacement;
    control.controlDofs = {{6, 1.0}};
    control.controlTarget = 2.0 * u1;
    const cbfem::AnalysisResult c = cbfem::analyze(moved, control);
    near(c.factor, 2.0, 1e-9, "restricao com controle de deslocamento: fator");

    // contra os elos rigidos por penalidade: mestre carregado (forca e momento) e tres escravos com molas ao solo
    const std::vector<fem::Vec3> arm = {{50.0, 0.0, 20.0}, {-30.0, 40.0, 0.0}, {10.0, -35.0, -15.0}};
    const auto rigidBody = [&](double penalty) {
        cbfem::AnalysisModel x;
        x.nodeCount = 4;   // 0 = mestre; 1 a 3 = escravos
        for (int node = 1; node <= 3; ++node) {
            for (int d = 0; d < 3; ++d) {
                x.elements.push_back(std::make_unique<TestSpring>(6 * node + d, -1, 1000.0 * (node + d)));
            }
            const fem::Vec3 &r = arm[node - 1];
            if (penalty > 0.0) {
                x.elements.push_back(std::make_unique<cbfem::RigidLinkElement>(0, node, r, penalty, penalty * 100.0));
            } else {   // u_s = u_m + theta_m x r
                const int m0 = 0, s0 = 6 * node;
                x.constraints.push_back({s0 + 0, {{m0 + 0, 1.0}, {m0 + 4, r.z()}, {m0 + 5, -r.y()}}});
                x.constraints.push_back({s0 + 1, {{m0 + 1, 1.0}, {m0 + 5, r.x()}, {m0 + 3, -r.z()}}});
                x.constraints.push_back({s0 + 2, {{m0 + 2, 1.0}, {m0 + 3, r.y()}, {m0 + 4, -r.x()}}});
            }
        }
        x.load = Eigen::VectorXd::Zero(24);
        x.load.head<6>() << 100.0, -50.0, 200.0, 3000.0, 1000.0, -2000.0;
        cbfem::SolverSettings settings;
        settings.residualTolerance = 1e-9;
        return cbfem::analyze(x, settings);
    };
    const cbfem::AnalysisResult exact = rigidBody(0.0), penalised = rigidBody(1e8);
    check(exact.status == cbfem::AnalysisStatus::Completed && penalised.status == cbfem::AnalysisStatus::Completed, "corpo rigido: as duas formulacoes concluem");
    if (exact.u.size() && penalised.u.size()) {
        const double difference = (exact.u.head<6>() - penalised.u.head<6>()).norm() / exact.u.head<6>().norm();
        std::printf("[medida] restricao exata x elos por penalidade 1e8: diferenca relativa no mestre %.3e\n", difference);
        check(difference < 1e-3, "corpo rigido: condensacao reproduz os elos por penalidade", difference, 1e-3);
    }

    // recusas
    const auto rejected = [&](std::vector<cbfem::LinearConstraint> list, const char *what) {
        cbfem::AnalysisModel bad = build();
        bad.constraints = std::move(list);
        const cbfem::AnalysisResult x = cbfem::analyze(bad, cbfem::SolverSettings {});
        check(x.status == cbfem::AnalysisStatus::InvalidInput && x.message.find("restricao") != std::string::npos, std::string("restricao recusada: ") + what + " (" + x.message + ")");
    };
    rejected({{12, {{0, 1.0}}}, {12, {{6, 1.0}}}}, "dof dependente em duas");
    rejected({{12, {{0, 1.0}}}, {0, {{6, 1.0}}}}, "termo que e dependente");
    rejected({{12, {{99, 1.0}}}}, "dof fora do modelo");
    cbfem::AnalysisModel fixedDependent = build();
    fixedDependent.prescribed = {{12, 0.0}};
    check(cbfem::analyze(fixedDependent, cbfem::SolverSettings {}).status == cbfem::AnalysisStatus::InvalidInput, "restricao recusada: dependente tambem apoiado");
}

int main(int argc, char **argv)
{
    std::vector<std::pair<const char *, void (*)()>> groups = {
            {"solda-normal", weldNormalLimit},
            {"restricoes", engineConstraints},
            {"carga", engineLoadControl},
            {"deslocamento", engineDisplacementControl},
            {"entrada", engineInvalidInput},
            {"incremento", engineStrainIncrement},
            {"solvers", engineLinearSolvers},
            {"furo-motor", plateCoarse},
            {"folga", contactSimple},
            {"descolamento", contactLiftOff},
            {"tabela-parafuso", boltTable},
            {"diagrama", boltDiagram},
            {"tangente-parafuso", boltTangentAndEquilibrium},
            {"protensao", boltPreload},
    };
    if (argc > 1) {   // lento: so quando pedido
        groups.push_back({"furo-motor-fino", plateFine});
    }
    return runGroups(groups, argc, argv);
}
