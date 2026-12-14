// Verificacao da casca elastoplastica (G1a): material, tangentes, equivalencia elastica com o fem_core, patch tests e benchmarks.
// "[ok]/[FALHA]" sao criterios de aprovacao; "[medida]" e numero registrado para o relatorio, sem criterio.
// Uso: cbfem_tests            roda a verificacao (sem o grupo lento)
//      cbfem_tests furo-fino  grupo lento: rodar em todo relatorio de portao
//      cbfem_tests --custo    estudo de tempo por elemento
#include "cbfem/analysis.h"
#include "cbfem/buckling.h"
#include "cbfem/coupling.h"
#include "cbfem/elements.h"
#include "cbfem/plane_stress_j2.h"
#include "cbfem/shell_ep.h"

#include <Eigen/Sparse>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

using cbfem::J2Material;
using cbfem::J2State;

namespace {

int failures = 0;

void check(bool ok, const std::string &what, double value = 0.0, double expected = 0.0)
{
    std::printf("%s  %s  (obtido %.8g, esperado %.8g)\n", ok ? "[ok]   " : "[FALHA]", what.c_str(), value, expected);
    if (!ok) {
        ++failures;
    }
}

void near(double value, double expected, double relTol, const std::string &what)
{
    const double err = std::abs(value - expected) / std::max(std::abs(expected), 1e-30);
    check(err <= relTol, what + " [erro " + std::to_string(100.0 * err) + " %]", value, expected);
}

void below(double value, double limit, const std::string &what)
{
    check(value <= limit, what, value, limit);
}

void measure(const std::string &what, double value)
{
    std::printf("[medida] %s = %.8g\n", what.c_str(), value);
}

const J2Material kSteel {200000.0, 0.3, 355.0, 0.0};   // MPa, mm

// ---------------------------------------------------------------- material

void lobattoIntegratesPolynomials()
{
    for (int n : {3, 5, 7, 9}) {
        std::vector<double> x, w;
        const bool ok = cbfem::lobattoRule(n, x, w);
        double worst = ok ? 0.0 : 1.0;
        for (int degree = 0; ok && degree <= 2 * n - 3; ++degree) {
            double sum = 0.0;
            for (int i = 0; i < n; ++i) {
                sum += w[i] * std::pow(x[i], degree);
            }
            worst = std::max(worst, std::abs(sum - (degree % 2 ? 0.0 : 2.0 / (degree + 1))));
        }
        below(worst, 1e-12, "Lobatto " + std::to_string(n) + " pontos exata ate o grau 2n-3");
    }
    std::vector<double> x, w;
    check(!cbfem::lobattoRule(4, x, w), "numero de camadas fora da lista e recusado");
}

/// Referencia independente: integracao explicita (Runge-Kutta de 2a ordem) das equacoes continuas, com correcao de deriva.
Eigen::Vector3d explicitReference(const J2Material &m, Eigen::Vector3d stress, double ep, const Eigen::Vector3d &dStrain, int steps)
{
    const Eigen::Matrix3d c = cbfem::planeStressElasticity(m);
    const Eigen::Vector3d h = dStrain / steps;
    auto rate = [&](const Eigen::Vector3d &s, double e, double &dep) {
        const double q = cbfem::vonMisesPlaneStress(s);
        const double sy = m.yield + m.hardening * e;
        Eigen::Vector3d normal((2.0 * s(0) - s(1)) / (2.0 * q), (2.0 * s(1) - s(0)) / (2.0 * q), 3.0 * s(2) / q);
        const Eigen::Vector3d cn = c * normal;
        const double loading = cn.dot(h);
        dep = 0.0;
        if (q < sy * (1.0 - 1e-9) || loading <= 0.0) {
            return Eigen::Vector3d(c * h);
        }
        dep = loading / (normal.dot(cn) + m.hardening);
        return Eigen::Vector3d(c * h - cn * dep);
    };
    for (int i = 0; i < steps; ++i) {
        double d1 = 0.0, d2 = 0.0;
        const Eigen::Vector3d k1 = rate(stress, ep, d1);
        const Eigen::Vector3d k2 = rate(stress + 0.5 * k1, ep + 0.5 * d1, d2);
        stress += k2;
        ep += d2;
        const double q = cbfem::vonMisesPlaneStress(stress), sy = m.yield + m.hardening * ep;
        if (q > sy) {
            stress *= sy / q;
        }
    }
    return stress;
}

Eigen::Vector3d subincremented(const J2Material &m, const J2State &start, const Eigen::Vector3d &from, const Eigen::Vector3d &to, int steps)
{
    J2State state = start;
    Eigen::Vector3d stress = Eigen::Vector3d::Zero();
    for (int i = 1; i <= steps; ++i) {
        const auto r = cbfem::integrateJ2(m, state, from + (to - from) * (static_cast<double>(i) / steps));
        state = r.state;
        stress = r.stress;
    }
    return stress;
}

void returnMappingAgainstSubincrements()
{
    std::mt19937 gen(7);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    const double ey = kSteel.yield / kSteel.E;
    double worstConverged = 0.0, worstSingle[3] = {0.0, 0.0, 0.0}, worstYield = 0.0;
    int failedConvergence = 0;
    for (double hardening : {0.0, 2000.0}) {
        J2Material m = kSteel;
        m.hardening = hardening;
        for (int sample = 0; sample < 60; ++sample) {
            // ponto de partida plastico e incremento com mudanca de direcao
            const Eigen::Vector3d e0 = 2.0 * ey * Eigen::Vector3d(unit(gen), unit(gen), unit(gen));
            const auto first = cbfem::integrateJ2(m, J2State {}, e0);
            const Eigen::Vector3d direction(unit(gen), unit(gen), unit(gen));
            const Eigen::Vector3d e1 = e0 + 3.0 * ey * direction;
            const Eigen::Vector3d reference = explicitReference(m, first.stress, first.state.equivalentPlasticStrain, e1 - e0, 20000);
            worstConverged = std::max(worstConverged, (subincremented(m, first.state, e0, e1, 4000) - reference).norm() / m.yield);
            const double scales[3] = {1.0, 1.0 / 3.0, 1.0 / 30.0};
            for (int k = 0; k < 3; ++k) {
                const Eigen::Vector3d target = e0 + scales[k] * 3.0 * ey * direction;
                const Eigen::Vector3d exact = explicitReference(m, first.stress, first.state.equivalentPlasticStrain, target - e0, 4000);
                const auto one = cbfem::integrateJ2(m, first.state, target);
                failedConvergence += one.converged ? 0 : 1;
                worstSingle[k] = std::max(worstSingle[k], (one.stress - exact).norm() / m.yield);
                if (one.plastic) {
                    const double sy = m.yield + m.hardening * one.state.equivalentPlasticStrain;
                    worstYield = std::max(worstYield, std::abs(cbfem::vonMisesPlaneStress(one.stress) - sy) / sy);
                }
            }
        }
    }
    check(failedConvergence == 0, "retorno converge em todas as amostras", failedConvergence, 0);
    below(worstYield, 1e-8, "tensao retornada fica sobre a superficie de escoamento");
    below(worstConverged, 2e-3, "retorno subincrementado x referencia explicita independente (erro / fy)");
    measure("erro / fy em UM passo, incremento de 3 deformacoes de escoamento (pior)", worstSingle[0]);
    measure("erro / fy em UM passo, incremento de 1 deformacao de escoamento (pior)", worstSingle[1]);
    measure("erro / fy em UM passo, incremento de 0,1 deformacao de escoamento (pior)", worstSingle[2]);
    check(worstSingle[2] < worstSingle[1] && worstSingle[1] < worstSingle[0], "erro de um passo cai com o tamanho do incremento", worstSingle[2], worstSingle[0]);

    // carregamento proporcional: cisalhamento puro tem solucao exata em um passo
    const auto shear = cbfem::integrateJ2(kSteel, J2State {}, Eigen::Vector3d(0.0, 0.0, 0.02));
    near(shear.stress(2), kSteel.yield / std::sqrt(3.0), 1e-9, "cisalhamento puro: tau = fy / raiz(3)");
}

void materialTangentAgainstFiniteDifferences()
{
    std::mt19937 gen(11);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    const double ey = kSteel.yield / kSteel.E;
    double worst = 0.0;
    int plastic = 0;
    for (double hardening : {0.0, 2000.0}) {
        J2Material m = kSteel;
        m.hardening = hardening;
        for (int sample = 0; sample < 100; ++sample) {
            const auto start = cbfem::integrateJ2(m, J2State {}, 1.5 * ey * Eigen::Vector3d(unit(gen), unit(gen), unit(gen)));
            const Eigen::Vector3d strain = 3.0 * ey * Eigen::Vector3d(unit(gen), unit(gen), unit(gen));
            const auto r = cbfem::integrateJ2(m, start.state, strain);
            const double q = cbfem::vonMisesPlaneStress(cbfem::planeStressElasticity(m) * (strain - start.state.plasticStrain));
            if (std::abs(q - (m.yield + m.hardening * start.state.equivalentPlasticStrain)) < 0.01 * m.yield) {
                continue;   // na quina entre elastico e plastico a derivada nao existe
            }
            plastic += r.plastic ? 1 : 0;
            Eigen::Matrix3d fd;
            const double h = 1e-7;
            for (int j = 0; j < 3; ++j) {
                Eigen::Vector3d d = Eigen::Vector3d::Zero();
                d(j) = h;
                fd.col(j) = (cbfem::integrateJ2(m, start.state, strain + d).stress - cbfem::integrateJ2(m, start.state, strain - d).stress) / (2.0 * h);
            }
            worst = std::max(worst, (fd - r.tangent).norm() / cbfem::planeStressElasticity(m).norm());
        }
    }
    check(plastic > 50, "amostras plasticas na verificacao da tangente do material", plastic, 50);
    below(worst, 1e-5, "tangente consistente do material x diferencas finitas");
}

// ---------------------------------------------------------------- iteracao local sem ajuda do motor

/// Estados aleatorios de deformacao grande, plasticidade perfeita, a partir do virgem e de um estado ja plastico:
/// o elemento tem de convergir os modos incompativeis sozinho (sem passo menor nem cutback).
void localIterationRobustness()
{
    const std::array<std::array<fem::Vec3, 4>, 4> shapes {{
        {fem::Vec3(0, 0, 0), fem::Vec3(10, 0, 0), fem::Vec3(10, 10, 0), fem::Vec3(0, 10, 0)},
        {fem::Vec3(0, 0, 0), fem::Vec3(12, 1, 0), fem::Vec3(9, 11, 0), fem::Vec3(-1, 8, 0)},
        {fem::Vec3(0, 0, 0), fem::Vec3(30, 0, 0), fem::Vec3(30, 6, 0), fem::Vec3(0, 6, 0)},
        {fem::Vec3(0, 0, 0), fem::Vec3(10, 0, 0), fem::Vec3(7, 7, 0), fem::Vec3(0, 10, 0)},
    }};
    std::mt19937 gen(20261209);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    long long evaluations = 0, failed = 0, iterations = 0;
    int worst = 0;
    for (const auto &shape : shapes) {
        const fem::ShellFrame frame = fem::shellFrame(shape);
        for (const double thickness : {2.0, 10.0}) {
            for (const int layers : {3, 5}) {
                const cbfem::ShellEpSection section {kSteel, thickness, 5.0 / 6.0, layers, layers == 3 ? cbfem::ThicknessRule::Lobatto : cbfem::ThicknessRule::SimpsonHalves};
                for (const double amplitude : {1.0, 3.0, 10.0, 30.0, 100.0}) {
                    for (int sample = 0; sample < 40; ++sample) {
                        const double scale = amplitude * kSteel.yield / kSteel.E;
                        const auto random = [&]() {
                            fem::Vec24 u;
                            for (int i = 0; i < 24; ++i) {
                                u(i) = scale * unit(gen) * (i % 6 < 3 ? 10.0 : 1.0);
                            }
                            return u;
                        };
                        cbfem::ShellEpState state = cbfem::shellEpInitialState(section);
                        for (int step = 0; step < 2; ++step) {   // o segundo estado parte de historico plastico
                            const auto r = cbfem::shellEpEvaluate(frame, section, state, random());
                            ++evaluations;
                            failed += r.converged ? 0 : 1;
                            iterations += r.localIterations;
                            worst = std::max(worst, r.localIterations);
                            if (r.converged) {
                                state = r.state;
                            }
                        }
                    }
                }
            }
        }
    }
    measure("iteracao local: avaliacoes", static_cast<double>(evaluations));
    measure("iteracao local: iteracoes medias", static_cast<double>(iterations) / evaluations);
    measure("iteracao local: maior numero de iteracoes", worst);
    check(failed == 0, "iteracao local: converge sozinha em todos os estados", static_cast<double>(failed), 0);
}

// ---------------------------------------------------------------- elemento

std::array<fem::Vec3, 4> quad(int which)
{
    std::array<fem::Vec3, 4> p {fem::Vec3(0, 0, 0), fem::Vec3(40, 0, 0), fem::Vec3(40, 30, 0), fem::Vec3(0, 30, 0)};
    if (which >= 1) {   // distorcido
        p[1] = fem::Vec3(52, 6, 0);
        p[2] = fem::Vec3(41, 37, 0);
        p[3] = fem::Vec3(-4, 28, 0);
    }
    if (which == 2) {   // inclinado no espaco
        const Eigen::AngleAxisd rot(0.7, fem::Vec3(1.0, 2.0, 0.5).normalized());
        for (auto &v : p) {
            v = rot * v + fem::Vec3(10.0, -5.0, 3.0);
        }
    }
    if (which == 3) {   // empenado
        p[2].z() += 2.5;
    }
    return p;
}

fem::Material femSteel()
{
    fem::Material m;
    m.id = 1;
    m.E = kSteel.E;
    m.nu = kSteel.nu;
    return m;
}

void elasticElementMatchesFemCore()
{
    double worstK = 0.0, worstF = 0.0;
    std::mt19937 gen(3);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    for (int shape = 0; shape < 4; ++shape) {
        for (double t : {1.0, 8.0, 40.0}) {
            for (const auto &[rule, layers] : {std::pair {cbfem::ThicknessRule::Lobatto, 3}, {cbfem::ThicknessRule::Lobatto, 5},
                                               {cbfem::ThicknessRule::Lobatto, 7}, {cbfem::ThicknessRule::Lobatto, 9},
                                               {cbfem::ThicknessRule::SimpsonHalves, 5}, {cbfem::ThicknessRule::SimpsonHalves, 9}}) {
                const fem::ShellFrame frame = fem::shellFrame(quad(shape));
                const auto reference = fem::shellStiffness(frame, femSteel(), t, 5.0 / 6.0);
                cbfem::ShellEpSection section {kSteel, t, 5.0 / 6.0, layers, rule};
                section.material.yield = 1e30;
                fem::Vec24 u;
                for (int i = 0; i < 24; ++i) {
                    u(i) = 1e-3 * unit(gen);
                }
                const auto r = cbfem::shellEpEvaluate(frame, section, cbfem::shellEpInitialState(section), u);
                worstK = std::max(worstK, (r.tangent - reference.K).norm() / reference.K.norm());
                worstF = std::max(worstF, (r.force - reference.K * u).norm() / (reference.K * u).norm());
            }
        }
    }
    below(worstK, 1e-8, "regime elastico: rigidez igual a do fem_core (72 combinacoes)");
    below(worstF, 1e-8, "regime elastico: forcas internas iguais a K u do fem_core");
}

void elementTangentAgainstFiniteDifferences()
{
    std::mt19937 gen(5);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    double worst = 0.0;
    int plasticPoints = 0, notConverged = 0, maxLocal = 0;
    for (int shape = 0; shape < 4; ++shape) {
        for (double hardening : {0.0, 2000.0}) {
            cbfem::ShellEpSection section {kSteel, 8.0, 5.0 / 6.0, 5};
            section.material.hardening = hardening;
            const fem::ShellFrame frame = fem::shellFrame(quad(shape));
            fem::Vec24 u0, u;
            for (int i = 0; i < 24; ++i) {
                const double scale = (i % 6 < 3) ? 0.08 : 0.004;
                u0(i) = scale * unit(gen);
                u(i) = u0(i) + 0.3 * scale * unit(gen);
            }
            const auto before = cbfem::shellEpEvaluate(frame, section, cbfem::shellEpInitialState(section), u0);
            const auto r = cbfem::shellEpEvaluate(frame, section, before.state, u);
            plasticPoints += r.plasticPoints;
            notConverged += (before.converged ? 0 : 1) + (r.converged ? 0 : 1);
            maxLocal = std::max(maxLocal, r.localIterations);
            fem::Mat24 fd;
            const double h = 1e-7;
            for (int j = 0; j < 24; ++j) {
                fem::Vec24 d = fem::Vec24::Zero();
                d(j) = h;
                fd.col(j) = (cbfem::shellEpEvaluate(frame, section, before.state, u + d).force
                             - cbfem::shellEpEvaluate(frame, section, before.state, u - d).force) / (2.0 * h);
            }
            worst = std::max(worst, (fd - r.tangent).norm() / r.tangent.norm());
        }
    }
    check(plasticPoints > 40, "pontos plasticos na verificacao da tangente do elemento", plasticPoints, 40);
    check(notConverged == 0, "iteracao local dos modos incompativeis converge", notConverged, 0);
    measure("iteracoes locais (maximo)", maxLocal);
    below(worst, 1e-5, "tangente consistente condensada x diferencas finitas");
}

// ---------------------------------------------------------------- malha e solver de teste (Newton com deslocamento imposto)

struct Mesh {
    std::vector<fem::Vec3> nodes;
    std::vector<std::array<int, 4>> quads;
};

struct Problem {
    Mesh mesh;
    cbfem::ShellEpSection section;
    std::map<int, double> prescribed;   // gdl -> valor final
    Eigen::VectorXd load;               // carga externa final (pode ser vazia)
};

/// Contagem da iteracao local dos modos incompativeis em todas as montagens (diagnostico de custo).
struct LocalCount {
    long long evaluations {0};
    long long iterations {0};
    long long failures {0};
    long long failuresSane {0};   // falhas da propria iteracao; o resto e recusa de estado fora de faixa (Newton global divergido)
    void clear() { *this = LocalCount {}; }
} localCount;

/// Com CBFEM_TRACE=arquivo no ambiente, grava o historico do residuo local de alguns elementos que falham (sem encher o log).
void traceFailure(std::size_t element, const fem::ShellFrame &frame, const cbfem::ShellEpSection &section, const cbfem::ShellEpState &committed,
                  const fem::Vec24 &u)
{
    static int traced = 0;
    static long long seen = 0;
    const char *file = std::getenv("CBFEM_TRACE");
    // amostra espalhada: as primeiras falhas e depois uma a cada 1000
    if (!file || traced >= 40 || (++seen > 8 && seen % 1000)) {
        return;
    }
    std::vector<double> history;
    const auto r = cbfem::shellEpEvaluate(frame, section, committed, u, &history);
    if (std::FILE *out = std::fopen(file, traced ? "a" : "w")) {
        double plasticBefore = 0.0;
        for (const auto &point : committed.points) {
            plasticBefore = std::max(plasticBefore, point.equivalentPlasticStrain);
        }
        std::fprintf(out, "elemento %zu; pontos plasticos %d de %zu; |u| %.3e; |alfa| partida %.3e fim %.3e; eps_p antes %.3e depois %.3e; "
                          "incremento plastico %.3e\nresiduo:",
                     element, r.plasticPoints, committed.points.size(), u.norm(), committed.alpha.norm(), r.state.alpha.norm(), plasticBefore,
                     r.maxEquivalentPlasticStrain, r.maxPlasticStrainIncrement);
        for (double h : history) {
            std::fprintf(out, " %.2e", h);
        }
        std::fprintf(out, "\n");
        std::fclose(out);
        ++traced;
    }
}

struct Solution {
    Eigen::VectorXd u;
    Eigen::VectorXd internal;
    std::vector<cbfem::ShellEpState> states;
    bool converged {true};
    int iterations {0};
    int steps {0};
    int cuts {0};          // passos divididos por nao convergencia
    int assemblies {0};
    double assemblySeconds {0.0};
    double factorSeconds {0.0};
};

void assemble(const Problem &p, const std::vector<cbfem::ShellEpState> &committed, const Eigen::VectorXd &u, Eigen::VectorXd &internal,
              std::vector<Eigen::Triplet<double>> &triplets, std::vector<cbfem::ShellEpState> &states, bool &ok)
{
    internal.setZero(u.size());
    triplets.clear();
    for (std::size_t e = 0; e < p.mesh.quads.size(); ++e) {
        const auto &q = p.mesh.quads[e];
        const fem::ShellFrame frame = fem::shellFrame({p.mesh.nodes[q[0]], p.mesh.nodes[q[1]], p.mesh.nodes[q[2]], p.mesh.nodes[q[3]]});
        const fem::Mat24 T = fem::shellTransform(frame);
        fem::Vec24 local;
        for (int i = 0; i < 24; ++i) {
            local(i) = u(6 * q[i / 6] + i % 6);
        }
        const auto r = cbfem::shellEpEvaluate(frame, p.section, committed[e], T * local);
        ok = ok && r.converged;
        ++localCount.evaluations;
        localCount.iterations += r.localIterations;
        localCount.failures += r.converged ? 0 : 1;
        if (!r.converged) {
            localCount.failuresSane += r.outOfRange ? 0 : 1;
            traceFailure(e, frame, p.section, committed[e], T * local);
        }
        states[e] = r.state;
        const fem::Vec24 f = T.transpose() * r.force;
        const fem::Mat24 k = T.transpose() * r.tangent * T;
        for (int i = 0; i < 24; ++i) {
            const int gi = 6 * q[i / 6] + i % 6;
            internal(gi) += f(i);
            for (int j = 0; j < 24; ++j) {
                triplets.emplace_back(gi, 6 * q[j / 6] + j % 6, k(i, j));
            }
        }
    }
}

/// Aplica carga e deslocamentos impostos em `steps` incrementos; `monitor` recebe cada passo convergido.
Solution solve(const Problem &p, int steps, const std::function<void(int, const Solution &)> &monitor = {}, double tolerance = 1e-9)
{
    const int n = 6 * static_cast<int>(p.mesh.nodes.size());
    Solution s;
    s.u = Eigen::VectorXd::Zero(n);
    localCount.clear();
    std::vector<cbfem::ShellEpState> committed(p.mesh.quads.size(), cbfem::shellEpInitialState(p.section));
    s.states = committed;
    std::vector<int> map(n, -1);
    int free = 0;
    for (int i = 0; i < n; ++i) {
        if (!p.prescribed.count(i)) {
            map[i] = free++;
        }
    }
    Eigen::VectorXd external = p.load.size() == n ? p.load : Eigen::VectorXd::Zero(n);
    std::vector<Eigen::Triplet<double>> triplets, reduced;
    const auto timed = [](double &total, const auto &work) {
        const auto begin = std::chrono::steady_clock::now();
        work();
        total += std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    };
    const auto assembleTimed = [&](const Eigen::VectorXd &u, std::vector<cbfem::ShellEpState> &states, bool &ok) {
        ++s.assemblies;
        timed(s.assemblySeconds, [&] { assemble(p, committed, u, s.internal, triplets, states, ok); });
    };
    const auto solveFree = [&](const Eigen::VectorXd &rhs, Eigen::VectorXd &x) {
        const auto begin = std::chrono::steady_clock::now();
        reduced.clear();
        for (const auto &t : triplets) {
            if (map[t.row()] >= 0 && map[t.col()] >= 0) {
                reduced.emplace_back(map[t.row()], map[t.col()], t.value());
            }
        }
        Eigen::SparseMatrix<double> k(free, free);
        k.setFromTriplets(reduced.begin(), reduced.end());
        Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> lu(k);   // tangente simetrica (fluxo associado)
        if (lu.info() != Eigen::Success) {
            return false;
        }
        x = lu.solve(rhs);
        s.factorSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        return true;
    };
    // passo adaptativo: se o Newton nao converge, volta ao ultimo estado convergido e divide o incremento
    double reached = 0.0, increment = 1.0 / steps;
    while (reached < 1.0 - 1e-12) {
        const double factor = std::min(1.0, reached + increment);
        const Eigen::VectorXd previous = s.u;
        // preditor: tangente no estado convergido, com o incremento dos deslocamentos impostos no lado direito
        bool ok = true;
        std::vector<cbfem::ShellEpState> trial = committed;
        assembleTimed(s.u, trial, ok);
        Eigen::VectorXd delta = Eigen::VectorXd::Zero(n);
        for (const auto &[dof, value] : p.prescribed) {
            delta(dof) = factor * value - s.u(dof);
        }
        Eigen::VectorXd residual(free), du;
        for (int i = 0; i < n; ++i) {
            if (map[i] >= 0) {
                residual(map[i]) = factor * external(i) - s.internal(i);
            }
        }
        for (const auto &t : triplets) {
            if (map[t.row()] >= 0 && map[t.col()] < 0) {
                residual(map[t.row()]) -= t.value() * delta(t.col());
            }
        }
        bool done = false;
        if (solveFree(residual, du)) {
            s.u += delta;
            for (int i = 0; i < n; ++i) {
                if (map[i] >= 0) {
                    s.u(i) += du(map[i]);
                }
            }
            for (int it = 0; it < 40; ++it) {
                ok = true;
                trial = committed;
                assembleTimed(s.u, trial, ok);
                for (int i = 0; i < n; ++i) {
                    if (map[i] >= 0) {
                        residual(map[i]) = factor * external(i) - s.internal(i);
                    }
                }
                const double reference = std::max(s.internal.norm(), (factor * external).norm());
                if (ok && residual.norm() <= tolerance * reference) {
                    done = true;
                    committed = trial;
                    break;
                }
                if (!solveFree(residual, du)) {
                    break;
                }
                for (int i = 0; i < n; ++i) {
                    if (map[i] >= 0) {
                        s.u(i) += du(map[i]);
                    }
                }
                ++s.iterations;
            }
        }
        if (done) {
            reached = factor;
            increment = std::min(1.0 / steps, 1.5 * increment);
            s.states = committed;
            if (monitor) {
                monitor(static_cast<int>(reached * steps), s);
            }
        } else {
            s.u = previous;
            ++s.cuts;
            increment *= 0.5;
            if (increment < 1.0 / (200.0 * steps)) {
                break;
            }
        }
    }
    s.converged = reached >= 1.0 - 1e-12;
    s.steps = s.converged ? steps : static_cast<int>(reached * steps);
    return s;
}

Mesh rectangle(double lx, double ly, int nx, int ny, bool distort)
{
    Mesh m;
    for (int j = 0; j <= ny; ++j) {
        for (int i = 0; i <= nx; ++i) {
            double x = lx * i / nx, y = ly * j / ny;
            if (distort && i > 0 && i < nx && j > 0 && j < ny) {
                x += 0.12 * lx / nx * std::sin(3.0 * i + j);
                y += 0.12 * ly / ny * std::cos(2.0 * j + i);
            }
            m.nodes.emplace_back(x, y, 0.0);
        }
    }
    for (int j = 0; j < ny; ++j) {
        for (int i = 0; i < nx; ++i) {
            const int a = j * (nx + 1) + i;
            m.quads.push_back({a, a + 1, a + nx + 2, a + nx + 1});
        }
    }
    return m;
}

void report(const std::string &name, const Problem &p, const Solution &s)
{
    std::printf("[custo]  %s: %zu elementos, %d montagens, %d iteracoes, %d passos divididos, montagem %.1f s, solucao linear %.1f s; iteracoes locais media %.2f, avaliacoes sem convergencia local %lld (falhas da iteracao em estado dentro da faixa: %lld)\n",
                name.c_str(), p.mesh.quads.size(), s.assemblies, s.iterations, s.cuts, s.assemblySeconds, s.factorSeconds,
                localCount.evaluations ? static_cast<double>(localCount.iterations) / localCount.evaluations : 0.0, localCount.failures, localCount.failuresSane);
}

// ---------------------------------------------------------------- patch tests

/// Campo uniforme imposto so no contorno; os nos internos tem de reproduzi-lo e todos os pontos de integracao ficar iguais.
void patchTest(const std::string &name, const std::function<std::array<double, 6>(double, double)> &field, double yield, bool expectPlastic)
{
    Problem p;
    p.mesh = rectangle(200.0, 120.0, 4, 3, true);
    p.section = {kSteel, 8.0, 5.0 / 6.0, 5};
    p.section.material.yield = yield;
    p.section.material.hardening = 2000.0;
    for (std::size_t n = 0; n < p.mesh.nodes.size(); ++n) {
        const auto &x = p.mesh.nodes[n];
        if (x.x() < 1e-9 || x.x() > 200.0 - 1e-9 || x.y() < 1e-9 || x.y() > 120.0 - 1e-9) {
            const auto value = field(x.x(), x.y());
            for (int d = 0; d < 6; ++d) {
                p.prescribed[6 * static_cast<int>(n) + d] = value[d];
            }
        }
    }
    const Solution s = solve(p, 5, {}, 1e-11);
    check(s.converged, name + ": convergiu", s.steps, 5);
    double error = 0.0, scale = 0.0;
    for (std::size_t n = 0; n < p.mesh.nodes.size(); ++n) {
        const auto exact = field(p.mesh.nodes[n].x(), p.mesh.nodes[n].y());
        for (int d = 0; d < 6; ++d) {
            error = std::max(error, std::abs(s.u(6 * static_cast<int>(n) + d) - exact[d]));
            scale = std::max(scale, std::abs(exact[d]));
        }
    }
    below(error / scale, 1e-8, name + ": deslocamentos internos exatos");
    const int layers = p.section.layers;
    // a deformacao plastica e guardada nos eixos locais de cada elemento: leva-la aos globais antes de comparar
    const auto global = [&](std::size_t element, const Eigen::Vector3d &local) {
        const auto &q = p.mesh.quads[element];
        const fem::ShellFrame frame = fem::shellFrame({p.mesh.nodes[q[0]], p.mesh.nodes[q[1]], p.mesh.nodes[q[2]], p.mesh.nodes[q[3]]});
        const Eigen::Matrix2d R = frame.R.topLeftCorner<2, 2>();
        Eigen::Matrix2d tensor;
        tensor << local(0), 0.5 * local(2), 0.5 * local(2), local(1);
        const Eigen::Matrix2d rotated = R.transpose() * tensor * R;
        return Eigen::Vector3d(rotated(0, 0), rotated(1, 1), 2.0 * rotated(0, 1));
    };
    double spread = 0.0, largest = 0.0;
    for (int l = 0; l < layers; ++l) {
        const Eigen::Vector3d first = global(0, s.states[0].points[l].plasticStrain);
        largest = std::max(largest, first.norm());
        for (std::size_t e = 0; e < s.states.size(); ++e) {
            for (int g = 0; g < 4; ++g) {
                spread = std::max(spread, (global(e, s.states[e].points[g * layers + l].plasticStrain) - first).norm());
            }
        }
    }
    if (expectPlastic) {
        check(largest > 1e-4, name + ": houve escoamento", largest, 1e-4);
        below(spread / largest, 1e-6, name + ": deformacao plastica uniforme em todos os pontos");
    } else {
        check(largest == 0.0, name + ": ficou elastico", largest, 0.0);
    }
}

void patchTests()
{
    const auto membrane = [](double amplitude) {
        return [amplitude](double x, double y) {
            const double exx = amplitude, eyy = -0.4 * amplitude, gxy = 0.7 * amplitude;
            // rotacao no plano compativel com o campo: theta_z = (dv/dx - du/dy) / 2 = 0 (cisalhamento dividido igualmente)
            return std::array<double, 6> {exx * x + 0.5 * gxy * y, eyy * y + 0.5 * gxy * x, 0.0, 0.0, 0.0, 0.0};
        };
    };
    // curvaturas constantes com cisalhamento transversal nulo: theta_y = -dw/dx, theta_x = dw/dy
    const auto bending = [](double amplitude) {
        return [amplitude](double x, double y) {
            const double a = amplitude, b = -0.3 * amplitude, c = 0.5 * amplitude;
            const double w = 0.5 * a * x * x + 0.5 * b * y * y + c * x * y;
            return std::array<double, 6> {0.0, 0.0, w, b * y + c * x, -(a * x + c * y), 0.0};
        };
    };
    patchTest("patch de membrana elastico", membrane(5e-4), 355.0, false);
    patchTest("patch de membrana em escoamento uniforme", membrane(6e-3), 355.0, true);
    patchTest("patch de flexao elastico", bending(1e-5), 355.0, false);
    patchTest("patch de flexao em escoamento", bending(2e-3), 355.0, true);
}

// ---------------------------------------------------------------- flexao plastica na espessura

/// Faixa em flexao pura fora do plano (rotacao imposta na ponta); momento por unidade de largura.
double stripMoment(int layers, double curvatureOverYield, cbfem::ThicknessRule rule = cbfem::ThicknessRule::Lobatto)
{
    const double L = 100.0, B = 20.0, t = 10.0;
    Problem p;
    p.mesh = rectangle(L, B, 1, 1, false);
    p.section = {kSteel, t, 5.0 / 6.0, layers, rule};
    p.section.material.nu = 0.0;
    const double kappaY = 2.0 * kSteel.yield / (kSteel.E * t);
    const double theta = curvatureOverYield * kappaY * L;
    std::vector<int> tip;
    for (std::size_t n = 0; n < p.mesh.nodes.size(); ++n) {
        const int node = static_cast<int>(n);
        if (p.mesh.nodes[n].x() < 1e-9) {
            // simetria: a secao da raiz continua livre para contrair na largura
            for (int d : {0, 2, 4, 5}) {
                p.prescribed[6 * node + d] = 0.0;
            }
            if (p.mesh.nodes[n].y() < 1e-9) {
                p.prescribed[6 * node + 1] = 0.0;
            }
        }
        if (p.mesh.nodes[n].x() > L - 1e-9) {
            p.prescribed[6 * node + 4] = theta;
            tip.push_back(node);
        }
    }
    const Solution s = solve(p, 20);
    double moment = 0.0;
    for (int node : tip) {
        moment += s.internal(6 * node + 4);
    }
    return s.converged ? moment / B : -1.0;
}

void plasticBendingThroughThickness()
{
    const double t = 10.0;
    const double firstYield = kSteel.yield * t * t / 6.0, plastic = kSteel.yield * t * t / 4.0;
    for (int layers : {3, 5, 7, 9}) {
        near(stripMoment(layers, 1.0), firstYield, 1e-6, "primeira plastificacao Wel fy, " + std::to_string(layers) + " camadas");
        std::vector<double> x, w;
        cbfem::lobattoRule(layers, x, w);
        double quadrature = 0.0;
        for (int i = 0; i < layers; ++i) {
            quadrature += w[i] * std::abs(x[i]);
        }
        const double collapse = stripMoment(layers, 60.0);
        near(collapse, quadrature * plastic, 5e-3, "colapso = integral numerica de Lobatto, " + std::to_string(layers) + " camadas");
        measure("momento de colapso / (Z fy) com " + std::to_string(layers) + " camadas", collapse / plastic);
    }
}

/// Estudo das regras de integracao na espessura (decisao 1 do dono sobre o G1a).
/// Referencia da secao retangular uniaxial, mu = curvatura / curvatura de escoamento >= 1: M = Mp (1 - 1 / (3 mu^2)).
void thicknessRules()
{
    const double t = 10.0;
    const double firstYield = kSteel.yield * t * t / 6.0, plastic = kSteel.yield * t * t / 4.0;
    const struct {
        const char *name;
        cbfem::ThicknessRule rule;
        int layers;
    } cases[] = {{"Lobatto", cbfem::ThicknessRule::Lobatto, 3},         {"Lobatto", cbfem::ThicknessRule::Lobatto, 5},
                 {"Lobatto", cbfem::ThicknessRule::Lobatto, 7},         {"Lobatto", cbfem::ThicknessRule::Lobatto, 9},
                 {"Simpson", cbfem::ThicknessRule::SimpsonHalves, 5},   {"Simpson", cbfem::ThicknessRule::SimpsonHalves, 9},
                 {"PontoMedio", cbfem::ThicknessRule::Midpoint, 4},     {"PontoMedio", cbfem::ThicknessRule::Midpoint, 6},
                 {"PontoMedio", cbfem::ThicknessRule::Midpoint, 8}};
    std::printf("regra;camadas;primeira plastificacao/(Wel fy);colapso/(Z fy);erro rigidez elastica %%;pior erro parcial a mais %%;pior erro parcial a menos %% (regra em 1D, mu de 1 a 30)\n");
    for (const auto &c : cases) {
        std::vector<double> x, w;
        const bool ok = cbfem::thicknessRule(c.rule, c.layers, x, w);
        check(ok, std::string("regra aceita: ") + c.name + " " + std::to_string(c.layers), c.layers);
        if (!ok) {
            continue;
        }
        double second = 0.0;
        for (int i = 0; i < c.layers; ++i) {
            second += w[i] * x[i] * x[i];
        }
        const double elasticError = 100.0 * (second / (2.0 / 3.0) - 1.0);
        const double first = stripMoment(c.layers, 1.0, c.rule) / firstYield;
        const double collapse = stripMoment(c.layers, 60.0, c.rule) / plastic;
        std::printf("%s;%d;%.4f;%.4f;%.2f", c.name, c.layers, first, collapse, elasticError);
        // plastificacao parcial: erro da quadratura sozinha, secao uniaxial perfeitamente plastica
        double over = 0.0, under = 0.0;
        for (double mu = 1.0; mu <= 30.0; mu += 0.01) {
            double moment = 0.0;
            for (int i = 0; i < c.layers; ++i) {
                moment += w[i] * std::abs(x[i]) * std::min(1.0, std::abs(x[i]) * mu);
            }
            const double error = 100.0 * (moment / (1.0 - 1.0 / (3.0 * mu * mu)) - 1.0);
            over = std::max(over, error);
            under = std::min(under, error);
        }
        std::printf(";%.2f;%.2f\n", over, under);
        if (c.rule == cbfem::ThicknessRule::SimpsonHalves) {
            near(first, 1.0, 1e-6, "Simpson " + std::to_string(c.layers) + ": primeira plastificacao Wel fy");
            near(collapse, 1.0, 5e-3, "Simpson " + std::to_string(c.layers) + ": colapso Z fy");
            near(second, 2.0 / 3.0, 1e-12, "Simpson " + std::to_string(c.layers) + ": rigidez elastica exata");
        }
    }
    std::vector<double> x, w;
    check(!cbfem::thicknessRule(cbfem::ThicknessRule::SimpsonHalves, 7, x, w) && !cbfem::thicknessRule(cbfem::ThicknessRule::Midpoint, 5, x, w),
          "numero de pontos que a regra nao admite e recusado");
}

// ---------------------------------------------------------------- flexao pura no plano (membrana)

/// Secao retangular t x H girando nas duas extremidades; momento resultante.
double inPlaneMoment(int ny, double curvatureOverYield)
{
    const double H = 100.0, t = 10.0, L = 2.0 * H / ny;
    Problem p;
    p.mesh = rectangle(L, H, 1, ny, false);
    p.section = {kSteel, t, 5.0 / 6.0, 3, cbfem::ThicknessRule::Lobatto};
    const double kappaY = 2.0 * kSteel.yield / (kSteel.E * H);
    const double theta = curvatureOverYield * kappaY * L;
    std::vector<int> tip;
    for (std::size_t n = 0; n < p.mesh.nodes.size(); ++n) {
        const int node = static_cast<int>(n);
        const auto &x = p.mesh.nodes[n];
        for (int d : {2, 3, 4}) {
            p.prescribed[6 * node + d] = 0.0;
        }
        if (x.x() < 1e-9) {
            p.prescribed[6 * node + 0] = 0.0;
            if (std::abs(x.y() - H / 2) < 1e-9) {
                p.prescribed[6 * node + 1] = 0.0;
            }
        } else {
            p.prescribed[6 * node + 0] = -theta * (x.y() - H / 2);
            tip.push_back(node);
        }
    }
    const Solution s = solve(p, 20);
    double moment = 0.0;
    for (int node : tip) {
        moment -= s.internal(6 * node + 0) * (p.mesh.nodes[node].y() - H / 2);
    }
    return s.converged ? moment : -1.0;
}

void pureBendingInPlane()
{
    const double H = 100.0, t = 10.0;
    for (int ny : {4, 8, 16}) {
        // primeira plastificacao: os pontos de Gauss nao chegam ao bordo; confere-se o momento elastico Wel fy
        near(inPlaneMoment(ny, 1.0), kSteel.yield * t * H * H / 6.0, 0.02, "flexao no plano: Wel fy, " + std::to_string(ny) + " elementos na altura");
        // a 8x a curvatura de escoamento o momento teorico ja e 0,995 Z fy; alem disso todos os pontos escoam e a tangente fica singular
        near(inPlaneMoment(ny, 8.0), kSteel.yield * t * H * H / 4.0, 0.02, "flexao no plano: colapso Z fy, " + std::to_string(ny) + " elementos na altura");
    }
}

// ---------------------------------------------------------------- balanco em flexao no plano (secao retangular)

// Adendo 19, item 4: avaliar os elementos em paralelo nao muda nenhum bit, nos dois solvers (que reaproveitam a analise simbolica)
void parallelAssembly()
{
    const int nx = 24, ny = 4;
    const double L = 600.0, H = 100.0;
    const auto run = [&](bool parallel, cbfem::LinearSolver solver) {
        const Mesh mesh = rectangle(L, H, nx, ny, false);
        cbfem::AnalysisModel model;
        model.nodeCount = static_cast<int>(mesh.nodes.size());
        for (const auto &quad : mesh.quads) {
            std::array<fem::Vec3, 4> corners;
            for (std::size_t c = 0; c < 4; ++c) {
                corners[c] = mesh.nodes[static_cast<std::size_t>(quad[c])];
            }
            model.elements.push_back(std::make_unique<cbfem::ShellElement>(quad, corners, cbfem::ShellEpSection {kSteel, 10.0, 5.0 / 6.0, 3, cbfem::ThicknessRule::Lobatto}));
        }
        for (std::size_t n = 0; n < mesh.nodes.size(); ++n) {
            const int node = static_cast<int>(n);
            for (int d : {2, 3, 4}) {
                model.prescribed.emplace_back(6 * node + d, 0.0);
            }
            if (mesh.nodes[n].x() < 1e-9) {
                model.prescribed.emplace_back(6 * node + 0, 0.0);
                model.prescribed.emplace_back(6 * node + 1, 0.0);
            }
            if (mesh.nodes[n].x() > L - 1e-9) {
                model.prescribed.emplace_back(6 * node + 1, -12.0);
            }
        }
        cbfem::SolverSettings settings;
        settings.parallelElements = parallel;
        settings.linearSolver = solver;
        return cbfem::analyze(model, settings);
    };
    const auto same = [](const cbfem::AnalysisResult &a, const cbfem::AnalysisResult &b) {
        return a.status == b.status && a.iterations == b.iterations && a.steps.size() == b.steps.size() && a.factor == b.factor && a.u.size() == b.u.size() && (a.u - b.u).cwiseAbs().maxCoeff() == 0.0
            && (a.internal - b.internal).cwiseAbs().maxCoeff() == 0.0;
    };
    const cbfem::AnalysisResult serial = run(false, cbfem::LinearSolver::Ldlt);
    check(serial.status == cbfem::AnalysisStatus::Completed && serial.iterations > 0, "paralelo: o modelo serial converge", serial.iterations, 1);
    for (int i = 0; i < 3; ++i) {
        check(same(serial, run(true, cbfem::LinearSolver::Ldlt)), "paralelo: LDLT igual bit a bit ao serial, repeticao " + std::to_string(i));
    }
    const cbfem::AnalysisResult lu = run(false, cbfem::LinearSolver::Lu);
    check(lu.status == cbfem::AnalysisStatus::Completed && same(lu, run(true, cbfem::LinearSolver::Lu)), "paralelo: LU igual bit a bit ao serial");
    near(lu.factor, serial.factor, 1e-12, "paralelo: os dois solvers chegam ao mesmo fator");
}

void cantileverInPlane()
{
    const double L = 600.0, H = 100.0, t = 10.0;
    for (const bool freeSection : {false, true}) {
    const std::string support = freeSection ? ", engaste com a secao livre para contrair" : ", engaste total";
    for (int ny : {4, 8, 16}) {
        Problem p;
        p.mesh = rectangle(L, H, 6 * ny, ny, false);
        p.section = {kSteel, t, 5.0 / 6.0, 3, cbfem::ThicknessRule::Lobatto};
        std::vector<int> tip;
        for (std::size_t n = 0; n < p.mesh.nodes.size(); ++n) {
            const int node = static_cast<int>(n);
            for (int d : {2, 3, 4}) {
                p.prescribed[6 * node + d] = 0.0;   // problema plano
            }
            if (p.mesh.nodes[n].x() < 1e-9) {
                p.prescribed[6 * node + 0] = 0.0;
                if (!freeSection || std::abs(p.mesh.nodes[n].y() - H / 2) < 1e-9) {
                    p.prescribed[6 * node + 1] = 0.0;
                }
            }
            if (p.mesh.nodes[n].x() > L - 1e-9) {
                tip.push_back(node);
            }
        }
        const double Pp = kSteel.yield * t * H * H / 4.0 / L;
        const double elasticTip = Pp * L * L * L / (3.0 * kSteel.E * t * H * H * H / 12.0);
        for (int node : tip) {
            p.prescribed[6 * node + 1] = -6.0 * elasticTip;
        }
        double peak = 0.0;
        const Solution s = solve(p, 60, [&](int, const Solution &state) {
            double force = 0.0;
            for (int node : tip) {
                force -= state.internal(6 * node + 1);
            }
            peak = std::max(peak, force);
        });
        report("balanco " + std::to_string(ny) + support, p, s);
        check(s.converged, "balanco no plano, " + std::to_string(ny) + " elementos na altura" + support + ": convergiu", s.steps, 60);
        measure("balanco no plano, carga maxima / (Z fy / L), " + std::to_string(ny) + " elementos na altura" + support, peak / Pp);
        // Z fy / L vem da teoria de viga, em que a secao se contrai livremente: o engaste total e outro problema (so registrado)
        if (ny == 16 && freeSection) {
            near(peak, Pp, 0.02, "balanco no plano: colapso plastico Z fy / L (malha fina)" + support);
        }
    }
    }
}

// ---------------------------------------------------------------- flambagem linear (Adendo 14, S2)

constexpr double kPi = 3.14159265358979323846;

/// Placa a x b simplesmente apoiada comprimida em x: menor fator de flambagem dividido pelo de Timoshenko, k pi^2 D / b^2.
double plateBucklingRatio(double a, double b, double t, int nx, int ny)
{
    const double N = 1.0;   // N/mm aplicado nas bordas x = 0 e x = a
    Mesh mesh = rectangle(a, b, nx, ny, false);
    cbfem::AnalysisModel model;
    model.nodeCount = static_cast<int>(mesh.nodes.size());
    cbfem::ShellEpSection section {kSteel, t, 5.0 / 6.0, 5};
    section.material.yield = 1e30;
    for (const auto &q : mesh.quads) {
        model.elements.push_back(std::make_unique<cbfem::ShellElement>(q, std::array<fem::Vec3, 4> {mesh.nodes[q[0]], mesh.nodes[q[1]], mesh.nodes[q[2]], mesh.nodes[q[3]]}, section));
    }
    model.load = Eigen::VectorXd::Zero(6 * model.nodeCount);
    for (int i = 0; i < model.nodeCount; ++i) {
        const fem::Vec3 &x = mesh.nodes[static_cast<std::size_t>(i)];
        const bool left = x.x() < 1e-9, right = x.x() > a - 1e-9, side = x.y() < 1e-9 || x.y() > b - 1e-9;
        const double tributary = N * b / ny * (side ? 0.5 : 1.0);
        if (left) {
            model.load(6 * i) += tributary;
        }
        if (right) {
            model.load(6 * i) -= tributary;
        }
        if (left || right || side) {
            model.prescribed.emplace_back(6 * i + 2, 0.0);
        }
        // movimentos de corpo rigido no plano
        if (std::abs(x.x() - a / 2) < 1e-9 && x.y() < 1e-9) {
            model.prescribed.emplace_back(6 * i, 0.0);
        }
        if (std::abs(x.y() - b / 2) < 1e-9 && (left || right)) {
            model.prescribed.emplace_back(6 * i + 1, 0.0);
        }
    }
    const cbfem::BucklingResult r = cbfem::linearBuckling(model, 3);
    check(r.ok && !r.factors.empty(), "flambagem: placa resolvida (" + r.message + ")");
    if (r.factors.empty()) {
        return 0.0;
    }
    const double D = kSteel.E * t * t * t / (12.0 * (1.0 - kSteel.nu * kSteel.nu));
    return r.factors.front() * N / (4.0 * kPi * kPi * D / (b * b));
}

void linearBucklingPlates()
{
    for (const double a : {1000.0, 2000.0}) {
        double previous = 0.0;
        for (const int ny : {8, 16, 32}) {
            const double ratio = plateBucklingRatio(a, 1000.0, 10.0, static_cast<int>(a / 1000.0) * ny, ny);
            std::printf("[medida] flambagem placa a/b = %.0f, %d elementos na largura: lambda / Timoshenko = %.4f\n", a / 1000.0, ny, ratio);
            if (ny > 8) {
                check(std::abs(ratio - 1.0) < std::abs(previous - 1.0), "flambagem: o erro cai com o refino", ratio, previous);
            }
            previous = ratio;
        }
        near(previous, 1.0, 0.01, "flambagem: placa apoiada, k = 4 (Timoshenko e Gere), malha fina");
    }
}

// ---------------------------------------------------------------- placa com furo

void plateWithHole(int refine)
{
    // quarto de chapa: semilargura 100, semicomprimento 200, furo de raio 20 (d/W = 0,2)
    const double W2 = 100.0, L2 = 200.0, R = 20.0, t = 5.0;
    {
        const int nr = 12 * refine, na = 8 * refine;
        Problem p;
        const double pi = std::acos(-1.0);
        // anel mapeado do furo ate o quadrado de lado W2; depois um trecho retangular ate L2
        std::vector<fem::Vec3> inner, outer;
        for (int j = 0; j <= 2 * na; ++j) {
            const double a = 0.5 * pi * j / (2 * na);
            inner.emplace_back(R * std::cos(a), R * std::sin(a), 0.0);
            outer.push_back(j <= na ? fem::Vec3(W2, W2 * j / na, 0.0) : fem::Vec3(W2 * (2 * na - j) / na, W2, 0.0));
        }
        for (int j = 0; j <= 2 * na; ++j) {
            for (int i = 0; i <= nr; ++i) {
                const double s = std::pow(static_cast<double>(i) / nr, 1.8);
                p.mesh.nodes.push_back(inner[j] * (1.0 - s) + outer[j] * s);
            }
        }
        const auto ring = [&](int i, int j) { return j * (nr + 1) + i; };
        for (int j = 0; j < 2 * na; ++j) {
            for (int i = 0; i < nr; ++i) {
                p.mesh.quads.push_back({ring(i, j), ring(i + 1, j), ring(i + 1, j + 1), ring(i, j + 1)});
            }
        }
        // a tracao e na direcao x: o trecho extra prolonga a chapa em x a partir da aresta x = W2
        const int nx = 4 * refine;
        std::vector<int> previous, tip;
        for (int j = 0; j <= na; ++j) {
            previous.push_back(ring(nr, j));
        }
        for (int i = 1; i <= nx; ++i) {
            std::vector<int> column;
            for (int j = 0; j <= na; ++j) {
                column.push_back(static_cast<int>(p.mesh.nodes.size()));
                p.mesh.nodes.emplace_back(W2 + (L2 - W2) * i / nx, W2 * j / na, 0.0);
            }
            for (int j = 0; j < na; ++j) {
                p.mesh.quads.push_back({previous[j], column[j], column[j + 1], previous[j + 1]});
            }
            previous = column;
        }
        tip = previous;
        p.section = {kSteel, t, 5.0 / 6.0, 3, cbfem::ThicknessRule::Lobatto};
        for (std::size_t n = 0; n < p.mesh.nodes.size(); ++n) {
            const int node = static_cast<int>(n);
            for (int d : {2, 3, 4}) {
                p.prescribed[6 * node + d] = 0.0;
            }
            if (std::abs(p.mesh.nodes[n].x()) < 1e-9) {
                p.prescribed[6 * node + 0] = 0.0;   // simetria
            }
            if (std::abs(p.mesh.nodes[n].y()) < 1e-9) {
                p.prescribed[6 * node + 1] = 0.0;
            }
        }
        const double net = (W2 - R) * t, Pn = net * kSteel.yield;

        // elastico: tensao uniforme na ponta
        Problem elastic = p;
        elastic.section.material.yield = 1e30;
        const double sigma = 100.0;
        elastic.load = Eigen::VectorXd::Zero(6 * static_cast<int>(p.mesh.nodes.size()));
        for (int j = 0; j <= na; ++j) {
            elastic.load(6 * tip[j] + 0) = sigma * t * (W2 / na) * (j == 0 || j == na ? 0.5 : 1.0);
        }
        const Solution e = solve(elastic, 1);
        // tensao circunferencial no topo do furo (angulo de 90 graus), pelo alongamento das duas primeiras cordas, extrapolado ao no
        const auto chordStrain = [&](int j0, int j1) {
            const int a = ring(0, j0), b = ring(0, j1);
            const fem::Vec3 d = p.mesh.nodes[b] - p.mesh.nodes[a];
            const fem::Vec3 du(e.u(6 * b) - e.u(6 * a), e.u(6 * b + 1) - e.u(6 * a + 1), 0.0);
            return d.dot(du) / d.squaredNorm();
        };
        const double e1 = chordStrain(2 * na, 2 * na - 1), e2 = chordStrain(2 * na - 1, 2 * na - 2);
        const double peakStress = kSteel.E * (e1 + (e1 - e2) / 8.0 * 1.0);
        const double ktNet = 2.0 + std::pow(1.0 - R / W2, 3);   // Howland / Heywood
        const double expected = ktNet * sigma * W2 / (W2 - R);
        measure("placa com furo, malha " + std::to_string(refine) + ": tensao de pico / referencia", peakStress / expected);
        if (refine == 2) {
            near(peakStress, expected, 0.03, "placa com furo: concentracao de tensao (Howland, malha fina)");
        }

        // plastico: deslocamento imposto na ponta ate o patamar
        Problem plastic = p;
        for (int node : tip) {
            plastic.prescribed[6 * node + 0] = 8.0 * kSteel.yield / kSteel.E * L2;
        }
        double peak = 0.0;
        const Solution s = solve(plastic, 80, [&](int, const Solution &state) {
            double force = 0.0;
            for (int node : tip) {
                force += state.internal(6 * node + 0);
            }
            peak = std::max(peak, force);
        });
        report("placa com furo, malha " + std::to_string(refine), plastic, s);
        check(s.converged, "placa com furo plastica, malha " + std::to_string(refine) + ": convergiu", s.steps, 80);
        measure("placa com furo, malha " + std::to_string(refine) + ": carga limite / (secao liquida x fy)", peak / Pn);
        if (refine == 2) {
            near(peak, Pn, 0.03, "placa com furo: carga limite = secao liquida x fy (malha fina)");
        }
    }
}

// ---------------------------------------------------------------- placas de Mindlin

/// Flecha central de placa quadrada de lado 1000 sob pressao, dividida por q a^4 / D.
double plateDeflectionCoefficient(double t, bool clamped, int n)
{
    const double a = 1000.0, q = 0.01;
    const double D = kSteel.E * t * t * t / (12.0 * (1.0 - kSteel.nu * kSteel.nu));
    {
        Problem p;
        p.mesh = rectangle(a, a, n, n, false);
        p.section = {kSteel, t, 5.0 / 6.0, 5};
        p.section.material.yield = 1e30;
        p.load = Eigen::VectorXd::Zero(6 * static_cast<int>(p.mesh.nodes.size()));
        for (const auto &quadNodes : p.mesh.quads) {
            const fem::ShellFrame frame = fem::shellFrame({p.mesh.nodes[quadNodes[0]], p.mesh.nodes[quadNodes[1]], p.mesh.nodes[quadNodes[2]], p.mesh.nodes[quadNodes[3]]});
            const fem::Vec24 f = fem::shellTransform(frame).transpose() * fem::shellPressureLoad(frame, {q, q, q, q});
            for (int i = 0; i < 24; ++i) {
                p.load(6 * quadNodes[i / 6] + i % 6) += f(i);
            }
        }
        int center = -1;
        for (std::size_t i = 0; i < p.mesh.nodes.size(); ++i) {
            const auto &x = p.mesh.nodes[i];
            const int node = static_cast<int>(i);
            p.prescribed[6 * node + 0] = 0.0;
            p.prescribed[6 * node + 1] = 0.0;
            p.prescribed[6 * node + 5] = 0.0;
            const bool edgeX = x.x() < 1e-9 || x.x() > a - 1e-9, edgeY = x.y() < 1e-9 || x.y() > a - 1e-9;
            if (edgeX || edgeY) {
                p.prescribed[6 * node + 2] = 0.0;
                if (clamped || edgeX) {
                    p.prescribed[6 * node + 3] = 0.0;   // apoio "duro": rotacao tangente a borda impedida
                }
                if (clamped || edgeY) {
                    p.prescribed[6 * node + 4] = 0.0;
                }
            }
            if (std::abs(x.x() - a / 2) < 1e-9 && std::abs(x.y() - a / 2) < 1e-9) {
                center = node;
            }
        }
        const Solution s = solve(p, 1);
        return std::abs(s.u(6 * center + 2)) * D / (q * std::pow(a, 4));
    }
}

void mindlinPlates()
{
    for (const bool clamped : {false, true}) {
        near(plateDeflectionCoefficient(10.0, clamped, 16), clamped ? 0.00126 : 0.00406, 0.02, std::string("placa quadrada ") + (clamped ? "engastada" : "apoiada") + " (Timoshenko)");
    }
}

// Adendo 14, S3: travamento por cisalhamento. L/t de 10 a 1000 contra Kirchhoff (0,00406 apoiada; 0,00126 engastada).
// Com L/t = 10 a placa de Mindlin e mais flexivel que a de Kirchhoff: a tolerancia ali e de um lado so.
void shearLocking()
{
    for (const bool clamped : {false, true}) {
        const double kirchhoff = clamped ? 0.00126 : 0.00406;
        for (const double slenderness : {10.0, 20.0, 50.0, 100.0, 1000.0}) {
            const double ratio = plateDeflectionCoefficient(1000.0 / slenderness, clamped, 16) / kirchhoff;
            std::printf("[medida] travamento %s L/t = %.0f: flecha / Kirchhoff = %.4f\n", clamped ? "engastada" : "apoiada", slenderness, ratio);
            const double upper = slenderness < 15.0 ? (clamped ? 1.25 : 1.08) : (slenderness < 30.0 ? (clamped ? 1.08 : 1.03) : 1.02);
            check(ratio > 0.98 && ratio < upper, std::string("travamento ") + (clamped ? "engastada" : "apoiada") + " L/t = " + std::to_string(static_cast<int>(slenderness)), ratio, upper);
        }
    }
}

// ---------------------------------------------------------------- custo

// Adendo 14, S1b: RBE3
void rbe3Coupling()
{
    using cbfem::LinearConstraint;
    const std::vector<fem::Vec3> positions = {{0.0, 0.0, 0.0}, {10.0, 0.0, 0.0}, {10.0, 8.0, 0.0}, {0.0, 8.0, 0.0}};
    const fem::Vec3 point(3.0, 2.0, 5.0);
    const fem::Vec3 translation(0.02, -0.01, 0.03), rotation(1e-3, -2e-3, 3e-3);
    const auto rigid = [&](const std::vector<LinearConstraint> &c, const std::vector<fem::Vec3> &x, const std::string &name) {
        check(c.size() == 6, "RBE3 " + name + ": seis restricoes", static_cast<double>(c.size()), 6.0);
        double worst = c.size() == 6 ? 0.0 : 1.0;
        for (const LinearConstraint &row : c) {
            const int d = row.dependent % 6;
            const double expected = d < 3 ? (translation + rotation.cross(point))(d) : rotation(d - 3);
            double value = 0.0;
            for (const auto &[dof, weight] : row.terms) {
                const int node = dof / 6, k = dof % 6;
                value += weight * (k < 3 ? (translation + rotation.cross(x[static_cast<std::size_t>(node)]))(k) : rotation(k - 3));
            }
            worst = std::max(worst, std::abs(value - expected));
        }
        below(worst, 1e-12, "RBE3 " + name + ": movimento de corpo rigido reproduzido no ponto");
    };
    rigid(cbfem::rbe3Constraints(4, point, {0, 1, 2, 3}, positions, {1.0, 2.0, 3.0, 4.0}), positions, "quadrilatero");
    // nos colineares: o giro em torno da linha vem dos giros dos nos
    const std::vector<fem::Vec3> line = {{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {8.0, 0.0, 0.0}};
    rigid(cbfem::rbe3Constraints(3, point, {0, 1, 2}, line, {0.25, 0.5, 0.25}), line, "colineares");
    rigid(cbfem::rbe3Constraints(1, point, {0}, {{2.0, 1.0, 0.0}}, {1.0}), {{2.0, 1.0, 0.0}}, "um no");
    // estatica: a transposta das restricoes leva forca e momento do ponto aos nos sem perder resultante
    const auto c = cbfem::rbe3Constraints(4, point, {0, 1, 2, 3}, positions, {1.0, 2.0, 3.0, 4.0});
    const fem::Vec3 force(100.0, -40.0, 250.0), moment(500.0, 900.0, -300.0);
    fem::Vec3 sum = fem::Vec3::Zero(), about = fem::Vec3::Zero();
    for (const LinearConstraint &row : c) {
        const int d = row.dependent % 6;
        const double load = d < 3 ? force(d) : moment(d - 3);
        for (const auto &[dof, weight] : row.terms) {
            const int node = dof / 6, k = dof % 6;
            fem::Vec3 part = fem::Vec3::Zero();
            part(k % 3) = weight * load;
            if (k < 3) {
                sum += part;
                about += positions[static_cast<std::size_t>(node)].cross(part);
            } else {
                about += part;
            }
        }
    }
    below(c.empty() ? 1.0 : (sum - force).norm(), 1e-9, "RBE3: a soma das forcas nos nos e a forca aplicada");
    below(c.empty() ? 1.0 : (about - (point.cross(force) + moment)).norm(), 1e-8, "RBE3: o momento em torno da origem e preservado");
    check(cbfem::rbe3Constraints(4, point, {0, 1}, positions, {1.0}).empty(), "RBE3: tamanhos diferentes sao recusados");
    // pesos por segmento: trecho sobre a aresta comum de duas fileiras de elementos 10 x 10
    std::vector<Eigen::Vector2d> local;
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 4; ++i) {
            local.emplace_back(10.0 * i, 10.0 * j);
        }
    }
    std::vector<std::array<int, 4>> quads;
    for (int j = 0; j < 2; ++j) {
        for (int i = 0; i < 3; ++i) {
            const int n = 4 * j + i;
            quads.push_back({n, n + 1, n + 5, n + 4});
        }
    }
    const auto weights = cbfem::segmentWeights(local, quads, {5.0, 10.0}, {15.0, 10.0});
    double total = 0.0, centre = 0.0;
    std::map<int, double> byNode;
    for (const auto &[node, weight] : weights) {
        total += weight;
        centre += weight * local[static_cast<std::size_t>(node)].x();
        byNode[node] += weight;
    }
    near(total, 1.0, 1e-12, "pesos do segmento: soma 1");
    near(centre, 10.0, 1e-12, "pesos do segmento: centroide no meio do trecho");
    near(byNode[5], 0.75, 1e-12, "pesos do segmento: no central");
    near(byNode[4], 0.125, 1e-12, "pesos do segmento: no vizinho");
    check(cbfem::segmentWeights(local, quads, {25.0, 10.0}, {35.0, 10.0}).empty(), "segmento fora da malha e recusado");
}

void costStudy()
{
    std::printf("elemento;camadas;regime;microssegundos por avaliacao;iteracoes locais;bytes de historico\n");
    std::mt19937 gen(5);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    const fem::ShellFrame frame = fem::shellFrame(quad(1));
    fem::Vec24 direction;
    for (int i = 0; i < 24; ++i) {
        direction(i) = ((i % 6 < 3) ? 0.08 : 0.004) * unit(gen);
    }
    for (int layers : {3, 5, 7, 9}) {
        for (const double amplitude : {0.01, 1.0}) {
            const cbfem::ShellEpSection section {kSteel, 8.0, 5.0 / 6.0, layers, cbfem::ThicknessRule::Lobatto};
            const auto state = cbfem::shellEpInitialState(section);
            double sink = 0.0;
            int iterations = 0, plastic = 0, count = 0;
            const auto begin = std::chrono::steady_clock::now();
            double elapsed = 0.0;
            while (elapsed < 0.5) {
                for (int i = 0; i < 200; ++i, ++count) {
                    const auto r = cbfem::shellEpEvaluate(frame, section, state, amplitude * direction * (1.0 + 1e-9 * i));
                    sink += r.force(0);
                    iterations = r.localIterations;
                    plastic = r.plasticPoints;
                }
                elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            }
            std::printf("casca;%d;%s (%d de %d pontos);%.2f;%d;%zu%s\n", layers, plastic ? "plastico" : "elastico", plastic, 4 * layers, 1e6 * elapsed / count,
                        iterations, state.points.size() * sizeof(J2State), sink == 12345.0 ? " " : "");
        }
    }
    const auto begin = std::chrono::steady_clock::now();
    double sink = 0.0;
    int count = 0;
    double elapsed = 0.0;
    while (elapsed < 0.5) {
        for (int i = 0; i < 2000; ++i, ++count) {
            sink += fem::shellStiffness(frame, femSteel(), 8.0 + 1e-9 * i, 5.0 / 6.0).K(0, 0);
        }
        elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    }
    std::printf("fem_core (rigidez elastica);-;elastico;%.2f;-;-%s\n", 1e6 * elapsed / count, sink == 12345.0 ? " " : "");
}

} // namespace

// Mutacao de 14/12 (buckling.cpp): placa apoiada comprimida, pequena, e as regras das restricoes lineares
cbfem::AnalysisModel compressedPlate()
{
    const double a = 1000.0, b = 1000.0, t = 10.0;
    const int nx = 8, ny = 8;
    Mesh mesh = rectangle(a, b, nx, ny, false);
    cbfem::AnalysisModel model;
    model.nodeCount = static_cast<int>(mesh.nodes.size());
    cbfem::ShellEpSection section {kSteel, t, 5.0 / 6.0, 5};
    section.material.yield = 1e30;
    for (const auto &q : mesh.quads) {
        model.elements.push_back(std::make_unique<cbfem::ShellElement>(q, std::array<fem::Vec3, 4> {mesh.nodes[q[0]], mesh.nodes[q[1]], mesh.nodes[q[2]], mesh.nodes[q[3]]}, section));
    }
    model.load = Eigen::VectorXd::Zero(6 * model.nodeCount);
    for (int i = 0; i < model.nodeCount; ++i) {
        const fem::Vec3 &x = mesh.nodes[static_cast<std::size_t>(i)];
        const bool left = x.x() < 1e-9, right = x.x() > a - 1e-9, side = x.y() < 1e-9 || x.y() > b - 1e-9;
        const double tributary = b / ny * (side ? 0.5 : 1.0);
        if (left) {
            model.load(6 * i) += tributary;
        }
        if (right) {
            model.load(6 * i) -= tributary;
        }
        if (left || right || side) {
            model.prescribed.emplace_back(6 * i + 2, 0.0);
        }
        if (std::abs(x.x() - a / 2) < 1e-9 && x.y() < 1e-9) {
            model.prescribed.emplace_back(6 * i, 0.0);
        }
        if (std::abs(x.y() - b / 2) < 1e-9 && (left || right)) {
            model.prescribed.emplace_back(6 * i + 1, 0.0);
        }
    }
    return model;
}

void bucklingLimits()
{
    cbfem::AnalysisModel plain = compressedPlate();
    const cbfem::BucklingResult one = cbfem::linearBuckling(plain, 1), three = cbfem::linearBuckling(plain, 3);
    check(one.ok && three.ok, "flambagem: placa resolvida");
    check(one.factors.size() == 1 && one.modes.size() == 1 && three.factors.size() == 3, "flambagem: devolve exatamente a quantidade pedida de fatores");
    if (!one.ok || one.factors.empty()) {
        return;
    }
    const double reference = one.factors.front();

    // um dof de elemento amarrado a um no virtual (sem elemento) e so uma troca de nome: mesmo fator
    for (const int dof : {0, 6}) {
        cbfem::AnalysisModel m = compressedPlate();
        const int virtualDof = 6 * m.nodeCount + (dof % 6);
        const double load = m.load(dof);
        m.nodeCount += 1;
        Eigen::VectorXd grown = Eigen::VectorXd::Zero(6 * m.nodeCount);
        grown.head(m.load.size()) = m.load;
        grown(dof) = 0.0;
        grown(virtualDof) = load;
        m.load = grown;
        m.constraints.push_back({dof, {{virtualDof, 1.0}}});
        const cbfem::BucklingResult r = cbfem::linearBuckling(m, 1);
        check(r.ok && !r.factors.empty(), "flambagem: dof amarrado a um no virtual resolve (" + r.message + ")");
        if (r.ok && !r.factors.empty()) {
            near(r.factors.front(), reference, 1e-6, "flambagem: amarrar a um no virtual nao muda o fator");
            check(r.referenceInternal(dof) == 0.0, "flambagem: a forca interna do dof dependente passa ao independente");
        }
    }

    // deslocamento imposto passado por restricao vale o mesmo que imposto direto
    std::vector<int> right;
    for (int i = 0; i < plain.nodeCount; ++i) {
        if (plain.load(6 * i) < 0.0) {
            right.push_back(6 * i);
        }
    }
    const auto shortened = [&](bool tied) {
        cbfem::AnalysisModel m = compressedPlate();
        std::vector<std::pair<int, double>> keep;
        for (const auto &[dof, value] : m.prescribed) {
            keep.emplace_back(dof, value);
        }
        for (int i = 0; i < m.nodeCount; ++i) {
            if (m.load(6 * i) > 0.0) {
                keep.emplace_back(6 * i, 0.0);   // borda esquerda presa
            }
        }
        m.load.resize(0);
        for (std::size_t k = 0; k < right.size(); ++k) {
            if (!tied || k == 0) {
                keep.emplace_back(right[k], -0.01);
            } else {
                m.constraints.push_back({right[k], {{right[0], 1.0}}});
            }
        }
        m.prescribed = keep;
        return cbfem::linearBuckling(m, 1);
    };
    const cbfem::BucklingResult direct = shortened(false), tied = shortened(true);
    check(direct.ok && tied.ok && !direct.factors.empty() && !tied.factors.empty(), "flambagem: encurtamento imposto resolve (" + direct.message + tied.message + ")");
    if (!direct.factors.empty() && !tied.factors.empty()) {
        near(tied.factors.front(), direct.factors.front(), 1e-6, "flambagem: imposto por restricao = imposto direto");
    }

    // entradas invalidas sao recusadas com a mensagem certa
    cbfem::AnalysisModel twice = compressedPlate();
    twice.constraints = {{0, {{6, 1.0}}}, {0, {{12, 1.0}}}};
    check(cbfem::linearBuckling(twice, 1).message == "restricao linear invalida", "flambagem: dof dependente duas vezes e recusado");
    cbfem::AnalysisModel onDependent = compressedPlate();
    onDependent.constraints = {{0, {{6, 1.0}}}};
    onDependent.prescribed.emplace_back(0, 0.0);
    const cbfem::BucklingResult rejected = cbfem::linearBuckling(onDependent, 1);
    check(!rejected.ok && rejected.message == "restricao fora do modelo", "flambagem: deslocamento imposto em dof dependente e recusado (" + rejected.message + ")");
}

int main(int argc, char **argv)
{
    if (argc > 1 && std::strcmp(argv[1], "--custo") == 0) {
        costStudy();
        return 0;
    }
    const std::vector<std::pair<const char *, void (*)()>> groups = {
        {"lobatto", lobattoIntegratesPolynomials},
        {"paralelo", parallelAssembly},
        {"retorno", returnMappingAgainstSubincrements},
        {"tangente-material", materialTangentAgainstFiniteDifferences},
        {"elastico", elasticElementMatchesFemCore},
        {"tangente-elemento", elementTangentAgainstFiniteDifferences},
        {"patch", patchTests},
        {"espessura", plasticBendingThroughThickness},
        {"regras", thicknessRules},
        {"flexao-plano", pureBendingInPlane},
        {"balanco", cantileverInPlane},
        {"furo", [] { plateWithHole(1); }},
        {"furo-fino", [] { plateWithHole(2); }},   // lento: so quando pedido
        {"mindlin", mindlinPlates},
        {"iteracao-local", localIterationRobustness},
        {"rbe3", rbe3Coupling},
        {"travamento", shearLocking},
        {"flambagem", linearBucklingPlates},
        {"flambagem-limites", bucklingLimits},
    };
    for (const auto &[name, run] : groups) {
        if (argc > 1 ? std::strcmp(argv[1], name) != 0 : std::strcmp(name, "furo-fino") == 0) {
            continue;
        }
        const auto begin = std::chrono::steady_clock::now();
        run();
        std::printf("[tempo]  grupo %s: %.1f s\n", name, std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
        std::fflush(stdout);
    }
    std::printf("\n%d falha(s)\n", failures);
    return failures ? 1 : 0;
}
