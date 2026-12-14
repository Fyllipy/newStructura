#include "generate.h"

#include "cbfem/host/joint_json.h"
#include "cbfem/templates/connection_templates.h"

#include <cmath>
#include <functional>

namespace cbfem::json_io {

namespace {

namespace tpl = cbfem::templates;

template <class P>
struct Field {
    const char *name, *label, *unit;
    std::function<Real &(P &)> value;
};

/// Campos do T-stub dentro de `P` (o proprio, ou o `row`/`stub` de outro modelo).
template <class P>
void addTStub(std::vector<Field<P>> &f, const std::function<tpl::TStubParameters &(P &)> &at, bool geometry, bool loads)
{
    const auto add = [&](const char *name, const char *label, const char *unit, Real tpl::TStubParameters::*member) {
        f.push_back({name, label, unit, [at, member](P &p) -> Real & { return at(p).*member; }});
    };
    if (geometry) {
        add("flangeThickness", "Espessura da mesa ou placa", "mm", &tpl::TStubParameters::flangeThickness);
        add("webThickness", "Espessura da alma", "mm", &tpl::TStubParameters::webThickness);
        add("flangeWidth", "Largura da mesa ou placa", "mm", &tpl::TStubParameters::flangeWidth);
        add("length", "Comprimento do elemento", "mm", &tpl::TStubParameters::length);
        add("boltSpacing", "Distância entre parafusos", "mm", &tpl::TStubParameters::boltSpacing);
        add("webHeight", "Altura modelada da alma", "mm", &tpl::TStubParameters::webHeight);
    }
    add("weldThroat", "Garganta da solda", "mm", &tpl::TStubParameters::weldThroat);
    add("holeDiameter", "Diâmetro do furo", "mm", &tpl::TStubParameters::holeDiameter);
    add("fy", "Aço da chapa: fy", "MPa", &tpl::TStubParameters::fy);
    add("fu", "Aço da chapa: fu", "MPa", &tpl::TStubParameters::fu);
    add("E", "Módulo de elasticidade", "MPa", &tpl::TStubParameters::E);
    add("nu", "Coeficiente de Poisson", "", &tpl::TStubParameters::nu);
    add("boltDiameter", "Parafuso: diâmetro", "mm", &tpl::TStubParameters::boltDiameter);
    add("boltEffectiveArea", "Parafuso: área efetiva à tração", "mm²", &tpl::TStubParameters::boltEffectiveArea);
    add("boltUltimate", "Parafuso: fub", "MPa", &tpl::TStubParameters::boltUltimate);
    add("boltC1", "Parafuso: coeficiente c1", "", &tpl::TStubParameters::boltC1);
    add("boltC2", "Parafuso: coeficiente c2", "", &tpl::TStubParameters::boltC2);
    add("weldStrength", "Metal da solda: resistência", "MPa", &tpl::TStubParameters::weldStrength);
    add("strainLimit", "Limite de deformação plástica", "", &tpl::TStubParameters::strainLimit);
    add("gammaPlate", "γ da chapa", "", &tpl::TStubParameters::gammaPlate);
    add("gammaConnector", "γ do parafuso", "", &tpl::TStubParameters::gammaConnector);
    add("gammaWeld", "γ da solda", "", &tpl::TStubParameters::gammaWeld);
    add("betaWeld", "β da solda", "", &tpl::TStubParameters::betaWeld);
    add("elementSize", "Tamanho de elemento (opcional)", "mm", &tpl::TStubParameters::elementSize);
    if (loads) {
        add("boltGripLength", "Parafuso: comprimento de aperto", "mm", &tpl::TStubParameters::boltGripLength);
        add("tension", "Tração total", "N", &tpl::TStubParameters::tension);
    }
}

template <class P>
void addCommon(std::vector<Field<P>> &f)
{
    const auto add = [&](const char *name, const char *label, const char *unit, Real tpl::CommonParameters::*member) {
        f.push_back({name, label, unit, [member](P &p) -> Real & { return p.common.*member; }});
    };
    add("fy", "Aço da chapa: fy", "MPa", &tpl::CommonParameters::fy);
    add("fu", "Aço da chapa: fu", "MPa", &tpl::CommonParameters::fu);
    add("E", "Módulo de elasticidade", "MPa", &tpl::CommonParameters::E);
    add("nu", "Coeficiente de Poisson", "", &tpl::CommonParameters::nu);
    add("strainLimit", "Limite de deformação plástica", "", &tpl::CommonParameters::strainLimit);
    add("gammaPlate", "γ da chapa", "", &tpl::CommonParameters::gammaPlate);
    add("gammaConnector", "γ do parafuso", "", &tpl::CommonParameters::gammaConnector);
    add("gammaWeld", "γ da solda", "", &tpl::CommonParameters::gammaWeld);
    add("betaWeld", "β da solda", "", &tpl::CommonParameters::betaWeld);
    add("elementSize", "Tamanho de elemento (opcional)", "mm", &tpl::CommonParameters::elementSize);
}

template <class P>
void addShearBolt(std::vector<Field<P>> &f)
{
    const auto add = [&](const char *name, const char *label, const char *unit, Real tpl::ShearBoltParameters::*member) {
        f.push_back({name, label, unit, [member](P &p) -> Real & { return p.bolt.*member; }});
    };
    add("boltDiameter", "Parafuso: diâmetro", "mm", &tpl::ShearBoltParameters::diameter);
    add("holeDiameter", "Diâmetro do furo", "mm", &tpl::ShearBoltParameters::holeDiameter);
    add("boltEffectiveArea", "Parafuso: área efetiva à tração", "mm²", &tpl::ShearBoltParameters::effectiveArea);
    add("boltShearArea", "Parafuso: área de cisalhamento", "mm²", &tpl::ShearBoltParameters::shearArea);
    add("boltShearFactor", "Parafuso: fator de cisalhamento (NBR 8800:2024: 0,45 ou 0,56)", "", &tpl::ShearBoltParameters::shearFactor);
    add("boltShearStiffness", "Parafuso: rigidez ao cisalhamento (opcional)", "N/mm", &tpl::ShearBoltParameters::shearStiffness);
    add("boltUltimate", "Parafuso: fub", "MPa", &tpl::ShearBoltParameters::ultimate);
    add("boltYield", "Parafuso: fyb", "MPa", &tpl::ShearBoltParameters::yield);
    add("boltUltimateElongation", "Parafuso: alongamento último", "", &tpl::ShearBoltParameters::ultimateElongation);
}

#define CBFEM_FIELD(P, name, label, unit, expression) {name, label, unit, [](P &p) -> Real & { return expression; }}

std::vector<Field<tpl::TStubParameters>> fieldsTStub()
{
    std::vector<Field<tpl::TStubParameters>> f;
    addTStub<tpl::TStubParameters>(f, [](tpl::TStubParameters &p) -> tpl::TStubParameters & { return p; }, true, true);
    return f;
}

std::vector<Field<tpl::EndPlateParameters>> fieldsEndPlate()
{
    using P = tpl::EndPlateParameters;
    std::vector<Field<P>> f {CBFEM_FIELD(P, "plateThickness", "Espessura da chapa de extremidade", "mm", p.plateThickness), CBFEM_FIELD(P, "plateWidth", "Largura da chapa", "mm", p.plateWidth),
                             CBFEM_FIELD(P, "gauge", "Distância entre parafusos", "mm", p.gauge), CBFEM_FIELD(P, "beamWebThickness", "Espessura da alma da viga", "mm", p.beamWebThickness),
                             CBFEM_FIELD(P, "effectiveLength", "Comprimento efetivo da linha", "mm", p.effectiveLength), CBFEM_FIELD(P, "weldThroat", "Garganta da solda", "mm", p.weldThroat),
                             CBFEM_FIELD(P, "webHeight", "Altura modelada da alma", "mm", p.webHeight)};
    std::vector<Field<P>> row;
    addTStub<P>(row, [](P &p) -> tpl::TStubParameters & { return p.row; }, false, true);
    for (auto &field : row) {
        if (std::string(field.name) != "weldThroat") {   // a da chapa prevalece
            f.push_back(std::move(field));
        }
    }
    return f;
}

std::vector<Field<tpl::SpliceParameters>> fieldsSplice()
{
    using P = tpl::SpliceParameters;
    std::vector<Field<P>> f {CBFEM_FIELD(P, "plateLength", "Comprimento de cada chapa", "mm", p.plateLength), CBFEM_FIELD(P, "plateWidth", "Largura", "mm", p.plateWidth),
                             CBFEM_FIELD(P, "thickness", "Espessura", "mm", p.thickness), CBFEM_FIELD(P, "overlap", "Sobreposição", "mm", p.overlap),
                             CBFEM_FIELD(P, "boltCount", "Número de parafusos", "", p.boltCount), CBFEM_FIELD(P, "boltEdge", "Distância à borda", "mm", p.boltEdge),
                             CBFEM_FIELD(P, "boltPitch", "Passo", "mm", p.boltPitch), CBFEM_FIELD(P, "force", "Tração total", "N", p.force)};
    addShearBolt<P>(f);
    addCommon<P>(f);
    return f;
}

std::vector<Field<tpl::DoubleAngleParameters>> fieldsDoubleAngle()
{
    using P = tpl::DoubleAngleParameters;
    std::vector<Field<P>> f {CBFEM_FIELD(P, "legWidth", "Largura da aba", "mm", p.legWidth), CBFEM_FIELD(P, "legLength", "Comprimento da cantoneira", "mm", p.legLength),
                             CBFEM_FIELD(P, "thickness", "Espessura da cantoneira", "mm", p.thickness), CBFEM_FIELD(P, "webThickness", "Espessura da alma da viga", "mm", p.webThickness),
                             CBFEM_FIELD(P, "boltCount", "Número de parafusos", "", p.boltCount), CBFEM_FIELD(P, "boltEdge", "Distância à borda", "mm", p.boltEdge),
                             CBFEM_FIELD(P, "boltPitch", "Passo", "mm", p.boltPitch), CBFEM_FIELD(P, "boltGauge", "Bitola", "mm", p.boltGauge),
                             CBFEM_FIELD(P, "shear", "Cortante total da viga", "N", p.shear)};
    addShearBolt<P>(f);
    addCommon<P>(f);
    return f;
}

std::vector<Field<tpl::GussetParameters>> fieldsGusset()
{
    using P = tpl::GussetParameters;
    std::vector<Field<P>> f {CBFEM_FIELD(P, "baseWidth", "Chapa base: largura", "mm", p.baseWidth), CBFEM_FIELD(P, "baseHeight", "Chapa base: altura", "mm", p.baseHeight),
                             CBFEM_FIELD(P, "baseThickness", "Chapa base: espessura", "mm", p.baseThickness), CBFEM_FIELD(P, "gussetOffset", "Gusset: posição", "mm", p.gussetOffset),
                             CBFEM_FIELD(P, "gussetWidth", "Gusset: largura (trecho de solda)", "mm", p.gussetWidth), CBFEM_FIELD(P, "gussetHeight", "Gusset: altura", "mm", p.gussetHeight),
                             CBFEM_FIELD(P, "gussetThickness", "Gusset: espessura", "mm", p.gussetThickness), CBFEM_FIELD(P, "weldLine", "Posição da linha de solda", "mm", p.weldLine),
                             CBFEM_FIELD(P, "weldThroat", "Garganta da solda", "mm", p.weldThroat), CBFEM_FIELD(P, "weldStrength", "Metal da solda: resistência", "MPa", p.weldStrength),
                             CBFEM_FIELD(P, "angleDegrees", "Ângulo da carga com a solda", "°", p.angleDegrees), CBFEM_FIELD(P, "force", "Força no gusset", "N", p.force)};
    addCommon<P>(f);
    return f;
}

std::vector<Field<tpl::BasePlateParameters>> fieldsBasePlate()
{
    using P = tpl::BasePlateParameters;
    std::vector<Field<P>> f;
    addTStub<P>(f, [](P &p) -> tpl::TStubParameters & { return p.stub; }, true, false);
    f.push_back(CBFEM_FIELD(P, "anchorEffectiveLength", "Chumbador: comprimento efetivo Lb", "mm", p.anchorEffectiveLength));
    f.push_back(CBFEM_FIELD(P, "concreteModulus", "Concreto: módulo Ec", "MPa", p.concreteModulus));
    f.push_back(CBFEM_FIELD(P, "concreteDepth", "Profundidade do apoio (opcional)", "mm", p.concreteDepth));
    f.push_back(CBFEM_FIELD(P, "axialForce", "Força normal (+ tração)", "N", p.axialForce));
    return f;
}

std::vector<Field<tpl::ColumnBaseParameters>> fieldsColumnBase()
{
    using P = tpl::ColumnBaseParameters;
    std::vector<Field<P>> f {CBFEM_FIELD(P, "plateThickness", "Placa: espessura", "mm", p.base.stub.flangeThickness), CBFEM_FIELD(P, "plateLength", "Placa: comprimento", "mm", p.plateLength),
                             CBFEM_FIELD(P, "plateWidth", "Placa: largura", "mm", p.plateWidth), CBFEM_FIELD(P, "columnDepth", "Pilar: altura do perfil", "mm", p.columnDepth),
                             CBFEM_FIELD(P, "columnFlangeWidth", "Pilar: largura da mesa", "mm", p.columnFlangeWidth), CBFEM_FIELD(P, "columnFlangeThickness", "Pilar: espessura da mesa", "mm", p.columnFlangeThickness),
                             CBFEM_FIELD(P, "columnWebThickness", "Pilar: espessura da alma", "mm", p.columnWebThickness), CBFEM_FIELD(P, "stubHeight", "Trecho de pilar modelado", "mm", p.stubHeight),
                             CBFEM_FIELD(P, "anchorEdge", "Chumbador: distância à borda", "mm", p.anchorEdge), CBFEM_FIELD(P, "anchorSpacing", "Chumbador: espaçamento", "mm", p.anchorSpacing),
                             CBFEM_FIELD(P, "anchorEffectiveLength", "Chumbador: comprimento efetivo Lb", "mm", p.base.anchorEffectiveLength),
                             CBFEM_FIELD(P, "concreteModulus", "Concreto: módulo Ec", "MPa", p.base.concreteModulus), CBFEM_FIELD(P, "concreteDepth", "Profundidade do apoio (opcional)", "mm", p.base.concreteDepth),
                             CBFEM_FIELD(P, "axialForce", "Força normal (+ tração)", "N", p.base.axialForce), CBFEM_FIELD(P, "moment", "Momento no plano da alma", "N mm", p.moment)};
    addTStub<P>(f, [](P &p) -> tpl::TStubParameters & { return p.base.stub; }, false, false);
    return f;
}

#undef CBFEM_FIELD

template <class Fields>
struct ParametersOf;
template <class P>
struct ParametersOf<std::vector<Field<P>>> {
    using type = P;
};

/// Modo do criterio: cada modelo o guarda num lugar.
void setMode(tpl::TStubParameters &p, DesignMode m) { p.mode = m; }
void setMode(tpl::EndPlateParameters &p, DesignMode m) { p.row.mode = m; }
void setMode(tpl::SpliceParameters &p, DesignMode m) { p.common.mode = m; }
void setMode(tpl::DoubleAngleParameters &p, DesignMode m) { p.common.mode = m; }
void setMode(tpl::GussetParameters &p, DesignMode m) { p.common.mode = m; }
void setMode(tpl::BasePlateParameters &p, DesignMode m) { p.stub.mode = m; }
void setMode(tpl::ColumnBaseParameters &p, DesignMode m) { p.base.stub.mode = m; }

/// Chama `visit(id, rotulo, campos, gerador)` para cada modelo.
template <class Visit>
void forEachTemplate(const Visit &visit)
{
    visit("tstub", "T-stub (tração)", fieldsTStub(), &tpl::buildTStub);
    visit("endplate", "Chapa de extremidade (linha tracionada)", fieldsEndPlate(), &tpl::buildEndPlate);
    visit("splice", "Emenda por sobreposição (cisalhamento)", fieldsSplice(), &tpl::buildSplice);
    visit("doubleangle", "Cantoneira dupla", fieldsDoubleAngle(), &tpl::buildDoubleAngle);
    visit("gusset", "Gusset soldado", fieldsGusset(), &tpl::buildGusset);
    visit("baseplate", "Base de pilar: uma alma, dois chumbadores", fieldsBasePlate(), &tpl::buildBasePlate);
    visit("columnbase", "Base de pilar I/H, quatro chumbadores", fieldsColumnBase(), &tpl::buildColumnBase);
}

} // namespace

nlohmann::json describeTemplates()
{
    nlohmann::json list = nlohmann::json::array();
    forEachTemplate([&](const char *id, const char *label, const auto &fields, auto) {
        nlohmann::json f = nlohmann::json::array();
        for (const auto &field : fields) {
            f.push_back({{"name", field.name}, {"label", field.label}, {"unit", field.unit}});
        }
        list.push_back({{"id", id}, {"label", label}, {"fields", f}});
    });
    return {{"templates", list}};
}

bool generateInput(const nlohmann::json &request, nlohmann::json &input, std::vector<std::string> &problems)
{
    input = nullptr;
    if (!request.is_object() || !request.contains("template") || !request["template"].is_string() || !request.contains("parameters") || !request["parameters"].is_object()) {
        problems.push_back("pedido invalido: esperado {template, mode, parameters}");
        return false;
    }
    const std::string wanted = request["template"].get<std::string>();
    const std::string mode = request.contains("mode") && request["mode"].is_string() ? request["mode"].get<std::string>() : std::string();
    bool found = false;
    forEachTemplate([&](const char *id, const char *, const auto &fields, auto build) {
        if (wanted != id) {
            return;
        }
        found = true;
        typename ParametersOf<std::decay_t<decltype(fields)>>::type p {};
        for (const auto &[name, value] : request["parameters"].items()) {
            bool known = false;
            for (const auto &field : fields) {
                if (name == field.name) {
                    known = true;
                    if (value.is_number() && std::isfinite(value.template get<double>())) {
                        field.value(p) = value.template get<double>();
                    } else if (!value.is_null()) {
                        problems.push_back(name + ": esperado um numero");
                    }
                    break;
                }
            }
            if (!known) {
                problems.push_back(name + ": parametro desconhecido neste modelo");
            }
        }
        if (mode == "product") {
            setMode(p, DesignMode::Product);
        } else if (mode == "comparison") {
            setMode(p, DesignMode::Comparison);
        } else if (!mode.empty()) {
            problems.push_back("mode: use product ou comparison");
        }
        if (!problems.empty()) {
            return;
        }
        std::vector<Issue> issues;
        JointModel model = build(p, issues);
        if (issues.empty()) {
            issues = validateJointModel(model);
        }
        if (!issues.empty()) {
            for (const Issue &issue : issues) {
                problems.push_back(issue.path + ": " + issue.message);
            }
            return;
        }
        Input out;
        out.model = std::move(model);
        input = toJson(out);
    });
    if (!found) {
        problems.push_back("modelo desconhecido: " + wanted);
    }
    return !input.is_null();
}

} // namespace cbfem::json_io
