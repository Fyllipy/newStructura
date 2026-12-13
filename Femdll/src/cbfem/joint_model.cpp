#include "joint_model.h"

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
        if (!g.otherPlate.empty()) {
            positive(g.shearArea, p + ".shearArea");
            positive(g.shearFactor, p + ".shearFactor");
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
        positive(w.throat, p + ".throat");
        positive(w.weldStrength, p + ".weldStrength");
        const Plate *weldBase = model.plate(w.base), *weldAttached = model.plate(w.attached);
        // chapa soldada nao paralela ao eixo u da base: a linha vem da geometria dela e lineV e dispensado
        const bool obliqueWeld = weldBase && weldAttached && std::abs(weldAttached->axisU.dot(weldBase->axisU) - 1.0) > 1e-9;
        if (!w.lineV && obliqueWeld) {
            // sem lineV
        } else if (!w.lineV) {
            add(Issue::Kind::Missing, p + ".lineV", "FALTA INFORMAR");
        } else if (const Plate *base = model.plate(w.base); base && base->height && !(*w.lineV > 0.0 && *w.lineV < *base->height)) {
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
        if (lc.loads.size() > 1) {
            add(Issue::Kind::MethodLimit, cp + ".loads", "LIMITE DO METODO: uma carga por caso nesta fase");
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

} // namespace cbfem
