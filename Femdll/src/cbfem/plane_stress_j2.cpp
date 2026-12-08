#include "plane_stress_j2.h"

#include <cmath>

// Retorno projetado em estado plano (Simo e Taylor): com P tal que sigma' P sigma = (2/3) q^2 (q = von Mises),
//   sigma(dg) = [C^-1 + dg P]^-1 C^-1 sigma_tentativa
//   f(dg)     = (1/2) sigma' P sigma - (1/3) sigma_y(ep_n + dg sqrt(2/3 sigma' P sigma))^2 = 0
// f e decrescente em dg; resolve-se por Newton protegido por bisseccao.
namespace cbfem {

namespace {

Eigen::Matrix3d projection()
{
    Eigen::Matrix3d p;
    p << 2.0, -1.0, 0.0, -1.0, 2.0, 0.0, 0.0, 0.0, 6.0;
    return p / 3.0;
}

struct Point {
    Eigen::Matrix3d e;       // [C^-1 + dg P]^-1
    Eigen::Vector3d stress;
    double xi {0.0};         // sigma' P sigma
    double f {0.0};
    double df {0.0};
};

Point evaluate(const J2Material &m, const Eigen::Matrix3d &compliance, const Eigen::Vector3d &elasticStrain, double ep, double dg)
{
    const Eigen::Matrix3d p = projection();
    Point out;
    out.e = (compliance + dg * p).inverse();
    out.stress = out.e * elasticStrain;
    out.xi = out.stress.dot(p * out.stress);
    const double r = std::sqrt(2.0 * out.xi / 3.0);
    const double sy = m.yield + m.hardening * (ep + dg * r);
    out.f = 0.5 * out.xi - sy * sy / 3.0;
    const Eigen::Vector3d dStress = -out.e * (p * out.stress);
    const double dXi = 2.0 * out.stress.dot(p * dStress);
    const double dr = r > 0.0 ? dXi / (3.0 * r) : 0.0;
    out.df = 0.5 * dXi - (2.0 / 3.0) * sy * m.hardening * (r + dg * dr);
    return out;
}

} // namespace

Eigen::Matrix3d planeStressElasticity(const J2Material &m)
{
    Eigen::Matrix3d c;
    c << 1.0, m.nu, 0.0, m.nu, 1.0, 0.0, 0.0, 0.0, 0.5 * (1.0 - m.nu);
    return c * (m.E / (1.0 - m.nu * m.nu));
}

double vonMisesPlaneStress(const Eigen::Vector3d &s)
{
    return std::sqrt(std::max(0.0, s(0) * s(0) - s(0) * s(1) + s(1) * s(1) + 3.0 * s(2) * s(2)));
}

J2Response integrateJ2(const J2Material &m, const J2State &committed, const Eigen::Vector3d &strain)
{
    J2Response out;
    out.state = committed;
    const Eigen::Matrix3d c = planeStressElasticity(m);
    const Eigen::Vector3d elasticTrial = strain - committed.plasticStrain;
    const Eigen::Vector3d trial = c * elasticTrial;
    const double syOld = m.yield + m.hardening * committed.equivalentPlasticStrain;
    if (vonMisesPlaneStress(trial) <= syOld * (1.0 + 1e-12)) {
        out.stress = trial;
        out.tangent = c;
        return out;
    }
    out.plastic = true;
    const Eigen::Matrix3d compliance = c.inverse();
    const double tolerance = 1e-12 * syOld * syOld;
    double low = 0.0, high = -1.0, dg = 0.0;
    Point point = evaluate(m, compliance, elasticTrial, committed.equivalentPlasticStrain, dg);
    out.converged = false;
    for (int it = 1; it <= 100; ++it) {
        out.iterations = it;
        if (std::abs(point.f) <= tolerance) {
            out.converged = true;
            break;
        }
        if (point.f > 0.0) {
            low = dg;
        } else {
            high = dg;
        }
        double next = point.df < 0.0 ? dg - point.f / point.df : -1.0;
        const bool outside = next <= low || (high >= 0.0 && next >= high);
        if (outside) {
            next = high >= 0.0 ? 0.5 * (low + high) : std::max(2.0 * dg, 1.0 / m.E);
        }
        dg = next;
        point = evaluate(m, compliance, elasticTrial, committed.equivalentPlasticStrain, dg);
    }
    const Eigen::Matrix3d p = projection();
    out.stress = point.stress;
    out.state.plasticStrain = committed.plasticStrain + dg * (p * point.stress);
    out.state.equivalentPlasticStrain = committed.equivalentPlasticStrain + dg * std::sqrt(2.0 * point.xi / 3.0);
    const Eigen::Vector3d n = point.e * (p * point.stress);
    const double beta = 2.0 * point.xi * m.hardening / (3.0 - 2.0 * m.hardening * dg);
    out.tangent = point.e - (n * n.transpose()) / (point.stress.dot(p * n) + beta);
    return out;
}

} // namespace cbfem
