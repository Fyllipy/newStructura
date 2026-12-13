#include "buckling.h"

#include <Eigen/Sparse>

#include <algorithm>
#include <cmath>

namespace cbfem {

namespace {

using Sparse = Eigen::SparseMatrix<double>;

struct Condensed {
    Sparse map;              ///< u = map q + particular
    Eigen::VectorXd particular;
};

/// Colunas: dofs independentes, nao impostos, com rigidez. Os dependentes saem das restricoes.
bool condense(const AnalysisModel &m, double factor, Condensed &out, std::string &message)
{
    const int n = 6 * m.nodeCount;
    std::vector<int> dependentOf(static_cast<std::size_t>(n), -1);
    std::vector<char> used(static_cast<std::size_t>(n), 0), fixed(static_cast<std::size_t>(n), 0);
    for (std::size_t i = 0; i < m.constraints.size(); ++i) {
        const int d = m.constraints[i].dependent;
        if (d < 0 || d >= n || dependentOf[static_cast<std::size_t>(d)] >= 0) {
            message = "restricao linear invalida";
            return false;
        }
        dependentOf[static_cast<std::size_t>(d)] = static_cast<int>(i);
    }
    out.particular = Eigen::VectorXd::Zero(n);
    for (const auto &[dof, value] : m.prescribed) {
        if (dof < 0 || dof >= n || dependentOf[static_cast<std::size_t>(dof)] >= 0) {
            message = "restricao fora do modelo";
            return false;
        }
        fixed[static_cast<std::size_t>(dof)] = 1;
        out.particular(dof) = factor * value;
    }
    for (const auto &element : m.elements) {
        for (const int dof : element->dofs) {
            if (dof < 0 || dof >= n) {
                message = "elemento com grau de liberdade fora do modelo";
                return false;
            }
            const int c = dependentOf[static_cast<std::size_t>(dof)];
            if (c < 0) {
                used[static_cast<std::size_t>(dof)] = 1;
            } else {
                for (const auto &term : m.constraints[static_cast<std::size_t>(c)].terms) {
                    used[static_cast<std::size_t>(term.first)] = 1;
                }
            }
        }
    }
    std::vector<int> column(static_cast<std::size_t>(n), -1);
    int free = 0;
    std::vector<Eigen::Triplet<double>> triplets;
    for (int i = 0; i < n; ++i) {
        const std::size_t k = static_cast<std::size_t>(i);
        if (used[k] && !fixed[k] && dependentOf[k] < 0) {
            triplets.emplace_back(i, free, 1.0);
            column[k] = free++;
        }
    }
    for (const auto &constraint : m.constraints) {
        for (const auto &[dof, weight] : constraint.terms) {
            out.particular(constraint.dependent) += weight * out.particular(dof);
            if (column[static_cast<std::size_t>(dof)] >= 0) {
                triplets.emplace_back(constraint.dependent, column[static_cast<std::size_t>(dof)], weight);
            }
        }
    }
    out.map.resize(n, free);
    out.map.setFromTriplets(triplets.begin(), triplets.end());
    return free > 0;
}

} // namespace

BucklingResult linearBuckling(AnalysisModel &model, int count, double referenceFactor, double preload)
{
    BucklingResult out;
    const int n = 6 * model.nodeCount;
    Condensed c;
    if (count <= 0 || n <= 0 || (model.load.size() && model.load.size() != n) || !condense(model, referenceFactor, c, out.message)) {
        if (out.message.empty()) {
            out.message = "modelo ou parametros invalidos";
        }
        return out;
    }
    const int free = static_cast<int>(c.map.cols());
    const Eigen::VectorXd load = model.load.size() ? Eigen::VectorXd(referenceFactor * model.load) : Eigen::VectorXd::Zero(n);
    const Sparse transposed = c.map.transpose();

    // estado de referencia: Newton (o contato e os parafusos podem mudar de rigidez)
    Eigen::VectorXd q = Eigen::VectorXd::Zero(free);
    Sparse stiffness;
    Eigen::SimplicialLDLT<Sparse> ldlt;
    ElementEvaluation evaluation;
    Eigen::VectorXd local;
    bool converged = false;
    for (int iteration = 0; iteration < 30; ++iteration) {
        const Eigen::VectorXd u = c.map * q + c.particular;
        Eigen::VectorXd internal = Eigen::VectorXd::Zero(n);
        std::vector<Eigen::Triplet<double>> triplets;
        for (auto &element : model.elements) {
            const int size = static_cast<int>(element->dofs.size());
            local.resize(size);
            for (int i = 0; i < size; ++i) {
                local(i) = u(element->dofs[i]);
            }
            evaluation.converged = true;
            element->evaluate(local, Stage {preload, false}, evaluation);
            if (!evaluation.converged || !evaluation.force.allFinite()) {
                out.message = "estado de referencia: um elemento nao convergiu";
                return out;
            }
            for (int i = 0; i < size; ++i) {
                internal(element->dofs[i]) += evaluation.force(i);
                for (int j = 0; j < size; ++j) {
                    triplets.emplace_back(element->dofs[i], element->dofs[j], evaluation.tangent(i, j));
                }
            }
        }
        Sparse full(n, n);
        full.setFromTriplets(triplets.begin(), triplets.end());
        stiffness = transposed * full * c.map;
        stiffness = Sparse(0.5 * (stiffness + Sparse(stiffness.transpose())));
        const Eigen::VectorXd residual = transposed * (load - internal);
        out.referenceInternal = internal;
        for (const auto &constraint : model.constraints) {
            for (const auto &[dof, weight] : constraint.terms) {
                out.referenceInternal(dof) += weight * internal(constraint.dependent);
            }
            out.referenceInternal(constraint.dependent) = 0.0;
        }
        if (iteration > 0 && residual.norm() <= 1e-6 * std::max((transposed * internal).norm() + (transposed * load).norm(), 1e-9)) {
            converged = true;
            break;
        }
        ldlt.compute(stiffness);
        if (ldlt.info() != Eigen::Success) {
            out.message = "rigidez do estado de referencia singular (mecanismo)";
            return out;
        }
        const Eigen::VectorXd step = ldlt.solve(residual);
        q += step;
        // em referencias autoequilibradas as forcas sao so ruido: a correcao desprezivel encerra
        if (iteration > 0 && step.norm() <= 1e-10 * std::max((c.map * q + c.particular).norm(), 1e-12)) {
            converged = true;
            break;
        }
    }
    if (!converged) {
        out.message = "estado de referencia nao convergiu (reduza o fator de referencia)";
        return out;
    }
    ldlt.compute(stiffness);
    if (ldlt.info() != Eigen::Success || (ldlt.vectorD().array() <= 0.0).any()) {
        out.message = "rigidez do estado de referencia nao e positiva";
        return out;
    }

    // rigidez geometrica das cascas na ultima avaliacao
    std::vector<Eigen::Triplet<double>> triplets;
    Eigen::MatrixXd geometric;
    for (const auto &element : model.elements) {
        if (!element->geometricStiffness(geometric)) {
            continue;
        }
        const int size = static_cast<int>(element->dofs.size());
        for (int i = 0; i < size; ++i) {
            for (int j = 0; j < size; ++j) {
                if (geometric(i, j) != 0.0) {
                    triplets.emplace_back(element->dofs[i], element->dofs[j], geometric(i, j));
                }
            }
        }
    }
    Sparse full(n, n);
    full.setFromTriplets(triplets.begin(), triplets.end());
    const Sparse b = -(transposed * full * c.map);
    out.ok = true;
    if (b.norm() == 0.0) {
        out.message = "sem tensoes de membrana no estado de referencia";
        return out;
    }

    // B x = mu K x, maiores |mu| por subespaco; lambda = 1 / mu para mu > 0
    const int block = std::min(free, std::max(2 * count + 6, 8));
    Eigen::MatrixXd x(free, block);
    unsigned seed = 12345u;
    for (int j = 0; j < block; ++j) {
        for (int i = 0; i < free; ++i) {
            seed = seed * 1103515245u + 12345u;   // sequencia fixa: resultado reprodutivel
            x(i, j) = static_cast<double>((seed >> 16) & 0x7fffu) / 32767.0 - 0.5;
        }
    }
    double previous = 0.0;
    Eigen::VectorXd mu;
    for (int iteration = 0; iteration < 300; ++iteration) {
        const Eigen::MatrixXd y = ldlt.solve(Eigen::MatrixXd(b * x));
        // ortonormaliza antes do Rayleigh-Ritz para o subespaco nao degenerar
        const Eigen::HouseholderQR<Eigen::MatrixXd> qr(y);
        const Eigen::MatrixXd basis = qr.householderQ() * Eigen::MatrixXd::Identity(free, block);
        const Eigen::MatrixXd kr = basis.transpose() * (stiffness * basis);
        const Eigen::MatrixXd br = basis.transpose() * (b * basis);
        const Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> ritz(0.5 * (br + br.transpose()), 0.5 * (kr + kr.transpose()));
        if (ritz.info() != Eigen::Success) {
            out.ok = false;
            out.message = "problema de autovalores nao resolvido";
            return out;
        }
        mu = ritz.eigenvalues();   // crescentes
        x = basis * ritz.eigenvectors();
        const double top = mu(block - 1);
        if (iteration > 3 && std::abs(top - previous) <= 1e-6 * std::max(std::abs(top), 1e-30)) {
            break;
        }
        previous = top;
    }
    const double floor = 1e-12 * mu.cwiseAbs().maxCoeff();
    for (int k = block - 1; k >= 0 && static_cast<int>(out.factors.size()) < count; --k) {
        if (!(mu(k) > floor)) {
            break;
        }
        Eigen::VectorXd mode = c.map * x.col(k);
        double largest = 0.0;
        for (int i = 0; i < n; ++i) {
            if (i % 6 < 3) {
                largest = std::max(largest, std::abs(mode(i)));
            }
        }
        if (largest > 0.0) {
            mode /= largest;
        }
        out.factors.push_back(referenceFactor / mu(k));
        out.modes.push_back(std::move(mode));
    }
    if (out.factors.empty()) {
        out.message = "nenhum fator positivo (carregamento sem compressao)";
    }
    return out;
}

} // namespace cbfem
