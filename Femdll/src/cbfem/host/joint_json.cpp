#include "joint_json.h"

#include <set>
#include <stdexcept>

namespace cbfem::json_io {

namespace {

[[noreturn]] void fail(const std::string &where, const std::string &what) { throw std::runtime_error(where + ": " + what); }

/// Objeto com a lista de chaves permitidas conferida.
const Json &object(const Json &j, const std::string &where, std::initializer_list<const char *> keys)
{
    if (!j.is_object()) {
        fail(where, "esperado um objeto");
    }
    const std::set<std::string> allowed(keys.begin(), keys.end());
    for (const auto &[key, value] : j.items()) {
        if (!allowed.count(key)) {
            fail(where + "." + key, "campo desconhecido");
        }
    }
    return j;
}

Real real(const Json &j, const char *key, const std::string &where)
{
    const auto found = j.find(key);
    if (found == j.end() || found->is_null()) {
        return {};
    }
    if (!found->is_number()) {
        fail(where + "." + key, "esperado um numero");
    }
    return found->get<double>();
}

std::string string(const Json &j, const char *key, const std::string &where)
{
    const auto found = j.find(key);
    if (found == j.end() || found->is_null()) {
        return {};
    }
    if (!found->is_string()) {
        fail(where + "." + key, "esperado um texto");
    }
    return found->get<std::string>();
}

int integer(const Json &j, const char *key, const std::string &where, int absent)
{
    const auto found = j.find(key);
    if (found == j.end()) {
        return absent;
    }
    if (!found->is_number_integer()) {
        fail(where + "." + key, "esperado um inteiro");
    }
    return found->get<int>();
}

const Json &list(const Json &j, const char *key, const std::string &where)
{
    static const Json empty = Json::array();
    const auto found = j.find(key);
    if (found == j.end()) {
        return empty;
    }
    if (!found->is_array()) {
        fail(where + "." + key, "esperada uma lista");
    }
    return *found;
}

fem::Vec3 vector(const Json &j, const char *key, const std::string &where, const fem::Vec3 &absent)
{
    const auto found = j.find(key);
    if (found == j.end()) {
        return absent;
    }
    if (!found->is_array() || found->size() != 3 || !(*found)[0].is_number() || !(*found)[1].is_number() || !(*found)[2].is_number()) {
        fail(where + "." + key, "esperados tres numeros");
    }
    return {(*found)[0].get<double>(), (*found)[1].get<double>(), (*found)[2].get<double>()};
}

const char *const kEdges[] = {"u0", "u1", "v0", "v1", "all"};

Edge edge(const Json &j, const std::string &where)
{
    const std::string name = string(j, "edge", where);
    for (int i = 0; i < 5; ++i) {
        if (name == kEdges[i]) {
            return static_cast<Edge>(i);
        }
    }
    fail(where + ".edge", "borda desconhecida");
}

void put(Json &j, const char *key, const Real &value)
{
    if (value) {
        j[key] = *value;
    }
}

bool anchorOptions(const JointModel &m)
{
    return m.numerics.anchorGrossArea || m.numerics.anchorEn1992Yield || m.numerics.anchorCutThreadFactor;
}

Json vec(const fem::Vec3 &v) { return Json::array({v.x(), v.y(), v.z()}); }

} // namespace

Json toJson(const Input &input)
{
    const JointModel &m = input.model;
    Json j;
    j["schema"] = kInputSchema;
    bool variants = m.numerics.thickness.has_value() || !m.numerics.weldRotationSpring || m.numerics.weldDistributed || m.numerics.loadEdgeCondensed || m.numerics.stopAtUnitLoad || m.numerics.boltBearingStiffness || anchorOptions(m) || (m.criterion.strainMeasure && *m.criterion.strainMeasure != StrainMeasureKind::PointPeak);
    for (const auto &p : m.plates) {
        variants = variants || p.elementSize.has_value();
    }
    variants = variants || input.classification.has_value();
    for (const auto &g : m.boltGroups) {
        variants = variants || !g.otherPlate.empty() || g.shearArea || g.shearFactor || g.shearStiffness || g.anchor || g.frictionCoeff || g.slipFactor;   // parafuso entre duas chapas: versao 2
    }
    for (const auto &c : m.contacts) {
        variants = variants || c.bearingStrength.has_value();
    }
    const bool typed = m.typology != "custom" || m.origin != "new" || !m.originIds.empty() || !m.generatorSignature.empty();
    j["version"] = typed ? kSchemaVersion : (variants ? kVariantVersion : 1);   // versao 2 carrega variantes, 3 a tipologia e a origem: o padrao continua igual, bit a bit
    j["units"] = {{"force", "N"}, {"length", "mm"}, {"stress", "MPa"}};
    for (const auto &x : m.materials) {
        Json o {{"id", x.id}};
        put(o, "fy", x.fy);
        put(o, "fu", x.fu);
        put(o, "E", x.E);
        put(o, "nu", x.nu);
        put(o, "hardeningRatio", x.hardeningRatio);
        j["materials"].push_back(o);
    }
    for (const auto &x : m.plates) {
        Json o {{"id", x.id}, {"material", x.material}, {"origin", vec(x.origin)}, {"axisU", vec(x.axisU)}, {"axisV", vec(x.axisV)}};
        put(o, "width", x.width);
        put(o, "height", x.height);
        put(o, "thickness", x.thickness);
        put(o, "elementSize", x.elementSize);
        o["holes"] = Json::array();
        for (const auto &h : x.holes) {
            o["holes"].push_back({{"u", h.u}, {"v", h.v}, {"diameter", h.diameter}});
        }
        if (!x.outline.empty()) {
            o["outline"] = Json::array();
            for (const auto &point : x.outline) {
                o["outline"].push_back({point[0], point[1]});
            }
        }
        if (!x.cutouts.empty()) {
            o["cutouts"] = Json::array();
            for (const auto &c : x.cutouts) {
                o["cutouts"].push_back({{"u0", c.u0}, {"v0", c.v0}, {"u1", c.u1}, {"v1", c.v1}});
            }
        }
        if (!x.polygonCutouts.empty()) {
            o["polygonCutouts"] = Json::array();
            for (const auto &poly : x.polygonCutouts) {
                Json arr = Json::array();
                for (const auto &pt : poly) {
                    arr.push_back({pt[0], pt[1]});
                }
                o["polygonCutouts"].push_back(std::move(arr));
            }
        }
        j["plates"].push_back(o);
    }
    for (const auto &x : m.members) {
        j["members"].push_back({{"id", x.id}, {"plates", x.plates}});
    }
    for (const auto &x : m.boltGroups) {
        Json o {{"id", x.id}, {"plate", x.plate}, {"otherPlate", x.otherPlate}};
        for (const auto &[u, v] : x.positions) {
            o["positions"].push_back(Json::array({u, v}));
        }
        put(o, "diameter", x.diameter);
        put(o, "effectiveArea", x.effectiveArea);
        put(o, "fub", x.fub);
        put(o, "gripLength", x.gripLength);
        put(o, "c1", x.c1);
        put(o, "c2", x.c2);
        put(o, "headCouplingDiameter", x.headCouplingDiameter);
        put(o, "shearArea", x.shearArea);
        put(o, "shearFactor", x.shearFactor);
        put(o, "shearStiffness", x.shearStiffness);
        put(o, "frictionCoeff", x.frictionCoeff);
        put(o, "slipFactor", x.slipFactor);
        if (x.anchor) {
            o["anchor"] = true;
        }
        put(o, "preload", x.preload);
        j["boltGroups"].push_back(o);
    }
    for (const auto &x : m.welds) {
        const char *typeName = x.type == WeldType::DoubleFillet ? "doubleFillet"
                             : (x.type == WeldType::Butt ? "butt" : (x.type == WeldType::Tied ? "tied" : "singleFillet"));
        Json o {{"id", x.id}, {"base", x.base}, {"attached", x.attached}, {"type", typeName}};
        put(o, "lineV", x.lineV);
        put(o, "throat", x.throat);
        put(o, "weldStrength", x.weldStrength);
        if (x.attachedEdge != Edge::V0) {
            o["attachedEdge"] = kEdges[static_cast<int>(x.attachedEdge)];
        }
        if (x.attachedSegment) {
            const auto &s = *x.attachedSegment;
            o["attachedSegment"] = {s[0], s[1], s[2], s[3]};
        }
        j["welds"].push_back(o);
    }
    for (const auto &x : m.contacts) {
        Json o {{"id", x.id}, {"plateA", x.plateA}, {"plateB", x.plateB}};
        put(o, "initialGap", x.initialGap);
        put(o, "penaltyFactor", x.penaltyFactor);
        put(o, "bearingStrength", x.bearingStrength);
        j["contacts"].push_back(o);
    }
    for (const auto &x : m.supports) {
        j["supports"].push_back({{"id", x.id}, {"plate", x.plate}, {"edge", kEdges[static_cast<int>(x.edge)]},
                                 {"fixed", std::vector<bool>(x.fixed, x.fixed + 6)}});
    }
    j["loadCases"] = Json::array();
    for (const auto &lc : m.loadCases) {
        Json loads = Json::array();
        for (const auto &x : lc.loads) {
            Json item {{"id", x.id}, {"plate", x.plate}, {"edge", kEdges[static_cast<int>(x.edge)]}, {"force", vec(x.force)}, {"moment", vec(x.moment)}};
            if (x.point) {
                item["point"] = vec(*x.point);
            }
            if (!x.otherPlates.empty()) {
                item["otherPlates"] = x.otherPlates;
            }
            loads.push_back(item);
        }
        j["loadCases"].push_back({{"id", lc.id}, {"loads", loads}});
    }
    Json c {{"provisional", m.criterion.provisional}};
    if (m.criterion.strainMeasure) {
        c["strainMeasure"] = *m.criterion.strainMeasure == StrainMeasureKind::NonlocalMean ? "equivalentPlasticNonlocalMean"
                             : (*m.criterion.strainMeasure == StrainMeasureKind::ElementMean ? "equivalentPlasticElementMean" : "equivalentPlasticPointPeak");
    }
    if (m.criterion.mode) {
        c["mode"] = *m.criterion.mode == DesignMode::Product ? "product" : "comparison";
    }
    put(c, "strainLimit", m.criterion.strainLimit);
    put(c, "gammaPlate", m.criterion.gammaPlate);
    put(c, "gammaConnector", m.criterion.gammaConnector);
    put(c, "gammaWeld", m.criterion.gammaWeld);
    put(c, "betaWeld", m.criterion.betaWeld);
    j["criterion"] = c;
    Json mesh {{"holeDivisions", m.mesh.holeDivisions}, {"radialDivisions", m.mesh.radialDivisions}};
    put(mesh, "elementSize", m.mesh.elementSize);
    put(mesh, "secondaryElementSize", m.mesh.secondaryElementSize);
    j["mesh"] = mesh;
    if (m.numerics.thickness || !m.numerics.weldRotationSpring || m.numerics.weldDistributed || m.numerics.loadEdgeCondensed || m.numerics.stopAtUnitLoad || m.numerics.boltBearingStiffness || anchorOptions(m)) {
        j["numerics"] = Json::object();
        if (m.numerics.anchorGrossArea) {
            j["numerics"]["anchorGrossArea"] = true;
        }
        put(j["numerics"], "anchorEn1992Yield", m.numerics.anchorEn1992Yield);
        put(j["numerics"], "anchorCutThreadFactor", m.numerics.anchorCutThreadFactor);
        if (m.numerics.stopAtUnitLoad) {
            j["numerics"]["stopAtUnitLoad"] = true;
        }
        if (m.numerics.boltBearingStiffness) {
            j["numerics"]["boltBearingStiffness"] = true;
        }
        if (m.numerics.thickness) {
            const ThicknessIntegration rule = *m.numerics.thickness;
            j["numerics"]["thicknessRule"] = rule == ThicknessIntegration::Lobatto9 ? "lobatto9"
                : (rule == ThicknessIntegration::Simpson5 ? "simpson5" : (rule == ThicknessIntegration::Simpson9 ? "simpson9" : "lobatto5"));
        }
        if (!m.numerics.weldRotationSpring) {
            j["numerics"]["weldRotationSpring"] = false;
        }
        if (m.numerics.weldDistributed) {
            j["numerics"]["weldDistributed"] = true;
        }
        if (m.numerics.loadEdgeCondensed) {
            j["numerics"]["loadEdgeCondensed"] = true;
        }
    }
    if (m.meshRule.maximumElementSize) {
        j["meshRule"] = {{"maximumElementSize", *m.meshRule.maximumElementSize}, {"declaredBias", m.meshRule.declaredBias},
                         {"provisional", m.meshRule.provisional}};
    }
    if (input.classification) {
        const ClassificationInput &c = *input.classification;
        Json o {{"norm", c.norm == StiffnessNorm::Nbr8800 ? "nbr8800" : "en1993"}, {"beamStiffness", c.beamStiffness}, {"braced", c.braced}, {"storeyRatioOk", c.storeyRatioOk}};
        if (c.eta) {
            o["eta"] = *c.eta;
        }
        if (c.connection) {
            static const char *names[] = {"welded", "endPlate", "angleCleats", "basePlate"};
            o["connection"] = names[static_cast<int>(*c.connection)];
            o["beamToColumn"] = c.beamToColumn;
        }
        j["classification"] = o;
    }
    j["assumptions"] = m.assumptions;
    if (typed) {
        j["typology"] = m.typology;
        j["origin"] = {{"kind", m.origin}, {"ids", m.originIds}};
        if (!m.generatorSignature.empty()) {
            j["generatorSignature"] = m.generatorSignature;
        }
    }
    Json limits = Json::object();
    put(limits, "memoryMB", input.memoryMB);
    put(limits, "timeSeconds", input.timeSeconds);
    put(limits, "maxSteps", input.maxSteps);
    j["limits"] = limits;
    j["fields"] = {{"every", input.fieldsEvery}};
    return j;
}

bool fromJson(const Json &document, Input &input, std::string &error)
{
    try {
        input = Input {};
        JointModel &m = input.model;
        const Json &j = object(document, "$", {"schema", "version", "units", "materials", "plates", "members", "boltGroups", "welds", "contacts",
                                              "supports", "loadCases", "criterion", "mesh", "meshRule", "assumptions", "limits", "fields", "numerics", "classification", "typology", "origin", "generatorSignature"});
        const int version = integer(j, "version", "$", 0);
        if (string(j, "schema", "$") != kInputSchema || (version != 1 && version != kVariantVersion && version != kSchemaVersion)) {
            fail("$.schema", "esquema ou versao nao suportados");
        }
        if (!j.contains("units") || j["units"] != Json({{"force", "N"}, {"length", "mm"}, {"stress", "MPa"}})) {
            fail("$.units", "as unidades tem de ser declaradas como N, mm e MPa");
        }
        for (const auto &o : list(j, "materials", "$")) {
            object(o, "materials", {"id", "fy", "fu", "E", "nu", "hardeningRatio"});
            m.materials.push_back({string(o, "id", "materials"), real(o, "fy", "materials"), real(o, "fu", "materials"), real(o, "E", "materials"),
                                   real(o, "nu", "materials"), real(o, "hardeningRatio", "materials")});
        }
        for (const auto &o : list(j, "plates", "$")) {
            object(o, "plates", {"id", "material", "origin", "axisU", "axisV", "width", "height", "thickness", "holes", "cutouts", "outline", "polygonCutouts", "elementSize"});
            Plate p;
            p.id = string(o, "id", "plates");
            p.material = string(o, "material", "plates");
            p.origin = vector(o, "origin", "plates", p.origin);
            p.axisU = vector(o, "axisU", "plates", p.axisU);
            p.axisV = vector(o, "axisV", "plates", p.axisV);
            p.width = real(o, "width", "plates");
            p.height = real(o, "height", "plates");
            p.thickness = real(o, "thickness", "plates");
            p.elementSize = real(o, "elementSize", "plates");
            for (const auto &h : list(o, "holes", "plates")) {
                object(h, "plates.holes", {"u", "v", "diameter"});
                const Real u = real(h, "u", "plates.holes"), v = real(h, "v", "plates.holes"), d = real(h, "diameter", "plates.holes");
                if (!u || !v || !d) {
                    fail("plates.holes", "furo precisa de u, v e diameter");
                }
                p.holes.push_back({*u, *v, *d});
            }
            if (o.contains("outline")) {
                for (const auto &point : list(o, "outline", "plates")) {
                    if (!point.is_array() || point.size() != 2 || !point[0].is_number() || !point[1].is_number()) {
                        fail("plates.outline", "cada vertice e um par [u, v]");
                    }
                    p.outline.push_back({point[0].get<double>(), point[1].get<double>()});
                }
            }
            if (o.contains("cutouts")) {
                for (const auto &c : list(o, "cutouts", "plates")) {
                    object(c, "plates.cutouts", {"u0", "v0", "u1", "v1"});
                    const Real a = real(c, "u0", "plates.cutouts"), b = real(c, "v0", "plates.cutouts"), e = real(c, "u1", "plates.cutouts"), f = real(c, "v1", "plates.cutouts");
                    if (!a || !b || !e || !f) {
                        fail("plates.cutouts", "recorte precisa de u0, v0, u1 e v1");
                    }
                    p.cutouts.push_back({*a, *b, *e, *f});
                }
            }
            if (o.contains("polygonCutouts")) {
                for (const auto &polyJson : list(o, "polygonCutouts", "plates")) {
                    if (!polyJson.is_array()) {
                        fail("plates.polygonCutouts", "cada recorte poligonal e uma lista de [u, v]");
                    }
                    std::vector<std::array<double, 2>> poly;
                    for (const auto &pt : polyJson) {
                        if (!pt.is_array() || pt.size() != 2 || !pt[0].is_number() || !pt[1].is_number()) {
                            fail("plates.polygonCutouts", "cada vertice e um par [u, v]");
                        }
                        poly.push_back({pt[0].get<double>(), pt[1].get<double>()});
                    }
                    p.polygonCutouts.push_back(std::move(poly));
                }
            }
            m.plates.push_back(p);
        }
        for (const auto &o : list(j, "members", "$")) {
            object(o, "members", {"id", "plates"});
            Member member {string(o, "id", "members"), {}};
            for (const auto &id : list(o, "plates", "members")) {
                member.plates.push_back(id.get<std::string>());
            }
            m.members.push_back(member);
        }
        for (const auto &o : list(j, "boltGroups", "$")) {
            const char *w = "boltGroups";
            object(o, w, {"id", "plate", "otherPlate", "positions", "diameter", "effectiveArea", "fub", "gripLength", "c1", "c2",
                          "headCouplingDiameter", "preload", "shearArea", "shearFactor", "shearStiffness", "frictionCoeff", "slipFactor", "anchor"});
            BoltGroup g;
            g.id = string(o, "id", w);
            g.plate = string(o, "plate", w);
            g.otherPlate = string(o, "otherPlate", w);
            for (const auto &p : list(o, "positions", w)) {
                if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number()) {
                    fail("boltGroups.positions", "esperados dois numeros");
                }
                g.positions.emplace_back(p[0].get<double>(), p[1].get<double>());
            }
            g.diameter = real(o, "diameter", w);
            g.effectiveArea = real(o, "effectiveArea", w);
            g.fub = real(o, "fub", w);
            g.gripLength = real(o, "gripLength", w);
            g.c1 = real(o, "c1", w);
            g.c2 = real(o, "c2", w);
            g.headCouplingDiameter = real(o, "headCouplingDiameter", w);
            g.shearArea = real(o, "shearArea", w);
            g.shearFactor = real(o, "shearFactor", w);
            g.shearStiffness = real(o, "shearStiffness", w);
            g.frictionCoeff = real(o, "frictionCoeff", w);
            g.slipFactor = real(o, "slipFactor", w);
            g.preload = real(o, "preload", w);
            if (o.contains("anchor")) {
                if (!o["anchor"].is_boolean()) {
                    fail("boltGroups.anchor", "esperado verdadeiro ou falso");
                }
                g.anchor = o["anchor"].get<bool>();
            }
            m.boltGroups.push_back(g);
        }
        for (const auto &o : list(j, "welds", "$")) {
            object(o, "welds", {"id", "base", "attached", "type", "lineV", "throat", "weldStrength", "attachedEdge", "attachedSegment"});
            const std::string wt = string(o, "type", "welds");
            WeldType wtype = WeldType::SingleFillet;
            if (wt == "singleFillet") {
                wtype = WeldType::SingleFillet;
            } else if (wt == "doubleFillet") {
                wtype = WeldType::DoubleFillet;
            } else if (wt == "butt") {
                wtype = WeldType::Butt;
            } else if (wt == "tied") {
                wtype = WeldType::Tied;
            } else {
                fail("welds.type", "tipo desconhecido (esperado singleFillet, doubleFillet, butt ou tied)");
            }
            Weld w {string(o, "id", "welds"), string(o, "base", "welds"), string(o, "attached", "welds"), real(o, "lineV", "welds"),
                    real(o, "throat", "welds"), real(o, "weldStrength", "welds"), wtype};
            if (o.contains("attachedEdge")) {
                const std::string e = string(o, "attachedEdge", "welds");
                bool ok = false;
                for (int idx = 0; idx < 5; ++idx) {
                    if (e == kEdges[idx]) {
                        w.attachedEdge = static_cast<Edge>(idx);
                        ok = true;
                        break;
                    }
                }
                if (!ok) {
                    fail("welds.attachedEdge", "borda desconhecida");
                }
            }
            if (o.contains("attachedSegment")) {
                const auto &seg = o["attachedSegment"];
                if (!seg.is_array() || seg.size() != 4 || !seg[0].is_number() || !seg[1].is_number() || !seg[2].is_number() || !seg[3].is_number()) {
                    fail("welds.attachedSegment", "esperados quatro numeros [u0, v0, u1, v1]");
                }
                w.attachedSegment = std::array<double, 4> {seg[0].get<double>(), seg[1].get<double>(), seg[2].get<double>(), seg[3].get<double>()};
            }
            m.welds.push_back(std::move(w));
        }
        for (const auto &o : list(j, "contacts", "$")) {
            object(o, "contacts", {"id", "plateA", "plateB", "initialGap", "penaltyFactor", "bearingStrength"});
            m.contacts.push_back({string(o, "id", "contacts"), string(o, "plateA", "contacts"), string(o, "plateB", "contacts"),
                                  real(o, "initialGap", "contacts"), real(o, "penaltyFactor", "contacts"), real(o, "bearingStrength", "contacts")});
        }
        for (const auto &o : list(j, "supports", "$")) {
            object(o, "supports", {"id", "plate", "edge", "fixed"});
            Support s;
            s.id = string(o, "id", "supports");
            s.plate = string(o, "plate", "supports");
            s.edge = edge(o, "supports");
            const Json &fixed = list(o, "fixed", "supports");
            if (fixed.size() != 6) {
                fail("supports.fixed", "esperados seis valores logicos");
            }
            for (int d = 0; d < 6; ++d) {
                s.fixed[d] = fixed[d].get<bool>();
            }
            m.supports.push_back(s);
        }
        for (const auto &lcj : list(j, "loadCases", "$")) {
            const Json &lc = object(lcj, "loadCases", {"id", "loads"});
            LoadCase loadCase;
            loadCase.id = string(lc, "id", "loadCases");
            for (const auto &o : list(lc, "loads", "loadCases")) {
                object(o, "loadCases.loads", {"id", "plate", "edge", "force", "moment", "point", "otherPlates"});
                Load load;
                load.id = string(o, "id", "loadCases.loads");
                load.plate = string(o, "plate", "loadCases.loads");
                load.edge = edge(o, "loadCases.loads");
                load.force = vector(o, "force", "loadCases.loads", load.force);
                load.moment = vector(o, "moment", "loadCases.loads", load.moment);
                if (o.contains("point")) {
                    load.point = vector(o, "point", "loadCases.loads", fem::Vec3::Zero().eval());
                }
                if (o.contains("otherPlates")) {
                    for (const auto &name : list(o, "otherPlates", "loadCases.loads")) {
                        if (!name.is_string()) {
                            fail("loadCases.loads.otherPlates", "esperada uma lista de nomes de chapas");
                        }
                        load.otherPlates.push_back(name.get<std::string>());
                    }
                }
                loadCase.loads.push_back(load);
            }
            m.loadCases.push_back(loadCase);
        }
        if (j.contains("criterion")) {
            const Json &c = object(j["criterion"], "criterion",
                                   {"strainMeasure", "strainLimit", "provisional", "gammaPlate", "gammaConnector", "gammaWeld", "mode", "betaWeld"});
            if (c.contains("strainMeasure")) {
                if (c["strainMeasure"] == "equivalentPlasticPointPeak") {
                    m.criterion.strainMeasure = StrainMeasureKind::PointPeak;
                } else if (c["strainMeasure"] == "equivalentPlasticNonlocalMean") {
                    m.criterion.strainMeasure = StrainMeasureKind::NonlocalMean;
                } else if (c["strainMeasure"] == "equivalentPlasticElementMean") {
                    m.criterion.strainMeasure = StrainMeasureKind::ElementMean;
                } else {
                    fail("criterion.strainMeasure", "medida desconhecida");
                }
            }
            if (c.contains("mode")) {
                if (c["mode"] != "product" && c["mode"] != "comparison") {
                    fail("criterion.mode", "esperado product ou comparison");
                }
                m.criterion.mode = c["mode"] == "product" ? DesignMode::Product : DesignMode::Comparison;
            }
            m.criterion.provisional = c.value("provisional", true);
            m.criterion.strainLimit = real(c, "strainLimit", "criterion");
            m.criterion.gammaPlate = real(c, "gammaPlate", "criterion");
            m.criterion.gammaConnector = real(c, "gammaConnector", "criterion");
            m.criterion.gammaWeld = real(c, "gammaWeld", "criterion");
            m.criterion.betaWeld = real(c, "betaWeld", "criterion");
        }
        if (j.contains("numerics")) {
            const Json &n = object(j["numerics"], "numerics", {"thicknessRule", "weldRotationSpring", "weldDistributed", "loadEdgeCondensed", "anchorGrossArea", "anchorEn1992Yield", "anchorCutThreadFactor", "stopAtUnitLoad", "boltBearingStiffness"});
            if (n.contains("stopAtUnitLoad")) {
                if (!n["stopAtUnitLoad"].is_boolean()) {
                    fail("numerics.stopAtUnitLoad", "esperado booleano");
                }
                m.numerics.stopAtUnitLoad = n["stopAtUnitLoad"].get<bool>();
            }
            if (n.contains("boltBearingStiffness")) {
                if (!n["boltBearingStiffness"].is_boolean()) {
                    fail("numerics.boltBearingStiffness", "esperado booleano");
                }
                m.numerics.boltBearingStiffness = n["boltBearingStiffness"].get<bool>();
            }
            if (n.contains("anchorGrossArea")) {
                if (!n["anchorGrossArea"].is_boolean()) {
                    fail("numerics.anchorGrossArea", "esperado booleano");
                }
                m.numerics.anchorGrossArea = n["anchorGrossArea"].get<bool>();
            }
            m.numerics.anchorEn1992Yield = real(n, "anchorEn1992Yield", "numerics");
            m.numerics.anchorCutThreadFactor = real(n, "anchorCutThreadFactor", "numerics");
            if (n.contains("weldDistributed")) {
                if (!n["weldDistributed"].is_boolean()) {
                    fail("numerics.weldDistributed", "esperado booleano");
                }
                m.numerics.weldDistributed = n["weldDistributed"].get<bool>();
            }
            if (n.contains("loadEdgeCondensed")) {
                if (!n["loadEdgeCondensed"].is_boolean()) {
                    fail("numerics.loadEdgeCondensed", "esperado booleano");
                }
                m.numerics.loadEdgeCondensed = n["loadEdgeCondensed"].get<bool>();
            }
            if (n.contains("weldRotationSpring")) {
                if (!n["weldRotationSpring"].is_boolean()) {
                    fail("numerics.weldRotationSpring", "esperado booleano");
                }
                m.numerics.weldRotationSpring = n["weldRotationSpring"].get<bool>();
            }
            if (n.contains("thicknessRule")) {
                if (n["thicknessRule"] == "lobatto5") {
                    m.numerics.thickness = ThicknessIntegration::Lobatto5;
                } else if (n["thicknessRule"] == "lobatto9") {
                    m.numerics.thickness = ThicknessIntegration::Lobatto9;
                } else if (n["thicknessRule"] == "simpson5") {
                    m.numerics.thickness = ThicknessIntegration::Simpson5;
                } else if (n["thicknessRule"] == "simpson9") {
                    m.numerics.thickness = ThicknessIntegration::Simpson9;
                } else {
                    fail("numerics.thicknessRule", "esperado lobatto5, lobatto9, simpson5 ou simpson9");
                }
            }
        }
        if (j.contains("mesh")) {
            const Json &mesh = object(j["mesh"], "mesh", {"elementSize", "secondaryElementSize", "holeDivisions", "radialDivisions"});
            m.mesh.elementSize = real(mesh, "elementSize", "mesh");
            m.mesh.secondaryElementSize = real(mesh, "secondaryElementSize", "mesh");
            m.mesh.holeDivisions = integer(mesh, "holeDivisions", "mesh", 0);
            m.mesh.radialDivisions = integer(mesh, "radialDivisions", "mesh", 0);
        }
        if (j.contains("classification")) {
            const Json &c = object(j["classification"], "classification", {"norm", "beamStiffness", "braced", "storeyRatioOk", "eta", "connection", "beamToColumn"});
            ClassificationInput in;
            const std::string norm = string(c, "norm", "classification");
            if (norm != "nbr8800" && norm != "en1993") {
                fail("classification.norm", "esperado nbr8800 ou en1993");
            }
            in.norm = norm == "nbr8800" ? StiffnessNorm::Nbr8800 : StiffnessNorm::En1993;
            const Real stiffness = real(c, "beamStiffness", "classification");
            in.beamStiffness = stiffness.value_or(0.0);
            in.braced = c.value("braced", false);
            in.storeyRatioOk = c.value("storeyRatioOk", true);
            in.eta = real(c, "eta", "classification");
            if (c.contains("connection")) {
                const std::string kind = string(c, "connection", "classification");
                if (kind == "welded") {
                    in.connection = ConnectionKind::Welded;
                } else if (kind == "endPlate") {
                    in.connection = ConnectionKind::BoltedEndPlate;
                } else if (kind == "angleCleats") {
                    in.connection = ConnectionKind::BoltedAngleCleats;
                } else if (kind == "basePlate") {
                    in.connection = ConnectionKind::BasePlate;
                } else {
                    fail("classification.connection", "esperado welded, endPlate, angleCleats ou basePlate");
                }
            }
            in.beamToColumn = c.value("beamToColumn", true);
            input.classification = in;
        }
        if (version < kSchemaVersion && (j.contains("typology") || j.contains("origin") || j.contains("generatorSignature"))) {
            fail("$.version", "tipologia, origem e assinatura exigem a versao 3");
        }
        if (j.contains("typology")) {
            m.typology = string(j, "typology", "$");
        }
        if (j.contains("origin")) {
            const Json &o = object(j["origin"], "origin", {"kind", "ids"});
            m.origin = string(o, "kind", "origin");
            if (m.origin != "project" && m.origin != "node" && m.origin != "new") {
                fail("origin.kind", "esperado project, node ou new");
            }
            for (const auto &id : list(o, "ids", "origin")) {
                m.originIds.push_back(id.get<std::string>());
            }
        }
        if (j.contains("generatorSignature")) {
            m.generatorSignature = string(j, "generatorSignature", "$");
        }
        if (version == 1) {
            bool newer = j.contains("classification") || j.contains("numerics") || (j.contains("criterion") && j["criterion"].value("strainMeasure", "equivalentPlasticPointPeak") != "equivalentPlasticPointPeak");
            for (const auto &p : m.plates) {
                newer = newer || p.elementSize.has_value();
            }
            for (const auto &g : m.boltGroups) {
                newer = newer || !g.otherPlate.empty() || g.shearArea || g.shearFactor || g.shearStiffness || g.anchor;
            }
            if (newer) {
                fail("$.version", "campos de variante exigem a versao 2");
            }
        }
        if (j.contains("meshRule")) {
            const Json &rule = object(j["meshRule"], "meshRule", {"maximumElementSize", "declaredBias", "provisional"});
            m.meshRule.maximumElementSize = real(rule, "maximumElementSize", "meshRule");
            m.meshRule.declaredBias = string(rule, "declaredBias", "meshRule");
            m.meshRule.provisional = rule.value("provisional", true);
        }
        for (const auto &a : list(j, "assumptions", "$")) {
            m.assumptions.push_back(a.get<std::string>());
        }
        if (j.contains("limits")) {
            const Json &limits = object(j["limits"], "limits", {"memoryMB", "timeSeconds", "maxSteps"});
            input.memoryMB = real(limits, "memoryMB", "limits");
            input.timeSeconds = real(limits, "timeSeconds", "limits");
            input.maxSteps = real(limits, "maxSteps", "limits");
            if ((input.timeSeconds && !(*input.timeSeconds > 0.0)) || (input.maxSteps && !(*input.maxSteps >= 1.0))) {
                fail("limits", "timeSeconds deve ser positivo e maxSteps >= 1");
            }
        }
        if (j.contains("fields")) {
            const Json &fields = object(j["fields"], "fields", {"every"});
            input.fieldsEvery = integer(fields, "every", "fields", 1);
        }
        return true;
    } catch (const std::runtime_error &e) {
        error = e.what();
    } catch (const Json::exception &e) {
        error = e.what();
    }
    return false;
}

std::string identityText(const Input &input)
{
    Json j = toJson(input);
    j.erase("limits");
    j.erase("fields");
    return std::string(kEngineVersion) + "\n" + j.dump();
}

namespace {

Json curveJson(const std::vector<JointCurvePoint> &curve)
{
    Json out = Json::array();
    for (const auto &p : curve) {
        Json o {{"loadFactor", p.loadFactor}, {"displacement", p.displacement}};
        if (p.hasRotation) {
            o["rotation"] = p.rotation;
        }
        out.push_back(o);
    }
    return out;
}

Json rigidityJson(const RigidityResult &r, const std::optional<ClassificationInput> &classification)
{
    Json o {{"mjRd", r.mjRd}, {"sjIni", r.sjIni}, {"phiCd", r.phiCd}, {"secantTwoThirds", r.secantTwoThirds}, {"med", r.med}, {"medReached", r.medReached},
            {"aboveTwoThirds", r.aboveTwoThirds}, {"indicative", true}};
    o["rotationMeasure"] = "rotacao do no mestre da borda carregada, em torno do eixo do momento; a outra borda e o apoio";
    if (r.medReached) {
        o["phiEd"] = r.phiEd;
        o["secantEd"] = r.secantEd;
    }
    o["points"] = Json::array();
    for (const auto &p : r.points) {
        o["points"].push_back({{"moment", p.moment}, {"rotation", p.rotation}});
    }
    if (classification) {
        const Classification c = classifyJoint(r, *classification);
        Json k {{"valid", c.valid}, {"indicative", c.indicative}};
        if (!c.valid) {
            k["reason"] = c.reason;
        } else {
            k["class"] = jointClassName(c.kind);
            k["stiffnessUsed"] = c.stiffnessUsed;
            k["pinnedLimit"] = c.pinnedLimit;
            k["rigidLimit"] = c.rigidLimit;
            k["rule"] = c.rule;
            if (c.hasGlobalStiffness) {
                k["globalStiffness"] = c.globalStiffness;
            }
            k["notes"] = c.notes;
        }
        o["classification"] = k;
    }
    return o;
}

} // namespace

Json resultToJson(const JointResult &r, const std::string &inputHash, const Json &fields, const std::optional<ClassificationInput> &classification, const std::string &stopReason)
{
    Json j;
    j["schema"] = kResultSchema;
    j["version"] = kSchemaVersion;
    j["engine"] = {{"core", kEngineVersion}, {"inputHash", inputHash}};
    j["status"] = r.status == JointStatus::Ok ? "ok" : (r.status == JointStatus::Unverifiable ? "unverifiable" : "failed");
    j["unverifiable"] = Json::array();
    for (const auto &i : r.issues) {
        j["unverifiable"].push_back({{"kind", issueKindName(i.kind)}, {"path", i.path}, {"message", i.message}});
    }
    j["variant"] = {{"thicknessRule", r.numerics.thicknessRule}, {"strainMeasure", r.numerics.strainMeasure}, {"strainLimit", r.numerics.strainLimit}, {"weldRotationSpring", r.numerics.weldRotationSpring}};
    j["variant"]["elementSizes"] = Json::array();
    for (const auto &[plate, size] : r.numerics.elementSizes) {
        j["variant"]["elementSizes"].push_back({{"plate", plate}, {"size", size}});
    }
    j["indicative"] = r.indicative;
    j["reference"] = {{"caseId", r.reference.caseId}, {"verdict", r.reference.verdict}, {"inDomain", r.reference.inDomain}, {"distanceToDomain", r.reference.distanceToDomain},
                      {"status", r.reference.status}, {"fromGenerator", r.reference.fromGenerator}, {"differencePercent", r.reference.differencePercent},
                      {"reason", r.reference.reason}, {"outside", r.reference.outside}, {"text", referenceStatusText(r.reference)}};
    j["assumptions"] = r.assumptions;
    j["warnings"] = r.warnings;
    if (r.status == JointStatus::Failed) {
        j["failure"] = r.failure;   // sem resistencia nem aproveitamento: o ultimo passo NAO e resultado
        // codigo estavel para a interface (Adendo 10, 1.4): timeout | maxSteps | noConvergence | cancelled | failed
        j["failureCode"] = !stopReason.empty() ? stopReason
                           : (r.solver.status == AnalysisStatus::StoppedNoConvergence ? "noConvergence" : (r.solver.status == AnalysisStatus::StoppedByCallback ? "cancelled" : "failed"));
        return j;
    }
    if (r.status != JointStatus::Ok) {
        return j;
    }
    j["utilization"] = r.utilization;
    if (r.loadFactorAtLimit > 0.0) {
        j["loadFactorAtLimit"] = r.loadFactorAtLimit;
    }
    if (r.alphaCr > 0.0) {
        j["alphaCr"] = r.alphaCr;
    }
    j["governing"] = {{"component", r.governingComponent}};
    j["initialStiffness"] = r.initialStiffness;
    j["equilibriumError"] = r.equilibriumError;
    j["momentEquilibriumError"] = r.momentEquilibriumError;
    j["curve"] = curveJson(r.curve);
    j["bolts"] = Json::array();
    for (const auto &b : r.bolts) {
        j["bolts"].push_back({{"group", b.group}, {"position", b.position}, {"force", b.force}, {"ratio", b.ratio}});
        if (b.shear != 0.0) {
            j["bolts"].back()["shear"] = b.shear;
        }
        if (b.bearing != 0.0) {
            j["bolts"].back()["bearingRatio"] = b.bearing;
        }
        if (b.punching != 0.0) {
            j["bolts"].back()["punchingRatio"] = b.punching;
        }
        if (b.slipRatio != 0.0) {
            j["bolts"].back()["slipRatio"] = b.slipRatio;
        }
    }
    j["welds"] = Json::array();
    for (const auto &w : r.welds) {
        Json item {{"id", w.id}, {"maxEquivalentPlasticStrain", w.maxEquivalentPlasticStrain}};
        if (w.maxEquivalentStress != 0.0) {
            item["maxEquivalentStress"] = w.maxEquivalentStress;
            item["stressRatio"] = w.stressRatio;
        }
        j["welds"].push_back(std::move(item));
    }
    j["plates"] = {{"maxPlasticStrain", r.maxPlateStrain}, {"maxEquivalentStress", r.maxPlateStress}, {"stressRatio", r.plateStressRatio}};
    if (!r.plateResults.empty()) {
        Json items = Json::array();
        for (const auto &p : r.plateResults) {
            items.push_back({{"id", p.id}, {"maxEquivalentStress", p.maxEquivalentStress}, {"maxPlasticStrain", p.maxPlasticStrain},
                             {"stressRatio", p.stressRatio}, {"strainRatio", p.strainRatio}});
        }
        j["plates"]["items"] = std::move(items);
    }
    if (r.concreteBearingRatio > 0.0) {
        j["concrete"] = {{"maxStress", r.maxConcreteStress}, {"peakStress", r.maxConcretePeakStress}, {"bearingRatio", r.concreteBearingRatio}};
    }
    j["governingCase"] = r.governingCase;
    j["cases"] = Json::array();
    for (const auto &c : r.cases) {
        Json bolts = Json::array();
        for (const auto &b : c.bolts) {
            Json bo {{"group", b.group}, {"position", b.position}, {"force", b.force}, {"ratio", b.ratio}};
            if (b.shear != 0.0) {
                bo["shear"] = b.shear;
            }
            if (b.bearing != 0.0) {
                bo["bearingRatio"] = b.bearing;
            }
            if (b.punching != 0.0) {
                bo["punchingRatio"] = b.punching;
            }
            if (b.slipRatio != 0.0) {
                bo["slipRatio"] = b.slipRatio;
            }
            bolts.push_back(std::move(bo));
        }
        Json curve = curveJson(c.curve);
        Json caseObj {{"id", c.id}, {"status", "ok"}, {"utilization", c.utilization},
                      {"governing", {{"component", c.governingComponent}}}, {"equilibriumError", c.equilibriumError}, {"bolts", bolts}, {"curve", curve}};
        if (c.loadFactorAtLimit > 0.0) {
            caseObj["loadFactorAtLimit"] = c.loadFactorAtLimit;
        }
        j["cases"].push_back(std::move(caseObj));
        if (c.alphaCr > 0.0) {
            j["cases"].back()["alphaCr"] = c.alphaCr;
        }
        if (c.rigidity.valid) {
            j["cases"].back()["rigidity"] = rigidityJson(c.rigidity, classification);
        }
    }
    if (!fields.is_null()) {
        j["fields"] = fields;
    }
    j["performance"] = {{"elements", r.elements}, {"dofs", r.dofs}, {"assemblySeconds", r.solver.assemblySeconds},
                        {"solveSeconds", r.solver.solveSeconds}};
    return j;
}

} // namespace cbfem::json_io
