#include "coupling.h"

#include <Eigen/Eigenvalues>

#include <cmath>
#include <map>

namespace cbfem {

namespace {

Eigen::Matrix3d skew(const fem::Vec3 &v)
{
    Eigen::Matrix3d m;
    m << 0.0, -v.z(), v.y(), v.z(), 0.0, -v.x(), -v.y(), v.x(), 0.0;
    return m;
}

} // namespace

std::vector<LinearConstraint> rbe3Constraints(int reference, const fem::Vec3 &point, const std::vector<int> &nodes,
                                              const std::vector<fem::Vec3> &positions, const std::vector<double> &weights)
{
    double total = 0.0;
    for (const double w : weights) {
        total += w;
    }
    if (nodes.empty() || nodes.size() != weights.size() || !(std::abs(total) > 0.0)) {
        return {};
    }
    for (const int n : nodes) {
        if (n < 0 || static_cast<std::size_t>(n) >= positions.size() || n == reference) {
            return {};
        }
    }
    fem::Vec3 centre = fem::Vec3::Zero();
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        centre += weights[i] / total * positions[static_cast<std::size_t>(nodes[i])];
    }
    Eigen::Matrix3d inertia = Eigen::Matrix3d::Zero();
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const Eigen::Matrix3d r = skew(positions[static_cast<std::size_t>(nodes[i])] - centre);
        inertia += weights[i] / total * r.transpose() * r;
    }
    // separa as direcoes em que os nos definem o giro (A) das que nao definem (N: media dos giros nodais)
    const Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> eigen(inertia);
    Eigen::Matrix3d regular = Eigen::Matrix3d::Zero(), singular = Eigen::Matrix3d::Zero();
    const double threshold = 1e-9 * eigen.eigenvalues().maxCoeff();
    for (int k = 0; k < 3; ++k) {
        const fem::Vec3 v = eigen.eigenvectors().col(k);
        if (eigen.eigenvalues()(k) > threshold && eigen.eigenvalues()(k) > 0.0) {
            regular += v * v.transpose() / eigen.eigenvalues()(k);
        } else {
            singular += v * v.transpose();
        }
    }
    const Eigen::Matrix3d arm = skew(point - centre);
    std::array<std::map<int, double>, 6> rows;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const double w = weights[i] / total;
        const Eigen::Matrix3d r = skew(positions[static_cast<std::size_t>(nodes[i])] - centre);
        const Eigen::Matrix3d turnByTranslation = w * regular * r, turnByRotation = w * singular;
        const Eigen::Matrix3d moveByTranslation = w * Eigen::Matrix3d::Identity() - arm * turnByTranslation, moveByRotation = -arm * turnByRotation;
        for (int a = 0; a < 3; ++a) {
            for (int b = 0; b < 3; ++b) {
                rows[static_cast<std::size_t>(a)][6 * nodes[i] + b] += moveByTranslation(a, b);
                rows[static_cast<std::size_t>(a)][6 * nodes[i] + 3 + b] += moveByRotation(a, b);
                rows[static_cast<std::size_t>(3 + a)][6 * nodes[i] + b] += turnByTranslation(a, b);
                rows[static_cast<std::size_t>(3 + a)][6 * nodes[i] + 3 + b] += turnByRotation(a, b);
            }
        }
    }
    std::vector<LinearConstraint> out;
    for (int d = 0; d < 6; ++d) {
        LinearConstraint c;
        c.dependent = 6 * reference + d;
        for (const auto &[dof, weight] : rows[static_cast<std::size_t>(d)]) {
            if (std::abs(weight) > 1e-14) {
                c.terms.emplace_back(dof, weight);
            }
        }
        if (c.terms.empty()) {
            c.terms.emplace_back(6 * nodes.front() + d, 0.0);   // o motor exige ao menos um termo
        }
        out.push_back(std::move(c));
    }
    return out;
}

std::vector<std::pair<int, double>> segmentWeights(const std::vector<Eigen::Vector2d> &local, const std::vector<std::array<int, 4>> &quads,
                                                   const Eigen::Vector2d &from, const Eigen::Vector2d &to, int subintervals)
{
    static const double corner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    const auto shape = [&](const std::array<int, 4> &quad, const Eigen::Vector2d &p, double *n) {
        Eigen::Vector2d natural = Eigen::Vector2d::Zero();
        for (int iteration = 0; iteration < 30; ++iteration) {
            Eigen::Vector2d residual = -p;
            Eigen::Matrix2d jacobian = Eigen::Matrix2d::Zero();
            for (int i = 0; i < 4; ++i) {
                const double a = 1.0 + corner[i][0] * natural.x(), b = 1.0 + corner[i][1] * natural.y();
                const Eigen::Vector2d &x = local[static_cast<std::size_t>(quad[static_cast<std::size_t>(i)])];
                residual += 0.25 * a * b * x;
                jacobian.col(0) += 0.25 * corner[i][0] * b * x;
                jacobian.col(1) += 0.25 * corner[i][1] * a * x;
            }
            const Eigen::Vector2d step = jacobian.fullPivLu().solve(residual);
            natural -= step;
            if (!natural.allFinite() || natural.cwiseAbs().maxCoeff() > 10.0) {
                return false;
            }
            if (step.norm() < 1e-12) {
                break;
            }
        }
        if (natural.cwiseAbs().maxCoeff() > 1.0 + 1e-8) {
            return false;
        }
        for (int i = 0; i < 4; ++i) {
            n[i] = 0.25 * (1.0 + corner[i][0] * natural.x()) * (1.0 + corner[i][1] * natural.y());
        }
        return true;
    };
    std::map<int, double> total;
    const double g = 0.5 / std::sqrt(3.0);
    for (int s = 0; s < subintervals; ++s) {
        for (const double offset : {0.5 - g, 0.5 + g}) {
            const Eigen::Vector2d p = from + (s + offset) / subintervals * (to - from);
            bool found = false;
            for (const auto &quad : quads) {
                double n[4];
                if (shape(quad, p, n)) {
                    for (int i = 0; i < 4; ++i) {
                        total[quad[static_cast<std::size_t>(i)]] += n[i] * 0.5 / subintervals;
                    }
                    found = true;
                    break;
                }
            }
            if (!found) {
                return {};
            }
        }
    }
    std::vector<std::pair<int, double>> out;
    for (const auto &[node, weight] : total) {
        if (std::abs(weight) > 1e-12) {
            out.emplace_back(node, weight);
        }
    }
    return out;
}

} // namespace cbfem
