#include "shell_ep.h"

#include <cmath>

// As matrizes B repetem as de fem_core/shell_q4.cpp (la sao internas ao arquivo). A equivalencia em regime elastico e testada
// elemento a elemento contra fem::shellStiffness (cbfem_tests), para que uma divergencia entre as duas copias apareca.
namespace cbfem {

namespace {

constexpr double kGauss = 0.57735026918962576451;
constexpr double kDrillingFactor = 1.0;
const double kSignR[4] = {-1.0, 1.0, 1.0, -1.0};
const double kSignS[4] = {-1.0, -1.0, 1.0, 1.0};

struct Kin {
    double N[4] {};
    double dNdr[4] {};
    double dNds[4] {};
    double dNdx[4] {};
    double dNdy[4] {};
    Eigen::Matrix2d J {Eigen::Matrix2d::Identity()};
    Eigen::Matrix2d Jinv {Eigen::Matrix2d::Identity()};
    double detJ {1.0};
};

Kin kinematics(const fem::ShellFrame &f, double r, double s)
{
    Kin k;
    for (int i = 0; i < 4; ++i) {
        k.N[i] = 0.25 * (1.0 + kSignR[i] * r) * (1.0 + kSignS[i] * s);
        k.dNdr[i] = 0.25 * kSignR[i] * (1.0 + kSignS[i] * s);
        k.dNds[i] = 0.25 * kSignS[i] * (1.0 + kSignR[i] * r);
    }
    k.J.setZero();
    for (int i = 0; i < 4; ++i) {
        k.J(0, 0) += k.dNdr[i] * f.x[i];
        k.J(0, 1) += k.dNdr[i] * f.y[i];
        k.J(1, 0) += k.dNds[i] * f.x[i];
        k.J(1, 1) += k.dNds[i] * f.y[i];
    }
    k.detJ = k.J.determinant();
    k.Jinv = k.J.inverse();
    for (int i = 0; i < 4; ++i) {
        k.dNdx[i] = k.Jinv(0, 0) * k.dNdr[i] + k.Jinv(0, 1) * k.dNds[i];
        k.dNdy[i] = k.Jinv(1, 0) * k.dNdr[i] + k.Jinv(1, 1) * k.dNds[i];
    }
    return k;
}

using B24 = Eigen::Matrix<double, 3, 24>;
using Ba = Eigen::Matrix<double, 3, 4>;

B24 membraneB(const Kin &k)
{
    B24 b = B24::Zero();
    for (int i = 0; i < 4; ++i) {
        b(0, 6 * i) = k.dNdx[i];
        b(1, 6 * i + 1) = k.dNdy[i];
        b(2, 6 * i) = k.dNdy[i];
        b(2, 6 * i + 1) = k.dNdx[i];
    }
    return b;
}

Ba incompatibleB(const Kin &center, const Kin &k, double r, double s)
{
    const double scale = center.detJ / k.detJ;
    const Eigen::Vector2d dP1 = scale * center.Jinv * Eigen::Vector2d(-2.0 * r, 0.0);
    const Eigen::Vector2d dP2 = scale * center.Jinv * Eigen::Vector2d(0.0, -2.0 * s);
    Ba b = Ba::Zero();
    b(0, 0) = dP1(0);
    b(2, 0) = dP1(1);
    b(0, 1) = dP2(0);
    b(2, 1) = dP2(1);
    b(1, 2) = dP1(1);
    b(2, 2) = dP1(0);
    b(1, 3) = dP2(1);
    b(2, 3) = dP2(0);
    return b;
}

B24 bendingB(const Kin &k)
{
    B24 b = B24::Zero();
    for (int i = 0; i < 4; ++i) {
        b(0, 6 * i + 4) = k.dNdx[i];
        b(1, 6 * i + 3) = -k.dNdy[i];
        b(2, 6 * i + 3) = -k.dNdx[i];
        b(2, 6 * i + 4) = k.dNdy[i];
    }
    return b;
}

Eigen::Matrix<double, 2, 24> shearB(const fem::ShellFrame &f, const Kin &k, double r, double s)
{
    auto covariantRow = [&](double tr, double ts, bool alongR) {
        const Kin t = kinematics(f, tr, ts);
        Eigen::Matrix<double, 1, 24> row = Eigen::Matrix<double, 1, 24>::Zero();
        const double xr = t.J(0, 0), yr = t.J(0, 1), xs = t.J(1, 0), ys = t.J(1, 1);
        for (int i = 0; i < 4; ++i) {
            row(6 * i + 2) = alongR ? t.dNdr[i] : t.dNds[i];
            row(6 * i + 3) = -(alongR ? yr : ys) * t.N[i];
            row(6 * i + 4) = (alongR ? xr : xs) * t.N[i];
        }
        return row;
    };
    Eigen::Matrix<double, 2, 24> nat;
    nat.row(0) = 0.5 * (1.0 + s) * covariantRow(0.0, 1.0, true) + 0.5 * (1.0 - s) * covariantRow(0.0, -1.0, true);
    nat.row(1) = 0.5 * (1.0 + r) * covariantRow(1.0, 0.0, false) + 0.5 * (1.0 - r) * covariantRow(-1.0, 0.0, false);
    return k.Jinv * nat;
}

struct GaussData {
    double w {0.0};
    B24 bm, bb;
    Ba ba;
};

} // namespace

bool lobattoRule(int n, std::vector<double> &points, std::vector<double> &weights)
{
    switch (n) {
    case 3:
        points = {-1.0, 0.0, 1.0};
        weights = {1.0 / 3.0, 4.0 / 3.0, 1.0 / 3.0};
        return true;
    case 5: {
        const double a = std::sqrt(3.0 / 7.0);
        points = {-1.0, -a, 0.0, a, 1.0};
        weights = {0.1, 49.0 / 90.0, 32.0 / 45.0, 49.0 / 90.0, 0.1};
        return true;
    }
    case 7: {
        const double a = std::sqrt(5.0 / 11.0 - (2.0 / 11.0) * std::sqrt(5.0 / 3.0));
        const double b = std::sqrt(5.0 / 11.0 + (2.0 / 11.0) * std::sqrt(5.0 / 3.0));
        const double wa = (124.0 + 7.0 * std::sqrt(15.0)) / 350.0, wb = (124.0 - 7.0 * std::sqrt(15.0)) / 350.0;
        points = {-1.0, -b, -a, 0.0, a, b, 1.0};
        weights = {1.0 / 21.0, wb, wa, 256.0 / 525.0, wa, wb, 1.0 / 21.0};
        return true;
    }
    case 9:
        points = {-1.0, -0.8997579954114602, -0.6771862795107377, -0.3631174638261782, 0.0, 0.3631174638261782, 0.6771862795107377, 0.8997579954114602, 1.0};
        weights = {1.0 / 36.0, 0.1654953615608055, 0.2745387125001617, 0.3464285109730463, 0.3715192743764172, 0.3464285109730463, 0.2745387125001617,
                   0.1654953615608055, 1.0 / 36.0};
        return true;
    default:
        return false;
    }
}

bool thicknessRule(ThicknessRule rule, int n, std::vector<double> &points, std::vector<double> &weights)
{
    switch (rule) {
    case ThicknessRule::Lobatto:
        return lobattoRule(n, points, weights);
    case ThicknessRule::SimpsonHalves: {
        if (n != 5 && n != 9) {
            return false;
        }
        const double h = 2.0 / (n - 1);
        points.resize(n);
        weights.assign(n, 0.0);
        for (int i = 0; i < n; ++i) {
            points[i] = -1.0 + h * i;
        }
        // cada metade tem (n-1)/2 intervalos (numero par), com a regra 1-4-1 em cada par
        for (int first = 0; first + 2 < n; first += 2) {
            weights[first] += h / 3.0;
            weights[first + 1] += 4.0 * h / 3.0;
            weights[first + 2] += h / 3.0;
        }
        return true;
    }
    case ThicknessRule::Midpoint: {
        if (n < 2 || n > 10 || n % 2) {
            return false;
        }
        points.resize(n);
        weights.assign(n, 2.0 / n);
        for (int i = 0; i < n; ++i) {
            points[i] = -1.0 + (2.0 * i + 1.0) / n;
        }
        return true;
    }
    }
    return false;
}

ShellEpState shellEpInitialState(const ShellEpSection &section)
{
    ShellEpState state;
    state.points.assign(static_cast<std::size_t>(4 * section.layers), J2State {});
    state.strain.assign(static_cast<std::size_t>(4 * section.layers), Eigen::Vector3d::Zero());
    return state;
}

fem::Mat24 shellEpGeometricStiffness(const fem::ShellFrame &f, const ShellEpSection &section, const ShellEpState &state)
{
    fem::Mat24 kg = fem::Mat24::Zero();
    std::vector<double> zeta, weight;
    if (!thicknessRule(section.rule, section.layers, zeta, weight) || state.strain.size() != static_cast<std::size_t>(4 * section.layers)) {
        return kg;
    }
    const Eigen::Matrix3d elasticity = section.thickness * planeStressElasticity(section.material);
    int p = 0;
    for (int gr = 0; gr < 2; ++gr) {
        for (int gs = 0; gs < 2; ++gs, ++p) {
            const Kin k = kinematics(f, gr == 0 ? -kGauss : kGauss, gs == 0 ? -kGauss : kGauss);
            Eigen::Vector3d mean = Eigen::Vector3d::Zero();
            for (int l = 0; l < section.layers; ++l) {
                const std::size_t index = static_cast<std::size_t>(p * section.layers + l);
                mean += 0.5 * weight[l] * (state.strain[index] - state.points[index].plasticStrain);
            }
            const Eigen::Vector3d n = elasticity * mean;
            Eigen::Matrix2d stress;
            stress << n(0), n(2), n(2), n(1);
            for (int i = 0; i < 4; ++i) {
                for (int j = 0; j < 4; ++j) {
                    const double value = k.detJ * Eigen::Vector2d(k.dNdx[i], k.dNdy[i]).dot(stress * Eigen::Vector2d(k.dNdx[j], k.dNdy[j]));
                    for (int c = 0; c < 3; ++c) {
                        kg(6 * i + c, 6 * j + c) += value;
                    }
                }
            }
        }
    }
    return kg;
}

ShellEpCache shellEpBuildCache(const fem::ShellFrame &f, const ShellEpSection &section)
{
    ShellEpCache c;
    if (!thicknessRule(section.rule, section.layers, c.zeta, c.weight) || !(section.thickness > 0.0)) {
        return c;
    }
    c.half = 0.5 * section.thickness;
    const Kin center = kinematics(f, 0.0, 0.0);
    const double g = section.material.E / (2.0 * (1.0 + section.material.nu));
    const double gt = g * section.thickness;

    int index = 0;
    for (int gr = 0; gr < 2; ++gr) {
        for (int gs = 0; gs < 2; ++gs) {
            const double r = (gr == 0 ? -kGauss : kGauss), s = (gs == 0 ? -kGauss : kGauss);
            const Kin k = kinematics(f, r, s);
            ShellEpCache::Gauss &d = c.gauss[index++];
            d.w = k.detJ;
            d.bm = membraneB(k);
            d.bb = bendingB(k);
            d.ba = incompatibleB(center, k, r, s);
            const auto bs = shearB(f, k, r, s);
            c.elastic += k.detJ * section.shearCorrection * gt * bs.transpose() * bs;
            Eigen::Matrix<double, 1, 24> bd = Eigen::Matrix<double, 1, 24>::Zero();
            for (int i = 0; i < 4; ++i) {
                bd(6 * i) = 0.5 * k.dNdy[i];
                bd(6 * i + 1) = -0.5 * k.dNdx[i];
                bd(6 * i + 5) = k.N[i];
            }
            c.elastic += k.detJ * kDrillingFactor * gt * bd.transpose() * bd;
        }
    }
    c.valid = true;
    return c;
}

ShellEpResponse shellEpEvaluate(const fem::ShellFrame &f, const ShellEpSection &section, const ShellEpState &committed, const fem::Vec24 &u,
                                std::vector<double> *localResidualHistory)
{
    return shellEpEvaluateCached(shellEpBuildCache(f, section), section, committed, u, localResidualHistory);
}

ShellEpResponse shellEpEvaluateCached(const ShellEpCache &cache, const ShellEpSection &section, const ShellEpState &committed, const fem::Vec24 &u,
                                      std::vector<double> *localResidualHistory)
{
    ShellEpResponse out;
    out.state = committed;
    if (!cache.valid || committed.points.size() != static_cast<std::size_t>(4 * section.layers)
        || committed.strain.size() != committed.points.size() || !u.allFinite()) {
        out.converged = false;
        out.outOfRange = !u.allFinite();
        return out;
    }
    const double half = cache.half;
    const auto &zeta = cache.zeta;
    const auto &weight = cache.weight;
    const auto &gauss = cache.gauss;
    const fem::Mat24 &elastic = cache.elastic;

    // deformacao acima de 100 % esta fora da hipotese de pequenas deformacoes (so chega aqui de um passo global divergido)
    for (const auto &d : gauss) {
        if ((d.bm * u).cwiseAbs().maxCoeff() > 1.0 || (half * d.bb * u).cwiseAbs().maxCoeff() > 1.0) {
            out.converged = false;
            out.outOfRange = true;
            return out;
        }
    }

    // Newton local nos modos incompativeis: f_alpha(u, alpha) = 0, sempre a partir do historico convergido.
    // Durante a iteracao so se monta o que depende de alpha (4x4); os blocos 24x24 sao montados uma vez, no fim.
    struct Resultants {
        Eigen::Vector3d n, m;
        Eigen::Matrix3d dmm, dmb, dbb;
    };
    std::array<Resultants, 4> at {};
    Eigen::Vector4d alpha = committed.alpha;
    Eigen::Vector4d fa;
    Eigen::Matrix4d kaa;
    double forceScale = 0.0;
    bool materialConverged = true;
    // resposta dos pontos para um `alpha` de tentativa (preenche at, fa, kaa e as medidas de saida)
    int assemblies = 0;
    const auto assemble = [&](const Eigen::Vector4d &trial) {
        ++assemblies;
        fa.setZero();
        kaa.setZero();
        out.plasticPoints = 0;
        out.maxEquivalentPlasticStrain = 0.0;
        out.maxEquivalentStress = 0.0;
        out.maxPrincipalMembraneStrain = 0.0;
        out.maxPlasticStrainIncrement = 0.0;
        materialConverged = true;
        forceScale = 0.0;
        for (int p = 0; p < 4; ++p) {
            const auto &d = gauss[p];
            const Eigen::Vector3d membrane = d.bm * u + d.ba * trial;
            const Eigen::Vector3d curvature = d.bb * u;
            const double mean = 0.5 * (membrane(0) + membrane(1));
            const double radius = std::hypot(0.5 * (membrane(0) - membrane(1)), 0.5 * membrane(2));
            out.maxPrincipalMembraneStrain = std::max(out.maxPrincipalMembraneStrain, std::abs(mean) + radius);
            Resultants &r = at[p];
            r.n.setZero();
            r.m.setZero();
            r.dmm.setZero();
            r.dmb.setZero();
            r.dbb.setZero();
            for (int l = 0; l < section.layers; ++l) {
                const double z = half * zeta[l], wz = half * weight[l];
                const std::size_t index = static_cast<std::size_t>(p * section.layers + l);
                const Eigen::Vector3d strain = membrane + z * curvature;
                const J2Response response = integrateJ2(section.material, committed.points[index], strain);
                out.state.strain[index] = strain;
                if (response.plastic) {
                    const Eigen::Vector3d d = strain - committed.strain[index];
                    out.maxPlasticStrainIncrement = std::max(out.maxPlasticStrainIncrement,
                                                             std::abs(0.5 * (d(0) + d(1))) + std::hypot(0.5 * (d(0) - d(1)), 0.5 * d(2)));
                }
                materialConverged = materialConverged && response.converged;
                out.state.points[index] = response.state;
                out.plasticPoints += response.plastic ? 1 : 0;
                out.maxEquivalentPlasticStrain = std::max(out.maxEquivalentPlasticStrain, response.state.equivalentPlasticStrain);
                const double sx = response.stress(0), sy = response.stress(1), txy = response.stress(2);
                const double vm = std::sqrt(std::max(0.0, sx * sx - sx * sy + sy * sy + 3.0 * txy * txy));
                out.maxEquivalentStress = std::max(out.maxEquivalentStress, vm);
                r.n += wz * response.stress;
                r.m += wz * z * response.stress;
                r.dmm += wz * response.tangent;
                r.dmb += wz * z * response.tangent;
                r.dbb += wz * z * z * response.tangent;
            }
            fa += d.w * (d.ba.transpose() * r.n);
            forceScale += d.w * (d.ba.cwiseAbs().transpose() * r.n.cwiseAbs()).norm();
            kaa += d.w * (d.ba.transpose() * r.dmm * d.ba);
        }
    };

    // hessiana elastica dos modos: regulariza a direcao quando a plasticidade perfeita deixa kaa (quase) singular
    Eigen::Matrix4d elasticKaa = Eigen::Matrix4d::Zero();
    const Eigen::Matrix3d membraneElasticity = section.thickness * planeStressElasticity(section.material);
    for (const auto &d : gauss) {
        elasticKaa += d.w * (d.ba.transpose() * membraneElasticity * d.ba);
    }

    // fa e o gradiente, em alpha, do potencial incremental (convexo) do elemento. A busca em linha usa o sinal da derivada
    // direcional fa . passo, que garante a descida; a norma de fa nao serve, porque pode subir ao longo de um bom passo.
    constexpr int kMaximumIterations = 60;
    constexpr int kMaximumAssemblies = 200;   // trava de seguranca
    double reference = 0.0;
    bool done = false;
    assemble(alpha);
    for (int it = 0; !done; ++it) {
        out.localIterations = it;
        reference = std::max(reference, forceScale);
        if (localResidualHistory) {
            localResidualHistory->push_back(reference > 0.0 ? fa.norm() / reference : fa.norm());
        }
        // dois criterios: residuo relativo as forcas de membrana; ou, quando elas sao so ruido (flexao pura), correcao
        // desprezivel frente aos deslocamentos do elemento
        if (fa.norm() <= 1e-10 * reference) {
            out.converged = materialConverged;
            break;
        }
        Eigen::Vector4d step = -(kaa + 1e-9 * elasticKaa).fullPivLu().solve(fa);
        if (step.norm() <= 1e-12 * (u.norm() + alpha.norm())) {
            out.converged = materialConverged;
            break;
        }
        if (it == kMaximumIterations || assemblies >= kMaximumAssemblies || !fa.allFinite()) {
            out.converged = false;
            break;
        }
        double slope = fa.dot(step);
        if (!step.allFinite() || !(slope < 0.0)) {
            step = -elasticKaa.ldlt().solve(fa);
            slope = fa.dot(step);
        }
        const Eigen::Vector4d from = alpha;
        double length = 1.0;
        assemble(from + step);
        double high = fa.dot(step);
        if (!(high <= -0.5 * slope)) {   // passou do minimo: procura a raiz da derivada em (0, 1) por falsa posicao
            double a = 0.0, ga = slope, b = 1.0, gb = high;
            int side = 0;
            for (int search = 0; search < 30 && assemblies < kMaximumAssemblies; ++search) {
                length = std::isfinite(gb) && gb > ga ? (a * gb - b * ga) / (gb - ga) : 0.5 * (a + b);
                if (!(length > a + 1e-3 * (b - a)) || !(length < b - 1e-3 * (b - a))) {
                    length = 0.5 * (a + b);
                }
                assemble(from + length * step);
                const double g = fa.dot(step);
                if (std::abs(g) <= -0.5 * slope) {
                    break;
                }
                if (g > 0.0 || !std::isfinite(g)) {
                    b = length;
                    gb = g;
                    ga *= side == 1 ? 0.5 : 1.0;
                    side = 1;
                } else {
                    a = length;
                    ga = g;
                    gb *= side == -1 ? 0.5 : 1.0;
                    side = -1;
                }
            }
        }
        alpha = from + length * step;
    }

    fem::Vec24 fu = fem::Vec24::Zero();
    fem::Mat24 kuu = fem::Mat24::Zero();
    Eigen::Matrix<double, 24, 4> kua = Eigen::Matrix<double, 24, 4>::Zero();
    for (int p = 0; p < 4; ++p) {
        const auto &d = gauss[p];
        const Resultants &r = at[p];
        fu += d.w * (d.bm.transpose() * r.n + d.bb.transpose() * r.m);
        const Eigen::Matrix<double, 3, 24> membraneRow = r.dmm * d.bm + r.dmb * d.bb;
        const Eigen::Matrix<double, 3, 24> bendingRow = r.dmb * d.bm + r.dbb * d.bb;
        kuu.noalias() += d.w * (d.bm.transpose() * membraneRow + d.bb.transpose() * bendingRow);
        kua.noalias() += d.w * (d.bm.transpose() * (r.dmm * d.ba) + d.bb.transpose() * (r.dmb * d.ba));
    }

    out.state.alpha = alpha;
    const auto lu = kaa.fullPivLu();
    const Eigen::Matrix<double, 4, 24> kau = kua.transpose();
    // condensacao: o residuo interno que sobrou (dentro da tolerancia) tambem e condensado
    out.force = fu - kua * lu.solve(fa) + elastic * u;
    out.tangent = kuu - kua * lu.solve(kau) + elastic;
    return out;
}

} // namespace cbfem
