#include "joint_analysis.h"
#include "buckling.h"
#include "coupling.h"
#include "strain_measure.h"

#include <array>
#include <limits>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace cbfem {

namespace {

constexpr double kDefaultHardeningRatio = 1.0 / 1000.0;   // PROVISORIO, declarado na saida
constexpr double kPi = 3.14159265358979323846;

std::size_t plateIndex(const JointModel &model, const std::string &id)
{
    for (std::size_t i = 0; i < model.plates.size(); ++i) {
        if (model.plates[i].id == id) {
            return i;
        }
    }
    return model.plates.size();
}

std::vector<int> edgeNodes(const JointModel &model, const MeshResult &mesh, const std::string &plate, Edge edge)
{
    const std::size_t p = plateIndex(model, plate);
    const Plate &data = model.plates[p];
    std::vector<int> nodes;
    for (std::size_t i = 0; i < mesh.plateNodes[p].size(); ++i) {
        const Eigen::Vector2d &uv = mesh.local[p][i];
        const bool take = edge == Edge::All || (edge == Edge::U0 && std::abs(uv.x()) < 1e-6) || (edge == Edge::U1 && std::abs(uv.x() - *data.width) < 1e-6)
            || (edge == Edge::V0 && std::abs(uv.y()) < 1e-6) || (edge == Edge::V1 && std::abs(uv.y() - *data.height) < 1e-6);
        if (take) {
            nodes.push_back(mesh.plateNodes[p][i]);
        }
    }
    return nodes;
}

/// Fracao do parafuso que o modelo representa: metade para cada plano de simetria (apoio que prende a normal da borda) que
/// passa pelo eixo dele.
double boltShare(const JointModel &model, const Plate &plate, const std::pair<double, double> &position)
{
    double share = 1.0;
    for (const Edge edge : {Edge::U0, Edge::U1, Edge::V0, Edge::V1}) {
        const bool alongU = edge == Edge::U0 || edge == Edge::U1;
        const double at = edge == Edge::U1 ? *plate.width : (edge == Edge::V1 ? *plate.height : 0.0);
        if (std::abs((alongU ? position.first : position.second) - at) > 1e-6) {
            continue;
        }
        const fem::Vec3 normal = alongU ? plate.axisU : plate.axisV;
        for (const auto &s : model.supports) {
            bool restrains = false;
            for (int d = 0; d < 3; ++d) {
                restrains = restrains || (s.fixed[d] && std::abs(std::abs(normal(d)) - 1.0) < 1e-9);
            }
            if (s.plate == plate.id && s.edge == edge && restrains) {
                share *= 0.5;
                break;
            }
        }
    }
    return share;
}

std::string text(const char *format, double value)
{
    char buffer[200];
    std::snprintf(buffer, sizeof buffer, format, value);
    return buffer;
}

/// Distancia livre lf (NBR 8800:2024, 6.3.3.3) do bordo do furo ate a borda da chapa, recorte ou furo vizinho na direcao (du, dv).
double clearDistance(const Plate &plate, double u, double v, double radius, double du, double dv)
{
    double best = std::numeric_limits<double>::max();
    // trecho do raio dentro da caixa; a borda que passa pelo centro do furo (plano de simetria) nao conta
    const auto box = [&](double u0, double v0, double u1, double v1, bool leaving) {
        double enter = -best, exit = best;
        for (const auto &[from, direction, low, high] : {std::array {u, du, u0, u1}, std::array {v, dv, v0, v1}}) {
            if (std::abs(direction) < 1e-12) {
                if (from <= low || from >= high) {
                    if (!leaving) {
                        return;
                    }
                }
                continue;
            }
            const double first = (low - from) / direction, second = (high - from) / direction;
            enter = std::max(enter, std::min(first, second));
            exit = std::min(exit, std::max(first, second));
        }
        const double distance = leaving ? exit : enter;
        if (exit > enter && distance > 1e-9) {
            best = std::min(best, distance - radius);
        }
    };
    box(0.0, 0.0, *plate.width, *plate.height, true);
    for (const auto &c : plateCutouts(plate)) {
        box(c.u0, c.v0, c.u1, c.v1, false);
    }
    for (const auto &h : plate.holes) {
        const double along = (h.u - u) * du + (h.v - v) * dv, across = std::abs((h.u - u) * dv - (h.v - v) * du);
        if (along > 1e-9 && across < radius + 0.5 * h.diameter) {
            best = std::min(best, along - radius - 0.5 * h.diameter);
        }
    }
    return std::max(best, 1e-6);
}

/// Distancias do centro do furo ate a borda/recorte (e) e ate o furo vizinho (p) na direcao unitaria (du, dv).
struct HoleDistances {
    double edge {std::numeric_limits<double>::max()};
    double pitch {std::numeric_limits<double>::max()};
    bool hasPitch {false};
};

HoleDistances holeDistancesAlong(const Plate &plate, double u, double v, double radius, double du, double dv)
{
    HoleDistances out;
    const auto box = [&](double u0, double v0, double u1, double v1, bool leaving) {
        double enter = -1e300, exit = 1e300;
        for (const auto &[from, direction, low, high] : {std::array {u, du, u0, u1}, std::array {v, dv, v0, v1}}) {
            if (std::abs(direction) < 1e-12) {
                if (from <= low || from >= high) {
                    if (!leaving) {
                        return;
                    }
                }
                continue;
            }
            const double first = (low - from) / direction, second = (high - from) / direction;
            enter = std::max(enter, std::min(first, second));
            exit = std::min(exit, std::max(first, second));
        }
        const double distance = leaving ? exit : enter;
        if (exit > enter && distance > 1e-9) {
            out.edge = std::min(out.edge, distance);
        }
    };
    box(0.0, 0.0, *plate.width, *plate.height, true);
    for (const auto &c : plateCutouts(plate)) {
        box(c.u0, c.v0, c.u1, c.v1, false);
    }
    for (const auto &h : plate.holes) {
        const double along = (h.u - u) * du + (h.v - v) * dv, across = std::abs((h.u - u) * dv - (h.v - v) * du);
        if (along > 1e-9 && across < radius + 0.5 * h.diameter) {
            out.pitch = std::min(out.pitch, along);
            out.hasPitch = true;
        }
    }
    return out;
}

/// Maior Fv,Sd / Fc,Rd entre as paredes de furo do parafuso (NBR 8800:2024 6.3.3.3 no produto; EN 1993-1-8 Tab. 3.4 nota 3 na comparacao).
double bearingRatio(const JointModel &model, const JointFe::Bolt &bolt)
{
    const double shear = bolt.element->response().shear / bolt.share;
    const fem::Vec3 slip = bolt.element->slipDirection();
    double ratio = 0.0;
    if (!(shear > 0.0) || slip.squaredNorm() == 0.0) {
        return ratio;
    }
    const bool product = *model.criterion.mode == DesignMode::Product;
    const auto group = std::find_if(model.boltGroups.begin(), model.boltGroups.end(), [&](const BoltGroup &g) { return g.id == bolt.group; });
    for (const auto &wall : bolt.walls) {
        const Plate &plate = model.plates[wall.plate];
        double du = wall.sign * slip.dot(plate.axisU), dv = wall.sign * slip.dot(plate.axisV);
        const double length = std::hypot(du, dv);
        if (!(length > 1e-9)) {
            continue;
        }
        du /= length, dv /= length;
        const double t = *plate.thickness, fu = *model.material(plate.material)->fu, d = *group->diameter;
        if (product) {
            const double lf = clearDistance(plate, wall.u, wall.v, wall.radius, du, dv);
            const double resistance = std::min(1.2 * lf * t * fu, 2.4 * d * t * fu) / *model.criterion.gammaConnector;
            if (resistance > 0.0) {
                ratio = std::max(ratio, shear / resistance);
            }
        } else {
            // EN 1993-1-8, Tabela 3.4, nota 3: para forca obliqua, verificar separadamente as componentes paralela e perpendicular as bordas
            const double d0 = std::max(2.0 * wall.radius, d);
            const auto checkAxis = [&](double compForce, double axU, double axV) {
                if (!(compForce > 1e-12)) {
                    return;
                }
                const HoleDistances along = holeDistancesAlong(plate, wall.u, wall.v, wall.radius, axU, axV);
                const HoleDistances perpA = holeDistancesAlong(plate, wall.u, wall.v, wall.radius, -axV, axU);
                const HoleDistances perpB = holeDistancesAlong(plate, wall.u, wall.v, wall.radius, axV, -axU);
                double alphaD = along.edge / (3.0 * d0);
                if (along.hasPitch) {
                    alphaD = std::min(alphaD, along.pitch / (3.0 * d0) - 0.25);
                }
                const double alphaB = std::clamp(std::min({alphaD, *group->fub / fu, 1.0}), 1e-6, 1.0);
                const double e2 = std::min(perpA.edge, perpB.edge);
                double k1 = std::min(2.8 * e2 / d0 - 1.7, 2.5);
                if (perpA.hasPitch || perpB.hasPitch) {
                    const double p2 = std::min(perpA.pitch, perpB.pitch);
                    k1 = std::min(k1, 1.4 * p2 / d0 - 1.7);
                }
                k1 = std::clamp(k1, 1e-6, 2.5);
                const double resistance = k1 * alphaB * fu * d * t / *model.criterion.gammaConnector;
                if (resistance > 0.0) {
                    ratio = std::max(ratio, compForce / resistance);
                }
            };
            checkAxis(shear * std::abs(du), du >= 0.0 ? 1.0 : -1.0, 0.0);
            checkAxis(shear * std::abs(dv), 0.0, dv >= 0.0 ? 1.0 : -1.0);
        }
    }
    return ratio;
}

/// Puncao da cabeca/porca do parafuso na chapa (EN 1993-1-8, Tab. 3.4: Bp,Rd = 0,6 pi dm tp fu / gamma_M2).
double punchingRatio(const JointModel &model, const JointFe::Bolt &bolt)
{
    if (*model.criterion.mode == DesignMode::Product) {
        return 0.0;
    }
    const double tension = bolt.element->response().tension / bolt.share;
    if (!(tension > 0.0)) {
        return 0.0;
    }
    const auto group = std::find_if(model.boltGroups.begin(), model.boltGroups.end(), [&](const BoltGroup &g) { return g.id == bolt.group; });
    if (group == model.boltGroups.end() || !group->headCouplingDiameter) {
        return 0.0;
    }
    const double dm = *group->headCouplingDiameter;
    double ratio = 0.0;
    auto checkPlate = [&](const std::string &id) {
        if (id.empty()) {
            return;
        }
        const Plate *plate = model.plate(id);
        if (!plate) {
            return;
        }
        const JointMaterial *mat = model.material(plate->material);
        if (!mat || !mat->fu) {
            return;
        }
        const double bpRd = 0.6 * kPi * dm * *plate->thickness * *mat->fu / *model.criterion.gammaConnector;
        if (bpRd > 0.0) {
            ratio = std::max(ratio, tension / bpRd);
        }
    };
    checkPlate(group->plate);
    checkPlate(group->otherPlate);
    return ratio;
}

/// Deslizamento de parafuso protendido por atrito:
/// - comparacao (EN 1993-1-8, 3.9.2 eq. 3.6/3.8): Fs,Rd = ks mu (Fp,C - 0,8 Ft,Ed) / gama, com Ft,Ed = tracao externa aplicada.
/// - produto (NBR 8800:2024, 6.3.4.4, furo padrao = servico): Ff,Rk = 0,80 mu Ce FTb (1 - Ft,Sk / (0,80 FTb)); informativo, nao entra no ELU.
double slipRatio(const JointModel &model, const JointFe &fe, const JointFe::Bolt &bolt)
{
    const double shear = bolt.element->response().shear / bolt.share;
    if (!(shear > 0.0)) {
        return 0.0;
    }
    const auto group = std::find_if(model.boltGroups.begin(), model.boltGroups.end(), [&](const BoltGroup &g) { return g.id == bolt.group; });
    if (group == model.boltGroups.end() || !(group->preload.value_or(0.0) > 0.0) || !group->frictionCoeff) {
        return 0.0;
    }
    const double tension = std::max(0.0, bolt.element->response().tension / bolt.share);
    // Quando ha contato entre as duas chapas ligadas, a tracao externa aplicada e F_parafuso - F_contato_tributario (equilibrio normal).
    // Atribui cada no de contato ao parafuso protendido mais proximo do mesmo par de chapas (celula tributaria local),
    // evitando que a compressao da zona comprimida em flexao mascare a perda de aperto na linha tracionada.
    double appliedTension = std::max(0.0, tension - *group->preload);
    if (!group->otherPlate.empty()) {
        std::vector<std::pair<const JointFe::Bolt *, fem::Vec3>> pairBolts;
        for (const auto &otherBolt : fe.bolts) {
            const auto og = std::find_if(model.boltGroups.begin(), model.boltGroups.end(),
                                         [&](const BoltGroup &bg) { return bg.id == otherBolt.group; });
            if (og == model.boltGroups.end() || !(og->preload.value_or(0.0) > 0.0)) {
                continue;
            }
            const bool samePair = (og->plate == group->plate && og->otherPlate == group->otherPlate)
                || (og->plate == group->otherPlate && og->otherPlate == group->plate);
            if (!samePair) {
                continue;
            }
            const Plate &pl = model.plates[plateIndex(model, og->plate)];
            const auto [bu, bv] = og->positions[static_cast<std::size_t>(otherBolt.position)];
            pairBolts.emplace_back(&otherBolt, pl.origin + bu * pl.axisU + bv * pl.axisV);
        }
        bool hasContact = false;
        double localContact = 0.0;
        for (std::size_t j = 0; j < fe.contacts.size(); ++j) {
            const Contact &c = model.contacts[static_cast<std::size_t>(fe.contactIndex[j])];
            const bool samePair = (c.plateA == group->plate && c.plateB == group->otherPlate)
                || (c.plateA == group->otherPlate && c.plateB == group->plate);
            if (!samePair) {
                continue;
            }
            hasContact = true;
            const double cf = fe.contacts[j]->force();
            if (!(cf > 0.0) || pairBolts.empty()) {
                continue;
            }
            const fem::Vec3 &cpos = fe.mesh.nodes[static_cast<std::size_t>(fe.contactNode[j])];
            double bestDist2 = 1e300;
            for (const auto &[pb, bpos] : pairBolts) {
                bestDist2 = std::min(bestDist2, (cpos - bpos).squaredNorm());
            }
            // Empates equidistantes repartem a forca proporcionalmente ao share (preserva simetria exata)
            double tieShare = 0.0;
            bool mine = false;
            const double tol = 1e-6 * std::max(bestDist2, 1.0);
            for (const auto &[pb, bpos] : pairBolts) {
                if ((cpos - bpos).squaredNorm() <= bestDist2 + tol) {
                    tieShare += pb->share;
                    if (pb == &bolt) {
                        mine = true;
                    }
                }
            }
            if (mine && tieShare > 0.0) {
                localContact += cf * (bolt.share / tieShare);
            }
        }
        if (hasContact) {
            appliedTension = std::max(0.0, tension - localContact / bolt.share);
        }
    }
    const double ks = group->slipFactor.value_or(1.0);
    const double mu = *group->frictionCoeff;
    if (*model.criterion.mode == DesignMode::Product) {
        const double fsRk = ks * mu * std::max(0.0, 0.80 * *group->preload - appliedTension);
        return fsRk > 0.0 ? shear / fsRk : 1e6;
    }
    const double effectivePreload = std::max(0.0, *group->preload - 0.8 * appliedTension);
    const double fsRd = ks * mu * effectivePreload / *model.criterion.gammaConnector;
    return fsRd > 0.0 ? shear / fsRd : 1e6;
}

/// Area da uniao de retangulos alinhados aos eixos [u0, u1] x [v0, v1] por compressao de coordenadas.
double unionRectArea(const std::vector<std::array<double, 4>> &rects)
{
    if (rects.empty()) {
        return 0.0;
    }
    if (rects.size() == 1) {
        return std::max(0.0, rects[0][1] - rects[0][0]) * std::max(0.0, rects[0][3] - rects[0][2]);
    }
    std::vector<double> xs, ys;
    for (const auto &r : rects) {
        xs.push_back(r[0]);
        xs.push_back(r[1]);
        ys.push_back(r[2]);
        ys.push_back(r[3]);
    }
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    double area = 0.0;
    for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
        const double xm = 0.5 * (xs[i] + xs[i + 1]);
        const double dx = xs[i + 1] - xs[i];
        if (!(dx > 0.0)) {
            continue;
        }
        for (std::size_t j = 0; j + 1 < ys.size(); ++j) {
            const double ym = 0.5 * (ys[j] + ys[j + 1]);
            const double dy = ys[j + 1] - ys[j];
            if (!(dy > 0.0)) {
                continue;
            }
            for (const auto &r : rects) {
                if (xm >= r[0] && xm <= r[1] && ym >= r[2] && ym <= r[3]) {
                    area += dx * dy;
                    break;
                }
            }
        }
    }
    return area;
}

} // namespace

/// Um caso de carga (o modelo recebido tem exatamente um).
static JointResult analyzeLoadCase(const JointModel &model, const JointStepCallback &onStep, std::size_t caseIndex)
{
    JointResult out;
    out.assumptions = model.assumptions;
    const std::string caseId = model.loadCases.front().id;
    JointFe fe;
    fe.mesh = ParametricMesher {}.mesh(model);
    if (!fe.mesh.issues.empty()) {
        out.status = JointStatus::Unverifiable;
        out.issues = fe.mesh.issues;
        return out;
    }
    const MeshResult &mesh = fe.mesh;
    const Criterion &criterion = model.criterion;
    const bool product = *criterion.mode == DesignMode::Product;
    AnalysisModel &analysis = fe.analysis;
    analysis.nodeCount = static_cast<int>(mesh.nodes.size());

    // variante numerica: regra de espessura e medida de deformacao (padrao = Lobatto 5 e pico por ponto)
    const ThicknessIntegration integration = model.numerics.thickness.value_or(kDefaultThicknessIntegration);
    const bool simpson = integration == ThicknessIntegration::Simpson5 || integration == ThicknessIntegration::Simpson9;
    const bool ninePoints = integration == ThicknessIntegration::Lobatto9 || integration == ThicknessIntegration::Simpson9;
    const ThicknessRule sectionRule = simpson ? ThicknessRule::SimpsonHalves : ThicknessRule::Lobatto;
    const int sectionLayers = ninePoints ? 9 : 5;
    const StrainMeasureKind measure = criterion.strainMeasure.value_or(kDefaultStrainMeasure);
    out.numerics.weldRotationSpring = model.numerics.weldRotationSpring;
    out.numerics.thicknessRule = std::string(simpson ? "simpson" : "lobatto") + (ninePoints ? "9" : "5");
    out.numerics.strainMeasure = measure == StrainMeasureKind::NonlocalMean ? "equivalentPlasticNonlocalMean"
                                 : (measure == StrainMeasureKind::ElementMean ? "equivalentPlasticElementMean" : "equivalentPlasticPointPeak");
    out.numerics.strainLimit = *criterion.strainLimit;
    for (const auto &p : model.plates) {
        if (p.elementSize) {
            out.numerics.elementSizes.emplace_back(p.id, *p.elementSize);
        }
    }
    StrainField strainField;
    double fieldRadius = 1e300;

    // cascas
    std::vector<double> tributary(mesh.nodes.size(), 0.0);
    std::set<std::string> hardeningAssumed;
    for (std::size_t e = 0; e < mesh.quads.size(); ++e) {
        const Plate &plate = model.plates[mesh.quadPlate[e]];
        const JointMaterial &m = *model.material(plate.material);
        const J2Material steel {*m.E, *m.nu, *m.fy / *criterion.gammaPlate, *m.E * m.hardeningRatio.value_or(kDefaultHardeningRatio)};
        if (!m.hardeningRatio) {
            hardeningAssumed.insert(m.id);
        }
        const auto &q = mesh.quads[e];
        const std::array<fem::Vec3, 4> x {mesh.nodes[q[0]], mesh.nodes[q[1]], mesh.nodes[q[2]], mesh.nodes[q[3]]};
        auto shell = std::make_unique<ShellElement>(q, x, ShellEpSection {steel, *plate.thickness, 5.0 / 6.0, sectionLayers, sectionRule});
        fe.shells.push_back(shell.get());
        strainField.add(shell.get(), x, static_cast<int>(mesh.quadPlate[e]));
        fieldRadius = std::min(fieldRadius, 0.5 * *plate.thickness);
        analysis.elements.push_back(std::move(shell));
        const double area = 0.5 * ((x[2] - x[0]).cross(x[3] - x[1])).norm();
        for (const int n : q) {
            tributary[n] += 0.25 * area;
        }
    }
    if (measure != StrainMeasureKind::PointPeak) {
        strainField.prepare(fieldRadius);   // raio t/2 da chapa mais fina; a media nunca mistura chapas
    }
    for (const auto &id : hardeningAssumed) {
        out.assumptions.push_back("PROVISORIO: encruamento E/1000 no material " + id);
    }

    // contatos com plano rigido ou entre chapas
    for (std::size_t contactIdx = 0; contactIdx < model.contacts.size(); ++contactIdx) {
        const auto &c = model.contacts[contactIdx];
        const std::size_t p = plateIndex(model, c.plateA);
        const Plate &plate = model.plates[p];
        const fem::Vec3 normal = plate.axisU.cross(plate.axisV);
        const double modulus = *model.material(plate.material)->E;
        if (!c.plateB.empty()) {
            // chapa contra chapa: nos coincidentes no plano; folga = distancia entre as superficies medias - (tA + tB) / 2 + folga inicial
            const std::size_t q = plateIndex(model, c.plateB);
            const Plate &other = model.plates[q];
            const fem::Vec3 unit = normal.normalized();
            const double sign = (other.origin - plate.origin).dot(unit) >= 0.0 ? 1.0 : -1.0;
            const double half = 0.5 * (*plate.thickness + *other.thickness);
            int pairs = 0;
            for (const int a : mesh.plateNodes[p]) {
                for (const int b : mesh.plateNodes[q]) {
                    const fem::Vec3 d = mesh.nodes[b] - mesh.nodes[a];
                    const double along = d.dot(unit);
                    if ((d - along * unit).norm() > 1e-6) {
                        continue;
                    }
                    const double gap = sign * along - half + c.initialGap.value_or(0.0);
                    const double area = 0.5 * (tributary[a] + tributary[b]);
                    auto element = std::make_unique<ContactElement>(a, b, sign * unit, gap,
                                                                    c.penaltyFactor.value_or(1.0) * modulus * area / (0.5 * (*plate.thickness + *other.thickness)));
                    fe.contacts.push_back(element.get());
                    fe.contactIndex.push_back(static_cast<int>(contactIdx));
                    fe.contactNode.push_back(b);
                    fe.contactArea.push_back(tributary[b]);
                    analysis.elements.push_back(std::move(element));
                    ++pairs;
                    break;
                }
            }
            bool interpolated = false;
            if (pairs == 0) {
                // nenhum no coincidente: cada no da chapa MENOR (os que cabem na outra) contra o ponto da maior, por interpolacao (RBE3)
                const bool firstIsSlave = *plate.width * *plate.height <= *other.width * *other.height;
                const std::size_t slave = firstIsSlave ? p : q, master = firstIsSlave ? q : p;
                const Plate &target = model.plates[master];
                std::vector<int> local(mesh.nodes.size(), -1);
                for (std::size_t j = 0; j < mesh.plateNodes[master].size(); ++j) {
                    local[static_cast<std::size_t>(mesh.plateNodes[master][j])] = static_cast<int>(j);
                }
                std::vector<std::array<int, 4>> quads;
                for (std::size_t e = 0; e < mesh.quads.size(); ++e) {
                    if (static_cast<std::size_t>(mesh.quadPlate[e]) == master) {
                        std::array<int, 4> corners {};
                        for (std::size_t k = 0; k < 4; ++k) {
                            corners[k] = local[static_cast<std::size_t>(mesh.quads[e][k])];
                        }
                        quads.push_back(corners);
                    }
                }
                for (const int node : mesh.plateNodes[slave]) {
                    const fem::Vec3 point = mesh.nodes[node] + (target.origin - mesh.nodes[node]).dot(unit) * unit;
                    const Eigen::Vector2d uv((point - target.origin).dot(target.axisU.normalized()), (point - target.origin).dot(target.axisV.normalized()));
                    const auto weights = segmentWeights(mesh.local[master], quads, uv, uv, 1);
                    if (weights.empty()) {
                        continue;   // fora da outra chapa (ou sobre um furo dela)
                    }
                    std::vector<int> nodes;
                    std::vector<double> shares;
                    double across = 0.0;   // area tributaria da outra chapa no ponto
                    for (const auto &[n, weight] : weights) {
                        nodes.push_back(mesh.plateNodes[master][static_cast<std::size_t>(n)]);
                        shares.push_back(weight);
                        across += weight * tributary[nodes.back()];
                    }
                    const double area = 0.5 * (tributary[node] + across);   // mesma regra dos pares coincidentes
                    const int virtualNode = analysis.nodeCount++;
                    for (LinearConstraint &row : rbe3Constraints(virtualNode, point, nodes, mesh.nodes, shares)) {
                        analysis.constraints.push_back(std::move(row));
                    }
                    // distancia da primeira superficie media para a segunda, no sentido da normal da primeira
                    const double along = (firstIsSlave ? 1.0 : -1.0) * (point - mesh.nodes[node]).dot(unit);
                    const double gap = sign * along - half + c.initialGap.value_or(0.0);
                    auto element = std::make_unique<ContactElement>(firstIsSlave ? node : virtualNode, firstIsSlave ? virtualNode : node, sign * unit, gap,
                                                                    c.penaltyFactor.value_or(1.0) * modulus * area / (0.5 * (*plate.thickness + *other.thickness)));
                    fe.contacts.push_back(element.get());
                    fe.contactIndex.push_back(static_cast<int>(contactIdx));
                    fe.contactNode.push_back(node);
                    fe.contactArea.push_back(tributary[node]);
                    analysis.elements.push_back(std::move(element));
                    ++pairs;
                    interpolated = true;
                }
            }
            if (pairs == 0) {
                out.status = JointStatus::Unverifiable;
                out.issues.push_back({Issue::Kind::MethodLimit, "contacts." + c.id, "LIMITE DO METODO: as duas chapas nao se sobrepoem em planta"});
                return out;
            }
            out.assumptions.push_back("contato " + c.id + " entre chapas: " + std::to_string(pairs)
                                      + (interpolated ? " nos da chapa menor contra a maior por interpolacao (RBE3, condensacao exata), so compressao, sem atrito"
                                                      : " pares de nos coincidentes, so compressao, sem atrito"));
            continue;
        }
        for (const int n : mesh.plateNodes[p]) {
            auto element = std::make_unique<ContactElement>(-1, n, normal, c.initialGap.value_or(0.0),
                                                            c.penaltyFactor.value_or(1.0) * modulus * tributary[n] / *plate.thickness);
            fe.contacts.push_back(element.get());
            fe.contactIndex.push_back(static_cast<int>(contactIdx));
            fe.contactNode.push_back(n);
            fe.contactArea.push_back(tributary[n]);
            analysis.elements.push_back(std::move(element));
        }
        out.assumptions.push_back("contato " + c.id + ": penalidade E A / t vezes " + text("%g", c.penaltyFactor.value_or(1.0)) + ", sem atrito");
    }

    if (!product && !model.welds.empty()) {
        out.assumptions.push_back("solda no modo comparacao: metodo direcional no plano da garganta a 45 graus (ambos os lados, desfavoravel, EN 1993-1-8, 4.5.3.2)");
    }
    // forca resultante do caso para orientacao de e1 e p1 no calculo de k12 (EN 1993-1-8, Tab. 6.11)
    fem::Vec3 caseForceDir = fem::Vec3::Zero();
    for (const Load &l : model.loadCases.front().loads) {
        caseForceDir += l.force;
    }
    // parafusos
    bool bearingDeclared = false, slipNbrDeclared = false;
    for (const auto &g : model.boltGroups) {
        const std::size_t p = plateIndex(model, g.plate);
        const Plate &plate = model.plates[p];
        const fem::Vec3 axis = plate.axisU.cross(plate.axisV);
        const bool twoPlates = !g.otherPlate.empty();
        const std::size_t other = twoPlates ? plateIndex(model, g.otherPlate) : p;
        // eixo da porca para a cabeca: a outra chapa fica do lado +normal => a porca esta la e o eixo aponta para -normal
        const fem::Vec3 boltAxis = twoPlates && (model.plates[other].origin - plate.origin).dot(axis) > 1e-9 ? fem::Vec3(-axis) : axis;
        // NBR 8800:2024, 6.3.3.1: Ft,Rd = Abe fub / gama a2. EN 1993-1-8, Tab. 3.4: 0,9 fub As / gama M2
        // no modo produto a area e a da norma, Abe = 0,75 Ab (NBR 8800:2024, 6.3.2.2), e nao a As informada (parafuso e chumbador)
        const double grossArea = 0.25 * std::acos(-1.0) * *g.diameter * *g.diameter;
        const double tensionArea = product ? 0.75 * grossArea : *g.effectiveArea;
        double resistance = (product ? 1.0 : 0.9) * tensionArea * *g.fub / *criterion.gammaConnector;
        if (g.anchor && model.numerics.anchorEn1992Yield) {   // opcao, Adendo 15, P2 (alinhado ao IDEA, decisao do dono, 12/12/2026, id P2c)
            const double gamma = std::max(1.4, 1.2 * *g.fub / *model.numerics.anchorEn1992Yield);
            resistance = model.numerics.anchorCutThreadFactor.value_or(0.85) * *g.fub * *g.effectiveArea / gamma;
            out.assumptions.push_back("chumbadores " + g.id + ": OPCAO EN 1992-4 para a tracao (nao e a NBR 8800), Ft,Rd = k fu As / max(1,4; 1,2 fu/fy)");
        }
        // cisalhamento (so entre duas chapas): Fv,Rd = fator * A * fub / gama (fator dado pelo chamador: NBR 8800:2024, 6.3.3.2, 0,45 ou 0,56, sobre
        // a area bruta Ab; EN 0,5 ou 0,6, sobre a area informada)
        const double shearResistance = twoPlates ? *g.shearFactor * (product ? grossArea : *g.shearArea) * *g.fub / *criterion.gammaConnector : 0.0;
        if (product) {
            out.assumptions.push_back("parafusos " + g.id + ": Ft,Rd = Abe fub / ga2 com Abe = 0,75 Ab (NBR 8800:2024, 6.3.2.2 e 6.3.3.1)"
                                      + (twoPlates ? std::string("; Fv,Rd = " + text("%g", *g.shearFactor) + " Ab fub / ga2 por plano de corte (6.3.3.2), com a area bruta") : std::string()));
        }
        const double preload = g.preload.value_or(0.0);
        if (preload >= resistance) {
            out.status = JointStatus::Unverifiable;
            out.issues.push_back({Issue::Kind::Invalid, "boltGroups." + g.id + ".preload", "DADO INVALIDO: protensao nao menor que Ft,Rd"});
            return out;
        }
        for (std::size_t k = 0; k < g.positions.size(); ++k) {
            const double share = boltShare(model, plate, g.positions[k]);
            double hole = 0.0;
            for (const auto &h : plate.holes) {
                if (std::abs(h.u - g.positions[k].first) < 1e-6 && std::abs(h.v - g.positions[k].second) < 1e-6) {
                    hole = 0.5 * h.diameter;
                }
            }
            std::vector<int> head;
            for (std::size_t i = 0; i < mesh.plateNodes[p].size(); ++i) {
                const double r = std::hypot(mesh.local[p][i].x() - g.positions[k].first, mesh.local[p][i].y() - g.positions[k].second);
                if (std::abs(r - hole) < 1e-6 || (g.headCouplingDiameter && r > hole - 1e-6 && r <= 0.5 * *g.headCouplingDiameter + 1e-6)) {
                    head.push_back(mesh.plateNodes[p][i]);
                }
            }
            // com o plano rigido a meia distancia, a mesa ve metade do comprimento: rigidez 2 E As / Lb (duas chapas: E As / Lb)
            // chumbador (anchor): uma so chapa, mas o alongamento e o do comprimento inteiro (Adendo 13, R3; EN 1993-1-8, Tab. 6.11, k16)
            BoltLaw law;
            const double stretched = g.anchor && model.numerics.anchorGrossArea ? grossArea : *g.effectiveArea;   // P2a
            law.tensionStiffness = (twoPlates || g.anchor ? 1.0 : 2.0) * share * *model.material(plate.material)->E * stretched / *g.gripLength;
            std::vector<int> nut;
            std::vector<JointFe::Bolt::Wall> walls;
            if (twoPlates) {
                // o furo da outra chapa esta no mesmo ponto global; a porca liga so aos nos do bordo desse furo
                const fem::Vec3 point = plate.origin + g.positions[k].first * plate.axisU + g.positions[k].second * plate.axisV;
                const Plate &second = model.plates[other];
                const double u0 = (point - second.origin).dot(second.axisU), v0 = (point - second.origin).dot(second.axisV);
                double holeB = 0.0;
                for (const auto &h : second.holes) {
                    if (std::abs(h.u - u0) < 1e-6 && std::abs(h.v - v0) < 1e-6) {
                        holeB = 0.5 * h.diameter;
                    }
                }
                for (std::size_t i = 0; i < mesh.plateNodes[other].size(); ++i) {
                    const double r = std::hypot(mesh.local[other][i].x() - u0, mesh.local[other][i].y() - v0);
                    if (std::abs(r - holeB) < 1e-6) {
                        nut.push_back(mesh.plateNodes[other][i]);
                    }
                }
                // EN 1993-1-8, Tab. 6.11: k11 = 8 d2 fub / dM16; opcionalmente associado em serie com k12 (esmagamento)
                const double k11 = 8.0 * *g.diameter * *g.diameter * *g.fub / 16.0;
                double standard = k11;
                if (model.numerics.boltBearingStiffness && !g.shearStiffness) {
                    const auto plateBearingDistances = [&](const Plate &pl, double hu, double hv, double hr) {
                        double du = caseForceDir.dot(pl.axisU), dv = caseForceDir.dot(pl.axisV);
                        const double len = std::hypot(du, dv);
                        double e1 = 0.0, p1 = 0.0;
                        if (len > 1e-9) {
                            du /= len;
                            dv /= len;
                            const HoleDistances dPos = holeDistancesAlong(pl, hu, hv, hr, du, dv);
                            const HoleDistances dNeg = holeDistancesAlong(pl, hu, hv, hr, -du, -dv);
                            e1 = std::min(dPos.edge, dNeg.edge);
                            if (dPos.hasPitch && dNeg.hasPitch) {
                                p1 = std::min(dPos.pitch, dNeg.pitch);
                            } else if (dPos.hasPitch) {
                                p1 = dPos.pitch;
                            } else if (dNeg.hasPitch) {
                                p1 = dNeg.pitch;
                            }
                        } else {
                            e1 = std::min({hu, *pl.width - hu, hv, *pl.height - hv});
                            for (const auto &otherHole : pl.holes) {
                                const double dist = std::hypot(otherHole.u - hu, otherHole.v - hv);
                                if (dist > 1e-6) {
                                    p1 = p1 > 0.0 ? std::min(p1, dist) : dist;
                                }
                            }
                        }
                        return std::pair {e1, p1};
                    };
                    const auto [e1A, p1A] = plateBearingDistances(plate, g.positions[k].first, g.positions[k].second, hole);
                    const auto [e1B, p1B] = plateBearingDistances(second, u0, v0, holeB);
                    const double e1 = std::min(e1A, e1B);
                    const double p1 = (p1A > 0.0 && p1B > 0.0) ? std::min(p1A, p1B) : std::max(p1A, p1B);
                    standard = boltShearStiffnessEn(*g.diameter, *g.fub, *plate.thickness, *model.material(plate.material)->fu,
                                                    *second.thickness, *model.material(second.material)->fu, e1, p1);
                    if (k == 0) {
                        out.assumptions.push_back("parafusos " + g.id + ": rigidez ao cisalhamento com k11 e k12 em serie (EN 1993-1-8, Tab. 6.11)");
                    }
                } else if (!g.shearStiffness && k == 0) {
                    out.assumptions.push_back("parafusos " + g.id + ": rigidez ao cisalhamento por parafuso = 8 d2 fub / d M16 (EN 1993-1-8, Tab. 6.11, k11), sem a parcela de esmagamento (k12)");
                }
                law.shearStiffness = share * g.shearStiffness.value_or(standard);
                law.shearResistance = share * shearResistance;
                law.quadratic = product;
                // o parafuso empurra a parede de A contra o deslizamento e a de B a favor (NBR 8800 6.3.3.3 no produto; EN 1993-1-8 Tab. 3.4 na comparacao)
                walls = {{p, g.positions[k].first, g.positions[k].second, hole, -1.0}, {other, u0, v0, holeB, 1.0}};
                law.slipGap = 0.5 * (2.0 * hole - *g.diameter) + 0.5 * (2.0 * holeB - *g.diameter);   // (d0A - d) / 2 + (d0B - d) / 2
            }
            law.tensionResistance = share * resistance;
            law.c1 = *g.c1;
            law.c2 = *g.c2;
            law.preload = share * preload;
            // duas chapas com cisalhamento: os dois lados sao comparados no plano de corte comum, a meio caminho entre as faces em contato
            std::optional<std::array<double, 2>> shearPlane;
            if (twoPlates) {
                const Plate &second = model.plates[other];
                const double headAt = plate.origin.dot(boltAxis), nutAt = second.origin.dot(boltAxis);
                const double common = 0.5 * ((headAt - 0.5 * *plate.thickness) + (nutAt + 0.5 * *second.thickness));
                shearPlane = std::array<double, 2> {common - headAt, common - nutAt};
            }
            auto element = std::make_unique<BoltElement>(head, nut, boltAxis, law, shearPlane);
            const fem::Vec3 centre = plate.origin + g.positions[k].first * plate.axisU + g.positions[k].second * plate.axisV;
            fe.bolts.push_back({element.get(), g.id, static_cast<int>(k), share, head.front(), centre - 0.5 * *g.gripLength * boltAxis, walls});
            analysis.elements.push_back(std::move(element));
        }
        if (product && preload > 0.0 && g.frictionCoeff && !slipNbrDeclared) {
            slipNbrDeclared = true;
            out.assumptions.push_back("parafusos protendidos: NBR 8800:2024, 6.3.4.4 — deslizamento em furo padrao e estado-limite de servico e nao limita a resistencia ultima");
        }
        if (twoPlates && !bearingDeclared) {
            bearingDeclared = true;
            out.assumptions.push_back(product ? "parafusos: pressao de contato nos furos pela NBR 8800:2024, 6.3.3.3 (1,2 lf t fu <= 2,4 db t fu, deformacao em servico limitada), lf na direcao da forca, bordas das chapas tratadas como livres; tracao e cisalhamento pela interacao quadratica de 6.3.3.4"
                                              : "parafusos: pressao de contato nos furos pela EN 1993-1-8, Tab. 3.4 (k1 alpha_b fu d t / gama M2)");
        }
        if (!g.headCouplingDiameter) {
            out.assumptions.push_back("parafusos " + g.id + ": cabeca ligada so aos nos do bordo do furo");
        }
        if (twoPlates) {
            out.assumptions.push_back("parafusos " + g.id + ": diagrama do livro CBFEM (D8), sem descarga; cisalhamento modelado; E do aco da chapa e rigidez E As / Lb");
        } else if (g.anchor) {
            out.assumptions.push_back("parafusos " + g.id + ": chumbador, diagrama do livro CBFEM (D8), sem descarga; rigidez E A / Lb (comprimento inteiro)");
        } else {
            out.assumptions.push_back("parafusos " + g.id + ": diagrama do livro CBFEM (D8), sem descarga; cisalhamento nao modelado; E do aco da chapa e rigidez 2 E As / Lb (plano de apoio no meio do aperto)");
        }
    }

    // soldas e juntas continuas (L3/L4)
    constexpr double kWeldHingeSpringFactor = 1e-5;   // rigidez da mola = fator x E t2 L
    std::vector<double> weldCoord;                    // coordenada ao longo do eixo longitudinal do cordao reto
    for (std::size_t k = 0; k < model.welds.size(); ++k) {
        const Weld &w = model.welds[k];
        const std::size_t basePlateIdx = plateIndex(model, w.base);
        const Plate &base = model.plates[basePlateIdx];
        const Plate &other = model.plates[plateIndex(model, w.attached)];
        const fem::Vec3 normal = base.axisU.cross(base.axisV);
        const fem::Vec3 unitNormal = normal.normalized();
        const JointMaterial &m = *model.material(base.material);
        const JointMaterial &attachedMaterial = *model.material(other.material);
        const bool isTied = w.type == WeldType::Tied;
        const bool isButt = w.type == WeldType::Butt;
        const bool isDouble = w.type == WeldType::DoubleFillet;
        const bool genericRbe3 = k < mesh.weldUsesRbe3.size() && mesh.weldUsesRbe3[k];
        const bool useRbe3 = model.numerics.weldDistributed || genericRbe3;
        const fem::Vec3 unitLong = genericRbe3 && k < mesh.weldAxis.size() && mesh.weldAxis[k].norm() > 1e-9 ? mesh.weldAxis[k].normalized() : other.axisU;

        // Lado da chapa base onde nasce a chapa ligada (no caminho legado mantem o sinal exato de other.axisV)
        double sideSign = other.axisV.dot(normal) >= 0.0 ? 1.0 : -1.0;
        if (genericRbe3) {
            const fem::Vec3 otherCenter = other.origin + 0.5 * *other.width * other.axisU + 0.5 * *other.height * other.axisV;
            sideSign = (otherCenter - base.origin).dot(unitNormal) >= -1e-9 ? 1.0 : -1.0;
        }
        const fem::Vec3 side = (genericRbe3 ? unitNormal : normal) * sideSign;

        WeldLaw law;
        if (!isTied) {
            double effThroat = w.throat.value_or(*other.thickness);
            if (isDouble) {
                effThroat *= 2.0;
            }
            if (isButt) {
                // Solda de penetracao total:
                // - produto (NBR 8800:2024, Tab. 9, p. 77-78): tracao fy / gama_a1 e cisalhamento 0,60 fy / gama_a1 => shearFactor = 1 / 0,6^2 = 25/9
                // - comparacao (EN 1993-1-8, 4.7.1 / EN 1993-1-1, 6.2.1): von Mises do metal-base (tracao fy / gama_M0 e cisalhamento fy / (raiz(3) gama_M0)) => shearFactor = 3
                const double baseLimit = std::min(*m.fy, *attachedMaterial.fy) / *criterion.gammaPlate;
                double limit = baseLimit;
                if (w.weldStrength) {
                    const double weldLim = product ? 0.6 * *w.weldStrength / *criterion.gammaWeld
                                                   : *w.weldStrength / (*criterion.betaWeld * *criterion.gammaWeld);
                    limit = std::min(baseLimit, weldLim);
                }
                const double buttShearFactor = product ? (25.0 / 9.0) : 3.0;
                law = weldLaw(effThroat, *m.E, *m.nu, limit, buttShearFactor);
                law.bothThroatSides = false;
                out.assumptions.push_back(product
                    ? "solda " + w.id + " (penetracao total): metal-base mais fraco, tracao fy / gama_a1 e cisalhamento 0,60 fy / gama_a1 (NBR 8800:2024, Tab. 9)"
                    : "solda " + w.id + " (penetracao total): resistencia governada pelo metal-base mais fraco (EN 1993-1-8, 4.7.1)");
            } else {
                // produto: NBR 8800:2024, Tabela 9 (0,6 fw / gama w2, sem fator direcional). comparacao: EN 1993-1-8, fu / (beta gama M2)
                const double limit = product ? 0.6 * *w.weldStrength / *criterion.gammaWeld : *w.weldStrength / (*criterion.betaWeld * *criterion.gammaWeld);
                law = weldLaw(effThroat, *m.E, *m.nu, limit, product ? 1.0 : 3.0);
                if (!product) {   // fu da parte mais fraca ligada; avalia os dois planos da garganta a +-45 graus (desfavoravel)
                    law.normalLimit = 0.9 * std::min(*m.fu, *attachedMaterial.fu) / *criterion.gammaWeld;
                    law.bothThroatSides = true;
                    out.assumptions.push_back("solda " + w.id + " (comparacao): alem da resultante, |sigma| normal a garganta <= 0,9 fu / gama M2 (EN 1993-1-8, 4.5.3.2)");
                }
            }
        }

        // Pre-monta a conectividade local da chapa base uma unica vez se usar RBE3
        std::vector<std::array<int, 4>> baseQuads;
        if (useRbe3) {
            std::vector<int> localMap(mesh.nodes.size(), -1);
            for (std::size_t j = 0; j < mesh.plateNodes[basePlateIdx].size(); ++j) {
                localMap[static_cast<std::size_t>(mesh.plateNodes[basePlateIdx][j])] = static_cast<int>(j);
            }
            for (std::size_t e = 0; e < mesh.quads.size(); ++e) {
                if (static_cast<std::size_t>(mesh.quadPlate[e]) == basePlateIdx) {
                    std::array<int, 4> q {};
                    for (std::size_t c = 0; c < 4; ++c) {
                        q[c] = localMap[static_cast<std::size_t>(mesh.quads[e][c])];
                    }
                    baseQuads.push_back(q);
                }
            }
        }

        const bool obliqueWeld = std::abs(other.axisU.dot(base.axisU) - 1.0) > 1e-9 || genericRbe3;
        const fem::Vec3 lineOrigin = !mesh.weldPairs[k].empty() ? mesh.nodes[static_cast<std::size_t>(mesh.weldPairs[k].front().second)] : other.origin;
        const double tieTrans = 1.0e4 * std::max(*m.E, *attachedMaterial.E) * std::min(*base.thickness, *other.thickness);
        const double tieRot = 1.0e4 * std::max(*m.E, *attachedMaterial.E) * std::pow(std::min(*base.thickness, *other.thickness), 3);

        for (std::size_t i = 0; i < mesh.weldPairs[k].size(); ++i) {
            const auto [a, b] = mesh.weldPairs[k][i];
            const fem::Vec3 onMidPlane = mesh.nodes[static_cast<std::size_t>(b)] - (mesh.nodes[static_cast<std::size_t>(b)] - base.origin).dot(unitNormal) * unitNormal;
            const fem::Vec3 point = (obliqueWeld ? onMidPlane : mesh.nodes[static_cast<std::size_t>(a)]) + 0.5 * *base.thickness * side;
            int anchorNode = a;
            fem::Vec3 anchorOffset = point - mesh.nodes[static_cast<std::size_t>(a)];
            if (useRbe3) {
                const auto onBase = [&](std::size_t j) {
                    const fem::Vec3 x = mesh.nodes[static_cast<std::size_t>(obliqueWeld ? mesh.weldPairs[k][j].second : mesh.weldPairs[k][j].first)];
                    return Eigen::Vector2d((x - base.origin).dot(base.axisU.normalized()), (x - base.origin).dot(base.axisV.normalized()));
                };
                const Eigen::Vector2d here = onBase(i);
                Eigen::Vector2d from = i > 0 ? Eigen::Vector2d(0.5 * (onBase(i - 1) + here)) : here;
                Eigen::Vector2d to = i + 1 < mesh.weldPairs[k].size() ? Eigen::Vector2d(0.5 * (onBase(i + 1) + here)) : here;
                auto weights = segmentWeights(mesh.local[basePlateIdx], baseQuads, from, to);
                if (weights.empty()) {
                    // Pequeno recuo para dentro da base caso o cordao esteja exatamente na borda da chapa base (ex.: junta de canto tubular)
                    const Eigen::Vector2d centerBase(0.5 * *base.width, 0.5 * *base.height);
                    const auto nudge = [&](const Eigen::Vector2d &p) {
                        const Eigen::Vector2d d = centerBase - p;
                        return d.norm() > 1e-9 ? Eigen::Vector2d(p + 1e-4 * d.normalized()) : p;
                    };
                    weights = segmentWeights(mesh.local[basePlateIdx], baseQuads, nudge(from), nudge(to));
                }
                if (!weights.empty()) {
                    std::vector<int> nodes;
                    std::vector<double> shares;
                    for (const auto &[node, share] : weights) {
                        nodes.push_back(mesh.plateNodes[basePlateIdx][static_cast<std::size_t>(node)]);
                        shares.push_back(share);
                    }
                    anchorNode = analysis.nodeCount++;
                    anchorOffset = fem::Vec3::Zero();
                    for (LinearConstraint &row : rbe3Constraints(anchorNode, point, nodes, mesh.nodes, shares)) {
                        analysis.constraints.push_back(std::move(row));
                    }
                } else if (model.numerics.weldDistributed) {
                    out.status = JointStatus::Unverifiable;
                    out.issues.push_back({Issue::Kind::MethodLimit, "welds." + w.id, "LIMITE DO METODO: trecho do cordao fora da malha da chapa base (interpolacao)"});
                    return out;
                }
            }
            if (isTied) {
                // L3: junta continua monolitica chapa-chapa (alma-mesa de perfil laminado ou tubular)
                analysis.elements.push_back(std::make_unique<RigidLinkElement>(anchorNode, b, mesh.nodes[static_cast<std::size_t>(b)] - point, tieTrans, tieRot));
                continue;
            }
            auto element = std::make_unique<WeldElement>(anchorNode, b, anchorOffset, point - mesh.nodes[static_cast<std::size_t>(b)], side, unitLong, mesh.weldLengths[k][i], law);
            if (obliqueWeld) {
                element->ignoreRotationAbout(unitNormal);   // o braco no plano da base nao pode passar pelo dof de perfuracao
            }
            if (isDouble || isButt) {
                // Filete duplo (dois cordoes afastados de t) e solda de topo (espessura t) tem rigidez real a flexao fora do plano
                const double rotFactor = isButt ? (1.0 / 12.0) : 0.5;
                const double spring = rotFactor * *attachedMaterial.E * *other.thickness * *other.thickness * mesh.weldLengths[k][i];
                analysis.elements.push_back(std::make_unique<RotationSpringElement>(anchorNode, b, unitLong, spring));
            } else if (obliqueWeld || model.numerics.weldRotationSpring) {
                // articulacao da linha de solda (filete simples): mola de rotacao minuscula em torno do cordao (so numerica; ver RotationSpringElement)
                const double spring = kWeldHingeSpringFactor * *attachedMaterial.E * *other.thickness * *other.thickness * mesh.weldLengths[k][i];
                analysis.elements.push_back(std::make_unique<RotationSpringElement>(a, b, unitLong, spring));
            }
            fe.welds.push_back(element.get());
            fe.weldIndex.push_back(static_cast<int>(k));
            fe.weldNodes.emplace_back(a, b);
            weldCoord.push_back((point - lineOrigin).dot(unitLong));
            analysis.elements.push_back(std::move(element));
        }
        if (isTied) {
            out.assumptions.push_back("junta continua " + w.id + " (L3): continuidade monolitica chapa-chapa por interpolacao RBE3 (sem verificacao de solda)");
        } else {
            out.assumptions.push_back("PROVISORIO: solda " + w.id + " com rigidez E/a e G/a e deformacao limite de 5 %");
            if (useRbe3) {
                out.assumptions.push_back("solda " + w.id + ": lado da base ligado por interpolacao (RBE3) no trecho tributario, condensacao exata");
            }
        }
    }

    // apoios e garra
    std::set<std::pair<int, double>> fixed;
    for (const auto &s : model.supports) {
        for (const int n : edgeNodes(model, mesh, s.plate, s.edge)) {
            for (int d = 0; d < 6; ++d) {
                if (s.fixed[d]) {
                    fixed.insert({6 * n + d, 0.0});
                }
            }
        }
    }
    const std::vector<Load> &loads = model.loadCases.front().loads;
    const Load &load = loads.front();
    int direction = 0;
    load.force.cwiseAbs().maxCoeff(&direction);
    // forca num so eixo global e sem momento: garra rigida (deslocamento imposto). Qualquer outra combinacao (A2.1), ou varias cargas no
    // mesmo caso (L2b, o no inteiro): um no mestre por carga, com elos rigidos, e um fator de carga comum.
    int components = 0;
    for (int d = 0; d < 3; ++d) {
        components += load.force(d) != 0.0 ? 1 : 0;
    }
    const bool epsMode = model.numerics.stopAtUnitLoad;
    const bool combined = loads.size() > 1 || components > 1 || !load.moment.isZero() || load.point.has_value() || !load.otherPlates.empty();
    const bool distributedEps = epsMode && !combined;
    const bool loadControlled = combined || distributedEps;
    double forceSquared = 0.0, momentSquared = 0.0, momentSum = 0.0;
    for (const Load &l : loads) {
        forceSquared += l.force.squaredNorm();
        momentSquared += l.moment.squaredNorm();
        momentSum += l.moment.norm();
    }
    fe.reference = combined ? std::sqrt(forceSquared + momentSquared) : std::abs(load.force(direction));
    fe.loadSign = (!combined && load.force(direction) < 0.0) ? -1.0 : 1.0;
    const auto loadPath = [&](std::size_t k) { return "loadCases[" + std::to_string(caseIndex) + "].loads[" + std::to_string(k) + "]"; };
    std::vector<std::vector<int>> grips;
    std::set<int> loaded;
    for (std::size_t k = 0; k < loads.size(); ++k) {
        std::vector<int> nodes = edgeNodes(model, mesh, loads[k].plate, loads[k].edge);
        for (const auto &other : loads[k].otherPlates) {
            const std::vector<int> more = edgeNodes(model, mesh, other, loads[k].edge);
            nodes.insert(nodes.end(), more.begin(), more.end());
        }
        const std::set<int> own(nodes.begin(), nodes.end());
        for (const int n : own) {
            if (!loaded.insert(n).second) {
                out.status = JointStatus::Unverifiable;
                out.issues.push_back({Issue::Kind::MethodLimit, loadPath(k), "LIMITE DO METODO: duas cargas sobre os mesmos nos"});
                return out;
            }
        }
        grips.push_back(std::move(nodes));
    }
    // deslocamento final imposto: escala da menor chapa carregada; o criterio encerra antes
    double span = 0.0;
    for (const auto &p : model.plates) {
        span = std::max({span, *p.width, *p.height});
    }
    const double opening = 0.1 * span;
    std::vector<int> masters;
    std::vector<fem::Vec3> points;
    std::vector<std::pair<int, double>> controlDofs;
    double controlTarget = 0.0;
    if (!combined && !distributedEps) {
        for (const int n : grips.front()) {
            const int dof = 6 * n + direction;
            if (fixed.count({dof, 0.0})) {
                out.status = JointStatus::Unverifiable;
                out.issues.push_back({Issue::Kind::Invalid, loadPath(0), "DADO INVALIDO: borda carregada presa na direcao da forca"});
                return out;
            }
            fe.loadedDofs.push_back(dof);
            analysis.prescribed.emplace_back(dof, fe.loadSign * opening);
        }
    } else if (distributedEps) {
        // Modo EPS com carga em um eixo: forca distribuida consistente na borda (rotacao livre, sem momento espurio de garra rigida)
        for (const int n : grips.front()) {
            const int dof = 6 * n + direction;
            if (fixed.count({dof, 0.0})) {
                out.status = JointStatus::Unverifiable;
                out.issues.push_back({Issue::Kind::Invalid, loadPath(0), "DADO INVALIDO: borda carregada presa na direcao da forca"});
                return out;
            }
        }
        const Plate &loadedPlate = model.plates[plateIndex(model, load.plate)];
        const fem::Vec3 edgeAxis = (load.edge == Edge::U0 || load.edge == Edge::U1) ? loadedPlate.axisV.normalized() : loadedPlate.axisU.normalized();
        std::vector<std::pair<double, int>> ordered;
        ordered.reserve(grips.front().size());
        for (const int n : grips.front()) {
            ordered.emplace_back((mesh.nodes[n] - loadedPlate.origin).dot(edgeAxis), n);
        }
        std::sort(ordered.begin(), ordered.end());
        std::vector<double> weights(ordered.size(), 1.0);
        if (ordered.size() >= 2 && load.edge != Edge::All) {
            double totalLen = 0.0;
            for (std::size_t i = 0; i < ordered.size(); ++i) {
                const double left = i > 0 ? ordered[i].first - ordered[i - 1].first : 0.0;
                const double right = i + 1 < ordered.size() ? ordered[i + 1].first - ordered[i].first : 0.0;
                weights[i] = 0.5 * (left + right);
                totalLen += weights[i];
            }
            if (totalLen > 1e-12) {
                for (double &w : weights) {
                    w /= totalLen;
                }
            } else {
                std::fill(weights.begin(), weights.end(), 1.0 / static_cast<double>(ordered.size()));
            }
        } else if (!ordered.empty()) {
            std::fill(weights.begin(), weights.end(), 1.0 / static_cast<double>(ordered.size()));
        }
        analysis.load = Eigen::VectorXd::Zero(6 * analysis.nodeCount);
        for (std::size_t i = 0; i < ordered.size(); ++i) {
            const int dof = 6 * ordered[i].second + direction;
            fe.loadedDofs.push_back(dof);
            analysis.load(dof) = load.force(direction) * weights[i];
            controlDofs.emplace_back(dof, fe.loadSign * weights[i]);
        }
        controlTarget = opening;
    }
    for (std::size_t k = 0; combined && k < loads.size(); ++k) {
            for (const int n : grips[k]) {
                for (int d = 0; d < 6; ++d) {
                    if (fixed.count({6 * n + d, 0.0})) {
                        out.status = JointStatus::Unverifiable;
                        out.issues.push_back({Issue::Kind::Invalid, loadPath(k), "DADO INVALIDO: borda carregada tambem apoiada"});
                        return out;
                    }
                }
            }
            fem::Vec3 centroid = fem::Vec3::Zero();
            for (const int n : grips[k]) {
                centroid += mesh.nodes[n];
            }
            centroid /= static_cast<double>(std::max<std::size_t>(grips[k].size(), 1));
            const fem::Vec3 point = loads[k].point.value_or(centroid);
            double youngest = 0.0, thinnest = 1e300;
            for (const auto &p : model.plates) {
                youngest = std::max(youngest, *model.material(p.material)->E);
                thinnest = std::min(thinnest, *p.thickness);
            }
            // penalidade bem acima da rigidez dos nos da casca (membrana ~ E t, flexao ~ E t^3)
            const double translational = 1.0e4 * youngest * thinnest, rotational = 1.0e4 * youngest * thinnest * thinnest * thinnest;
            const int masterNode = analysis.nodeCount++;
            masters.push_back(masterNode);
            points.push_back(point);
            if (model.numerics.loadEdgeCondensed) {
                // mesma cinematica do elo rigido, sem penalidade: u_n = U + Theta x r, theta_n = Theta
                std::set<int> slaves;
                for (const int n : grips[k]) {
                    slaves.insert(n);
                }
                for (const LinearConstraint &row : analysis.constraints) {
                    for (const auto &term : row.terms) {
                        if (slaves.count(term.first / 6)) {
                            out.status = JointStatus::Unverifiable;
                            out.issues.push_back({Issue::Kind::MethodLimit, "numerics.loadEdgeCondensed", "LIMITE DO METODO: borda carregada tambem ligada por interpolacao"});
                            return out;
                        }
                    }
                }
                for (const int n : slaves) {
                    const fem::Vec3 r = mesh.nodes[n] - point;
                    for (int d = 0; d < 3; ++d) {
                        const int i = (d + 1) % 3, j = (d + 2) % 3;   // (Theta x r)_d = Theta_i r_j - Theta_j r_i
                        analysis.constraints.push_back({6 * n + d, {{6 * masterNode + d, 1.0}, {6 * masterNode + 3 + i, r(j)}, {6 * masterNode + 3 + j, -r(i)}}});
                        analysis.constraints.push_back({6 * n + 3 + d, {{6 * masterNode + 3 + d, 1.0}}});
                    }
                }
                out.assumptions.push_back("borda carregada: condensacao exata no no mestre (opcao), sem penalidade");
            } else {
                for (const int n : grips[k]) {
                    analysis.elements.push_back(std::make_unique<RigidLinkElement>(masterNode, n, mesh.nodes[n] - point, translational, rotational));
                }
            }
    }
    if (combined) {
        analysis.load = Eigen::VectorXd::Zero(6 * analysis.nodeCount);
        for (std::size_t k = 0; k < loads.size(); ++k) {
            const Load &l = loads[k];
            for (int d = 0; d < 3; ++d) {
                analysis.load(6 * masters[k] + d) = l.force(d);
                analysis.load(6 * masters[k] + 3 + d) = l.moment(d);
            }
            // controle: soma do trabalho conjugado normalizada; forca pura = deslocamento (mm), momento puro = rotacao (rad)
            for (int d = 0; d < 3; ++d) {
                if (l.force(d) != 0.0) {
                    controlDofs.emplace_back(6 * masters[k] + d, l.force(d) / fe.reference);
                }
                if (l.moment(d) != 0.0) {
                    controlDofs.emplace_back(6 * masters[k] + 3 + d, l.moment(d) / fe.reference);
                }
            }
            out.assumptions.push_back("esforcos de extremidade: borda carregada como corpo rigido (elos rigidos por penalidade) ligado a um no mestre em "
                                      + std::string(l.point ? "ponto informado" : "centro dos nos da borda") + ", onde atua a resultante");
        }
        controlTarget = (0.1 * span * std::sqrt(forceSquared) + 1.0 * std::sqrt(momentSquared)) / fe.reference;   // forca: 10 % do vao em mm; momento: 1 rad
    }
    for (const auto &f : fixed) {
        analysis.prescribed.push_back(f);
    }
    // o modelo representa a fracao da ligacao dada pelas simetrias: a forca do caso e a do modelo
    out.elements = fe.shells.size();
    out.dofs = static_cast<std::size_t>(6 * analysis.nodeCount);

    SolverSettings settings;
    if (loadControlled) {
        settings.control = Control::Displacement;
        settings.controlDofs = controlDofs;
        settings.controlTarget = controlTarget;
    }
    settings.initialIncrement = 0.002;
    settings.maximumIncrement = 0.02;
    settings.minimumIncrement = 1e-7;
    settings.maximumIterations = 40;
    settings.preloadIncrements = 0;
    if (loads.size() > 1) {   // L2b: duas ligacoes em paralelo no patamar (criterio numerico; nao muda o modelo)
        settings.residualAlone = 1e-3;
        out.assumptions.push_back("varias cargas no caso: passo aceito com residuo abaixo de 1/1000 da tolerancia mesmo sem atender os criterios de correcao e de energia");
    }
    // L2b: dentro da folga do furo as forcas sao quase nulas, e o ruido de arredondamento do elo rigido (1e-4 N) passava da tolerancia
    // relativa. So muda o criterio de convergencia, e so nos casos com folga e esforcos combinados (os demais ficam bit a bit iguais).
    if (combined && std::any_of(fe.bolts.begin(), fe.bolts.end(), [](const auto &bolt) { return bolt.element->hasClearance(); })) {
        settings.loadFloor = 1e-2;
        out.assumptions.push_back("folga no furo com esforcos combinados: residuo comparado com pelo menos 1/100 da carga do caso (criterio numerico; nao muda o modelo)");
    }
    if (!loadControlled) {
        settings.extent = 3.0;   // deslocamento imposto de ate 30 % do vao quando o criterio ainda nao foi atingido em 10 %
    }
    for (const auto &g : model.boltGroups) {
        if (g.preload.value_or(0.0) > 0.0) {
            settings.preloadIncrements = 4;
        }
    }
    for (const auto &p : model.plates) {
        settings.characteristicLength = std::min(settings.characteristicLength, *p.thickness);
    }

    const double strainLimit = *criterion.strainLimit;
    double previousRatio = 0.0, previousEpsRatio = 0.0, previousFactor = 0.0;
    bool reached = false, epsReached = false, cancelled = false;
    int step = 0;
    // estado dos parafusos, soldas e concreto no passo anterior e no fator de carga limite (mesma interpolacao da carga)
    std::vector<JointBoltResult> previousBolts, limitBolts;
    std::vector<JointWeldResult> previousWelds, limitWelds;
    double previousPlateStrain = 0.0, previousPlateStress = 0.0, previousPlateStressRatio = 0.0;
    double previousConcreteStress = 0.0, previousConcretePeakStress = 0.0, previousConcreteRatio = 0.0;
    const auto boltState = [&] {
        std::vector<JointBoltResult> state;
        for (const auto &bolt : fe.bolts) {
            state.push_back({bolt.group, bolt.position, bolt.element->response().tension / bolt.share, bolt.element->response().deformationRatio,
                             bolt.element->response().shear / bolt.share, bearingRatio(model, bolt), punchingRatio(model, bolt), slipRatio(model, fe, bolt)});
        }
        return state;
    };
    // Avaliacao integrada por cordao de solda (redistribuicao plastica, separando trechos tracionado e comprimido)
    const auto weldStressFor = [&](const WeldLaw &law, const Eigen::Vector3d &s) {
        double eq = 0.0;
        if (law.bothThroatSides) {
            constexpr double kInvSqrt2 = 0.70710678118654752440;
            const double sp1 = (s(0) + s(1)) * kInvSqrt2, tp1 = (-s(0) + s(1)) * kInvSqrt2;
            const double sp2 = (s(0) - s(1)) * kInvSqrt2, tp2 = (s(0) + s(1)) * kInvSqrt2;
            eq = std::max(std::sqrt(sp1 * sp1 + law.shearFactor * (tp1 * tp1 + s(2) * s(2))),
                          std::sqrt(sp2 * sp2 + law.shearFactor * (tp2 * tp2 + s(2) * s(2))));
        } else {
            eq = std::sqrt(s(0) * s(0) + law.shearFactor * (s(1) * s(1) + s(2) * s(2)));
        }
        double ratio = law.limit > 0.0 ? eq / law.limit : 0.0;
        if (law.normalLimit > 0.0) {
            const double sn = law.bothThroatSides ? (std::abs(s(0)) + std::abs(s(1))) * 0.70710678118654752440 : std::abs(s(0));
            ratio = std::max(ratio, sn / law.normalLimit);
        }
        return std::pair {eq, ratio};
    };
    const auto weldState = [&] {
        std::vector<JointWeldResult> state;
        state.reserve(model.welds.size());
        struct Accum {
            Eigen::Vector3d fTotal {Eigen::Vector3d::Zero()};
            double aTotal {0.0};
            double asTotal {0.0};
            double mNormal {0.0}, mTransverse {0.0};
            const WeldLaw *law {nullptr};
        };
        std::vector<Accum> accum(model.welds.size());
        for (const auto &w : model.welds) {
            state.push_back({w.id, 0.0, 0.0, 0.0});
        }
        for (std::size_t i = 0; i < fe.welds.size(); ++i) {
            const std::size_t idx = static_cast<std::size_t>(fe.weldIndex[i]);
            JointWeldResult &w = state[idx];
            w.maxEquivalentPlasticStrain = std::max(w.maxEquivalentPlasticStrain, fe.welds[i]->equivalentPlasticStrain());
            const Eigen::Vector3d s = fe.welds[i]->stress();
            const double a = fe.welds[i]->area();
            Accum &ac = accum[idx];
            ac.law = &fe.welds[i]->law();
            ac.fTotal += a * s;
            ac.aTotal += a;
            ac.asTotal += a * weldCoord[i];
        }
        for (std::size_t i = 0; i < fe.welds.size(); ++i) {
            const std::size_t idx = static_cast<std::size_t>(fe.weldIndex[i]);
            Accum &ac = accum[idx];
            if (!(ac.aTotal > 0.0)) {
                continue;
            }
            const double x = weldCoord[i] - ac.asTotal / ac.aTotal;
            const double a = fe.welds[i]->area();
            const Eigen::Vector3d s = fe.welds[i]->stress();
            ac.mNormal += a * x * s(0);
            ac.mTransverse += a * x * s(1);
        }
        for (std::size_t idx = 0; idx < model.welds.size(); ++idx) {
            const Accum &ac = accum[idx];
            if (!ac.law || !(ac.aTotal > 0.0)) {
                continue;
            }
            const Eigen::Vector3d sForce = ac.fTotal / ac.aTotal;
            const auto [eqF, rF] = weldStressFor(*ac.law, sForce);
            double eq = eqF;
            double r = rF;
            const double wPl = ac.law->throat > 0.0 ? ac.aTotal * ac.aTotal / (4.0 * ac.law->throat) : 0.0;
            if (wPl > 0.0 && (ac.mNormal != 0.0 || ac.mTransverse != 0.0)) {
                // Interacao plastica forca-momento da secao retangular da garganta (EN 1993-1-1, 6.2.9.1 e EN 1993-1-8, 4.5.3.2):
                // (lambda * rF)^2 + lambda * rM = 1 => razao plastica = 1 / lambda = 0,5 * (rM + sqrt(rM^2 + 4 * rF^2))
                const Eigen::Vector3d sMoment(ac.mNormal / wPl, ac.mTransverse / wPl, 0.0);
                const auto [eqM, rM] = weldStressFor(*ac.law, sMoment);
                eq = 0.5 * (eqM + std::sqrt(eqM * eqM + 4.0 * eqF * eqF));
                r = 0.5 * (rM + std::sqrt(rM * rM + 4.0 * rF * rF));
            }
            state[idx].maxEquivalentStress = eq;
            state[idx].stressRatio = r;
        }
        return state;
    };
    // Area efetiva de apoio no concreto (EN 1993-1-8, 6.2.5; livro CBFEM, 3.9.2): c = t sqrt(fy / (3 fjd gama))
    std::vector<double> contactEffectiveArea(model.contacts.size(), 0.0);
    std::vector<char> contactInEffective(fe.contacts.size(), 0);
    for (std::size_t ci = 0; ci < model.contacts.size(); ++ci) {
        const Contact &c = model.contacts[ci];
        if (!c.plateB.empty() || !c.bearingStrength) {
            continue;
        }
        const std::size_t baseIdx = plateIndex(model, c.plateA);
        const Plate &base = model.plates[baseIdx];
        const JointMaterial &mat = *model.material(base.material);
        const double spread = *base.thickness * std::sqrt(*mat.fy / (3.0 * *c.bearingStrength * *criterion.gammaPlate));
        std::vector<std::array<double, 4>> rects;
        for (const auto &w : model.welds) {
            if (w.base != c.plateA) {
                continue;
            }
            const Plate &att = model.plates[plateIndex(model, w.attached)];
            const fem::Vec3 p0 = att.origin;
            const fem::Vec3 p1 = att.origin + *att.width * att.axisU;
            const double u0 = (p0 - base.origin).dot(base.axisU), u1 = (p1 - base.origin).dot(base.axisU);
            const double v0 = (p0 - base.origin).dot(base.axisV), v1 = (p1 - base.origin).dot(base.axisV);
            const fem::Vec3 attNorm = att.axisU.cross(att.axisV).normalized();
            const double ht = 0.5 * *att.thickness;
            const double uPad = ht * std::abs(attNorm.dot(base.axisU)) + spread;
            const double vPad = ht * std::abs(attNorm.dot(base.axisV)) + spread;
            rects.push_back({std::max(0.0, std::min(u0, u1) - uPad), std::min(*base.width, std::max(u0, u1) + uPad),
                             std::max(0.0, std::min(v0, v1) - vPad), std::min(*base.height, std::max(v0, v1) + vPad)});
        }
        if (rects.empty()) {
            rects.push_back({0.0, *base.width, 0.0, *base.height});
        }
        contactEffectiveArea[ci] = unionRectArea(rects);
        for (std::size_t j = 0; j < fe.contacts.size(); ++j) {
            if (fe.contactIndex[j] != static_cast<int>(ci)) {
                continue;
            }
            const fem::Vec3 &pos = mesh.nodes[static_cast<std::size_t>(fe.contactNode[j])];
            const double u = (pos - base.origin).dot(base.axisU);
            const double v = (pos - base.origin).dot(base.axisV);
            for (const auto &r : rects) {
                if (u >= r[0] - 1e-6 && u <= r[1] + 1e-6 && v >= r[2] - 1e-6 && v <= r[3] + 1e-6) {
                    contactInEffective[j] = 1;
                    break;
                }
            }
        }
    }
    struct ConcreteState {
        double maxStress {0.0}, maxPeakStress {0.0}, maxRatio {0.0}, governingStrength {0.0};
        std::string governing;
    };
    const auto concreteState = [&] {
        ConcreteState cs;
        for (std::size_t ci = 0; ci < model.contacts.size(); ++ci) {
            const Contact &c = model.contacts[ci];
            if (!c.plateB.empty() || !c.bearingStrength) {
                continue;
            }
            double sumFIn = 0.0, sumAIn = 0.0, sumFTotal = 0.0, peakIn = 0.0;
            for (std::size_t j = 0; j < fe.contacts.size(); ++j) {
                if (fe.contactIndex[j] == static_cast<int>(ci) && fe.contacts[j]->force() > 0.0) {
                    const double f = fe.contacts[j]->force();
                    sumFTotal += f;
                    if (contactInEffective[j]) {
                        sumFIn += f;
                        sumAIn += fe.contactArea[j];
                        if (fe.contactArea[j] > 0.0) {
                            peakIn = std::max(peakIn, f / fe.contactArea[j]);
                        }
                    }
                }
            }
            double avgStress = 0.0;
            if (sumAIn > 0.0) {
                avgStress = std::max(avgStress, sumFIn / sumAIn);
            }
            if (contactEffectiveArea[ci] > 0.0 && sumFTotal > 0.0) {
                avgStress = std::max(avgStress, sumFTotal / contactEffectiveArea[ci]);
            }
            if (peakIn > cs.maxPeakStress) {
                cs.maxPeakStress = peakIn;
            }
            if (avgStress > 0.0) {
                const double r = avgStress / *c.bearingStrength;
                if (avgStress > cs.maxStress) {
                    cs.maxStress = avgStress;
                }
                if (r > cs.maxRatio) {
                    cs.maxRatio = r;
                    cs.governingStrength = *c.bearingStrength;
                    cs.governing = "concrete:" + c.id;
                }
            }
        }
        return cs;
    };
    // flambagem linear (antes da analise nao linear: os elementos ainda sem historico). Protensao fora.
    {
        const double reference = loadControlled ? 1e-3 : 1e-4;
        const BucklingResult buckling = linearBuckling(analysis, 1, reference, 0.0);
        if (buckling.ok && !buckling.factors.empty()) {
            double multiplier = buckling.factors.front();
            if (!loadControlled) {   // o fator e do deslocamento imposto: converte para fator de carga pela reacao
                double reaction = 0.0;
                for (const int dof : fe.loadedDofs) {
                    reaction += buckling.referenceInternal(dof);
                }
                multiplier *= fe.loadSign * reaction / reference / fe.reference;
            }
            if (multiplier > 0.0) {
                out.alphaCr = multiplier;
                fe.bucklingMode = buckling.modes.front();
                if (multiplier < 15.0) {
                    out.assumptions.push_back(text("flambagem linear: alphaCr = %.2f, abaixo de 15: efeitos de 2a ordem podem ser relevantes (informativo, nao altera o resultado)", multiplier));
                }
            }
        } else if (!buckling.ok) {
            out.assumptions.push_back("flambagem linear nao avaliada: " + buckling.message);
        }
    }

    // razao de utilizacao (>= 1 = limite) no estado atual dos elementos, o componente que governa e a deformacao da chapa
    struct LimitState {
        double ratio {0.0}, plateStrain {0.0};
        std::string component;
    };
    const auto limitState = [&] {
        double ratio = 0.0;
        std::string component;
        const auto consider = [&](double value, const std::string &name) {
            if (value > ratio) {
                ratio = value;
                component = name;
            }
        };
        double plateStrain = 0.0, pointPeak = 0.0;
        std::size_t peakPlate = 0;
        for (std::size_t e = 0; e < fe.shells.size(); ++e) {
            const double strain = fe.shells[e]->maxEquivalentPlasticStrain();
            if (strain > pointPeak) {
                pointPeak = strain;
                peakPlate = mesh.quadPlate[e];
            }
        }
        // (b) e (c) sao medias: valem para a ligacao; a chapa citada e a do maior pico por ponto
        plateStrain = measure == StrainMeasureKind::NonlocalMean ? strainField.nonlocalPeak()
                      : (measure == StrainMeasureKind::ElementMean ? strainField.elementAveragePeak() : pointPeak);
        consider(plateStrain / strainLimit, "plate:" + model.plates[peakPlate].id);
        for (const auto &bolt : fe.bolts) {
            consider(bolt.element->response().deformationRatio, "bolt:" + bolt.group + "#" + std::to_string(bolt.position));
            consider(bearingRatio(model, bolt), "bearing:" + bolt.group + "#" + std::to_string(bolt.position));
            consider(punchingRatio(model, bolt), "punching:" + bolt.group + "#" + std::to_string(bolt.position));
            if (!product) {   // NBR 8800:2024, 6.3.4.4: deslizamento em furo padrao e ELS, nao entra no ELU
                consider(slipRatio(model, fe, bolt), "slip:" + bolt.group + "#" + std::to_string(bolt.position));
            }
        }
        for (std::size_t i = 0; i < fe.welds.size(); ++i) {
            consider(fe.welds[i]->equivalentPlasticStrain() / 0.05, "weld:" + model.welds[fe.weldIndex[i]].id);
        }
        const ConcreteState cs = concreteState();
        if (cs.maxRatio > 0.0) {
            consider(cs.maxRatio, cs.governing);
        }
        return LimitState {ratio, plateStrain, component};
    };
    // Aproveitamento na carga atual (modo EPS): inclui razao de forca nos parafusos e razao plastica dos cordoes de solda (EN 1993-1-1, 6.2.9.1)
    const auto epsState = [&](const LimitState &base, const std::vector<JointWeldResult> &welds) {
        LimitState outState = base;
        const auto consider = [&](double value, const std::string &name) {
            if (value > outState.ratio) {
                outState.ratio = value;
                outState.component = name;
            }
        };
        for (const auto &bolt : fe.bolts) {
            consider(bolt.element->response().forceRatio, "bolt:" + bolt.group + "#" + std::to_string(bolt.position));
        }
        for (const auto &w : welds) {
            consider(w.stressRatio, "weld:" + w.id);
        }
        return outState;
    };
    // Localizacao do limite: o fator informado e interpolado entre dois passos, e a lei do parafuso tem quina no patamar.
    // O passo que atravessa o limite e refeito menor enquanto o fator variar mais de 1 % nele (parametro numerico).
    settings.refine = [&](double stepFactor, double, const Eigen::VectorXd &internal) {
        double reaction = 0.0;
        for (const int dof : fe.loadedDofs) {
            reaction += internal(dof);
        }
        const double factor = loadControlled ? stepFactor : fe.loadSign * reaction / fe.reference;
        if (epsMode && previousFactor < 1.0 && factor >= 1.0 && std::abs(factor - previousFactor) > 0.01) {
            return true;
        }
        return previousRatio < 1.0 && std::abs(factor - previousFactor) > 0.01 * std::abs(factor) && limitState().ratio >= 1.0;
    };

    out.solver = analyze(analysis, settings, [&](const StepRecord &record, const Eigen::VectorXd &u, const Eigen::VectorXd &internal) {
        double reaction = 0.0;
        for (const int dof : fe.loadedDofs) {
            reaction += internal(dof);
        }
        const double factor = loadControlled ? record.factor : fe.loadSign * reaction / fe.reference;
        const double displacement = loadControlled ? record.control : record.factor * opening;
        const LimitState state = limitState();
        std::vector<JointWeldResult> welds = weldState();
        const LimitState eps = epsMode ? epsState(state, welds) : state;
        const double ratio = state.ratio, plateStrain = state.plateStrain;
        const std::string &component = state.component;
        if (displacement > 0.0 && out.initialStiffness == 0.0) {
            out.initialStiffness = factor * fe.reference / displacement;
        }
        JointCurvePoint point;
        point.caseId = caseId;
        point.loadFactor = factor;
        point.displacement = displacement;
        for (std::size_t k = 0; k < masters.size(); ++k) {
            if (loads[k].moment.norm() > 0.0) {
                const fem::Vec3 theta(u(6 * masters[k] + 3), u(6 * masters[k] + 4), u(6 * masters[k] + 5));
                point.rotation = theta.dot(loads[k].moment.normalized());
                point.hasRotation = true;
                break;
            }
        }
        out.curve.push_back(point);
        double plateStress = 0.0, plateStressRatio = 0.0;
        std::vector<JointPlateResult> perPlate;
        perPlate.reserve(model.plates.size());
        for (const auto &p : model.plates) {
            perPlate.push_back({p.id, 0.0, 0.0, 0.0, 0.0});
        }
        const double sLim = model.criterion.strainLimit ? *model.criterion.strainLimit : 0.05;
        for (std::size_t e = 0; e < fe.shells.size(); ++e) {
            const double vm = fe.shells[e]->maxEquivalentStress();
            const double ep = fe.shells[e]->maxEquivalentPlasticStrain();
            plateStress = std::max(plateStress, vm);
            const double fyDesign = fe.shells[e]->section().material.yield;
            const double sr = fyDesign > 0.0 ? vm / fyDesign : 0.0;
            if (fyDesign > 0.0) {
                plateStressRatio = std::max(plateStressRatio, sr);
            }
            if (e < fe.mesh.quadPlate.size()) {
                const int pi = fe.mesh.quadPlate[e];
                if (pi >= 0 && static_cast<std::size_t>(pi) < perPlate.size()) {
                    JointPlateResult &pr = perPlate[static_cast<std::size_t>(pi)];
                    pr.maxEquivalentStress = std::max(pr.maxEquivalentStress, vm);
                    pr.maxPlasticStrain = std::max(pr.maxPlasticStrain, ep);
                    pr.stressRatio = std::max(pr.stressRatio, sr);
                    pr.strainRatio = sLim > 0.0 ? std::max(pr.strainRatio, ep / sLim) : 0.0;
                }
            }
        }
        out.maxPlateStrain = plateStrain;
        out.maxPlateStress = plateStress;
        out.plateStressRatio = plateStressRatio;
        out.plateResults = std::move(perPlate);
        const ConcreteState cs = concreteState();
        out.maxConcreteStress = cs.maxStress;
        out.maxConcretePeakStress = cs.maxPeakStress;
        out.concreteBearingRatio = cs.maxRatio;
        std::vector<JointBoltResult> bolts = boltState();
        const bool hitLimit = record.factor > 0.0 && ratio >= 1.0;
        const bool hitUnit = epsMode && record.factor > 0.0 && factor >= 1.0;
        if (hitLimit || hitUnit) {
            double f = 1.0;
            if (hitLimit && (!hitUnit || (1.0 - previousRatio) / std::max(ratio - previousRatio, 1e-12)
                                             <= (1.0 - previousFactor) / std::max(factor - previousFactor, 1e-12))) {
                f = (1.0 - previousRatio) / std::max(ratio - previousRatio, 1e-12);
                out.loadFactorAtLimit = previousFactor + f * (factor - previousFactor);
                out.utilization = 1.0 / std::max(out.loadFactorAtLimit, 1e-12);
                out.governingComponent = component;
            } else {
                f = (1.0 - previousFactor) / std::max(factor - previousFactor, 1e-12);
                out.loadFactorAtLimit = 0.0;   // modo EPS: capacidade limite nao foi atingida nem buscada
                out.utilization = previousEpsRatio + f * (eps.ratio - previousEpsRatio);
                out.governingComponent = eps.component;
                epsReached = true;
            }
            reached = true;
            const auto at = [f](double before, double now) { return before + f * (now - before); };
            out.maxPlateStrain = at(previousPlateStrain, plateStrain);
            out.maxPlateStress = at(previousPlateStress, plateStress);
            out.plateStressRatio = at(previousPlateStressRatio, plateStressRatio);
            out.maxConcreteStress = at(previousConcreteStress, cs.maxStress);
            out.maxConcretePeakStress = at(previousConcretePeakStress, cs.maxPeakStress);
            out.concreteBearingRatio = at(previousConcreteRatio, cs.maxRatio);
            if (cs.governingStrength > 0.0 && out.maxConcretePeakStress > 1.25 * cs.governingStrength && out.concreteBearingRatio < 1.0) {
                char buf[256];
                std::snprintf(buf, sizeof(buf),
                              "concreto: pico local de compressao (%.2f MPa) excede fjd (%.2f MPa) enquanto a media em Aeff e %.2f MPa (verifique esmagamento sob flexao)",
                              out.maxConcretePeakStress, cs.governingStrength, out.maxConcreteStress);
                out.warnings.emplace_back(buf);
            }
            limitBolts = bolts;
            for (std::size_t i = 0; i < limitBolts.size(); ++i) {
                const bool before = i < previousBolts.size();
                limitBolts[i].force = at(before ? previousBolts[i].force : 0.0, bolts[i].force);
                limitBolts[i].ratio = at(before ? previousBolts[i].ratio : 0.0, bolts[i].ratio);
                limitBolts[i].shear = at(before ? previousBolts[i].shear : 0.0, bolts[i].shear);
                limitBolts[i].bearing = at(before ? previousBolts[i].bearing : 0.0, bolts[i].bearing);
                limitBolts[i].punching = at(before ? previousBolts[i].punching : 0.0, bolts[i].punching);
                limitBolts[i].slipRatio = at(before ? previousBolts[i].slipRatio : 0.0, bolts[i].slipRatio);
            }
            limitWelds = welds;
            for (std::size_t i = 0; i < limitWelds.size(); ++i) {
                const bool before = i < previousWelds.size();
                limitWelds[i].maxEquivalentPlasticStrain = at(before ? previousWelds[i].maxEquivalentPlasticStrain : 0.0, welds[i].maxEquivalentPlasticStrain);
                limitWelds[i].maxEquivalentStress = at(before ? previousWelds[i].maxEquivalentStress : 0.0, welds[i].maxEquivalentStress);
                limitWelds[i].stressRatio = at(before ? previousWelds[i].stressRatio : 0.0, welds[i].stressRatio);
            }
        }
        previousBolts = std::move(bolts);
        previousWelds = std::move(welds);
        previousPlateStrain = plateStrain;
        previousPlateStress = plateStress;
        previousPlateStressRatio = plateStressRatio;
        previousConcreteStress = cs.maxStress;
        previousConcretePeakStress = cs.maxPeakStress;
        previousConcreteRatio = cs.maxRatio;
        previousRatio = ratio;
        previousEpsRatio = eps.ratio;
        previousFactor = factor;
        if (onStep && !onStep(fe, out.curve.back(), u, step++)) {
            cancelled = true;
            return false;
        }
        return !reached;
    });

    if (out.solver.u.size() && combined) {
        // equilibrio vetorial nos tres eixos: resultante transmitida pelo mestre + apoios + contatos + parafusos
        const Eigen::VectorXd &u = out.solver.u;
        fem::Vec3 applied = fem::Vec3::Zero(), others = fem::Vec3::Zero(), moment = fem::Vec3::Zero(), appliedMoment = fem::Vec3::Zero();
        double forceScale = 0.0, momentScale = 0.0;
        for (std::size_t k = 0; k < masters.size(); ++k) {
            const fem::Vec3 f = out.solver.internal.segment<3>(6 * masters[k]), m = out.solver.internal.segment<3>(6 * masters[k] + 3);
            applied += f;
            forceScale += f.norm();
            moment += points[k].cross(f) + m;
            appliedMoment += points[k].cross(f) + m;
            momentScale += f.norm() * span + m.norm();
        }
        bool momentKnown = true;   // apoio ou elemento preso ao chao em no virtual nao tem posicao: momento nao e calculado
        const auto momentOf = [&](int dof, double value) {
            const std::size_t node = static_cast<std::size_t>(dof / 6);
            if (node >= mesh.nodes.size()) {
                momentKnown = false;
            } else if (dof % 6 < 3) {
                moment += mesh.nodes[node].cross(value * fem::Vec3::Unit(dof % 6));
            } else {
                moment += value * fem::Vec3::Unit(dof % 6 - 3);
            }
        };
        for (const auto &f : fixed) {
            if (f.first % 6 < 3) {
                others(f.first % 6) += out.solver.internal(f.first);
            }
            momentOf(f.first, out.solver.internal(f.first));
        }
        const auto reactionOf = [&](Element &element) {
            Eigen::VectorXd local(static_cast<int>(element.dofs.size()));
            for (std::size_t i = 0; i < element.dofs.size(); ++i) {
                local(static_cast<int>(i)) = u(element.dofs[i]);
            }
            ElementEvaluation evaluation;
            element.evaluate(local, Stage {}, evaluation);
            fem::Vec3 sum = fem::Vec3::Zero();
            for (std::size_t i = 0; i < element.dofs.size(); ++i) {
                if (element.dofs[i] % 6 < 3) {
                    sum(element.dofs[i] % 6) += evaluation.force(static_cast<int>(i));
                }
            }
            return std::make_pair(sum, evaluation.force);
        };
        // elemento preso ao chao: a sua forca e reacao externa (a parte entre chapas se anula na soma)
        const auto ground = [&](const Element &element, const Eigen::VectorXd &force) {
            for (std::size_t i = 0; i < element.dofs.size(); ++i) {
                momentOf(element.dofs[i], -force(static_cast<int>(i)));
            }
        };
        for (auto *contact : fe.contacts) {
            const auto [sum, force] = reactionOf(*contact);
            others -= sum;
            if (contact->grounded()) {
                ground(*contact, force);
            }
        }
        for (const auto &bolt : fe.bolts) {
            const auto [sum, force] = reactionOf(*bolt.element);
            others -= sum;
            if (bolt.element->grounded()) {
                ground(*bolt.element, force);
            }
        }
        // escala de forca: a resultante transmitida ou, no momento puro, o momento dividido pelo vao (a forca dos apoios que o equilibra)
        const double scale = std::max({forceScale, out.solver.factor * momentSum / span, 1e-12});
        out.equilibriumError = (applied + others).norm() / scale;
        out.momentEquilibriumError = momentKnown ? moment.norm() / std::max(momentScale, 1e-12) : -1.0;
        out.supportForce = others;
        out.supportMoment = moment - appliedMoment;
    } else if (out.solver.u.size()) {
        // equilibrio na direcao da carga: garra + apoios + contatos + parafusos tem de se anular
        double applied = 0.0, others = 0.0;
        std::set<int> gripDofs(fe.loadedDofs.begin(), fe.loadedDofs.end());
        for (const int dof : gripDofs) {
            applied += out.solver.internal(dof);
        }
        for (const auto &f : fixed) {
            if (f.first % 6 == direction) {
                others += out.solver.internal(f.first);
            }
        }
        const Eigen::VectorXd &u = out.solver.u;
        const auto reactionOf = [&](Element &element) {
            Eigen::VectorXd local(static_cast<int>(element.dofs.size()));
            for (std::size_t i = 0; i < element.dofs.size(); ++i) {
                local(static_cast<int>(i)) = u(element.dofs[i]);
            }
            ElementEvaluation evaluation;
            element.evaluate(local, Stage {}, evaluation);
            double sum = 0.0;
            for (std::size_t i = 0; i < element.dofs.size(); ++i) {
                if (element.dofs[i] % 6 == direction) {
                    sum += evaluation.force(static_cast<int>(i));
                }
            }
            return sum;
        };
        for (auto *contact : fe.contacts) {
            others -= reactionOf(*contact);   // apoio rigido: a forca do elemento sobre os nos esta em `internal`
        }
        for (const auto &bolt : fe.bolts) {
            others -= reactionOf(*bolt.element);
        }
        out.equilibriumError = std::abs(applied + others) / std::max(std::abs(applied), 1e-12);
    }
    // sem limite atingido (falha): vale o ultimo passo
    out.bolts = reached ? limitBolts : boltState();
    out.welds = reached ? limitWelds : weldState();

    out.assumptions.push_back(std::string("criterio ") + (product ? "NBR 8800 (produto)" : "EN (comparacao)") + ": deformacao plastica equivalente de "
                              + text("%g %%", 100.0 * strainLimit)
                              + (measure == StrainMeasureKind::NonlocalMean ? " na media nao local (raio t/2)" : (measure == StrainMeasureKind::ElementMean ? " na media por elemento" : " no pico por ponto")) + (criterion.provisional ? " (PROVISORIO)" : ""));
    out.assumptions.push_back("PROVISORIO: integracao na espessura " + std::string(simpson ? "Simpson" : "Lobatto") + " de "
                              + std::to_string(sectionLayers) + " pontos; incremento maximo de deformacao de 1 ey");
    if (integration == ThicknessIntegration::Lobatto5) {
        out.assumptions.push_back("opcao rapida (Lobatto de 5 pontos): na secao plastificada M / Mpl = 0,913, contra 1,000 do padrao (Simpson de 5 pontos)");
    }
    if (model.meshRule.maximumElementSize) {
        out.assumptions.push_back((model.meshRule.provisional ? std::string("PROVISORIO: ") : std::string()) + "regra de malha: elementos de ate "
                                  + text("%g mm", *model.meshRule.maximumElementSize) + "; " + model.meshRule.declaredBias);
    } else {
        out.warnings.push_back("INDICATIVO: sem regra de malha validada para esta geometria; a resistencia depende da malha");
    }
    out.indicative = !model.meshRule.maximumElementSize || model.meshRule.provisional || criterion.provisional;

    if (cancelled) {
        out.status = JointStatus::Failed;
        out.failure = "analise cancelada";
    } else if (!reached) {
        out.status = JointStatus::Failed;
        out.failure = out.solver.status == AnalysisStatus::Completed ? "criterio nao atingido no deslocamento maximo" : out.solver.message;
    } else if (!epsReached && !(out.loadFactorAtLimit > 0.0)) {
        out.status = JointStatus::Failed;
        out.failure = "resistencia nao positiva";
    } else {
        out.status = JointStatus::Ok;
        if (!epsReached) {
            out.utilization = 1.0 / out.loadFactorAtLimit;
            if (!out.curve.empty() && out.curve.front().hasRotation) {
                // curva M-phi: momento = fator * |momento do caso|; o momento de calculo e o do caso (fator 1)
                const double applied = load.moment.norm();
                std::vector<RotationPoint> points {{0.0, 0.0}};
                for (const auto &p : out.curve) {
                    points.push_back({p.loadFactor * applied, p.rotation});
                }
                out.rigidity = analyzeMomentRotation(points, out.loadFactorAtLimit * applied, applied);
            }
        }
    }
    return out;
}

JointResult analyzeJoint(const JointModel &model, const JointStepCallback &onStep)
{
    JointResult out;
    out.assumptions = model.assumptions;
    const std::vector<Issue> issues = validateJointModel(model);
    if (!issues.empty()) {
        out.status = JointStatus::Unverifiable;
        out.issues = issues;
        return out;
    }
    std::vector<JointResult> each;
    for (std::size_t c = 0; c < model.loadCases.size(); ++c) {
        JointModel single = model;
        single.loadCases = {model.loadCases[c]};
        each.push_back(analyzeLoadCase(single, onStep, c));
        if (each.back().status != JointStatus::Ok) {
            // um caso sem resultado tira o resultado da ligacao: o dos outros casos nao pode valer sozinho
            JointResult failed = each.back();
            failed.utilization = 0.0;
            failed.loadFactorAtLimit = 0.0;
            if (failed.status == JointStatus::Failed) {
                failed.failure = "caso " + model.loadCases[c].id + ": " + failed.failure;
            }
            return failed;
        }
    }
    std::size_t governing = 0;
    for (std::size_t c = 1; c < each.size(); ++c) {
        if (each[c].utilization > each[governing].utilization) {
            governing = c;
        }
    }
    JointResult top = each[governing];
    top.governingCase = model.loadCases[governing].id;
    top.reference = assessReference(model);
    top.indicative = top.reference.status != "validated";
    for (std::size_t c = 0; c < each.size(); ++c) {
        JointCaseResult r;
        r.id = model.loadCases[c].id;
        r.status = each[c].status;
        r.loadFactorAtLimit = each[c].loadFactorAtLimit;
        r.utilization = each[c].utilization;
        r.governingComponent = each[c].governingComponent;
        r.maxPlateStrain = each[c].maxPlateStrain;
        r.maxPlateStress = each[c].maxPlateStress;
        r.plateStressRatio = each[c].plateStressRatio;
        r.plateResults = each[c].plateResults;
        r.maxConcreteStress = each[c].maxConcreteStress;
        r.maxConcretePeakStress = each[c].maxConcretePeakStress;
        r.concreteBearingRatio = each[c].concreteBearingRatio;
        r.equilibriumError = each[c].equilibriumError;
        r.momentEquilibriumError = each[c].momentEquilibriumError;
        r.supportForce = each[c].supportForce;
        r.supportMoment = each[c].supportMoment;
        r.alphaCr = each[c].alphaCr;
        r.curve = each[c].curve;
        r.bolts = each[c].bolts;
        r.rigidity = each[c].rigidity;
        top.cases.push_back(std::move(r));
    }
    if (each.size() > 1) {
        top.assumptions.push_back("casos de carga resolvidos separadamente; vale o de maior aproveitamento (" + top.governingCase + ")");
    }
    return top;
}

} // namespace cbfem
