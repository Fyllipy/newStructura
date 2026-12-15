#include "reference.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace cbfem {

namespace {

struct Hasher {
    std::uint64_t h {1469598103934665603ULL};
    void bytes(const std::string &s)
    {
        for (const unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        h ^= 0xff;
        h *= 1099511628211ULL;
    }
    void add(const std::string &s) { bytes("s:" + s); }
    void add(double v)
    {
        char buffer[48];
        std::snprintf(buffer, sizeof buffer, "%.17g", v);
        bytes(buffer);
    }
    void add(const Real &v) { v ? add(*v) : bytes("none"); }
    void add(int v) { add(static_cast<double>(v)); }
    void add(bool v) { add(v ? 1.0 : 0.0); }
    void add(const fem::Vec3 &v)
    {
        add(v.x());
        add(v.y());
        add(v.z());
    }
};

double code(const std::optional<StrainMeasureKind> &m) { return m ? static_cast<double>(*m) : -1.0; }
double code(const std::optional<DesignMode> &m) { return m ? static_cast<double>(*m) : -1.0; }
double opt(const Real &v) { return v ? *v : -1.0; }

} // namespace

std::string modelFingerprint(const JointModel &m)
{
    Hasher h;
    for (const auto &x : m.materials) {
        h.add(x.id);
        h.add(x.fy);
        h.add(x.fu);
        h.add(x.E);
        h.add(x.nu);
        h.add(x.hardeningRatio);
    }
    h.add(std::string("plates"));
    for (const auto &p : m.plates) {
        h.add(p.id);
        h.add(p.material);
        h.add(p.origin);
        h.add(p.axisU);
        h.add(p.axisV);
        h.add(p.width);
        h.add(p.height);
        h.add(p.thickness);
        h.add(p.elementSize);
        for (const auto &o : p.holes) {
            h.add(o.u);
            h.add(o.v);
            h.add(o.diameter);
        }
        h.add(std::string("cut"));
        for (const auto &c : plateCutouts(p)) {
            h.add(c.u0);
            h.add(c.v0);
            h.add(c.u1);
            h.add(c.v1);
        }
    }
    h.add(std::string("members"));
    for (const auto &x : m.members) {
        h.add(x.id);
        for (const auto &p : x.plates) {
            h.add(p);
        }
    }
    h.add(std::string("bolts"));
    for (const auto &g : m.boltGroups) {
        h.add(g.id);
        h.add(g.plate);
        h.add(g.otherPlate);
        for (const auto &p : g.positions) {
            h.add(p.first);
            h.add(p.second);
        }
        h.add(g.diameter);
        h.add(g.effectiveArea);
        h.add(g.fub);
        h.add(g.gripLength);
        h.add(g.c1);
        h.add(g.c2);
        h.add(g.headCouplingDiameter);
        h.add(g.preload);
        h.add(g.shearArea);
        h.add(g.shearFactor);
        h.add(g.shearStiffness);
        if (g.anchor) {
            h.add(std::string("anchor"));
        }
    }
    h.add(std::string("welds"));
    for (const auto &w : m.welds) {
        h.add(w.id);
        h.add(w.base);
        h.add(w.attached);
        h.add(w.lineV);
        h.add(w.throat);
        h.add(w.weldStrength);
        h.add(static_cast<int>(w.type));
    }
    h.add(std::string("contacts"));
    for (const auto &c : m.contacts) {
        h.add(c.id);
        h.add(c.plateA);
        h.add(c.plateB);
        h.add(c.initialGap);
        h.add(c.penaltyFactor);
    }
    h.add(std::string("supports"));
    for (const auto &s : m.supports) {
        h.add(s.id);
        h.add(s.plate);
        h.add(static_cast<int>(s.edge));
        for (const bool f : s.fixed) {
            h.add(f);
        }
    }
    h.add(code(m.criterion.strainMeasure));
    h.add(m.criterion.strainLimit);
    h.add(m.criterion.provisional);
    h.add(m.criterion.gammaPlate);
    h.add(m.criterion.gammaConnector);
    h.add(m.criterion.gammaWeld);
    h.add(code(m.criterion.mode));
    h.add(m.criterion.betaWeld);
    h.add(m.numerics.thickness ? static_cast<double>(*m.numerics.thickness) : -1.0);
    h.add(m.numerics.weldRotationSpring);
    if (m.numerics.weldDistributed) {   // so quando ligada: a assinatura dos modelos padrao nao muda
        h.add(m.numerics.weldDistributed);
    }
    if (m.numerics.loadEdgeCondensed) {
        h.add(std::string("loadEdgeCondensed"));
    }
    // opcoes do chumbador (Adendo 15): so entram quando informadas, para nao mudar a impressao dos modelos de referencia
    if (m.numerics.anchorGrossArea) {
        h.add(std::string("anchorGrossArea"));
    }
    if (m.numerics.anchorEn1992Yield) {
        h.add(std::string("anchorEn1992Yield"));
        h.add(*m.numerics.anchorEn1992Yield);
    }
    if (m.numerics.anchorCutThreadFactor) {
        h.add(std::string("anchorCutThreadFactor"));
        h.add(*m.numerics.anchorCutThreadFactor);
    }
    h.add(m.mesh.elementSize);
    h.add(m.mesh.secondaryElementSize);
    h.add(m.mesh.holeDivisions);
    h.add(m.mesh.radialDivisions);
    h.add(m.meshRule.maximumElementSize);
    h.add(m.meshRule.declaredBias);
    h.add(m.meshRule.provisional);
    char out[24];
    std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(h.h));
    return out;
}

std::vector<std::string> referenceFeatureNames()
{
    std::vector<std::string> n = {"plates", "boltGroups", "welds", "holes", "boltPositions", "contacts", "supports", "loadCases", "loads", "forceDirX", "forceDirY", "forceDirZ", "momentApplied"};
    for (int i = 0; i < 3; ++i) {
        const std::string p = "plate" + std::to_string(i) + ".";
        for (const char *k : {"thickness", "width", "height", "elementSize"}) {
            n.push_back(p + k);
        }
    }
    for (const char *k : {"fy", "fu", "E", "nu", "hardeningRatio"}) {
        n.push_back(std::string("material.") + k);
    }
    for (const char *k : {"diameter", "effectiveArea", "fub", "gripLength", "c1", "c2", "headCoupling", "preload", "shearArea", "shearFactor", "shearStiffness"}) {
        n.push_back(std::string("bolt.") + k);
    }
    for (const char *k : {"throat", "strength", "lineV"}) {
        n.push_back(std::string("weld.") + k);
    }
    for (const char *k : {"strainMeasure", "strainLimit", "mode", "gammaPlate", "gammaConnector", "gammaWeld", "betaWeld", "thicknessIntegration", "weldRotationSpring", "meshSize",
                          "meshSecondary", "holeDivisions", "radialDivisions", "meshRuleMax"}) {
        n.push_back(std::string("criterion.") + k);
    }
    n.push_back("contact.penaltyFactor");   // rigidez do apoio (base de pilar)
    return n;
}

std::vector<double> referenceFeatures(const JointModel &m)
{
    std::vector<double> f;
    double holes = 0.0, positions = 0.0;
    for (const auto &p : m.plates) {
        holes += static_cast<double>(p.holes.size());
    }
    for (const auto &g : m.boltGroups) {
        positions += static_cast<double>(g.positions.size());
    }
    double loads = 0.0, moment = 0.0;
    fem::Vec3 dir = fem::Vec3::Zero();
    for (const auto &c : m.loadCases) {
        loads += static_cast<double>(c.loads.size());
        for (const auto &l : c.loads) {
            moment = std::max(moment, l.moment.norm() > 0.0 ? 1.0 : 0.0);
        }
    }
    if (!m.loadCases.empty() && !m.loadCases[0].loads.empty() && m.loadCases[0].loads[0].force.norm() > 0.0) {
        dir = m.loadCases[0].loads[0].force.normalized();
    }
    f = {static_cast<double>(m.plates.size()), static_cast<double>(m.boltGroups.size()), static_cast<double>(m.welds.size()), holes, positions, static_cast<double>(m.contacts.size()),
         static_cast<double>(m.supports.size()), static_cast<double>(m.loadCases.size()), loads, dir.x(), dir.y(), dir.z(), moment};
    for (std::size_t i = 0; i < 3; ++i) {
        if (i < m.plates.size()) {
            const Plate &p = m.plates[i];
            f.insert(f.end(), {opt(p.thickness), opt(p.width), opt(p.height), opt(p.elementSize)});
        } else {
            f.insert(f.end(), {-1.0, -1.0, -1.0, -1.0});
        }
    }
    const JointMaterial *mat = m.plates.empty() ? nullptr : m.material(m.plates[0].material);
    if (mat) {
        f.insert(f.end(), {opt(mat->fy), opt(mat->fu), opt(mat->E), opt(mat->nu), opt(mat->hardeningRatio)});
    } else {
        f.insert(f.end(), {-1.0, -1.0, -1.0, -1.0, -1.0});
    }
    if (!m.boltGroups.empty()) {
        const BoltGroup &g = m.boltGroups[0];
        f.insert(f.end(), {opt(g.diameter), opt(g.effectiveArea), opt(g.fub), opt(g.gripLength), opt(g.c1), opt(g.c2), opt(g.headCouplingDiameter), opt(g.preload), opt(g.shearArea),
                           opt(g.shearFactor), opt(g.shearStiffness)});
    } else {
        f.insert(f.end(), 11, -1.0);
    }
    if (!m.welds.empty()) {
        f.insert(f.end(), {opt(m.welds[0].throat), opt(m.welds[0].weldStrength), opt(m.welds[0].lineV)});
    } else {
        f.insert(f.end(), 3, -1.0);
    }
    f.insert(f.end(), {code(m.criterion.strainMeasure), opt(m.criterion.strainLimit), code(m.criterion.mode), opt(m.criterion.gammaPlate), opt(m.criterion.gammaConnector),
                       opt(m.criterion.gammaWeld), opt(m.criterion.betaWeld), static_cast<double>(m.numerics.thickness.value_or(kDefaultThicknessIntegration)),
                       m.numerics.weldRotationSpring ? 1.0 : 0.0, opt(m.mesh.elementSize), opt(m.mesh.secondaryElementSize), static_cast<double>(m.mesh.holeDivisions),
                       static_cast<double>(m.mesh.radialDivisions), opt(m.meshRule.maximumElementSize)});
    f.push_back(m.contacts.empty() ? -1.0 : opt(m.contacts[0].penaltyFactor));
    return f;
}

namespace {

double scale(double v) { return std::max(std::abs(v), 1e-3); }

} // namespace

ReferenceAssessment assessReference(const JointModel &m)
{
    ReferenceAssessment a;
    if (m.typology.empty() || m.typology == "custom") {
        a.reason = "modelo livre (typology = custom): sem caso de referencia";
        return a;
    }
    a.fromGenerator = !m.generatorSignature.empty() && m.generatorSignature == modelFingerprint(m);
    if (!a.fromGenerator) {
        a.reason = "modelo editado fora do gerador (a assinatura do gerador nao confere)";
        return a;
    }
    const std::vector<double> features = referenceFeatures(m);
    const std::vector<std::string> names = referenceFeatureNames();
    std::vector<const ReferenceCase *> cases;
    for (const auto &c : referenceCases()) {
        if (c.typology == m.typology && c.features.size() == features.size()) {
            cases.push_back(&c);
        }
    }
    if (cases.empty()) {
        a.reason = "a tipologia '" + m.typology + "' nao tem caso de referencia (SEM REFERENCIA)";
        return a;
    }
    // dominio: caixa envolvente dos casos da tipologia
    double worst = 0.0;
    for (std::size_t i = 0; i < features.size(); ++i) {
        double lo = cases[0]->features[i], hi = lo;
        for (const auto *c : cases) {
            lo = std::min(lo, c->features[i]);
            hi = std::max(hi, c->features[i]);
        }
        const double slack = 1e-9 * scale(std::max(std::abs(lo), std::abs(hi)));
        double excess = 0.0;
        if (features[i] < lo - slack) {
            excess = lo - features[i];
        } else if (features[i] > hi + slack) {
            excess = features[i] - hi;
        }
        if (excess > 0.0) {
            const double relative = excess / scale(std::max(std::abs(lo), std::abs(hi)));
            worst = std::max(worst, relative);
            a.outside.push_back(names[i]);
        }
    }
    a.distanceToDomain = worst;
    a.inDomain = a.outside.empty();
    // caso mais proximo
    const ReferenceCase *best = cases[0];
    double bestDistance = 1e300;
    for (const auto *c : cases) {
        double d = 0.0;
        for (std::size_t i = 0; i < features.size(); ++i) {
            const double r = (features[i] - c->features[i]) / scale(c->features[i]);
            d += r * r;
        }
        if (d < bestDistance) {
            bestDistance = d;
            best = c;
        }
    }
    a.caseId = best->id;
    a.verdict = best->verdict;
    a.differencePercent = best->differencePercent;
    classifyVerdict(a);
    if (a.status != "indicative") {
        if (!kBoltSealsApproved && !m.boltGroups.empty()) {
            a.status = "indicative";
            a.reason = "a revalidar: elemento de parafuso corrigido em 14/12/2026; caso " + a.caseId + " com veredito " + a.verdict;
        } else if (m.criterion.mode == DesignMode::Comparison && !m.welds.empty()) {
            a.status = "indicative";
            a.reason = "comparacao da solda em revisao (14/12/2026); caso " + a.caseId + " com veredito " + a.verdict;
        }
    }
    return a;
}

void classifyVerdict(ReferenceAssessment &a)
{
    if (!a.inDomain) {
        a.reason = "fora do dominio de validacao (" + a.outside.front() + (a.outside.size() > 1 ? " e outros" : "") + ")";
    } else if (a.verdict == "REPROVADO") {
        // diferenca grande demais: nao e "atencao", o resultado segue indicativo
        char text[96];
        std::snprintf(text, sizeof text, "caso %s REPROVADO (diferenca %+.1f %%)", a.caseId.c_str(), a.differencePercent);
        a.reason = text;
    } else if (a.verdict != "VALIDADO") {
        a.status = "attention";
        char text[96];
        std::snprintf(text, sizeof text, "caso %s com veredito ATENCAO (diferenca %+.1f %%)", a.caseId.c_str(), a.differencePercent);
        a.reason = text;
    } else {
        a.status = "validated";
    }
    if (!kSealDebtPaid && a.status != "indicative") {
        a.status = "indicative";
        a.reason = "divida de mutacao do selo nao paga (Adendo 11-C); caso " + a.caseId + " com veredito " + a.verdict;
    }
}

std::string referenceStatusText(const ReferenceAssessment &a)
{
    char text[160];
    if (a.status == "validated") {
        std::snprintf(text, sizeof text, "validado contra calculo manual (caso %s)", a.caseId.c_str());
    } else if (a.status == "attention") {
        std::snprintf(text, sizeof text, "ATENCAO (caso %s, diferenca %+.1f %%)", a.caseId.c_str(), a.differencePercent);
    } else {
        std::snprintf(text, sizeof text, "INDICATIVO (%s)", a.reason.c_str());
    }
    return text;
}

// A tabela abaixo e conferida pelo teste `referencia-selo`: cada linha tem de bater com o modelo gerado e com o veredito medido.
const std::vector<ReferenceCase> &referenceCases()
{
    static const std::vector<ReferenceCase> cases = {
#include "reference_table.inc"
    };
    return cases;
}

} // namespace cbfem
