#include "connection_templates.h"
#include "generator_stamp.h"

#include "cbfem/elements.h"

#include <cmath>

namespace cbfem::templates {

namespace {

constexpr double kDefaultElementSize = 10.0;   // PROVISORIO: malha dos modelos novos (declarada em `assumptions`)

class Checker {
public:
    Checker(std::vector<Issue> &issues, std::string prefix) : issues_(issues), prefix_(std::move(prefix)) {}

    void need(const Real &value, const std::string &name)
    {
        if (!value) {
            issues_.push_back({Issue::Kind::Missing, prefix_ + "." + name, "FALTA INFORMAR"});
        } else if (!(*value > 0.0) || !std::isfinite(*value)) {
            issues_.push_back({Issue::Kind::Invalid, prefix_ + "." + name, "DADO INVALIDO: deve ser positivo"});
        }
    }

    void needCommon(const CommonParameters &c)
    {
        need(c.fy, "common.fy");
        need(c.fu, "common.fu");
        need(c.E, "common.E");
        need(c.strainLimit, "common.strainLimit");
        need(c.gammaPlate, "common.gammaPlate");
        need(c.gammaConnector, "common.gammaConnector");
        need(c.gammaWeld, "common.gammaWeld");
        if (!c.nu) {
            issues_.push_back({Issue::Kind::Missing, prefix_ + ".common.nu", "FALTA INFORMAR"});
        }
        if (!c.mode) {
            issues_.push_back({Issue::Kind::Missing, prefix_ + ".common.mode", "FALTA INFORMAR"});
        }
    }

    void needBolt(const ShearBoltParameters &b)
    {
        need(b.diameter, "bolt.diameter");
        need(b.holeDiameter, "bolt.holeDiameter");
        need(b.effectiveArea, "bolt.effectiveArea");
        need(b.shearArea, "bolt.shearArea");
        need(b.shearFactor, "bolt.shearFactor");
        if (b.shearStiffness) {
            need(b.shearStiffness, "bolt.shearStiffness");
        }
        need(b.ultimate, "bolt.ultimate");
        need(b.yield, "bolt.yield");
        need(b.ultimateElongation, "bolt.ultimateElongation");
    }

    void limit(const std::string &name, const std::string &message) { issues_.push_back({Issue::Kind::MethodLimit, prefix_ + "." + name, "LIMITE DO METODO: " + message}); }

    bool ok() const { return issues_.empty(); }

private:
    std::vector<Issue> &issues_;
    std::string prefix_;
};

void fillCommon(JointModel &model, const CommonParameters &c)
{
    model.materials = {{"aco", c.fy, c.fu, c.E, c.nu, {}}};
    model.criterion.strainMeasure = kDefaultStrainMeasure;
    model.criterion.strainLimit = c.strainLimit;
    model.criterion.provisional = true;
    model.criterion.gammaPlate = c.gammaPlate;
    model.criterion.gammaConnector = c.gammaConnector;
    model.criterion.gammaWeld = c.gammaWeld;
    model.criterion.betaWeld = c.betaWeld;
    model.criterion.mode = c.mode;
    const double size = c.elementSize ? *c.elementSize : kDefaultElementSize;
    model.mesh.elementSize = size;
    model.mesh.secondaryElementSize = size;
    model.mesh.holeDivisions = 3;
    model.mesh.radialDivisions = 3;
}

BoltGroup shearGroup(const std::string &plate, const std::string &other, const ShearBoltParameters &b, const CommonParameters &c, double thickness,
                     std::vector<std::pair<double, double>> positions)
{
    BoltGroup g;
    g.id = "parafusos";
    g.plate = plate;
    g.otherPlate = other;
    g.positions = std::move(positions);
    g.diameter = b.diameter;
    g.effectiveArea = b.effectiveArea;
    g.fub = b.ultimate;
    g.gripLength = 2.0 * thickness;
    double c1 = 0.0, c2 = 0.0;
    boltDuctility(*b.yield, *b.ultimate, *b.ultimateElongation, *c.E, c1, c2);
    g.c1 = c1;
    g.c2 = c2;
    g.shearArea = b.shearArea;
    g.shearFactor = b.shearFactor;
    g.shearStiffness = b.shearStiffness;
    return g;
}

} // namespace

JointModel buildSplice(const SpliceParameters &p, std::vector<Issue> &issues)
{
    JointModel model;
    Checker check(issues, "splice");
    check.need(p.plateLength, "plateLength");
    check.need(p.plateWidth, "plateWidth");
    check.need(p.thickness, "thickness");
    check.need(p.overlap, "overlap");
    check.need(p.boltCount, "boltCount");
    check.need(p.boltEdge, "boltEdge");
    check.need(p.force, "force");
    check.needBolt(p.bolt);
    check.needCommon(p.common);
    if (!check.ok()) {
        return model;
    }
    const int count = static_cast<int>(*p.boltCount);
    if (count < 1 || std::abs(*p.boltCount - count) > 1e-9) {
        check.limit("boltCount", "numero de parafusos deve ser inteiro positivo");
        return model;
    }
    if (count > 1 && !p.boltPitch) {
        issues.push_back({Issue::Kind::Missing, "splice.boltPitch", "FALTA INFORMAR"});
        return model;
    }
    const double pitch = count > 1 ? *p.boltPitch : 0.0, d0 = *p.bolt.holeDiameter;
    const double lastV = *p.boltEdge + (count - 1) * pitch;
    if (!(*p.boltEdge > 0.5 * d0 && *p.plateWidth - lastV > 0.5 * d0 && *p.overlap > d0 && *p.overlap < *p.plateLength)) {
        check.limit("boltEdge", "furo encosta na borda ou a sobreposicao nao comporta o furo");
        return model;
    }
    const double t = *p.thickness, L = *p.plateLength, ov = *p.overlap;
    fillCommon(model, p.common);
    Plate a;
    a.id = "A";
    a.material = "aco";
    a.width = L;
    a.height = p.plateWidth;
    a.thickness = t;
    Plate b = a;
    b.id = "B";
    b.origin = {L - ov, 0.0, t};
    std::vector<std::pair<double, double>> onA;
    for (int i = 0; i < count; ++i) {
        const double v = *p.boltEdge + i * pitch;
        a.holes.push_back({L - 0.5 * ov, v, d0});
        b.holes.push_back({0.5 * ov, v, d0});
        onA.emplace_back(L - 0.5 * ov, v);
    }
    model.plates = {a, b};
    model.boltGroups = {shearGroup("A", "B", p.bolt, p.common, t, onA)};
    model.supports = {{"engaste", "A", Edge::U0, {true, true, true, true, true, true}},
                      {"contida-A", "A", Edge::All, {false, false, true, false, false, false}},
                      {"contida-B", "B", Edge::All, {false, false, true, false, false, false}}};
    Load load;
    load.id = "tracao";
    load.plate = "B";
    load.edge = Edge::U1;
    load.force = {*p.force, 0.0, 0.0};
    model.loadCases = {{"tracao", {load}}};
    model.assumptions = {"emenda por sobreposicao: chapas contidas fora do plano (sem excentricidade de flexao), cisalhamento simples",
                         "PROVISORIO: malha de " + std::to_string(static_cast<int>(p.common.elementSize ? *p.common.elementSize : kDefaultElementSize)) + " mm nos modelos novos"};
    stampGenerated(model, "splice");
    return model;
}

JointModel buildDoubleAngle(const DoubleAngleParameters &p, std::vector<Issue> &issues)
{
    JointModel model;
    Checker check(issues, "doubleAngle");
    check.need(p.legWidth, "legWidth");
    check.need(p.legLength, "legLength");
    check.need(p.thickness, "thickness");
    check.need(p.webThickness, "webThickness");
    check.need(p.boltCount, "boltCount");
    check.need(p.boltEdge, "boltEdge");
    check.need(p.boltGauge, "boltGauge");
    check.need(p.shear, "shear");
    check.needBolt(p.bolt);
    check.needCommon(p.common);
    if (!check.ok()) {
        return model;
    }
    const int count = static_cast<int>(*p.boltCount);
    if (count < 1 || std::abs(*p.boltCount - count) > 1e-9) {
        check.limit("boltCount", "numero de parafusos deve ser inteiro positivo");
        return model;
    }
    if (count > 1 && !p.boltPitch) {
        issues.push_back({Issue::Kind::Missing, "doubleAngle.boltPitch", "FALTA INFORMAR"});
        return model;
    }
    const double pitch = count > 1 ? *p.boltPitch : 0.0, d0 = *p.bolt.holeDiameter;
    const double lastV = *p.boltEdge + (count - 1) * pitch;
    const double edgeWeb = *p.legWidth - *p.boltGauge;   // distancia do parafuso a borda livre da perna e da alma (alma simetrica)
    if (!(*p.boltEdge > 0.5 * d0 && *p.legLength - lastV > 0.5 * d0 && *p.boltGauge > 0.5 * d0 && edgeWeb > 0.5 * d0)) {
        check.limit("boltGauge", "furo encosta na borda da perna ou da alma");
        return model;
    }
    fillCommon(model, p.common);
    Plate leg;
    leg.id = "perna";
    leg.material = "aco";
    leg.width = p.legWidth;
    leg.height = p.legLength;
    leg.thickness = p.thickness;
    Plate web;
    web.id = "alma";
    web.material = "aco";
    web.origin = {*p.boltGauge - edgeWeb, 0.0, *p.thickness};
    web.width = p.legWidth;
    web.height = p.legLength;
    web.thickness = p.webThickness;
    std::vector<std::pair<double, double>> onLeg;
    for (int i = 0; i < count; ++i) {
        const double v = *p.boltEdge + i * pitch;
        leg.holes.push_back({*p.boltGauge, v, d0});
        web.holes.push_back({edgeWeb, v, d0});
        onLeg.emplace_back(*p.boltGauge, v);
    }
    model.plates = {leg, web};
    model.boltGroups = {shearGroup("perna", "alma", p.bolt, p.common, 0.5 * (*p.thickness + *p.webThickness), onLeg)};
    model.supports = {{"lado-do-pilar", "perna", Edge::U0, {true, true, true, true, true, true}},
                      {"contida-perna", "perna", Edge::All, {false, false, true, false, false, false}},
                      {"contida-alma", "alma", Edge::All, {false, false, true, false, false, false}}};
    Load load;
    load.id = "cortante";
    load.plate = "alma";
    load.edge = Edge::V1;
    load.force = {0.0, 0.5 * *p.shear, 0.0};   // uma cantoneira: metade do cortante
    model.loadCases = {{"cortante", {load}}};
    model.assumptions = {"cantoneira dupla por simetria: uma cantoneira, metade do cortante; cisalhamento simples por parafuso na interface perna-alma",
                         "LIMITE DO METODO: a outra perna e considerada engastada no pilar; a flexao da cantoneira no canto nao e modelada",
                         "PROVISORIO: malha de " + std::to_string(static_cast<int>(p.common.elementSize ? *p.common.elementSize : kDefaultElementSize)) + " mm nos modelos novos"};
    stampGenerated(model, "doubleangle");
    return model;
}

JointModel buildEndPlate(const EndPlateParameters &p, std::vector<Issue> &issues)
{
    JointModel model;
    Checker check(issues, "endPlate");
    check.need(p.plateThickness, "plateThickness");
    check.need(p.plateWidth, "plateWidth");
    check.need(p.gauge, "gauge");
    check.need(p.beamWebThickness, "beamWebThickness");
    check.need(p.effectiveLength, "effectiveLength");
    check.need(p.weldThroat, "weldThroat");
    check.need(p.webHeight, "webHeight");
    if (!check.ok()) {
        return model;
    }
    TStubParameters row = p.row;
    row.flangeThickness = p.plateThickness;
    row.flangeWidth = p.plateWidth;
    row.boltSpacing = p.gauge;
    row.webThickness = p.beamWebThickness;
    row.length = p.effectiveLength;
    row.weldThroat = p.weldThroat;
    row.webHeight = p.webHeight;
    model = buildTStub(row, issues);
    if (issues.empty()) {
        model.assumptions.push_back("chapa de extremidade: uma linha de parafusos tracionados como T-stub equivalente (EN 1993-1-8, 6.2.6.5); comprimento efetivo informado");
    }
    stampGenerated(model, "endplate");
    return model;
}

namespace {
/// Lb do chumbador: informado, ou 8 d + meia porca + placa + arruela + graute (EN 1993-1-8, Tab. 6.11, k16; Adendo 15, P2).
Real anchorLength(const BasePlateParameters &p)
{
    if (p.anchorEffectiveLength || !p.anchorNutHeight || !p.anchorWasher || !p.groutThickness || !p.stub.boltDiameter || !p.stub.flangeThickness) {
        return p.anchorEffectiveLength;
    }
    return 8.0 * *p.stub.boltDiameter + 0.5 * *p.anchorNutHeight + *p.stub.flangeThickness + *p.anchorWasher + *p.groutThickness;
}

/// Apoio de Winkler (opcao, Adendo 15, P3; alinhado ao IDEA, decisao do dono, 12/12/2026, id P3), N/mm3:
/// kc = Ec / ((1,65 + nu) raiz(Aef / 1 m2)) (1 / (h / (0,5 d) + 0,3) + 1), por 1 m. Aef = area da placa, d = menor lado dela.
double winklerModulus(const BasePlateParameters &p, double width, double length, double depth)
{
    const double area = width * length / 1.0e6;
    const double side = std::min(width, length);
    return *p.concreteModulus / ((1.65 + p.concretePoisson.value_or(0.2)) * std::sqrt(area)) * (1.0 / (depth / (0.5 * side) + 0.3) + 1.0) / 1000.0;
}
}   // namespace

JointModel buildBasePlate(const BasePlateParameters &p, std::vector<Issue> &issues)
{
    const auto need = [&](const Real &value, const char *name, bool positive) {
        if (!value) {
            issues.push_back({Issue::Kind::Missing, std::string("baseplate.") + name, "FALTA INFORMAR"});
        } else if (!std::isfinite(*value) || (positive ? !(*value > 0.0) : *value == 0.0)) {
            issues.push_back({Issue::Kind::Invalid, std::string("baseplate.") + name, positive ? "DADO INVALIDO: deve ser positivo" : "DADO INVALIDO: nao pode ser zero"});
        }
    };
    const std::size_t before = issues.size();
    need(anchorLength(p), "anchorEffectiveLength", true);
    need(p.concreteModulus, "concreteModulus", true);
    if (p.concreteDepth) {
        need(p.concreteDepth, "concreteDepth", true);
    }
    need(p.axialForce, "axialForce", false);
    if (issues.size() != before) {
        return {};
    }
    TStubParameters row = p.stub;
    row.boltGripLength = anchorLength(p);
    row.tension = std::abs(*p.axialForce);
    std::vector<Issue> mine;   // o T-stub devolve modelo vazio quando a lista ja vem preenchida
    JointModel model = buildTStub(row, mine);
    issues.insert(issues.end(), mine.begin(), mine.end());
    if (issues.size() != before) {
        return model;
    }
    model.boltGroups[0].anchor = true;   // k = E As / Lb
    // apoio elastico do concreto, so compressao: rigidez por area Ec / h; o nucleo usa fator x E / t da chapa
    // h da geometria: k13 da EN 1993-1-8, Tab. 6.11, k13 = Ec raiz(beff leff) / (1,275 E), sobre a area beff leff; c = 1,25 tp (Nota 1)
    const double beff = std::min(*p.stub.webThickness + 2.5 * *p.stub.flangeThickness, *p.stub.flangeWidth);
    const double depth = p.concreteDepth ? *p.concreteDepth : 1.275 * std::sqrt(beff * *p.stub.length);
    if (!p.rigidSupport) {
        const double perArea = p.winklerSupport ? winklerModulus(p, *p.stub.flangeWidth, *p.stub.length, depth) : *p.concreteModulus / depth;
        model.contacts[0].penaltyFactor = perArea * *p.stub.flangeThickness / *p.stub.E;
    }
    if (*p.axialForce < 0.0) {
        model.loadCases[0].id = "compressao";
        model.loadCases[0].loads[0].id = "compressao";
        model.loadCases[0].loads[0].force = -model.loadCases[0].loads[0].force;
    }
    model.assumptions.push_back("base de pilar: uma alma sobre a placa (T-stub equivalente, EN 1993-1-8, 6.2.4 e 6.2.6); chumbador so trabalha em tracao");
    const std::string support = p.rigidSupport ? "plano rigido (opcao)"
                                : p.concreteDepth ? "elastico, rigidez Ec/h com h informado"
                                                  : "elastico, rigidez Ec/h com h = 1,275 raiz(beff leff) (EN 1993-1-8, Tab. 6.11, k13; c = 1,25 tp)";
    model.assumptions.push_back("base de pilar: apoio so-compressao " + support + "; SOMENTE O ACO e verificado: verificar o concreto a parte (esmagamento, arrancamento e ancoragem)");
    stampGenerated(model, "baseplate");
    return model;
}

JointModel buildGusset(const GussetParameters &p, std::vector<Issue> &issues)
{
    JointModel model;
    Checker check(issues, "gusset");
    check.need(p.baseWidth, "baseWidth");
    check.need(p.baseHeight, "baseHeight");
    check.need(p.baseThickness, "baseThickness");
    check.need(p.gussetWidth, "gussetWidth");
    check.need(p.gussetHeight, "gussetHeight");
    check.need(p.gussetThickness, "gussetThickness");
    check.need(p.weldThroat, "weldThroat");
    check.need(p.weldStrength, "weldStrength");
    check.need(p.force, "force");
    check.needCommon(p.common);
    if (!p.gussetOffset) {
        issues.push_back({Issue::Kind::Missing, "gusset.gussetOffset", "FALTA INFORMAR"});
    }
    if (!p.weldLine) {
        issues.push_back({Issue::Kind::Missing, "gusset.weldLine", "FALTA INFORMAR"});
    }
    if (!p.angleDegrees) {
        issues.push_back({Issue::Kind::Missing, "gusset.angleDegrees", "FALTA INFORMAR"});
    }
    if (!check.ok() || !issues.empty()) {
        return model;
    }
    if (!(*p.gussetOffset >= 0.0 && *p.gussetOffset + *p.gussetWidth <= *p.baseWidth + 1e-9 && *p.weldLine > 0.0 && *p.weldLine < *p.baseHeight)) {
        check.limit("gussetOffset", "o trecho de solda sai da chapa base");
        return model;
    }
    fillCommon(model, p.common);
    Plate base;
    base.id = "base";
    base.material = "aco";
    base.width = p.baseWidth;
    base.height = p.baseHeight;
    base.thickness = p.baseThickness;
    Plate gusset;
    gusset.id = "gusset";
    gusset.material = "aco";
    gusset.origin = {*p.gussetOffset, *p.weldLine, 0.5 * *p.baseThickness};
    gusset.axisV = fem::Vec3::UnitZ();
    gusset.width = p.gussetWidth;
    gusset.height = p.gussetHeight;
    gusset.thickness = p.gussetThickness;
    model.plates = {base, gusset};
    model.welds = {{"cordao", "base", "gusset", p.weldLine, p.weldThroat, p.weldStrength, WeldType::SingleFillet}};
    model.contacts = {{"apoio", "base", "", {}, {}}};
    model.supports = {{"lado", "base", Edge::U0, {true, true, true, true, true, true}}};
    const double a = *p.angleDegrees * 3.14159265358979323846 / 180.0;
    Load load;
    load.id = "diagonal";
    load.plate = "gusset";
    load.edge = Edge::V1;
    // cos(90 graus) deixa ~1e-12 N de componente ao longo da solda e o solver deixa de convergir: componentes de ruido viram zero exato
    const auto component = [&](double value) { return std::abs(value) < 1e-9 * *p.force ? 0.0 : value; };
    load.force = {component(*p.force * std::cos(a)), 0.0, component(*p.force * std::sin(a))};
    model.loadCases = {{"diagonal", {load}}};
    model.assumptions = {"gusset: forca no plano do gusset a " + std::to_string(static_cast<int>(*p.angleDegrees)) + " graus da linha da solda, aplicada na borda livre",
                         "PROVISORIO: malha de " + std::to_string(static_cast<int>(p.common.elementSize ? *p.common.elementSize : kDefaultElementSize)) + " mm nos modelos novos"};
    stampGenerated(model, "gusset");
    return model;
}

JointModel buildColumnBase(const ColumnBaseParameters &p, std::vector<Issue> &issues)
{
    const BasePlateParameters &b = p.base;
    const auto need = [&](const Real &value, const char *name) {
        if (!value) {
            issues.push_back({Issue::Kind::Missing, std::string("columnbase.") + name, "FALTA INFORMAR"});
        } else if (!(*value > 0.0) || !std::isfinite(*value)) {
            issues.push_back({Issue::Kind::Invalid, std::string("columnbase.") + name, "DADO INVALIDO: deve ser positivo"});
        }
    };
    const std::size_t before = issues.size();
    need(p.columnDepth, "columnDepth");
    need(p.columnFlangeWidth, "columnFlangeWidth");
    need(p.columnFlangeThickness, "columnFlangeThickness");
    need(p.columnWebThickness, "columnWebThickness");
    need(p.plateLength, "plateLength");
    need(p.plateWidth, "plateWidth");
    need(p.anchorEdge, "anchorEdge");
    need(p.anchorSpacing, "anchorSpacing");
    need(p.stubHeight, "stubHeight");
    need(b.stub.flangeThickness, "plateThickness");
    need(b.stub.weldThroat, "weldThroat");
    need(b.stub.holeDiameter, "holeDiameter");
    need(b.stub.E, "E");
    need(anchorLength(b), "anchorEffectiveLength");
    need(b.concreteModulus, "concreteModulus");
    if (b.concreteDepth) {
        need(b.concreteDepth, "concreteDepth");
    }
    const double force = b.axialForce.value_or(0.0), moment = p.moment.value_or(0.0);
    if (!std::isfinite(force) || !std::isfinite(moment) || (force == 0.0 && moment == 0.0)) {
        issues.push_back({Issue::Kind::Invalid, "columnbase.axialForce", "DADO INVALIDO: informe N ou M diferente de zero"});
    }
    if (issues.size() != before) {
        return {};
    }
    const double tp = *b.stub.flangeThickness, d = *p.columnDepth, bf = *p.columnFlangeWidth, tf = *p.columnFlangeThickness, tw = *p.columnWebThickness;
    const double lx = *p.plateLength, ly = *p.plateWidth, a1 = *p.anchorEdge, a2 = *p.anchorSpacing, hole = *b.stub.holeDiameter;
    const double mid = 0.5 * lx, arm = 0.5 * (d - tf);                             // eixo do pilar e distancia ate o plano medio da mesa
    const double weldV = 0.5 * tw + 0.8 * std::sqrt(2.0) * *b.stub.weldThroat;     // como no T-stub (definicao de m)
    if (!(d > 2.0 * tf && d <= lx && bf <= ly)) {
        issues.push_back({Issue::Kind::MethodLimit, "columnbase.plateLength", "LIMITE DO METODO: o perfil precisa caber sobre a placa"});
    } else if (!(mid - 0.5 * d - a1 > 0.5 * hole && a1 > 0.5 * hole && 0.5 * a2 - weldV > 0.5 * hole && 0.5 * ly - 0.5 * a2 > 0.5 * hole)) {
        issues.push_back({Issue::Kind::MethodLimit, "columnbase.anchorEdge", "LIMITE DO METODO: chumbador sobre o perfil, a solda ou a borda (base tipo 1: fora das mesas)"});
    }
    if (issues.size() != before) {
        return {};
    }

    // materiais, chumbador e criterio saem do mesmo gerador do T-stub; chapas, soldas, apoios e cargas sao os do pilar
    TStubParameters row = b.stub;
    row.webThickness = tw;
    row.flangeWidth = ly;
    row.length = lx;
    row.boltSpacing = a2;
    row.webHeight = p.stubHeight;
    row.boltGripLength = anchorLength(b);
    row.tension = 1.0;
    std::vector<Issue> mine;
    JointModel model = buildTStub(row, mine);
    issues.insert(issues.end(), mine.begin(), mine.end());
    if (issues.size() != before) {
        return {};
    }

    const double cy = 0.5 * ly;   // modelo completo, sem planos de simetria
    Plate base = model.plates[0];
    base.id = "placa";
    base.width = lx;
    base.height = ly;
    base.holes = {{a1, cy - 0.5 * a2, hole}, {a1, cy + 0.5 * a2, hole}, {lx - a1, cy - 0.5 * a2, hole}, {lx - a1, cy + 0.5 * a2, hole}};
    const auto column = [&](const std::string &id, double u, double v, const fem::Vec3 &axisU, double width, double thickness) {
        Plate plate = model.plates[1];
        plate.id = id;
        plate.origin = {u, v, 0.5 * tp};
        plate.axisU = axisU;
        plate.axisV = fem::Vec3::UnitZ();
        plate.width = width;
        plate.thickness = thickness;
        return plate;
    };
    const Plate flange1 = column("mesa-1", mid - arm, cy - 0.5 * bf, fem::Vec3::UnitY(), bf, tf);
    const Plate flange2 = column("mesa-2", mid + arm, cy - 0.5 * bf, fem::Vec3::UnitY(), bf, tf);
    const Plate web = column("alma", mid - arm, cy, fem::Vec3::UnitX(), 2.0 * arm, tw);
    model.plates = {base, flange1, flange2, web};
    model.members = {{"pilar", {"placa", "mesa-1", "mesa-2", "alma"}}};
    model.boltGroups[0].id = "chumbadores";
    model.boltGroups[0].anchor = true;
    model.boltGroups[0].plate = "placa";
    model.boltGroups[0].positions.clear();
    for (const auto &h : base.holes) {
        model.boltGroups[0].positions.push_back({h.u, h.v});
    }
    const Real webThroat = 2.0 * *b.stub.weldThroat;   // os dois filetes da alma numa so linha, no plano medio
    model.welds = {{"solda-mesa-1", "placa", "mesa-1", {}, b.stub.weldThroat, b.stub.weldStrength, WeldType::SingleFillet},
                   {"solda-mesa-2", "placa", "mesa-2", {}, b.stub.weldThroat, b.stub.weldStrength, WeldType::SingleFillet},
                   {"solda-alma", "placa", "alma", cy, webThroat, b.stub.weldStrength, WeldType::SingleFillet}};

    // h do apoio pela geometria: T-stub sob a mesa (beff = tf + 2c, leff = bf + 2c), c = 1,25 tp (EN 1993-1-8, Tab. 6.11)
    const double beff = std::min(tf + 2.5 * tp, lx), leff = std::min(bf + 2.5 * tp, ly);
    const double depth = b.concreteDepth ? *b.concreteDepth : 1.275 * std::sqrt(beff * leff);
    model.contacts = {{"apoio", "placa", "", {}, {}}};
    if (!b.rigidSupport) {
        const double perArea = b.winklerSupport ? winklerModulus(b, ly, lx, depth) : *b.concreteModulus / depth;
        model.contacts[0].penaltyFactor = perArea * tp / *b.stub.E;
    }

    model.supports = {
        {"sem-cortante-x", "placa", Edge::U0, {true, false, false, false, false, false}},
        {"sem-cortante-y", "placa", Edge::V0, {false, true, false, false, false, false}},
    };
    Load load;
    load.id = "extremidade-do-pilar";
    load.plate = "mesa-1";
    load.otherPlates = {"mesa-2", "alma"};
    load.edge = Edge::V1;
    load.force = {0.0, 0.0, force};
    load.moment = {0.0, moment, 0.0};                                            // +My traciona o lado u = 0
    load.point = base.origin + fem::Vec3(mid, cy, 0.5 * tp + *p.stubHeight);
    model.loadCases = {{"pilar", {load}}};
    const std::string support = b.rigidSupport ? "plano rigido (opcao)"
                                : b.concreteDepth ? "elastico, rigidez Ec/h com h informado"
                                                  : "elastico, rigidez Ec/h com h = 1,275 raiz(beff leff) (EN 1993-1-8, Tab. 6.11, k13; c = 1,25 tp)";
    model.assumptions.push_back("base de pilar I/H: mesas e alma soldadas na placa e unidas pela secao carregada (corpo rigido) no topo do trecho; alma com os dois filetes numa linha; chumbador so trabalha em tracao");
    model.assumptions.push_back("base de pilar: apoio so-compressao " + support + "; SOMENTE O ACO e verificado: verificar o concreto a parte (esmagamento, arrancamento e ancoragem)");
    stampGenerated(model, "baseplate");
    return model;
}

} // namespace cbfem::templates
