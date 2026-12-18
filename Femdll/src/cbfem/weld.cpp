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
    const double cap = m_law.normalLimit;

    if (m_law.bothThroatSides) {
        // EN 1993-1-8, 4.5.3.2: intersecao das duas superficies de escoamento a +45 e -45 graus em torno do eixo longitudinal.
        // Limita ambos os planos simultaneamente (retorno em uma face ou na quina s_n = 0 / s_t = 0).
        constexpr double kInvSqrt2 = 0.70710678118654752440;
        const double b = m_law.shearFactor;
        const auto planeEq = [&](const Eigen::Vector3d &s, double sign) {
            const double sp = (s(0) + sign * s(1)) * kInvSqrt2;
            const double tp = (-sign * s(0) + s(1)) * kInvSqrt2;
            return std::sqrt(sp * sp + b * (tp * tp + s(2) * s(2)));
        };
        const double qPlus = planeEq(trial, 1.0), qMinus = planeEq(trial, -1.0);
        const double qMax = std::max(qPlus, qMinus);
        const double maxNormalTrial = (std::abs(trial(0)) + std::abs(trial(1))) * kInvSqrt2;
        const bool overCap = cap > 0.0 && maxNormalTrial > cap;
        const bool overEq = qMax > yield * (1.0 + 1e-12);
        if (!overEq && !overCap) {
            out.force = m_area * m_b.transpose() * m_stress;
            out.tangent = m_area * m_b.transpose() * tangent * m_b;
            out.limitRatio = m_trialEquivalent / m_law.strainLimit;
            out.strainIncrementRatio = 0.0;
            return;
        }
        const double signEq = (trial(0) * trial(1) >= 0.0) ? -1.0 : 1.0;
        const auto rotation = [&](double s) {
            Eigen::Matrix3d r = Eigen::Matrix3d::Identity();
            r(0, 0) = kInvSqrt2;
            r(0, 1) = s * kInvSqrt2;
            r(1, 0) = -s * kInvSqrt2;
            r(1, 1) = kInvSqrt2;
            return r;
        };
        if (overEq) {
            // 1) Tentativa de retorno em uma unica superficie (a mais violada) com inversa analitica 2x2 + 1x1
            const double cn = 1.0 / k(0), cs = 1.0 / k(1);
            const double cAvg = 0.5 * (cn + cs), cDiff = 0.5 * (cn - cs);
            const double a01 = -signEq * cDiff;
            const Eigen::Matrix3d rEq = rotation(signEq);
            const Eigen::Vector3d eStrain = rEq * (relative - m_plastic);
            const auto solveFace = [&](double dg, Eigen::Matrix3d &eAlg, Eigen::Vector3d &sRot) {
                const double a00 = cAvg + dg, a11 = cAvg + b * dg, a22 = cs + b * dg;
                const double invDet = 1.0 / (a00 * a11 - a01 * a01);
                eAlg.setZero();
                eAlg(0, 0) = a11 * invDet;
                eAlg(1, 1) = a00 * invDet;
                eAlg(0, 1) = eAlg(1, 0) = -a01 * invDet;
                eAlg(2, 2) = 1.0 / a22;
                sRot = eAlg * eStrain;
            };
            const double h = m_law.hardening / m_law.throat;
            double low = 0.0, high = -1.0, dg = 0.0;
            Eigen::Matrix3d eAlg;
            Eigen::Vector3d sRot;
            solveFace(0.0, eAlg, sRot);
            for (int it = 0; it < 60; ++it) {
                const double q = equivalentStress(sRot);
                const double f = q - yield - h * dg * q;
                if (std::abs(f) <= 1e-12 * yield) {
                    break;
                }
                if (f > 0.0) {
                    low = dg;
                } else {
                    high = dg;
                }
                const Eigen::Vector3d flow = p.cwiseProduct(sRot);
                const Eigen::Vector3d ds = -eAlg * flow;
                const double dq = q > 0.0 ? flow.dot(ds) / q : 0.0;
                const double df = dq - h * (q + dg * dq);
                double next = df < 0.0 ? dg - f / df : -1.0;
                if (next <= low || (high >= 0.0 && next >= high)) {
                    next = high >= 0.0 ? 0.5 * (low + high) : std::max(2.0 * dg, 1.0 / k.maxCoeff());
                }
                dg = next;
                solveFace(dg, eAlg, sRot);
            }
            const Eigen::Vector3d sInt = rEq.transpose() * sRot;
            const double qFace = equivalentStress(sRot);
            const double qOther = planeEq(sInt, -signEq);
            if (qOther <= qFace * (1.0 + 1e-10)) {
                // Retorno valido na face (nao violou o outro plano de 45 graus)
                const Eigen::Vector3d flow = p.cwiseProduct(sRot);
                m_stress = sInt;
                m_trialPlastic = m_plastic + rEq.transpose() * (dg * flow);
                m_trialEquivalent = m_equivalent + dg * qFace / m_law.throat;
                const Eigen::Vector3d an = eAlg * flow;
                const double extra = h * qFace * qFace / std::max(1.0 - h * dg, 1e-12);
                const Eigen::Matrix3d tangentRot = eAlg - an * an.transpose() / (flow.dot(an) + extra);
                tangent = rEq.transpose() * tangentRot * rEq;
                out.converged = std::isfinite(dg);
            } else {
                // 2) Ambas as superficies ativas: retorno exato sobre a quina (s_t = 0 ou s_n = 0), onde f+ = f- = sqrt(alpha s_act^2 + b s_l^2) = Y
                const int act = std::abs(trial(0)) >= std::abs(trial(1)) ? 0 : 1;
                const double alpha = 0.5 * (1.0 + b);
                const double kAct = k(act), kL = k(2);
                const double tAct = trial(act), tL = trial(2);
                auto evalCorner = [&](double g, double &sAct, double &sL, double &q) {
                    sAct = tAct / (1.0 + alpha * kAct * g);
                    sL = tL / (1.0 + b * kL * g);
                    q = std::sqrt(alpha * sAct * sAct + b * sL * sL);
                };
                double cLow = 0.0, cHigh = -1.0, cDg = 0.0, sAct = tAct, sL = tL, qC = 0.0;
                evalCorner(0.0, sAct, sL, qC);
                for (int it = 0; it < 60; ++it) {
                    const double f = qC - yield - h * cDg * qC;
                    if (std::abs(f) <= 1e-12 * yield) {
                        break;
                    }
                    if (f > 0.0) {
                        cLow = cDg;
                    } else {
                        cHigh = cDg;
                    }
                    const double aAct = kAct / (1.0 + alpha * kAct * cDg);
                    const double aL = kL / (1.0 + b * kL * cDg);
                    const double dq = qC > 0.0 ? -(alpha * alpha * aAct * sAct * sAct + b * b * aL * sL * sL) / qC : 0.0;
                    const double df = dq - h * (qC + cDg * dq);
                    double next = df < 0.0 ? cDg - f / df : -1.0;
                    if (next <= cLow || (cHigh >= 0.0 && next >= cHigh)) {
                        next = cHigh >= 0.0 ? 0.5 * (cLow + cHigh) : std::max(2.0 * cDg, 1.0 / k.maxCoeff());
                    }
                    cDg = next;
                    evalCorner(cDg, sAct, sL, qC);
                }
                m_stress.setZero();
                m_stress(act) = sAct;
                m_stress(2) = sL;
                m_trialPlastic = m_plastic + (trial - m_stress).cwiseQuotient(k);
                m_trialEquivalent = m_equivalent + cDg * qC / m_law.throat;
                const double aAct = kAct / (1.0 + alpha * kAct * cDg);
                const double aL = kL / (1.0 + b * kL * cDg);
                const double flAct = alpha * sAct, flL = b * sL;
                const double anAct = aAct * flAct, anL = aL * flL;
                const double extra = h * qC * qC / std::max(1.0 - h * cDg, 1e-12);
                const double denom = flAct * anAct + flL * anL + extra;
                tangent.setZero();
                tangent(act, act) = aAct - anAct * anAct / denom;
                tangent(2, 2) = aL - anL * anL / denom;
                tangent(act, 2) = tangent(2, act) = -anAct * anL / denom;
                // Estabilizacao numerica na direcao nula da quina (s = 0): evita matriz singular sem alterar a tensao retornada
                tangent(1 - act, 1 - act) = 1e-4 * k(1 - act);
                out.converged = std::isfinite(cDg);
            }
            if (cap > 0.0) {
                const double sp1 = (m_stress(0) + m_stress(1)) * kInvSqrt2;
                const double sp2 = (m_stress(0) - m_stress(1)) * kInvSqrt2;
                const bool clip1 = std::abs(sp1) > cap;
                const bool clip2 = std::abs(sp2) > cap;
                if (clip1 || clip2) {
                    // Nos dois planos de +-45 graus, |sp1| <= cap e |sp2| <= cap formam o quadrado [-cap, cap]^2
                    const double c1 = clip1 ? std::copysign(cap, sp1) : sp1;
                    const double c2 = clip2 ? std::copysign(cap, sp2) : sp2;
                    m_stress(0) = (c1 + c2) * kInvSqrt2;
                    m_stress(1) = (c1 - c2) * kInvSqrt2;
                    const Eigen::Vector3d inc = (trial - m_stress).cwiseQuotient(k);
                    m_trialPlastic = m_plastic + inc;
                    m_trialEquivalent = m_equivalent + inc.norm() / m_law.throat;
                    const Eigen::Matrix3d r45 = rotation(1.0);
                    Eigen::Matrix3d tRot = r45 * tangent * r45.transpose();
                    if (clip1) {
                        tRot.row(0).setZero();
                        tRot.col(0).setZero();
                        tRot(0, 0) = 1e-4 * k(0);
                    }
                    if (clip2) {
                        tRot.row(1).setZero();
                        tRot.col(1).setZero();
                        tRot(1, 1) = 1e-4 * k(1);
                    }
                    tangent = r45.transpose() * tRot * r45;
                }
            }
        } else if (overCap) {
            // Apenas o teto normal |sigma_perp| <= 0,9 fu / gama M2 ativo nos planos de +-45 graus (quadrado [-cap, cap]^2)
            const double sp1 = (trial(0) + trial(1)) * kInvSqrt2;
            const double sp2 = (trial(0) - trial(1)) * kInvSqrt2;
            const bool clip1 = std::abs(sp1) > cap;
            const bool clip2 = std::abs(sp2) > cap;
            const double c1 = clip1 ? std::copysign(cap, sp1) : sp1;
            const double c2 = clip2 ? std::copysign(cap, sp2) : sp2;
            m_stress(0) = (c1 + c2) * kInvSqrt2;
            m_stress(1) = (c1 - c2) * kInvSqrt2;
            m_stress(2) = trial(2);
            const Eigen::Vector3d inc = (trial - m_stress).cwiseQuotient(k);
            m_trialPlastic = m_plastic + inc;
            m_trialEquivalent = m_equivalent + inc.norm() / m_law.throat;
            const Eigen::Matrix3d r45 = rotation(1.0);
            Eigen::Matrix3d kRot = r45 * Eigen::Matrix3d(k.asDiagonal()) * r45.transpose();
            if (clip1) {
                kRot.row(0).setZero();
                kRot.col(0).setZero();
                kRot(0, 0) = 1e-4 * k(0);
            }
            if (clip2) {
                kRot.row(1).setZero();
                kRot.col(1).setZero();
                kRot(1, 1) = 1e-4 * k(1);
            }
            tangent = r45.transpose() * kRot * r45;
        }
        out.force = m_area * m_b.transpose() * m_stress;
        out.tangent = m_area * m_b.transpose() * tangent * m_b;
        out.limitRatio = m_trialEquivalent / m_law.strainLimit;
        out.strainIncrementRatio = 0.0;
        return;
    }

    // segunda superficie (EN 1993-1-8, 4.5.3.2): |sigma| <= normalLimit. Metrica elastica diagonal: a projecao sai por casos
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
