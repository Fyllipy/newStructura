#include "analysis.h"

#include <Eigen/Sparse>
#include <Eigen/SparseLU>

#include <algorithm>
#include <chrono>
#include <cmath>
#ifdef _MSC_VER
#include <execution>
#include <numeric>
#endif

namespace cbfem {

namespace {

double seconds(const std::chrono::steady_clock::time_point &since)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

class Driver {
public:
    Driver(AnalysisModel &model, const SolverSettings &settings, AnalysisResult &result) : m(model), s(settings), r(result) {}

    bool prepare()
    {
        n = 6 * m.nodeCount;
        external = m.load.size() ? m.load : Eigen::VectorXd::Zero(n);
        if (n <= 0 || external.size() != n || !(s.initialIncrement > 0.0) || !(s.minimumIncrement > 0.0) || !(s.characteristicLength > 0.0)) {
            return fail("modelo ou parametros invalidos");
        }
        std::vector<char> used(n, 0), fixed(n, 0);
        dependentOf.assign(n, -1);
        for (std::size_t i = 0; i < m.constraints.size(); ++i) {
            const int dependent = m.constraints[i].dependent;
            if (dependent < 0 || dependent >= n || m.constraints[i].terms.empty()) {
                return fail("restricao linear invalida: dof fora do modelo ou sem termos");
            }
            if (dependentOf[dependent] >= 0) {
                return fail("restricao linear invalida: o mesmo dof e dependente em mais de uma restricao");
            }
            dependentOf[dependent] = static_cast<int>(i);
        }
        for (const auto &constraint : m.constraints) {
            for (const auto &[dof, weight] : constraint.terms) {
                if (dof < 0 || dof >= n || !std::isfinite(weight)) {
                    return fail("restricao linear invalida: termo fora do modelo ou peso nao finito");
                }
                if (dependentOf[dof] >= 0) {
                    return fail("restricao linear invalida: um termo e dependente em outra restricao (sem cadeias)");
                }
            }
        }
        symmetric = true;
        for (const auto &element : m.elements) {
            symmetric = symmetric && element->symmetricTangent();
            if (element->requiresPreloadPhase() && s.preloadIncrements <= 0) {
                return fail("ha protensao e nenhuma fase de protensao (preloadIncrements)");
            }
            for (int dof : element->dofs) {
                if (dof < 0 || dof >= n) {
                    return fail("elemento com grau de liberdade fora do modelo");
                }
                forEachIndependent(dof, [&](int target, double) { used[target] = 1; });
            }
        }
        for (const auto &[dof, value] : m.prescribed) {
            if (dof < 0 || dof >= n) {
                return fail("restricao fora do modelo");
            }
            if (dependentOf[dof] >= 0) {
                return fail("restricao linear invalida: dof dependente tambem tem valor imposto");
            }
            fixed[dof] = 1;
            if (s.control == Control::Displacement && value != 0.0) {
                return fail("controle de deslocamento so aceita restricoes nulas");
            }
        }
        applied = external;
        for (const auto &constraint : m.constraints) {
            for (const auto &[dof, weight] : constraint.terms) {
                external(dof) += weight * applied(constraint.dependent);
            }
            external(constraint.dependent) = 0.0;
        }
        map.assign(n, -1);
        free = 0;
        for (int i = 0; i < n; ++i) {
            if (fixed[i] || dependentOf[i] >= 0) {
                continue;
            }
            if (!used[i]) {
                if (external(i) != 0.0) {
                    return fail("carga em grau de liberdade sem rigidez (mecanismo)");
                }
                continue;
            }
            map[i] = free++;
        }
        if (s.control == Control::Displacement) {
            if (s.controlDofs.empty() || s.controlTarget == 0.0) {
                return fail("controle de deslocamento sem grau de liberdade ou sem alvo");
            }
            for (const auto &[dof, weight] : s.controlDofs) {
                if (dof < 0 || dof >= n || map[dof] < 0 || weight == 0.0) {
                    return fail("grau de liberdade de controle invalido");
                }
            }
        }
        r.usedLu = (s.linearSolver == LinearSolver::Lu);
        return true;
    }

    bool fail(const char *message)
    {
        r.status = AnalysisStatus::InvalidInput;
        r.message = message;
        return false;
    }

    /// Monta forcas internas e tangente reduzida. Devolve false se algum elemento nao convergiu.
    bool assemble(const Eigen::VectorXd &u, const Stage &stage)
    {
        const auto begin = std::chrono::steady_clock::now();
        ++r.assemblies;
        internal.setZero(n);
        magnitude.setZero(n);
        triplets.clear();
        coupling.clear();
        strainRatio = 0.0;
        limitRatio = 0.0;
        bool ok = true;
        evaluate(u, stage);
        for (std::size_t e = 0; e < m.elements.size(); ++e) {   // soma serial, sempre na ordem dos elementos
            const auto &dofs = m.elements[e]->dofs;
            const int size = static_cast<int>(dofs.size());
            const ElementEvaluation &evaluation = evaluations[e];
            ++r.elementEvaluations;
            r.elementFailures += evaluation.converged ? 0 : 1;
            ok = ok && evaluation.converged && evaluation.force.allFinite() && evaluation.tangent.allFinite();
            strainRatio = std::max(strainRatio, evaluation.strainIncrementRatio);
            limitRatio = std::max(limitRatio, evaluation.limitRatio);
            for (int i = 0; i < size; ++i) {
                internal(dofs[i]) += evaluation.force(i);
                magnitude(dofs[i]) += std::abs(evaluation.force(i));
                forEachIndependent(dofs[i], [&](int rowDof, double rowWeight) {
                    const int row = map[rowDof];
                    if (row < 0) {
                        return;
                    }
                    for (int j = 0; j < size; ++j) {
                        const double entry = evaluation.tangent(i, j);
                        if (entry == 0.0) {
                            continue;
                        }
                        forEachIndependent(dofs[j], [&](int columnDof, double columnWeight) {
                            const int column = map[columnDof];
                            const double value = rowWeight * columnWeight * entry;
                            if (value == 0.0) {
                                return;
                            }
                            if (column >= 0) {
                                triplets.emplace_back(row, column, value);
                            } else {
                                coupling.emplace_back(row, columnDof, value);
                            }
                        });
                    }
                });
            }
        }
        dependentInternal.setZero(n);
        for (const auto &constraint : m.constraints) {
            const int dependent = constraint.dependent;
            dependentInternal(dependent) = internal(dependent);
            for (const auto &[dof, weight] : constraint.terms) {
                internal(dof) += weight * internal(dependent);
                magnitude(dof) += std::abs(weight) * magnitude(dependent);
            }
            internal(dependent) = 0.0;
            magnitude(dependent) = 0.0;
        }
        r.assemblySeconds += seconds(begin);
        return ok;
    }

    /// Cada elemento grava so no proprio espaco (`evaluations[e]`, `locals[e]`) e nos proprios membros: nada e compartilhado.
    void evaluate(const Eigen::VectorXd &u, const Stage &stage)
    {
        const std::size_t count = m.elements.size();
        evaluations.resize(count);
        locals.resize(count);
        const auto one = [&](std::size_t e) {
            Element &element = *m.elements[e];
            Eigen::VectorXd &local = locals[e];
            local.resize(static_cast<Eigen::Index>(element.dofs.size()));
            for (std::size_t i = 0; i < element.dofs.size(); ++i) {
                local(static_cast<Eigen::Index>(i)) = u(element.dofs[i]);
            }
            ElementEvaluation &out = evaluations[e];
            out.converged = true;
            out.strainIncrementRatio = 0.0;
            out.limitRatio = 0.0;
            element.evaluate(local, stage, out);
        };
#ifdef _MSC_VER
        if (s.parallelElements) {
            if (order.size() != count) {
                order.resize(count);
                std::iota(order.begin(), order.end(), std::size_t {0});
            }
            std::for_each(std::execution::par, order.begin(), order.end(), one);
            return;
        }
#endif
        for (std::size_t e = 0; e < count; ++e) {
            one(e);
        }
    }

    /// Verdadeiro se `k` tem o padrao de nao zeros ja analisado; senao guarda o novo padrao (sem alocar no caminho rapido).
    bool samePattern(const Eigen::SparseMatrix<double> &k)
    {
        const std::size_t outerLen = static_cast<std::size_t>(k.outerSize() + 1);
        const std::size_t innerLen = static_cast<std::size_t>(k.nonZeros());
        if (patternOuter.size() == outerLen && patternInner.size() == innerLen
            && std::equal(patternOuter.begin(), patternOuter.end(), k.outerIndexPtr())
            && std::equal(patternInner.begin(), patternInner.end(), k.innerIndexPtr())) {
            return true;
        }
        patternOuter.assign(k.outerIndexPtr(), k.outerIndexPtr() + outerLen);
        patternInner.assign(k.innerIndexPtr(), k.innerIndexPtr() + innerLen);
        return false;
    }

    /// Fatora a tangente e resolve para um ou dois lados direitos.
    bool solve(const Eigen::VectorXd &first, Eigen::VectorXd &x, const Eigen::VectorXd *second, Eigen::VectorXd *y)
    {
        if (free == 0) {   // tudo imposto: nada a resolver
            x.resize(0);
            if (second) {
                y->resize(0);
            }
            return true;
        }
        const auto begin = std::chrono::steady_clock::now();
        Eigen::SparseMatrix<double> k(free, free);
        k.setFromTriplets(triplets.begin(), triplets.end());
        bool ok = false;
        if (!r.usedLu) {
            Eigen::SparseMatrix<double> kSym;
            const Eigen::SparseMatrix<double> *mat = &k;
            if (!symmetric) {
                kSym = 0.5 * (k + Eigen::SparseMatrix<double>(k.transpose()));
                mat = &kSym;
            }
            if (!samePattern(*mat)) {
                ldlt.analyzePattern(*mat);
            }
            ldlt.factorize(*mat);
            if (ldlt.info() == Eigen::Success) {
                x = ldlt.solve(first);
                if (second) {
                    *y = ldlt.solve(*second);
                }
                ok = x.allFinite() && (!second || y->allFinite());
            }
            if (!ok && s.linearSolver == LinearSolver::Auto) {
                // Fallback automatico para SparseLU se LDLT nao fatorar (ex.: tangente indefinida/nao simetrica severa)
                r.usedLu = true;
                patternOuter.clear();
                patternInner.clear();
            }
        }
        if (r.usedLu) {
            if (!samePattern(k)) {   // a analise simbolica so e refeita quando o padrao muda
                lu.analyzePattern(k);
            }
            lu.factorize(k);
            if (lu.info() == Eigen::Success) {
                x = lu.solve(first);
                if (second) {
                    *y = lu.solve(*second);
                }
                ok = true;
            }
        }
        r.matrixNonZeros = static_cast<std::size_t>(k.nonZeros());
        r.solveSeconds += seconds(begin);
        return ok && x.allFinite() && (!second || y->allFinite());
    }

    double forceNorm(const Eigen::VectorXd &v) const
    {
        double sum = 0.0;
        for (int i = 0; i < n; ++i) {
            const double value = (i % 6 < 3) ? v(i) : v(i) / s.characteristicLength;
            sum += value * value;
        }
        return std::sqrt(sum);
    }

    double displacementNorm(const Eigen::VectorXd &v) const
    {
        double sum = 0.0;
        for (int i = 0; i < n; ++i) {
            const double value = (i % 6 < 3) ? v(i) : v(i) * s.characteristicLength;
            sum += value * value;
        }
        return std::sqrt(sum);
    }

    /// Chama `visit(dof independente, peso)`: o proprio dof, ou os termos da restricao de que ele depende.
    template <class Visit>
    void forEachIndependent(int dof, Visit &&visit) const
    {
        const int constraint = dependentOf[dof];
        if (constraint < 0) {
            visit(dof, 1.0);
            return;
        }
        for (const auto &[target, weight] : m.constraints[constraint].terms) {
            visit(target, weight);
        }
    }

    double controlValue(const Eigen::VectorXd &u) const
    {
        double value = 0.0;
        for (const auto &[dof, weight] : s.controlDofs) {
            value += weight * u(dof);
        }
        return value;
    }

    struct Attempt {
        bool converged {false};
        bool strainLimited {false};
        int iterations {0};
        double factor {0.0};
        double strainRatio {0.0};
        double limitRatio {0.0};
    };

    /// Um incremento: do estado confirmado (`u`, `factor`) ate `target` (fator de carga ou fracao do controle).
    Attempt attempt(Eigen::VectorXd &u, double factor, double target, const Stage &stage, bool displacementControl)
    {
        Attempt a;
        a.factor = displacementControl ? factor : target;
        const Eigen::VectorXd start = u;
        Eigen::VectorXd rhs(free), du, unit, direction;
        if (displacementControl) {
            rhs.setZero();
        }
        double energy0 = 0.0;
        for (int iteration = 0; iteration <= s.maximumIterations; ++iteration) {
            a.iterations = iteration;
            const bool elementsOk = assemble(u, stage);
            // na primeira iteracao os deslocamentos impostos ainda nao foram aplicados: entram pelo lado direito
            Eigen::VectorXd delta = Eigen::VectorXd::Zero(n);
            bool pending = false;
            for (const auto &[dof, value] : m.prescribed) {
                delta(dof) = a.factor * value - u(dof);
                pending = pending || delta(dof) != 0.0;
            }
            Eigen::VectorXd unbalanced = a.factor * external - internal;
            for (int i = 0; i < n; ++i) {
                if (map[i] >= 0) {
                    rhs(map[i]) = unbalanced(i);
                } else {
                    unbalanced(i) = 0.0;
                }
            }
            for (const auto &t : coupling) {
                rhs(t.row()) -= t.value() * delta(t.col());
            }
            double dFactor = 0.0;
            if (displacementControl) {
                unit.resize(free);
                for (int i = 0; i < n; ++i) {
                    if (map[i] >= 0) {
                        unit(map[i]) = external(i);
                    }
                }
                if (!solve(rhs, du, &unit, &direction)) {
                    return a;
                }
                double cu = 0.0, cd = 0.0;
                for (const auto &[dof, weight] : s.controlDofs) {
                    cu += weight * du(map[dof]);
                    cd += weight * direction(map[dof]);
                }
                if (std::abs(cd) < 1e-300) {
                    return a;
                }
                dFactor = (target * s.controlTarget - controlValue(u) - cu) / cd;
                du += dFactor * direction;
            } else if (!solve(rhs, du, nullptr, nullptr)) {
                return a;
            }
            Eigen::VectorXd correction = Eigen::VectorXd::Zero(n);
            for (int i = 0; i < n; ++i) {
                if (map[i] >= 0) {
                    correction(i) = du(map[i]);
                }
            }
            // no controle de deslocamento o lado direito efetivo inclui a variacao do fator de carga
            const double energy = std::abs(displacementControl ? du.dot(rhs + dFactor * unit) : du.dot(rhs));
            if (iteration == 0) {
                energy0 = energy;
            } else if (!pending) {
                const double reference = std::max({forceNorm(a.factor * external), forceNorm(internal), 1e-3 * forceNorm(magnitude), s.loadFloor * forceNorm(external), 1e-9});
                const double step = std::max(displacementNorm(u - start), 1e-12);
                const bool residualOk = forceNorm(unbalanced) <= s.residualTolerance * reference;
                const bool displacementOk = displacementNorm(correction) <= s.displacementTolerance * step;
                const bool energyOk = energy <= s.energyTolerance * std::max(energy0, 1e-300);
                const bool controlOk = !displacementControl
                    || std::abs(target * s.controlTarget - controlValue(u)) <= 1e-8 * std::abs(s.controlTarget);
                const bool noise = s.residualAlone > 0.0 && forceNorm(unbalanced) <= s.residualAlone * s.residualTolerance * reference;
                if (elementsOk && controlOk && (noise || (residualOk && displacementOk && energyOk))) {
                    a.strainRatio = strainRatio;
                    a.limitRatio = limitRatio;
                    a.converged = true;
                    return a;
                }
                // incremento de deformacao muito acima do limite: nao vale a pena insistir
                if (strainRatio > 4.0 * s.maximumStrainIncrementRatio) {
                    a.strainLimited = true;
                    a.strainRatio = strainRatio;
                    return a;
                }
                ++r.iterations;
            }
            for (const auto &[dof, value] : m.prescribed) {
                u(dof) = a.factor * value;
            }
            u += correction;
            for (const auto &constraint : m.constraints) {
                double value = 0.0;
                for (const auto &[dof, weight] : constraint.terms) {
                    value += weight * u(dof);
                }
                u(constraint.dependent) = value;
            }
            a.factor += dFactor;
            if (!u.allFinite()) {
                return a;
            }
        }
        return a;
    }

    /// Uma fase: protensao (fator 0, protensao de 0 a 1) ou carregamento (protensao 1, alvo de 0 a 1).
    bool phase(bool preloading, Eigen::VectorXd &u, double &factor, const StepCallback &onStep)
    {
        const bool displacementControl = !preloading && s.control == Control::Displacement;
        const double nominal = preloading ? 1.0 / s.preloadIncrements : s.initialIncrement;
        const double largest = preloading ? nominal : std::max(s.maximumIncrement, s.initialIncrement);
        const double end = preloading ? 1.0 : std::max(1.0, s.extent);
        double reached = 0.0, increment = nominal;
        while (reached < end - 1e-12) {
            const double target = std::min(end, reached + increment);
            const double preload = preloading ? target : 1.0;
            Eigen::VectorXd trial = u;
            Attempt a = attempt(trial, factor, preloading ? 0.0 : target, Stage {preload, preloading}, displacementControl);
            const bool tooLarge = a.strainLimited || (a.converged && a.strainRatio > s.maximumStrainIncrementRatio);
            if (a.converged && !tooLarge && !preloading && s.refine && 0.5 * increment >= s.minimumIncrement
                && s.refine(a.factor, displacementControl ? controlValue(trial) : 0.0, internal)) {
                increment *= 0.5;   // nada foi confirmado: o mesmo passo e refeito menor
                continue;
            }
            if (a.converged && !tooLarge) {
                for (auto &element : m.elements) {
                    element->commit();
                }
                u = trial;
                factor = a.factor;
                reached = target;
                r.u = u;
                r.internal = internal;
                r.factor = factor;
                r.constraintForce.setZero(n);
                for (const auto &constraint : m.constraints) {
                    r.constraintForce(constraint.dependent) = factor * applied(constraint.dependent) - dependentInternal(constraint.dependent);
                }
                const StepRecord record {factor, preload, displacementControl ? controlValue(u) : 0.0, a.iterations, a.strainRatio, a.limitRatio};
                r.steps.push_back(record);
                if (onStep && !onStep(record, u, internal)) {
                    r.status = AnalysisStatus::StoppedByCallback;
                    return false;
                }
                double grow = a.iterations <= 4 ? 1.5 : (a.iterations >= 10 ? 0.7 : 1.0);
                if (a.strainRatio > 0.0) {
                    grow = std::min(grow, 0.9 * s.maximumStrainIncrementRatio / a.strainRatio);
                }
                // um passo aceito nunca encolhe abaixo do incremento minimo; a protensao nao encolhe depois de aceita
                increment = std::clamp(increment * std::max(grow, preloading ? 1.0 : 0.25), s.minimumIncrement, largest);
                if (static_cast<int>(r.steps.size()) >= s.maximumSteps && reached < end - 1e-12) {
                    r.status = AnalysisStatus::StoppedNoConvergence;
                    r.message = "numero maximo de passos atingido";
                    return false;
                }
            } else {
                ++r.cutbacks;
                increment *= tooLarge ? std::clamp(0.9 * s.maximumStrainIncrementRatio / a.strainRatio, 0.1, 0.5) : 0.5;
                if (increment < s.minimumIncrement) {
                    r.status = AnalysisStatus::StoppedNoConvergence;
                    r.message = tooLarge ? "incremento de deformacao acima do limite no menor passo" : "sem convergencia no menor passo";
                    return false;
                }
            }
        }
        return true;
    }

    AnalysisModel &m;
    const SolverSettings &s;
    AnalysisResult &r;
    int n {0}, free {0};
    bool symmetric {true};
    std::vector<int> map, dependentOf;
    Eigen::VectorXd external, applied, internal, dependentInternal, magnitude;
    std::vector<Eigen::Triplet<double>> triplets, coupling;   // coupling: (linha livre, dof restrito)
    std::vector<ElementEvaluation> evaluations;
    std::vector<Eigen::VectorXd> locals;
    std::vector<std::size_t> order;
    Eigen::SparseLU<Eigen::SparseMatrix<double>> lu;          // um dos dois e usado (r.usedLu)
    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> ldlt;
    std::vector<int> patternOuter, patternInner;
    double strainRatio {0.0}, limitRatio {0.0};
};

} // namespace

AnalysisResult analyze(AnalysisModel &model, const SolverSettings &settings, const StepCallback &onStep)
{
    AnalysisResult result;
    Driver driver(model, settings, result);
    if (!driver.prepare()) {
        return result;
    }
    Eigen::VectorXd u = Eigen::VectorXd::Zero(driver.n);
    result.u = u;
    result.internal = u;
    double factor = 0.0;
    if (settings.preloadIncrements > 0 && !driver.phase(true, u, factor, onStep)) {
        return result;
    }
    if (driver.phase(false, u, factor, onStep)) {
        result.status = AnalysisStatus::Completed;
    }
    return result;
}

} // namespace cbfem
