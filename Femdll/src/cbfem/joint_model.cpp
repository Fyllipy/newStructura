#include "joint_model.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace cbfem {

const char *issueKindName(Issue::Kind kind)
{
    switch (kind) {
    case Issue::Kind::Missing: return "missing";
    case Issue::Kind::Invalid: return "invalid";
    case Issue::Kind::MethodLimit: return "methodLimit";
    }
    return "invalid";
}

const JointMaterial *JointModel::material(const std::string &id) const
{
    for (const auto &m : materials) {
        if (m.id == id) {
            return &m;
        }
    }
    return nullptr;
}

const Plate *JointModel::plate(const std::string &id) const
{
    for (const auto &p : plates) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

std::vector<Issue> validateJointModel(const JointModel &model)
{
    std::vector<Issue> issues;
    const auto add = [&](Issue::Kind kind, const std::string &path, const std::string &message) { issues.push_back({kind, path, message}); };
    const auto positive = [&](const Real &value, const std::string &path) {
        if (!value) {
            add(Issue::Kind::Missing, path, "FALTA INFORMAR");
        } else if (!(*value > 0.0) || !std::isfinite(*value)) {
            add(Issue::Kind::Invalid, path, "DADO INVALIDO: deve ser positivo");
        }
    };
    const auto at = [](const char *list, std::size_t i) { return std::string(list) + "[" + std::to_string(i) + "]"; };
    std::set<std::string> ids;
    const auto unique = [&](const std::string &id, const std::string &path) {
        if (id.empty()) {
            add(Issue::Kind::Missing, path + ".id", "FALTA INFORMAR");
        } else if (!ids.insert(id).second) {
            add(Issue::Kind::Invalid, path + ".id", "DADO INVALIDO: identificador repetido");
        }
    };
    const auto knownPlate = [&](const std::string &id, const std::string &path) {
        if (id.empty()) {
            add(Issue::Kind::Missing, path, "FALTA INFORMAR");
        } else if (!model.plate(id)) {
            add(Issue::Kind::Invalid, path, "DADO INVALIDO: chapa inexistente");
        }
    };

    if (model.plates.empty()) {
        add(Issue::Kind::Missing, "plates", "FALTA INFORMAR: nenhuma chapa");
    }
    for (std::size_t i = 0; i < model.materials.size(); ++i) {
        const auto &m = model.materials[i];
        const std::string p = at("materials", i);
        unique(m.id, p);
        positive(m.fy, p + ".fy");
        positive(m.fu, p + ".fu");
        positive(m.E, p + ".E");
        if (!m.nu) {
            add(Issue::Kind::Missing, p + ".nu", "FALTA INFORMAR");
        } else if (!(*m.nu >= 0.0 && *m.nu < 0.5)) {
            add(Issue::Kind::Invalid, p + ".nu", "DADO INVALIDO: fora de [0; 0,5)");
        }
        if (m.fy && m.fu && *m.fu < *m.fy) {
            add(Issue::Kind::Invalid, p + ".fu", "DADO INVALIDO: fu menor que fy");
        }
        if (m.hardeningRatio && !(*m.hardeningRatio >= 0.0)) {
            add(Issue::Kind::Invalid, p + ".hardeningRatio", "DADO INVALIDO: negativo");
        }
    }
    for (std::size_t i = 0; i < model.plates.size(); ++i) {
        const auto &plate = model.plates[i];
        const std::string p = at("plates", i);
        unique(plate.id, p);
        if (!model.material(plate.material)) {
            add(plate.material.empty() ? Issue::Kind::Missing : Issue::Kind::Invalid, p + ".material", "material nao informado ou inexistente");
        }
        positive(plate.width, p + ".width");
        positive(plate.height, p + ".height");
        positive(plate.thickness, p + ".thickness");
        if (plate.elementSize) {
            positive(plate.elementSize, p + ".elementSize");
        }
        if (std::abs(plate.axisU.norm() - 1.0) > 1e-9 || std::abs(plate.axisV.norm() - 1.0) > 1e-9 || std::abs(plate.axisU.dot(plate.axisV)) > 1e-9) {
            add(Issue::Kind::Invalid, p + ".axisU", "DADO INVALIDO: eixos da chapa nao sao ortonormais");
        }
        for (std::size_t h = 0; h < plate.holes.size(); ++h) {
            const auto &hole = plate.holes[h];
            const std::string q = p + ".holes[" + std::to_string(h) + "]";
            if (!(hole.diameter > 0.0)) {
                add(Issue::Kind::Invalid, q + ".diameter", "DADO INVALIDO: deve ser positivo");
            }
            if (plate.width && plate.height && !(hole.u >= 0.0 && hole.u <= *plate.width && hole.v >= 0.0 && hole.v <= *plate.height)) {
                add(Issue::Kind::Invalid, q, "DADO INVALIDO: centro do furo fora da chapa");
            }
        }
        if (!plate.outline.empty()) {
            const std::string q = p + ".outline";
            const auto &o = plate.outline;
            const std::size_t n = o.size();
            const char *invalid = n < 3 ? "DADO INVALIDO: contorno com menos de 3 vertices" : nullptr;
            bool inclined = false;
            double low[2] = {1e300, 1e300}, high[2] = {-1e300, -1e300};
            double signedArea2 = 0.0;
            for (std::size_t a = 0; !invalid && a < n; ++a) {
                const auto &from = o[a], &to = o[(a + 1) % n];
                if (!std::isfinite(from[0]) || !std::isfinite(from[1])) {
                    invalid = "DADO INVALIDO: vertice nao numerico";
                } else if (std::hypot(to[0] - from[0], to[1] - from[1]) <= 1e-12) {
                    invalid = "DADO INVALIDO: aresta de comprimento zero";
                }
                inclined = inclined || (std::abs(from[0] - to[0]) > 1e-9 && std::abs(from[1] - to[1]) > 1e-9);
                signedArea2 += from[0] * to[1] - to[0] * from[1];
                for (int axis = 0; axis < 2; ++axis) {
                    low[axis] = std::min(low[axis], from[axis]);
                    high[axis] = std::max(high[axis], from[axis]);
                }
            }
            if (!invalid && std::abs(signedArea2) <= 1e-9) {
                invalid = "DADO INVALIDO: contorno sem area";
            }
            if (!invalid && plate.width && plate.height) {
                if (!inclined && n >= 4) {
                    if (low[0] != 0.0 || low[1] != 0.0 || high[0] != *plate.width || high[1] != *plate.height) {
                        invalid = "DADO INVALIDO: a envolvente do contorno tem de ser [0, width] x [0, height]";
                    }
                } else if (low[0] < -1e-6 || low[1] < -1e-6 || high[0] > *plate.width + 1e-6 || high[1] > *plate.height + 1e-6) {
                    invalid = "DADO INVALIDO: contorno fora da envolvente [0, width] x [0, height]";
                }
            }
            const auto cross2 = [](const std::array<double, 2> &a, const std::array<double, 2> &b, const std::array<double, 2> &c) {
                return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            };
            const auto onSeg = [](const std::array<double, 2> &a, const std::array<double, 2> &b, const std::array<double, 2> &c) {
                return c[0] >= std::min(a[0], b[0]) - 1e-9 && c[0] <= std::max(a[0], b[0]) + 1e-9
                    && c[1] >= std::min(a[1], b[1]) - 1e-9 && c[1] <= std::max(a[1], b[1]) + 1e-9;
            };
            for (std::size_t a = 0; !invalid && a < n; ++a) {
                for (std::size_t b = a + 1; !invalid && b < n; ++b) {
                    const auto &a0 = o[a], &a1 = o[(a + 1) % n], &b0 = o[b], &b1 = o[(b + 1) % n];
                    if (b == a + 1 || (a == 0 && b == n - 1)) {
                        const auto &from = b == a + 1 ? a0 : b0, &corner = b == a + 1 ? a1 : a0, &to = b == a + 1 ? b1 : a1;
                        const double dx1 = corner[0] - from[0], dy1 = corner[1] - from[1];
                        const double dx2 = to[0] - corner[0], dy2 = to[1] - corner[1];
                        const double cr = dx1 * dy2 - dy1 * dx2;
                        const double dt = dx1 * dx2 + dy1 * dy2;
                        if (std::abs(cr) <= 1e-9 * std::hypot(dx1, dy1) * std::hypot(dx2, dy2) && dt < 0.0) {
                            invalid = "DADO INVALIDO: aresta que volta sobre a anterior";
                        }
                        continue;
                    }
                    const double d1 = cross2(a0, a1, b0), d2 = cross2(a0, a1, b1);
                    const double d3 = cross2(b0, b1, a0), d4 = cross2(b0, b1, a1);
                    const bool proper = ((d1 > 1e-9 && d2 < -1e-9) || (d1 < -1e-9 && d2 > 1e-9))
                                     && ((d3 > 1e-9 && d4 < -1e-9) || (d3 < -1e-9 && d4 > 1e-9));
                    const bool colTouch = (std::abs(d1) <= 1e-9 && onSeg(a0, a1, b0)) || (std::abs(d2) <= 1e-9 && onSeg(a0, a1, b1))
                                       || (std::abs(d3) <= 1e-9 && onSeg(b0, b1, a0)) || (std::abs(d4) <= 1e-9 && onSeg(b0, b1, a1));
                    if (proper || colTouch) {
                        invalid = "DADO INVALIDO: contorno que se cruza ou se toca";
                    }
                }
            }
            if (invalid) {
                add(Issue::Kind::Invalid, q, invalid);
            }
        }
        for (std::size_t k = 0; k < plate.polygonCutouts.size(); ++k) {
            const auto &poly = plate.polygonCutouts[k];
            const std::string q = p + ".polygonCutouts[" + std::to_string(k) + "]";
            if (poly.size() < 3) {
                add(Issue::Kind::Invalid, q, "DADO INVALIDO: recorte poligonal com menos de 3 vertices");
                continue;
            }
            double area2 = 0.0;
            bool ok = true;
            for (std::size_t a = 0; a < poly.size(); ++a) {
                const auto &u = poly[a], &v = poly[(a + 1) % poly.size()];
                if (!std::isfinite(u[0]) || !std::isfinite(u[1])) {
                    ok = false;
                }
                if (plate.width && plate.height && (u[0] < -1e-6 || u[1] < -1e-6 || u[0] > *plate.width + 1e-6 || u[1] > *plate.height + 1e-6)) {
                    ok = false;
                }
                area2 += u[0] * v[1] - v[0] * u[1];
            }
            if (!ok || std::abs(area2) <= 1e-9) {
                add(Issue::Kind::Invalid, q, "DADO INVALIDO: recorte poligonal invalido ou fora da chapa");
            }
        }
        for (std::size_t k = 0; k < plate.cutouts.size(); ++k) {
            const auto &c = plate.cutouts[k];
            const std::string q = p + ".cutouts[" + std::to_string(k) + "]";
            if (!(std::isfinite(c.u0) && std::isfinite(c.v0) && std::isfinite(c.u1) && std::isfinite(c.v1)) || !(c.u1 > c.u0) || !(c.v1 > c.v0)) {
                add(Issue::Kind::Invalid, q, "DADO INVALIDO: recorte sem area");
            } else if (plate.width && plate.height) {
                if (c.u0 < 0.0 || c.v0 < 0.0 || c.u1 > *plate.width || c.v1 > *plate.height) {
                    add(Issue::Kind::Invalid, q, "DADO INVALIDO: recorte fora da chapa");
                } else if (c.u0 <= 0.0 && c.v0 <= 0.0 && c.u1 >= *plate.width && c.v1 >= *plate.height) {
                    add(Issue::Kind::Invalid, q, "DADO INVALIDO: recorte toma a chapa toda");
                }
            }
        }
    }
    for (std::size_t i = 0; i < model.members.size(); ++i) {
        unique(model.members[i].id, at("members", i));
        for (const auto &id : model.members[i].plates) {
            knownPlate(id, at("members", i) + ".plates");
        }
    }
    for (std::size_t i = 0; i < model.boltGroups.size(); ++i) {
        const auto &g = model.boltGroups[i];
        const std::string p = at("boltGroups", i);
        unique(g.id, p);
        knownPlate(g.plate, p + ".plate");
        if (!g.otherPlate.empty()) {
            knownPlate(g.otherPlate, p + ".otherPlate");
        }
        positive(g.diameter, p + ".diameter");
        positive(g.effectiveArea, p + ".effectiveArea");
        positive(g.fub, p + ".fub");
        positive(g.gripLength, p + ".gripLength");
        positive(g.c1, p + ".c1");
        positive(g.c2, p + ".c2");
        if (g.preload && !(*g.preload >= 0.0)) {
            add(Issue::Kind::Invalid, p + ".preload", "DADO INVALIDO: negativa");
        }
        if (g.frictionCoeff) {
            positive(g.frictionCoeff, p + ".frictionCoeff");
        }
        if (g.slipFactor) {
            positive(g.slipFactor, p + ".slipFactor");
        }
        if (!g.otherPlate.empty()) {
            positive(g.shearArea, p + ".shearArea");
            positive(g.shearFactor, p + ".shearFactor");
            if (model.criterion.mode == DesignMode::Product && g.shearFactor && std::abs(*g.shearFactor - 0.45) > 1e-9 && std::abs(*g.shearFactor - 0.56) > 1e-9) {
                add(Issue::Kind::Invalid, p + ".shearFactor",
                    "DADO INVALIDO: no modo produto o fator e 0,45 (parafuso comum ou rosca no plano de corte) ou 0,56 (rosca fora do plano), NBR 8800:2024, 6.3.3.2");
            }
            // L1: a pressao de contato (NBR 8800:2024, 6.3.3.3) usa o fu do aco da parede do furo
            if (model.criterion.mode == DesignMode::Product) {
                for (const std::string &id : {g.plate, g.otherPlate}) {
                    for (const Plate &plate : model.plates) {
                        for (std::size_t i = 0; plate.id == id && i < model.materials.size(); ++i) {
                            const std::string path = "materials[" + std::to_string(i) + "].fu";
                            if (model.materials[i].id == plate.material && !model.materials[i].fu) {
                                add(Issue::Kind::Missing, path, "FALTA INFORMAR: fu para a pressao de contato nos furos");
                            }
                        }
                    }
                }
            }
            if (g.shearStiffness) {   // ausente = k11 da EN 1993-1-8 (padrao documentado, Adendo 13, R4)
                positive(g.shearStiffness, p + ".shearStiffness");
            }
            const Plate *a = model.plate(g.plate), *b = model.plate(g.otherPlate);
            if (a && b && g.plate == g.otherPlate) {
                add(Issue::Kind::Invalid, p + ".otherPlate", "DADO INVALIDO: igual a chapa do grupo");
            } else if (a && b) {
                const fem::Vec3 na = a->axisU.cross(a->axisV), nb = b->axisU.cross(b->axisV);
                if (std::abs(std::abs(na.normalized().dot(nb.normalized())) - 1.0) > 1e-9) {
                    add(Issue::Kind::MethodLimit, p + ".otherPlate", "LIMITE DO METODO: parafuso entre chapas nao paralelas");
                } else {
                    for (std::size_t k = 0; k < g.positions.size(); ++k) {
                        const fem::Vec3 centre = a->origin + g.positions[k].first * a->axisU + g.positions[k].second * a->axisV;
                        const fem::Vec3 d = centre - b->origin;
                        const double u = d.dot(b->axisU), v = d.dot(b->axisV);
                        bool found = false;
                        for (const auto &hole : b->holes) {
                            found = found || (std::abs(hole.u - u) < 1e-6 && std::abs(hole.v - v) < 1e-6 && (!g.diameter || hole.diameter >= *g.diameter));
                        }
                        if (!found) {
                            add(Issue::Kind::Invalid, p + ".positions[" + std::to_string(k) + "]", "DADO INVALIDO: sem furo coincidente na outra chapa");
                        }
                    }
                }
            }
        }
        if (g.positions.empty()) {
            add(Issue::Kind::Missing, p + ".positions", "FALTA INFORMAR");
        }
        if (const Plate *plate = model.plate(g.plate)) {
            for (std::size_t k = 0; k < g.positions.size(); ++k) {
                bool onHole = false;
                for (const auto &hole : plate->holes) {
                    onHole = onHole || (std::abs(hole.u - g.positions[k].first) < 1e-6 && std::abs(hole.v - g.positions[k].second) < 1e-6
                                        && (!g.diameter || hole.diameter >= *g.diameter));
                }
                if (!onHole) {
                    add(Issue::Kind::Invalid, p + ".positions[" + std::to_string(k) + "]", "DADO INVALIDO: sem furo que comporte o parafuso");
                }
            }
        }
    }
    for (std::size_t i = 0; i < model.welds.size(); ++i) {
        const auto &w = model.welds[i];
        const std::string p = at("welds", i);
        unique(w.id, p);
        knownPlate(w.base, p + ".base");
        knownPlate(w.attached, p + ".attached");
        if (w.base == w.attached && !w.base.empty()) {
            add(Issue::Kind::Invalid, p + ".attached", "DADO INVALIDO: chapa ligada igual a chapa base");
        }
        const bool isTied = w.type == WeldType::Tied;
        const bool isButt = w.type == WeldType::Butt;
        if (!isTied && !isButt) {
            positive(w.throat, p + ".throat");
            positive(w.weldStrength, p + ".weldStrength");
        } else {
            if (w.throat) {
                positive(w.throat, p + ".throat");
            }
            if (w.weldStrength) {
                positive(w.weldStrength, p + ".weldStrength");
            }
        }
        if (w.attachedSegment) {
            const auto &seg = *w.attachedSegment;
            if (!std::isfinite(seg[0]) || !std::isfinite(seg[1]) || !std::isfinite(seg[2]) || !std::isfinite(seg[3])
                || std::hypot(seg[2] - seg[0], seg[3] - seg[1]) <= 1e-9) {
                add(Issue::Kind::Invalid, p + ".attachedSegment", "DADO INVALIDO: segmento de solda nulo ou nao finito");
            }
        }
        const Plate *weldBase = model.plate(w.base), *weldAttached = model.plate(w.attached);
        const bool genericWeld = w.attachedEdge != Edge::V0 || w.attachedSegment.has_value() || isTied || isButt || w.type == WeldType::DoubleFillet;
        // chapa soldada nao paralela ao eixo u da base ou solda generica: a linha vem da geometria da borda ligada
        const bool obliqueWeld = weldBase && weldAttached && std::abs(weldAttached->axisU.dot(weldBase->axisU) - 1.0) > 1e-9;
        if (!w.lineV && (obliqueWeld || genericWeld)) {
            // sem lineV: deduzida da geometria da borda/segmento
        } else if (!w.lineV) {
            add(Issue::Kind::Missing, p + ".lineV", "FALTA INFORMAR");
        } else if (const Plate *base = model.plate(w.base); base && base->height && !(*w.lineV >= -1e-6 && *w.lineV <= *base->height + 1e-6)) {
            add(Issue::Kind::Invalid, p + ".lineV", "DADO INVALIDO: fora da chapa base");
        }
    }
    for (std::size_t i = 0; i < model.contacts.size(); ++i) {
        const auto &c = model.contacts[i];
        const std::string p = at("contacts", i);
        unique(c.id, p);
        knownPlate(c.plateA, p + ".plateA");
        if (!c.plateB.empty()) {
            knownPlate(c.plateB, p + ".plateB");
            if (c.plateB == c.plateA) {
                add(Issue::Kind::Invalid, p + ".plateB", "DADO INVALIDO: igual a plateA");
            } else if (const Plate *a = model.plate(c.plateA), *b = model.plate(c.plateB); a && b) {
                const fem::Vec3 na = a->axisU.cross(a->axisV), nb = b->axisU.cross(b->axisV);
                if (std::abs(std::abs(na.dot(nb)) - na.norm() * nb.norm()) > 1e-9 * na.norm() * nb.norm()) {
                    add(Issue::Kind::MethodLimit, p + ".plateB", "LIMITE DO METODO: contato so entre chapas paralelas");
                }
            }
        }
        if (c.initialGap && !(*c.initialGap >= 0.0)) {
            add(Issue::Kind::Invalid, p + ".initialGap", "DADO INVALIDO: negativa");
        }
        if (c.penaltyFactor) {
            positive(c.penaltyFactor, p + ".penaltyFactor");
        }
        if (c.bearingStrength) {
            positive(c.bearingStrength, p + ".bearingStrength");
        }
    }
    if (model.supports.empty()) {
        add(Issue::Kind::Missing, "supports", "FALTA INFORMAR: nenhum apoio");
    }
    for (std::size_t i = 0; i < model.supports.size(); ++i) {
        unique(model.supports[i].id, at("supports", i));
        knownPlate(model.supports[i].plate, at("supports", i) + ".plate");
    }
    if (model.loadCases.empty()) {
        add(Issue::Kind::Missing, "loadCases", "FALTA INFORMAR: nenhum caso de carga");
    }
    std::set<std::string> caseIds;
    for (std::size_t c = 0; c < model.loadCases.size(); ++c) {
        const std::string cp = at("loadCases", c);
        const auto &lc = model.loadCases[c];
        if (lc.id.empty()) {
            add(Issue::Kind::Missing, cp + ".id", "FALTA INFORMAR");
        } else if (!caseIds.insert(lc.id).second) {
            add(Issue::Kind::Invalid, cp + ".id", "DADO INVALIDO: identificador repetido");
        }
        if (lc.loads.empty()) {
            add(Issue::Kind::Missing, cp + ".loads", "FALTA INFORMAR: nenhum carregamento");
        }
        // L2b: varias cargas por caso, cada uma na sua borda (a analise ainda recusa cantos repartidos entre bordas)
        for (std::size_t i = 0; i < lc.loads.size(); ++i) {
            for (std::size_t j = 0; j < i; ++j) {
                if (lc.loads[i].plate == lc.loads[j].plate && lc.loads[i].edge == lc.loads[j].edge) {
                    add(Issue::Kind::MethodLimit, cp + ".loads", "LIMITE DO METODO: duas cargas na mesma borda");
                }
            }
        }
        for (std::size_t i = 0; i < lc.loads.size(); ++i) {
            const auto &l = lc.loads[i];
            const std::string p = cp + ".loads[" + std::to_string(i) + "]";
            knownPlate(l.plate, p + ".plate");
            for (const auto &other : l.otherPlates) {
                knownPlate(other, p + ".otherPlates");
            }
            int components = 0;
            for (int d = 0; d < 3; ++d) {
                components += l.force(d) != 0.0 ? 1 : 0;
            }
            if (!l.force.allFinite() || (components == 0 && l.moment.allFinite() && l.moment.isZero())) {
                add(Issue::Kind::Invalid, p + ".force", "DADO INVALIDO: carga nula ou nao finita");
            }
            if (!l.moment.allFinite() || (l.point && !l.point->allFinite())) {
                add(Issue::Kind::Invalid, p + ".force", "DADO INVALIDO: momento ou ponto de aplicacao nao finito");
            }
            if (l.edge == Edge::All) {
                add(Issue::Kind::MethodLimit, p, "LIMITE DO METODO: a carga atua numa borda, nao em todas");
            }
        }
    }
    const auto &c = model.criterion;
    if (!c.strainMeasure) {
        add(Issue::Kind::Missing, "criterion.strainMeasure", "FALTA INFORMAR");
    }
    positive(c.strainLimit, "criterion.strainLimit");
    positive(c.gammaPlate, "criterion.gammaPlate");
    positive(c.gammaConnector, "criterion.gammaConnector");
    if (!model.welds.empty()) {
        positive(c.gammaWeld, "criterion.gammaWeld");
    }
    if (!c.mode) {
        add(Issue::Kind::Missing, "criterion.mode", "FALTA INFORMAR");
    } else if (*c.mode == DesignMode::Comparison && !model.welds.empty()) {
        positive(c.betaWeld, "criterion.betaWeld");
    }
    positive(model.mesh.elementSize, "mesh.elementSize");
    if (model.mesh.secondaryElementSize) {
        positive(model.mesh.secondaryElementSize, "mesh.secondaryElementSize");
    }
    if (model.mesh.holeDivisions < 1) {
        add(Issue::Kind::Missing, "mesh.holeDivisions", "FALTA INFORMAR");
    }
    if (model.mesh.radialDivisions < 1) {
        add(Issue::Kind::Missing, "mesh.radialDivisions", "FALTA INFORMAR");
    }
    if (model.meshRule.maximumElementSize && model.mesh.elementSize && *model.mesh.elementSize > *model.meshRule.maximumElementSize * (1.0 + 1e-9)) {
        add(Issue::Kind::MethodLimit, "mesh.elementSize", "LIMITE DO METODO: malha mais grossa que a regra validada para esta geometria");
    }
    return issues;
}

namespace {

/// Ponto estritamente dentro do contorno ortogonal (conta as arestas verticais a direita).
bool insideOutline(const std::vector<std::array<double, 2>> &o, double u, double v)
{
    bool inside = false;
    for (std::size_t i = 0; i < o.size(); ++i) {
        const auto &a = o[i], &b = o[(i + 1) % o.size()];
        if (a[0] == b[0] && a[0] > u && (a[1] > v) != (b[1] > v)) {
            inside = !inside;
        }
    }
    return inside;
}

std::vector<double> outlineLines(const std::vector<std::array<double, 2>> &o, int axis)
{
    std::vector<double> x;
    for (const auto &p : o) {
        x.push_back(p[axis]);
    }
    std::sort(x.begin(), x.end());
    x.erase(std::unique(x.begin(), x.end()), x.end());
    return x;
}

} // namespace

std::vector<JointCutout> plateCutouts(const Plate &plate)
{
    std::vector<JointCutout> out = plate.cutouts;
    if (plate.outline.size() < 4 || plateHasFreeGeometry(plate)) {
        return out;
    }
    const std::vector<double> xs = outlineLines(plate.outline, 0), ys = outlineLines(plate.outline, 1);
    for (std::size_t j = 0; j + 1 < ys.size(); ++j) {
        const double v = 0.5 * (ys[j] + ys[j + 1]);
        bool open = false;
        for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
            if (insideOutline(plate.outline, 0.5 * (xs[i] + xs[i + 1]), v)) {
                open = false;
            } else if (open) {
                out.back().u1 = xs[i + 1];   // celulas vazias vizinhas na mesma faixa viram um recorte so
            } else {
                out.push_back({xs[i], ys[j], xs[i + 1], ys[j + 1]});
                open = true;
            }
        }
    }
    return out;
}

bool plateHasFreeGeometry(const Plate &plate)
{
    if (!plate.polygonCutouts.empty()) {
        return true;
    }
    if (plate.outline.empty()) {
        return false;
    }
    if (plate.outline.size() < 4) {
        return true;
    }
    for (std::size_t i = 0; i < plate.outline.size(); ++i) {
        const auto &a = plate.outline[i], &b = plate.outline[(i + 1) % plate.outline.size()];
        if (std::abs(a[0] - b[0]) > 1e-9 && std::abs(a[1] - b[1]) > 1e-9) {
            return true;
        }
    }
    return false;
}

std::vector<std::array<double, 2>> discretizeArc(double cx, double cy, double radius, double startRad, double endRad, int segments)
{
    std::vector<std::array<double, 2>> pts;
    const int n = std::max(1, segments);
    pts.reserve(static_cast<std::size_t>(n + 1));
    for (int i = 0; i <= n; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(n);
        const double ang = startRad + t * (endRad - startRad);
        pts.push_back({cx + radius * std::cos(ang), cy + radius * std::sin(ang)});
    }
    return pts;
}

std::vector<std::array<double, 2>> chamferPolygon(const std::vector<std::array<double, 2>> &poly, std::size_t vertexIndex, double cutA, double cutB)
{
    if (poly.size() < 3 || vertexIndex >= poly.size() || !(cutA > 0.0) || !(cutB > 0.0)) {
        return poly;
    }
    const std::size_t n = poly.size();
    const auto &prev = poly[(vertexIndex + n - 1) % n];
    const auto &curr = poly[vertexIndex];
    const auto &next = poly[(vertexIndex + 1) % n];
    const double lenA = std::hypot(prev[0] - curr[0], prev[1] - curr[1]);
    const double lenB = std::hypot(next[0] - curr[0], next[1] - curr[1]);
    if (cutA >= lenA - 1e-9 || cutB >= lenB - 1e-9) {
        return poly;
    }
    const std::array<double, 2> pA {curr[0] + (prev[0] - curr[0]) * (cutA / lenA), curr[1] + (prev[1] - curr[1]) * (cutA / lenA)};
    const std::array<double, 2> pB {curr[0] + (next[0] - curr[0]) * (cutB / lenB), curr[1] + (next[1] - curr[1]) * (cutB / lenB)};
    std::vector<std::array<double, 2>> out;
    out.reserve(n + 1);
    for (std::size_t i = 0; i < n; ++i) {
        if (i == vertexIndex) {
            out.push_back(pA);
            out.push_back(pB);
        } else {
            out.push_back(poly[i]);
        }
    }
    return out;
}

} // namespace cbfem
