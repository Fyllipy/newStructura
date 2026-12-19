#include "elements.h"

#include <algorithm>
#include <cmath>

namespace cbfem {

// ---------------------------------------------------------------- casca

ShellElement::ShellElement(const std::array<int, 4> &nodes, const std::array<fem::Vec3, 4> &coordinates, const ShellEpSection &section)
    : m_nodes(nodes), m_frame(fem::shellFrame(coordinates)), m_transform(fem::shellTransform(m_frame)), m_section(section),
      m_cache(shellEpBuildCache(m_frame, section)), m_committed(shellEpInitialState(section)), m_trial(m_committed)
{
    for (int node : nodes) {
        for (int d = 0; d < 6; ++d) {
            dofs.push_back(6 * node + d);
        }
    }
}

void ShellElement::evaluate(const Eigen::VectorXd &u, const Stage &, ElementEvaluation &out)
{
    const fem::Vec24 local = m_transform * u;
    ShellEpResponse r = shellEpEvaluateCached(m_cache, m_section, m_committed, local);
    out.force = m_transform.transpose() * r.force;
    out.tangent = m_transform.transpose() * r.tangent * m_transform;
    out.converged = r.converged;
    out.strainIncrementRatio = r.maxPlasticStrainIncrement / (m_section.material.yield / m_section.material.E);
    m_trialPlastic = r.maxEquivalentPlasticStrain;
    m_trialStress = r.maxEquivalentStress;
    m_trialMembrane = r.maxPrincipalMembraneStrain;
    m_trial = std::move(r.state);
}

bool ShellElement::geometricStiffness(Eigen::MatrixXd &out) const
{
    out = m_transform.transpose() * shellEpGeometricStiffness(m_frame, m_section, m_trial) * m_transform;
    return true;
}

void ShellElement::commit()
{
    m_committed = m_trial;
    m_maxPlastic = m_trialPlastic;
    m_maxStress = m_trialStress;
    m_maxMembrane = m_trialMembrane;
}

// ---------------------------------------------------------------- elo rigido

RigidLinkElement::RigidLinkElement(int master, int slave, const fem::Vec3 &arm, double translationStiffness, double rotationStiffness)
{
    for (const int node : {master, slave}) {
        for (int d = 0; d < 6; ++d) {
            dofs.push_back(6 * node + d);
        }
    }
    // folgas g = B u, com u = [U, Theta, u_S, theta_S]: g_t = u_S - U + [r]x Theta ; g_r = theta_S - Theta
    Eigen::MatrixXd b = Eigen::MatrixXd::Zero(6, 12);
    fem::Mat3 skew;
    skew << 0.0, -arm.z(), arm.y(), arm.z(), 0.0, -arm.x(), -arm.y(), arm.x(), 0.0;
    b.block<3, 3>(0, 0) = -fem::Mat3::Identity();
    b.block<3, 3>(0, 3) = skew;
    b.block<3, 3>(0, 6) = fem::Mat3::Identity();
    b.block<3, 3>(3, 3) = -fem::Mat3::Identity();
    b.block<3, 3>(3, 9) = fem::Mat3::Identity();
    Eigen::VectorXd d(6);
    d << translationStiffness, translationStiffness, translationStiffness, rotationStiffness, rotationStiffness, rotationStiffness;
    m_k = b.transpose() * d.asDiagonal() * b;
}

void RigidLinkElement::evaluate(const Eigen::VectorXd &u, const Stage &, ElementEvaluation &out)
{
    out.force = m_k * u;
    out.tangent = m_k;
}

RotationSpringElement::RotationSpringElement(int nodeA, int nodeB, const fem::Vec3 &axis, double stiffness)
{
    for (const int node : {nodeA, nodeB}) {
        for (int d = 0; d < 6; ++d) {
            dofs.push_back(6 * node + d);
        }
    }
    const fem::Vec3 a = axis.normalized();
    Eigen::MatrixXd b = Eigen::MatrixXd::Zero(1, 12);   // folga = a . (theta_B - theta_A)
    for (int i = 0; i < 3; ++i) {
        b(0, 3 + i) = -a(i);
        b(0, 9 + i) = a(i);
    }
    m_k = stiffness * b.transpose() * b;
}

void RotationSpringElement::evaluate(const Eigen::VectorXd &u, const Stage &, ElementEvaluation &out)
{
    out.force = m_k * u;
    out.tangent = m_k;
}

// ---------------------------------------------------------------- contato

ContactElement::ContactElement(int nodeA, int nodeB, const fem::Vec3 &normal, double initialGap, double stiffness)
    : m_ground(nodeA < 0), m_normal(normal.normalized()), m_gap(initialGap), m_stiffness(stiffness)
{
    for (int node : {nodeA, nodeB}) {
        if (node < 0) {
            continue;
        }
        for (int d = 0; d < 3; ++d) {
            dofs.push_back(6 * node + d);
        }
    }
}

void ContactElement::evaluate(const Eigen::VectorXd &u, const Stage &, ElementEvaluation &out)
{
    const int size = static_cast<int>(dofs.size());
    Eigen::VectorXd b(size);   // d(folga)/du
    if (m_ground) {
        b = m_normal;
    } else {
        b.head<3>() = -m_normal;
        b.tail<3>() = m_normal;
    }
    const double gap = m_gap + b.dot(u);
    const bool closed = gap <= 1e-12;
    m_force = closed ? -m_stiffness * gap : 0.0;
    out.force = -m_force * b;
    out.tangent = Eigen::MatrixXd::Zero(size, size);
    if (closed) {
        out.tangent = m_stiffness * b * b.transpose();
    }
}

// ---------------------------------------------------------------- parafuso

void boltDuctility(double yield, double ultimate, double elongation, double youngs, double &c1, double &c2)
{
    c1 = (ultimate - yield) / (0.25 * elongation * youngs - yield);
    c2 = elongation * youngs / (4.0 * yield);
}

double boltShearStiffnessEn(double diameter, double fub, double tA, double fuA, double tB, double fuB, double e1, double p1)
{
    // EN 1993-1-8, Tabela 6.11 (por parafuso, em N/mm): k11 = 8 d^2 fub / dM16; k12 = 12 kb kt d fu
    constexpr double kDM16 = 16.0;
    const double k11 = 8.0 * diameter * diameter * fub / kDM16;
    const double kbEdge = e1 > 0.0 ? 0.25 * e1 / diameter + 0.5 : 1.25;
    const double kbPitch = p1 > 0.0 ? 0.25 * p1 / diameter + 0.375 : 1.25;
    const double kb = std::min({kbEdge, kbPitch, 1.25});
    const auto bearingStiff = [&](double t, double fu) {
        const double kt = std::min(1.5 * t / kDM16, 2.5);
        return 12.0 * kb * kt * diameter * fu;
    };
    const double k12A = bearingStiff(tA, fuA), k12B = bearingStiff(tB, fuB);
    if (!(k11 > 0.0) || !(k12A > 0.0) || !(k12B > 0.0)) {
        return k11;
    }
    return 1.0 / (1.0 / k11 + 1.0 / k12A + 1.0 / k12B);
}

double concreteWinklerStiffness(double Ec, double nu, double Aeff, double height, double diameter)
{
    // Rigidez superficial de Winkler (N/mm^3): Ec / ((alpha1 + nu) sqrt(Aeff)) * (1 / (h / (0.5 d) + 0.3) + 1), alpha1 = 1.65
    if (!(Ec > 0.0) || !(Aeff > 0.0) || !(diameter > 0.0)) {
        return 0.0;
    }
    const double depthTerm = height > 0.0 ? 1.0 / (height / (0.5 * diameter) + 0.3) + 1.0 : 1.0;
    return Ec / ((1.65 + nu) * std::sqrt(Aeff)) * depthTerm;
}

namespace {

/// Forcas das superficies regradas; sem jacobiana.
BoltResponse surfaces(const BoltLaw &law, double dt, double dv)
{
    BoltResponse out;
    const double ftRd = law.tensionResistance, fvRd = law.shearResistance;
    const bool hasShear = law.shearStiffness > 0.0 && fvRd > 0.0;
    const double ftEl = ftRd / (law.c1 * law.c2 - law.c1 + 1.0);   // eq. 3.5.2
    const double dtEl = ftEl / law.tensionStiffness;               // eq. 3.5.4
    const double dtRd = law.c2 * dtEl;                             // eq. 3.5.5
    const double fvEl = 2.0 / 3.0 * fvRd;                          // eq. 3.5.7
    const double dvEl = hasShear ? fvEl / law.shearStiffness : 1.0;
    const double dvRd = 3.0 * dvEl;                                // eq. 3.5.6
    const double r = 0.4 / 1.4;                                    // figuras 3.6.2 e 3.6.3
    const double tension = std::max(0.0, dt), slip = hasShear ? dv : 0.0;

    const auto shearAt = [&](double s) { return std::pair {dvEl + s * (dvRd - dvEl), fvEl + s * (fvRd - fvEl)}; };   // (desloc., forca)
    const auto tensionAt = [&](double s) { return std::pair {dtEl + s * (dtRd - dtEl), ftEl + s * (ftRd - ftEl)}; };

    if (law.quadratic && hasShear) {
        // NBR 8800:2024, 6.3.3.4. Familia de elipses, como a familia de retas da figura 3.6: no estagio s o alongamento e o deslizamento
        // estao na elipse de eixos Dt(s), Dv(s) e as forcas na de eixos Ft(s), Fv(s). Em s = 1 (razao de deformacao 1) e o circulo da norma.
        // s > 1 so continua o endurecimento para o solver atravessar o limite; o resultado e o interpolado na razao 1.
        constexpr double kBeyond = 2.0;
        const double elastic = std::hypot(tension / dtEl, slip / dvEl);
        if (elastic <= 1.0) {
            out.tension = law.tensionStiffness * tension;
            out.shear = law.shearStiffness * slip;
        } else {
            const auto outside = [&](double s) { return std::hypot(tension / tensionAt(s).first, slip / shearAt(s).first); };
            double s = kBeyond;
            if (outside(kBeyond) < 1.0) {
                double low = 0.0, high = kBeyond;
                for (int i = 0; i < 60; ++i) {
                    const double mid = 0.5 * (low + high);
                    (outside(mid) > 1.0 ? low : high) = mid;
                }
                s = 0.5 * (low + high);
            }
            const double scale = 1.0 / std::max(outside(s), 1.0);
            out.tension = scale * tensionAt(s).second * tension / tensionAt(s).first;
            out.shear = scale * shearAt(s).second * slip / shearAt(s).first;
        }
        out.deformationRatio = std::hypot(tension / dtRd, slip / dvRd);
        out.forceRatio = std::hypot(out.tension / ftRd, out.shear / fvRd);
        return out;
    }

    const double tau0 = tension / dtEl;
    const double sT = std::clamp((tension - dtEl) / (dtRd - dtEl), 0.0, 1.0);
    if (!hasShear) {
        out.tension = tension <= dtEl ? law.tensionStiffness * tension : tensionAt(sT).second;
        out.deformationRatio = tension / dtRd;
    } else if (tension <= dtEl && slip / dvEl + tau0 / 1.4 <= 1.0) {
        // trecho linear
        out.tension = law.tensionStiffness * tension;
        out.shear = law.shearStiffness * slip;
        out.deformationRatio = std::max(tension / dtRd, slip / dvRd + tension / (1.4 * dtRd));
    } else if (tension > dtEl && slip <= r * shearAt(sT).first) {
        // plastificacao em tracao
        out.tension = tensionAt(sT).second;
        out.shear = shearAt(sT).second * slip / shearAt(sT).first;
        out.deformationRatio = std::max(tension / dtRd, slip / dvRd + tension / (1.4 * dtRd));
    } else {
        // interacao: ponto (tau, s) com deslizamento = (1 - tau/1,4) Dv(s) e alongamento = tau Dt(s)
        const auto mismatch = [&](double s) { return (1.0 - (tension / tensionAt(s).first) / 1.4) * shearAt(s).first - slip; };
        double s = 1.0;
        out.deformationRatio = slip / dvRd + tension / (1.4 * dtRd);
        if (mismatch(1.0) > 0.0) {
            double low = 0.0, high = 1.0;
            for (int i = 0; i < 60; ++i) {
                const double mid = 0.5 * (low + high);
                (mismatch(mid) > 0.0 ? high : low) = mid;
            }
            s = 0.5 * (low + high);
        }
        double tau = tension / tensionAt(s).first;
        if (mismatch(1.0) <= 0.0) {
            // alem da superficie ultima: projeta radialmente e mantem o patamar
            tau = (tension / dtRd) / std::max(out.deformationRatio, 1e-300);
        }
        tau = std::clamp(tau, 0.0, 1.0);
        out.tension = tau * tensionAt(s).second;
        out.shear = (1.0 - tau / 1.4) * shearAt(s).second;
    }
    out.forceRatio = out.tension / ftRd;
    if (hasShear) {
        out.forceRatio = std::max(out.forceRatio, out.shear / fvRd + out.tension / (1.4 * ftRd));
    }
    return out;
}

} // namespace

BoltResponse boltResponse(const BoltLaw &law, double elongation, double slip)
{
    BoltResponse out = surfaces(law, elongation, slip);
    // jacobiana por diferencas centrais sobre a lei fechada; nos vertices e a media dos dois lados
    const double ht = 1e-7 * law.tensionResistance / law.tensionStiffness;
    const double hv = law.shearStiffness > 0.0 ? 1e-7 * law.shearResistance / law.shearStiffness : 0.0;
    if (elongation > ht) {
        const BoltResponse a = surfaces(law, elongation + ht, slip), b = surfaces(law, elongation - ht, slip);
        out.jacobian(0, 0) = (a.tension - b.tension) / (2.0 * ht);
        out.jacobian(1, 0) = (a.shear - b.shear) / (2.0 * ht);
    } else if (elongation >= -ht) {
        out.jacobian(0, 0) = law.tensionStiffness;   // no zero, o lado tracionado (a analise parte daqui)
    }
    if (hv > 0.0) {
        const double low = std::max(0.0, slip - hv);
        const BoltResponse a = surfaces(law, elongation, slip + hv), b = surfaces(law, elongation, low);
        out.jacobian(0, 1) = (a.tension - b.tension) / (slip + hv - low);
        out.jacobian(1, 1) = (a.shear - b.shear) / (slip + hv - low);
    }
    return out;
}

BoltElement::BoltElement(const std::vector<int> &headNodes, const std::vector<int> &nutNodes, const fem::Vec3 &axis, const BoltLaw &law,
                         const std::optional<std::array<double, 2>> &shearPlane)
    : m_heads(static_cast<int>(headNodes.size())), m_nuts(static_cast<int>(nutNodes.size())), m_axis(axis.normalized()), m_law(law)
{
    if (shearPlane) {
        m_stride = 6;
        m_lever = *shearPlane;
    }
    for (const auto *set : {&headNodes, &nutNodes}) {
        for (int node : *set) {
            for (int d = 0; d < m_stride; ++d) {
                dofs.push_back(6 * node + d);
            }
        }
    }
}

void BoltElement::evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out)
{
    const int size = static_cast<int>(dofs.size());
    // B: deslocamento relativo (media da cabeca - media da porca)
    Eigen::MatrixXd b = Eigen::MatrixXd::Zero(3, size);
    for (int i = 0; i < m_heads + m_nuts; ++i) {
        const double weight = i < m_heads ? 1.0 / m_heads : -1.0 / m_nuts;
        b.block<3, 3>(0, m_stride * i) = weight * Eigen::Matrix3d::Identity();
        if (m_stride == 6) {   // theta x (h a) = -(h a) x theta; nao entra na parcela axial
            const fem::Vec3 r = m_lever[i < m_heads ? 0 : 1] * m_axis;
            Eigen::Matrix3d skew;
            skew << 0.0, -r.z(), r.y(), r.z(), 0.0, -r.x(), -r.y(), r.x(), 0.0;
            b.block<3, 3>(0, m_stride * i + 3) = -weight * skew;
        }
    }
    const fem::Vec3 relative = b * u;
    const double axial = relative.dot(m_axis);
    const fem::Vec3 transverse = relative - axial * m_axis;
    const double travel = transverse.norm();
    m_slip = travel > 0.0 ? fem::Vec3(transverse / travel) : fem::Vec3::Zero();
    const double slip = m_law.slipGap > 0.0 ? std::max(0.0, travel - m_law.slipGap) : travel;
    const Eigen::Matrix3d along = m_axis * m_axis.transpose();
    const Eigen::Matrix3d across = Eigen::Matrix3d::Identity() - along;

    // alongamento no diagrama que corresponde a uma forca de protensao (inclusive acima do limite elastico)
    const auto elongationFor = [&](double tension) {
        const double elastic = m_law.tensionResistance / (m_law.c1 * m_law.c2 - m_law.c1 + 1.0);
        return tension <= elastic ? tension / m_law.tensionStiffness
                                  : elastic / m_law.tensionStiffness + (tension - elastic) / (m_law.c1 * m_law.tensionStiffness);
    };
    const bool preloading = stage.preloading && m_law.preload > 0.0;
    m_trialLock = m_lock;
    double elongation = axial + m_lock;
    if (preloading) {
        const double target = stage.preload * std::min(m_law.preload, m_law.tensionResistance);
        m_trialLock = elongationFor(target) - axial;
        elongation = axial + m_trialLock;   // forca constante durante o aperto
    }
    m_last = boltResponse(m_law, elongation, slip);
    if (preloading) {
        // a forca nao muda com o deslocamento; a tangente mantem a rigidez da haste (iteracao quase-Newton, sem singularidade)
        m_last.jacobian(0, 0) = m_law.tensionStiffness;
        m_last.jacobian(1, 0) = 0.0;
        m_last.jacobian(0, 1) = 0.0;
    }

    fem::Vec3 force = m_last.tension * m_axis;
    Eigen::Matrix3d k = m_last.jacobian(0, 0) * along;
    if (m_law.shearStiffness > 0.0 && m_law.slipGap > 0.0) {
        // folga: dentro dela so a rigidez numerica; depois, a lei de cisalhamento sobre o deslizamento descontado da folga
        const double regular = kGapRegularization * m_law.shearStiffness;
        const fem::Vec3 e = travel > 0.0 ? fem::Vec3(transverse / travel) : fem::Vec3::Zero();
        const double inside = std::min(travel, m_law.slipGap);
        force += regular * inside * e;
        if (travel < m_law.slipGap) {
            k += regular * across;
        } else {
            k += regular * (m_law.slipGap / travel) * (across - e * e.transpose());
        }
        if (slip > 0.0) {
            force += m_last.shear * e;
            k += m_last.jacobian(0, 1) * m_axis * e.transpose() + m_last.jacobian(1, 0) * e * m_axis.transpose() + m_last.jacobian(1, 1) * e * e.transpose()
                + (m_last.shear / travel) * (across - e * e.transpose());
        }
    } else if (m_law.shearStiffness > 0.0) {
        if (slip > 1e-9 * m_law.shearResistance / m_law.shearStiffness) {
            const fem::Vec3 e = transverse / slip;
            force += m_last.shear * e;
            k += m_last.jacobian(0, 1) * m_axis * e.transpose() + m_last.jacobian(1, 0) * e * m_axis.transpose()
                + m_last.jacobian(1, 1) * e * e.transpose() + (m_last.shear / slip) * (across - e * e.transpose());
        } else {
            force += m_last.jacobian(1, 1) * transverse;
            k += m_last.jacobian(1, 1) * across;
        }
    }
    out.force = b.transpose() * force;
    out.tangent = b.transpose() * k * b;
    out.limitRatio = m_last.deformationRatio;
}

} // namespace cbfem
