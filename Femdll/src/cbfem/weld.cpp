#include "weld.h"

#include <cmath>

namespace cbfem {

WeldLaw weldLaw(double throat, double youngs, double poisson, double limit, double shearFactor)
{
    WeldLaw law;
    law.throat = throat;
    law.normalStiffness = youngs / throat;
    law.shearStiffness = youngs / (2.0 * (1.0 + poisson)) / throat;
    law.limit = limit;
    law.shearFactor = shearFactor;
    return law;
}

namespace {

Eigen::Matrix3d skew(const fem::Vec3 &r)
{
    Eigen::Matrix3d s;
    s << 0.0, -r.z(), r.y(), r.z(), 0.0, -r.x(), -r.y(), r.x(), 0.0;
    return s;
}

} // namespace

WeldElement::WeldElement(int nodeA, int nodeB, const fem::Vec3 &offsetA, const fem::Vec3 &offsetB, const fem::Vec3 &normal,
                         const fem::Vec3 &longitudinal, double length, const WeldLaw &law)
    : m_ground(nodeA < 0), m_law(law), m_area(law.throat * length)
{
    const fem::Vec3 n = normal.normalized();
    const fem::Vec3 l = (longitudinal - longitudinal.dot(n) * n).normalized();
    Eigen::Matrix3d rotation;
    rotation.row(0) = n;
    rotation.row(1) = l.cross(n);
    rotation.row(2) = l;
    for (int node : {nodeA, nodeB}) {
        if (node < 0) {
            continue;
        }
        for (int d = 0; d < 6; ++d) {
            dofs.push_back(6 * node + d);
        }
    }
    m_b = Eigen::MatrixXd::Zero(3, static_cast<int>(dofs.size()));
    // u no ponto = u + theta x r = u - skew(r) theta
    int column = 0;
    if (!m_ground) {
        m_b.block<3, 3>(0, column) = -rotation;
        m_b.block<3, 3>(0, column + 3) = rotation * skew(offsetA);
        column += 6;
    }
    m_b.block<3, 3>(0, column) = rotation;
    m_b.block<3, 3>(0, column + 3) = -rotation * skew(offsetB);
}

void WeldElement::ignoreRotationAbout(const fem::Vec3 &axis)
{
    if (m_ground) {
        return;
    }
    const fem::Vec3 a = axis.normalized();
    const Eigen::Matrix3d keep = Eigen::Matrix3d::Identity() - a * a.transpose();
    m_b.block<3, 3>(0, 3) = m_b.block<3, 3>(0, 3) * keep;
}

void WeldElement::evaluate(const Eigen::VectorXd &u, const Stage &, ElementEvaluation &out)
{
    const Eigen::Vector3d k(m_law.normalStiffness, m_law.shearStiffness, m_law.shearStiffness);
    const Eigen::Vector3d p(1.0, m_law.shearFactor, m_law.shearFactor);
    const Eigen::Vector3d relative = m_b * u;
    const Eigen::Vector3d trial = k.cwiseProduct(relative - m_plastic);
    const double yield = m_law.limit + m_law.hardening * m_equivalent;
    const auto equivalentStress = [&](const Eigen::Vector3d &t) { return std::sqrt(t.dot(p.cwiseProduct(t))); };

    Eigen::Matrix3d tangent = k.asDiagonal();
    m_trialPlastic = m_plastic;
    m_trialEquivalent = m_equivalent;
    m_stress = trial;
    out.converged = true;
    // segunda superficie (EN 1993-1-8, 4.5.3.2): |sigma| <= normalLimit. Metrica elastica diagonal: a projecao sai por casos
    const double cap = m_law.normalLimit;
    const bool overCap = cap > 0.0 && std::abs(trial(0)) > cap;
    const auto plasticPart = [&](const Eigen::Vector3d &stress) {
        const Eigen::Vector3d increment = (trial - stress).cwiseQuotient(k);
        m_stress = stress;
        m_trialPlastic = m_plastic + increment;
        m_trialEquivalent = m_equivalent + std::sqrt(increment.cwiseProduct(increment).dot(p.cwiseInverse())) / m_law.throat;
    };
    const Eigen::Vector3d clipped(overCap ? std::copysign(cap, trial(0)) : trial(0), trial(1), trial(2));
    if (overCap && equivalentStress(clipped) <= yield) {   // so o limite normal ativo
        plasticPart(clipped);
        tangent(0, 0) = 0.0;
    } else if (equivalentStress(trial) > yield * (1.0 + 1e-12)) {
        // projecao: t_i = t_i^tentativa / (1 + dg k_i p_i); encruamento linear em dg Y / a
        const auto stressAt = [&](double dg) {
            return Eigen::Vector3d(trial.cwiseQuotient(Eigen::Vector3d::Ones() + dg * k.cwiseProduct(p)));
        };
        const auto residual = [&](double dg) {
            const double q = equivalentStress(stressAt(dg));
            return q - yield - m_law.hardening * dg * q / m_law.throat;
        };
        double low = 0.0, high = 1.0 / k.maxCoeff();
        for (int i = 0; i < 200 && residual(high) > 0.0; ++i) {
            high *= 2.0;
        }
        for (int i = 0; i < 200 && high - low > 1e-15 * high; ++i) {
            const double mid = 0.5 * (low + high);
            (residual(mid) > 0.0 ? low : high) = mid;
        }
        const double dg = 0.5 * (low + high);
        m_stress = stressAt(dg);
        const double q = equivalentStress(m_stress);
        const Eigen::Vector3d flow = p.cwiseProduct(m_stress);
        m_trialPlastic = m_plastic + dg * flow;
        m_trialEquivalent = m_equivalent + dg * q / m_law.throat;
        // tangente consistente
        const Eigen::Vector3d a = k.cwiseQuotient(Eigen::Vector3d::Ones() + dg * k.cwiseProduct(p));
        const Eigen::Vector3d an = a.cwiseProduct(flow);
        // dq = n.dt / q e d(dg q / a) fecham o termo de encruamento
        const double h = m_law.hardening / m_law.throat;
        const double extra = h * q * q / std::max(1.0 - h * dg, 1e-12);
        tangent = Eigen::Matrix3d(a.asDiagonal()) - an * an.transpose() / (flow.dot(an) + extra);
        out.converged = std::isfinite(dg);
        if (cap > 0.0 && std::abs(m_stress(0)) > cap) {   // canto: as duas superficies ativas
            const Eigen::Vector2d shear(trial(1), trial(2));
            const double radius = std::sqrt(std::max(yield * yield - cap * cap, 0.0) / m_law.shearFactor);
            const Eigen::Vector2d direction = shear.normalized();
            const Eigen::Vector2d returned = radius * direction;
            plasticPart({std::copysign(cap, trial(0)), returned.x(), returned.y()});
            tangent.setZero();
            if (shear.norm() > 0.0) {
                tangent.block<2, 2>(1, 1) = k(1) * radius / shear.norm() * (Eigen::Matrix2d::Identity() - direction * direction.transpose());
            }
        }
    }
    out.force = m_area * m_b.transpose() * m_stress;
    out.tangent = m_area * m_b.transpose() * tangent * m_b;
    out.limitRatio = m_trialEquivalent / m_law.strainLimit;
    out.strainIncrementRatio = 0.0;
}

void WeldElement::commit()
{
    m_plastic = m_trialPlastic;
    m_equivalent = m_trialEquivalent;
}

} // namespace cbfem
