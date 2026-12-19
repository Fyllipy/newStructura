#include "generate.h"

#include "cbfem/host/joint_json.h"
#include "cbfem/templates/connection_templates.h"
#include "cbfem/templates/node_builder.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>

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

/// Monta um no inteiro 3D automaticamente a partir do bloco `source` exportado pelo Structura (cardapio de ligacoes + barras + esforcos).
bool generateWholeNode(const nlohmann::json &request, const std::string &mode, bool stopAtUnitLoad, nlohmann::json &input, std::vector<std::string> &problems)
{
    if (!request.contains("source") || !request["source"].is_object()) {
        problems.push_back("source: faltam os dados do no do Structura");
        return false;
    }
    const auto &source = request["source"];
    const auto &membersJson = source.contains("members") && source["members"].is_array() ? source["members"] : nlohmann::json::array();
    if (membersJson.empty()) {
        problems.push_back("source.members: nenhuma barra no no");
        return false;
    }
    const auto &optionsJson = request.contains("options") && request["options"].is_array() ? request["options"]
                            : (source.contains("options") && source["options"].is_array() ? source["options"] : nlohmann::json::array());
    const std::string combName = request.contains("combination") && request["combination"].is_string() ? request["combination"].get<std::string>() : std::string();
    const bool product = (mode != "comparison");

    Criterion crit;
    crit.mode = product ? DesignMode::Product : DesignMode::Comparison;
    crit.strainMeasure = StrainMeasureKind::NonlocalMean;
    crit.strainLimit = 0.05;
    crit.gammaPlate = product ? 1.10 : 1.0;
    crit.gammaConnector = product ? 1.35 : 1.25;
    crit.gammaWeld = product ? 1.35 : 1.25;
    if (!product) {
        crit.betaWeld = 0.9;
    }

    std::vector<std::string> nodeAssumptions;
    const auto fmtNum = [](double v) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.6g", v);
        return std::string(buf);
    };
    const auto recordDefault = [&](const std::string &what, const std::string &val) {
        nodeAssumptions.push_back(what + " = " + val + " (valor por omissao, nao informado pelo Structura)");
    };

    double elemSize = 25.0;
    if (request.contains("parameters") && request["parameters"].is_object() && request["parameters"].contains("elementSize") && request["parameters"]["elementSize"].is_number()) {
        elemSize = std::max(5.0, request["parameters"]["elementSize"].get<double>());
    } else {
        recordDefault("malha.elementSize", fmtNum(elemSize) + " mm");
    }
    MeshSettings mesh {elemSize, elemSize, 2, 2};
    tpl::NodeBuilder nb(crit, mesh);

    const auto numOr = [](const nlohmann::json &obj, const char *key, double fallback) {
        return obj.is_object() && obj.contains(key) && obj[key].is_number() && obj[key].get<double>() > 0.0 ? obj[key].get<double>() : fallback;
    };
    const auto numOrTracked = [&](const nlohmann::json &obj, std::initializer_list<const char *> keys, double fallback,
                                  const std::string &label, const char *unit) {
        if (obj.is_object()) {
            for (const char *key : keys) {
                if (obj.contains(key) && obj[key].is_number() && obj[key].get<double>() > 0.0) {
                    return obj[key].get<double>();
                }
            }
        }
        recordDefault(label, fmtNum(fallback) + (unit && unit[0] ? std::string(" ") + unit : std::string()));
        return fallback;
    };
    const auto vec3Or = [](const nlohmann::json &obj, const char *key, const fem::Vec3 &fallback) {
        if (obj.is_object() && obj.contains(key) && obj[key].is_array() && obj[key].size() == 3) {
            const fem::Vec3 v(obj[key][0].get<double>(), obj[key][1].get<double>(), obj[key][2].get<double>());
            if (v.norm() > 1e-9) {
                return v.normalized();
            }
        }
        return fallback;
    };
    const auto profileKindOf = [](const std::string &family) {
        if (family.find("Tubo") != std::string::npos || family.find("RHS") != std::string::npos || family.find("SHS") != std::string::npos || family.find("Box") != std::string::npos) {
            return tpl::ProfileKind::Box;
        }
        if (family.find("U") == 0 || family.find("Canal") != std::string::npos || family.find("Channel") != std::string::npos) {
            return tpl::ProfileKind::Channel;
        }
        if (family.find("Chapa") != std::string::npos || family.find("Flat") != std::string::npos) {
            return tpl::ProfileKind::Flat;
        }
        return tpl::ProfileKind::I;
    };

    // Identifica barra de apoio: usa "bearing": true do source se existir; senao prefere barra sem ligacao, vertical e de maior altura
    std::set<int> connectedMembers;
    std::map<int, std::vector<nlohmann::json>> optionsByMember;
    for (const auto &o : optionsJson) {
        if (o.is_object() && o.contains("memberId") && o["memberId"].is_number_integer()) {
            const int mid = o["memberId"].get<int>();
            connectedMembers.insert(mid);
            optionsByMember[mid].push_back(o);
        }
    }
    int bearingId = -1;
    std::string bearingReason;
    for (const auto &mj : membersJson) {
        if (mj.is_object() && mj.contains("bearing") && mj["bearing"].is_boolean() && mj["bearing"].get<bool>()) {
            bearingId = mj.value("memberId", 0);
            bearingReason = "definida explicitamente por bearing=true no source";
            break;
        }
    }
    if (bearingId < 0) {
        double bestScore = -1e300;
        bool bestConnected = true;
        bool bestVertical = false;
        double bestDepth = 0.0;
        for (const auto &mj : membersJson) {
            const int mid = mj.value("memberId", 0);
            const fem::Vec3 dir = vec3Or(mj, "direction", fem::Vec3::UnitZ());
            const double vertical = std::abs(dir.z());
            const double d = mj.contains("geometry") ? numOr(mj["geometry"], "d", numOr(mj["geometry"], "h", 200.0)) : 200.0;
            const bool isConnected = connectedMembers.count(mid) > 0;
            const double score = (isConnected ? 0.0 : 10000.0) + (vertical > 0.7 ? 5000.0 : 0.0) + d;
            if (score > bestScore) {
                bestScore = score;
                bearingId = mid;
                bestConnected = isConnected;
                bestVertical = (vertical > 0.7);
                bestDepth = d;
            }
        }
        bearingReason = std::string("heuristica (") + (bestConnected ? "com ligacao" : "sem ligacao de chegada")
                        + (bestVertical ? ", vertical" : ", nao vertical") + ", altura d = " + fmtNum(bestDepth) + " mm)";
    }
    nodeAssumptions.push_back("barra de apoio: m" + std::to_string(bearingId) + " (" + bearingReason + ")");

    // Busca esforcos da combinacao escolhida (ou primeira disponivel).
    // Convencao de sinais do Structura no equilibrio nodal (pilar fim J, viga fim I):
    // fim "I" recebe fator -1 e fim "J" recebe fator +1 para todas as 6 componentes (N, Vy, Vz, T, My, Mz),
    // mantendo equilibrio consistente de forcas e momentos no centro do no.
    std::map<int, std::array<double, 6>> memberForces;
    if (source.contains("loadCases") && source["loadCases"].is_array()) {
        for (const auto &lc : source["loadCases"]) {
            const std::string name = lc.value("combination", std::string());
            if (!combName.empty() && name != combName) {
                continue;
            }
            if (lc.contains("members") && lc["members"].is_array()) {
                for (const auto &em : lc["members"]) {
                    const int mid = em.value("memberId", 0);
                    const double sign = em.value("end", std::string("J")) == "I" ? -1.0 : 1.0;
                    memberForces[mid] = {sign * em.value("N", 0.0), sign * em.value("Vy", 0.0), sign * em.value("Vz", 0.0),
                                         sign * em.value("T", 0.0), sign * em.value("My", 0.0), sign * em.value("Mz", 0.0)};
                }
            }
            break;
        }
    }
    nodeAssumptions.push_back(
        "convencao de esforcos do no: triedro local destro (x = direction, y = depthAxis, z = x x y); "
        "N e T em x, Vy e My em y, Vz e Mz em z; sinal -1 no fim I e +1 no fim J para forcas e momentos; "
        "momento aplicado na ponta do toco transferido por M_ponta = M_no - r x F");

    // Verifica se o membro de apoio e continuo no no (ha outra barra colinear oposta) e qual a extensao maxima das barras que chegam no sentido -bearingDir
    fem::Vec3 bearingDir = fem::Vec3::UnitZ();
    fem::Vec3 bearingOffset = fem::Vec3::Zero();
    bool bearingContinuous = false;
    double maxTopExtent = 0.0;
    for (const auto &mj : membersJson) {
        if (mj.value("memberId", 0) == bearingId) {
            bearingDir = vec3Or(mj, "direction", fem::Vec3::UnitZ());
            if (mj.contains("offsetMm") && mj["offsetMm"].is_array() && mj["offsetMm"].size() == 3) {
                bearingOffset = fem::Vec3(mj["offsetMm"][0].get<double>(), mj["offsetMm"][1].get<double>(), mj["offsetMm"][2].get<double>());
            }
            if (mj.contains("continuous") && mj["continuous"].is_boolean() && mj["continuous"].get<bool>()) {
                bearingContinuous = true;
            }
        }
    }
    for (const auto &mj : membersJson) {
        if (mj.value("memberId", 0) == bearingId) {
            continue;
        }
        const fem::Vec3 d = vec3Or(mj, "direction", fem::Vec3::UnitX());
        if (!bearingContinuous && d.dot(bearingDir) < -0.985) {
            bearingContinuous = true;
        }
        fem::Vec3 mOffset = fem::Vec3::Zero();
        if (mj.contains("offsetMm") && mj["offsetMm"].is_array() && mj["offsetMm"].size() == 3) {
            mOffset = fem::Vec3(mj["offsetMm"][0].get<double>(), mj["offsetMm"][1].get<double>(), mj["offsetMm"][2].get<double>());
        }
        fem::Vec3 mY = vec3Or(mj, "depthAxis", std::abs(d.z()) < 0.9 ? fem::Vec3::UnitZ() : fem::Vec3::UnitX());
        mY = mY - mY.dot(d) * d;
        if (mY.norm() > 1e-6) {
            mY.normalize();
        }
        const double mDepth = mj.contains("geometry") ? numOr(mj["geometry"], "d", numOr(mj["geometry"], "h", 200.0)) : 200.0;
        const double topProj = (mOffset - bearingOffset).dot(-bearingDir) + 0.5 * mDepth * std::abs(mY.dot(bearingDir));
        maxTopExtent = std::max(maxTopExtent, topProj);
    }

    // Verifica se o no e uma placa de base (baseType == 4): o pilar e carregado em U1 e apoiado na placa de base em U0
    bool hasBasePlateOp = false;
    int basePlateMemberId = -1;
    for (const auto &o : optionsJson) {
        if (o.is_object() && o.value("baseType", o.value("type", -1)) == 4) {
            hasBasePlateOp = true;
            basePlateMemberId = o.value("memberId", bearingId);
            break;
        }
    }

    std::set<std::string> addedMaterials;
    std::map<int, std::string> memberIdToName;
    std::map<int, fem::Vec3> memberDirById;
    double bearingHalfDepth = 100.0;
    for (const auto &mj : membersJson) {
        const int mid = mj.value("memberId", 0);
        const std::string mname = "m" + std::to_string(mid);
        memberIdToName[mid] = mname;
        const std::string matId = "mat_" + mname;
        if (addedMaterials.insert(matId).second) {
            const double fy = numOrTracked(mj, {"fy"}, 250.0, mname + ".fy", "MPa");
            const double fu = std::max(fy, numOrTracked(mj, {"fu"}, 400.0, mname + ".fu", "MPa"));
            const double E = numOrTracked(mj, {"E"}, 200000.0, mname + ".E", "MPa");
            const double nu = numOrTracked(mj, {"nu"}, 0.3, mname + ".nu", "");
            nb.addMaterial({matId, fy, fu, E, nu, {}});
        }
        const auto &g = mj.contains("geometry") && mj["geometry"].is_object() ? mj["geometry"] : nlohmann::json::object();
        tpl::SectionSpec sec;
        sec.kind = profileKindOf(mj.value("family", std::string()));
        sec.depth = numOrTracked(g, {"d", "h"}, 200.0, mname + ".d", "mm");
        sec.flangeWidth = numOrTracked(g, {"bf", "b"}, 100.0, mname + ".bf", "mm");
        sec.flangeThickness = numOrTracked(g, {"tf", "t"}, 10.0, mname + ".tf", "mm");
        sec.webThickness = numOrTracked(g, {"tw", "t"}, 8.0, mname + ".tw", "mm");
        if (mid == bearingId) {
            bearingHalfDepth = 0.5 * sec.depth;
        }

        tpl::MemberSpec spec;
        spec.id = mname;
        spec.material = matId;
        spec.section = sec;
        // Eixos locais do Structura (triedro destro):
        // localX = ex (eixo da barra: N, T)
        // localY = ez (depthAxis, direcao da altura da secao: Vy, My)
        // localZ = localX x localY (direcao da largura da mesa, flexao forte: Vz, Mz)
        const fem::Vec3 ex = vec3Or(mj, "direction", mid == bearingId ? fem::Vec3::UnitZ() : fem::Vec3::UnitX());
        fem::Vec3 localY = vec3Or(mj, "depthAxis", std::abs(ex.z()) < 0.9 ? fem::Vec3::UnitZ() : fem::Vec3::UnitX());
        localY = localY - localY.dot(ex) * ex;
        if (localY.norm() < 1e-6) {
            localY = std::abs(ex.x()) < 0.9 ? fem::Vec3::UnitX() : fem::Vec3::UnitY();
            localY = (localY - localY.dot(ex) * ex).normalized();
        } else {
            localY.normalize();
        }
        const fem::Vec3 localZ = ex.cross(localY).normalized();
        fem::Vec3 memberOffset = fem::Vec3::Zero();
        if (mj.contains("offsetMm") && mj["offsetMm"].is_array() && mj["offsetMm"].size() == 3) {
            memberOffset = fem::Vec3(mj["offsetMm"][0].get<double>(), mj["offsetMm"][1].get<double>(), mj["offsetMm"][2].get<double>());
        }
        spec.axisX = ex;
        spec.axisZ = localY;
        memberDirById[mid] = ex;
        const bool isBaseCol = hasBasePlateOp && (mid == basePlateMemberId || (membersJson.size() == 1 && mid == bearingId));
        spec.bearing = (mid == bearingId) && !isBaseCol;
        spec.elementSize = elemSize;
        if (spec.bearing) {
            if (bearingContinuous) {
                spec.length = std::max(400.0, 2.0 * sec.depth);
                spec.origin = memberOffset - 0.5 * spec.length * ex;
                spec.fixBothEnds = true;
                nodeAssumptions.push_back("barra de apoio " + mname + ": continua no no (engastada nas duas extremidades U0 e U1)");
            } else {
                // Pilar/apoio terminado no no (ex.: no de canto/cobertura): termina rente ao topo real das vigas que chegam,
                // com topo livre (U0) e engastado apenas na base (U1).
                const double topStub = std::max(0.0, maxTopExtent);
                const double bottomLen = std::max(350.0, 2.0 * sec.depth);
                spec.origin = memberOffset - topStub * ex;
                spec.length = topStub + bottomLen;
                spec.fixBothEnds = false;
                spec.fixFarEndOnly = true;
                nodeAssumptions.push_back("barra de apoio " + mname + ": terminada no no (topo livre em U0 rente a viga, engastada apenas na base U1)");
            }
        } else if (isBaseCol) {
            spec.origin = memberOffset;
            spec.length = std::max(300.0, 1.5 * sec.depth);
            if (memberForces.count(mid)) {
                const auto &f = memberForces[mid];
                const fem::Vec3 forceNode = f[0] * ex + f[1] * localY + f[2] * localZ;
                const fem::Vec3 momentNode = f[3] * ex + f[4] * localY + f[5] * localZ;
                const fem::Vec3 tip = spec.origin + spec.length * ex;
                spec.endForce = forceNode;
                spec.endMoment = momentNode - tip.cross(forceNode);
            }
            if (spec.endForce.isZero() && spec.endMoment.isZero()) {
                spec.endForce = -100000.0 * ex;
                recordDefault(mname + ".cargaReferencia", "-100 kN axial (combinacao zerada)");
            }
        } else {
            double trim = bearingHalfDepth + 15.0;
            bool hasTrim = false;
            if (optionsByMember.count(mid)) {
                double maxTrim = 0.0;
                for (const auto &opt : optionsByMember[mid]) {
                    if (opt.contains("trimMm") && opt["trimMm"].is_number() && opt["trimMm"].get<double>() > 0.0) {
                        maxTrim = std::max(maxTrim, opt["trimMm"].get<double>());
                        hasTrim = true;
                    }
                }
                if (hasTrim) {
                    trim = maxTrim;
                }
            }
            if (!hasTrim) {
                recordDefault(mname + ".trimMm", fmtNum(trim) + " mm");
            }
            spec.origin = memberOffset + trim * ex;
            spec.length = std::max(180.0, std::min(350.0, 1.2 * sec.depth));
            if (memberForces.count(mid)) {
                const auto &f = memberForces[mid];
                const fem::Vec3 forceNode = f[0] * ex + f[1] * localY + f[2] * localZ;
                const fem::Vec3 momentNode = f[3] * ex + f[4] * localY + f[5] * localZ;
                // A carga e aplicada na ponta livre do toco (tip = origin + length * ex); transfere o braco r = tip - 0
                // para que o momento resultante no centro do no (M_ponta + r x F) seja exatamente momentNode.
                const fem::Vec3 tip = spec.origin + spec.length * ex;
                spec.endForce = forceNode;
                spec.endMoment = momentNode - tip.cross(forceNode);
            }
            if (spec.endForce.isZero() && spec.endMoment.isZero()) {
                spec.endForce = -10000.0 * localY;   // carga unitaria de referencia se a combinacao estiver zerada
                recordDefault(mname + ".cargaReferencia", "-10 kN em depthAxis (combinacao zerada)");
            }
        }
        nb.addMember(spec);
    }

    const std::string supName = memberIdToName.count(bearingId) ? memberIdToName[bearingId] : memberIdToName.begin()->second;
    std::string plateMatId;
    if (request.contains("parameters") && request["parameters"].is_object() && request["parameters"].contains("plateFy")
        && request["parameters"]["plateFy"].is_number() && request["parameters"]["plateFy"].get<double>() > 0.0) {
        const double pFy = request["parameters"]["plateFy"].get<double>();
        const double pFu = std::max(pFy, numOr(request["parameters"], "plateFu", pFy * 1.4));
        plateMatId = "mat_plate";
        nb.addMaterial({plateMatId, pFy, pFu, 200000.0, 0.3, {}});
    }
    int opIdx = 0;
    for (const auto &o : optionsJson) {
        if (!o.is_object() || !o.contains("memberId")) {
            continue;
        }
        const int mid = o.value("memberId", 0);
        const int baseType = o.value("baseType", o.value("type", 0));
        if (!memberIdToName.count(mid)) {
            continue;
        }
        // Placa de base (4) e enrijecedor (100) podem atuar sobre a propria barra de apoio
        if (mid == bearingId && baseType != 4 && baseType != 100) {
            continue;
        }
        const std::string beamName = memberIdToName[mid];
        const auto &v = o.contains("values") && o["values"].is_object() ? o["values"] : nlohmann::json::object();
        const std::string opId = "op" + std::to_string(++opIdx);

        tpl::BoltSpec bspec;
        bspec.diameter = numOrTracked(v, {"db", "anchorD"}, 16.0, opId + ".db", "mm");
        bspec.holeDiameter = bspec.diameter;   // furo justo para estabilidade sob controle de forca
        recordDefault(opId + ".holeDiameter", fmtNum(bspec.holeDiameter) + " mm (furo igual ao diametro do parafuso, sem folga)");
        bspec.effectiveArea = 0.75 * 0.25 * 3.14159265358979323846 * bspec.diameter * bspec.diameter;
        bspec.shearArea = bspec.effectiveArea;
        recordDefault(opId + ".effectiveArea", "0.75 * Ab = " + fmtNum(bspec.effectiveArea) + " mm2 (tambem no modo comparacao)");
        bspec.shearFactor = product ? 0.45 : 0.6;
        recordDefault(opId + ".shearFactor", fmtNum(bspec.shearFactor));
        bspec.fub = numOrTracked(v, {"boltFub", "anchorFub"}, 800.0, opId + ".boltFub", "MPa");

        if (o.contains("copes") && o["copes"].is_array()) {
            for (const auto &cp : o["copes"]) {
                if (cp.is_object()) {
                    nb.addCope(beamName, cp.value("top", true), cp.value("length", 0.0), cp.value("depth", 0.0));
                }
            }
        }

        constexpr double kThroat = 0.7071067811865475;
        if (baseType == 0 || baseType == 1) {   // ShearTab (tala de alma) ou DoubleAngle
            tpl::FinPlateOp fin;
            fin.id = opId;
            fin.supportMember = supName;
            fin.beamMember = beamName;
            fin.material = plateMatId;
            fin.thickness = numOrTracked(v, {"plateT", "angleT"}, 10.0, opId + ".plateT", "mm");
            fin.rows = std::max(2, static_cast<int>(std::round(numOrTracked(v, {"rows"}, 2.0, opId + ".rows", ""))));
            fin.cols = std::max(1, static_cast<int>(std::round(numOrTracked(v, {"cols"}, 2.0, opId + ".cols", ""))));
            fin.pitchVert = numOrTracked(v, {"pitch"}, 60.0, opId + ".pitch", "mm");
            fin.pitchHoriz = numOrTracked(v, {"pitchH"}, 45.0, opId + ".pitchH", "mm");
            fin.edgeVert = numOrTracked(v, {"edgeV"}, 35.0, opId + ".edgeV", "mm");
            fin.edgeEnd = numOrTracked(v, {"edgeH"}, 35.0, opId + ".edgeH", "mm");
            fin.height = numOrTracked(v, {"plateH"}, (fin.rows - 1) * fin.pitchVert + 2.0 * fin.edgeVert, opId + ".plateH", "mm");
            fin.length = numOrTracked(v, {"plateL"}, std::max(110.0, (fin.cols - 1) * fin.pitchHoriz + 2.0 * fin.edgeEnd + 20.0), opId + ".plateL", "mm");
            fin.weldThroat = numOrTracked(v, {"weldLeg", "weldW"}, 8.0, opId + ".weldLeg", "mm") * kThroat;
            fin.weldStrength = numOrTracked(v, {"weldFw"}, 485.0, opId + ".weldFw", "MPa");
            fin.bolt = bspec;
            nb.addFinPlate(fin);
        } else if (baseType == 7) {   // EndPlate (chapa de topo)
            tpl::EndPlateOp ep;
            ep.id = opId;
            ep.supportMember = supName;
            ep.beamMember = beamName;
            ep.material = plateMatId;
            ep.thickness = numOrTracked(v, {"plateT"}, 16.0, opId + ".plateT", "mm");
            ep.width = numOrTracked(v, {"plateW"}, 160.0, opId + ".plateW", "mm");
            ep.height = numOrTracked(v, {"plateH"}, 260.0, opId + ".plateH", "mm");
            ep.boltGauge = numOrTracked(v, {"gauge"}, 90.0, opId + ".gauge", "mm");
            ep.weldThroat = numOrTracked(v, {"weldW", "weldLeg"}, 8.0, opId + ".weldW", "mm") * kThroat;
            ep.weldStrength = numOrTracked(v, {"weldFw"}, 485.0, opId + ".weldFw", "MPa");
            const int rows = std::max(2, static_cast<int>(std::round(numOrTracked(v, {"rows"}, 2.0, opId + ".rows", ""))));
            const double pitch = numOrTracked(v, {"pitch"}, 80.0, opId + ".pitch", "mm");
            const double v0 = 0.5 * ep.height - 0.5 * (rows - 1) * pitch;
            for (int r = 0; r < rows; ++r) {
                ep.boltRowsV.push_back(v0 + r * pitch);
            }
            ep.bolt = bspec;
            nb.addEndPlate(ep);
        } else if (baseType == 2) {   // Gusset
            tpl::GussetOp gus;
            gus.id = opId;
            gus.supportMember = supName;
            gus.beamMember = beamName;
            gus.material = plateMatId;
            gus.origin = fem::Vec3::Zero();
            gus.width = numOrTracked(v, {"gWidth"}, 140.0, opId + ".gWidth", "mm");
            gus.height = numOrTracked(v, {"gHeight"}, 140.0, opId + ".gHeight", "mm");
            gus.thickness = numOrTracked(v, {"gT"}, 10.0, opId + ".gT", "mm");
            gus.topChamferU = 0.25 * gus.width;
            gus.topChamferV = 0.25 * gus.height;
            recordDefault(opId + ".topChamfer", fmtNum(gus.topChamferU) + " x " + fmtNum(gus.topChamferV) + " mm");
            gus.weldThroat = numOrTracked(v, {"weldLeg"}, 8.0, opId + ".weldLeg", "mm") * kThroat;
            gus.weldStrength = numOrTracked(v, {"weldFw"}, 485.0, opId + ".weldFw", "MPa");
            nb.addGusset(gus);
        } else if (baseType == 3) {   // Splice (emenda de viga/pilar)
            int partnerId = -1;
            const fem::Vec3 dirA = memberDirById.count(mid) ? memberDirById[mid] : fem::Vec3::UnitX();
            for (const auto &[otherId, otherDir] : memberDirById) {
                if (otherId != mid && dirA.dot(otherDir) < -0.985) {
                    partnerId = otherId;
                    break;
                }
            }
            const std::string otherName = (partnerId >= 0 && memberIdToName.count(partnerId)) ? memberIdToName[partnerId] : supName;
            tpl::SpliceOp spl;
            spl.id = opId;
            spl.plateA = beamName + "_web";
            spl.plateB = otherName + "_web";
            spl.material = plateMatId;
            spl.coverThickness = numOrTracked(v, {"opT", "plateT"}, 10.0, opId + ".coverThickness", "mm");
            spl.coverLength = numOrTracked(v, {"plateL", "opL"}, 220.0, opId + ".coverLength", "mm");
            spl.coverWidth = numOrTracked(v, {"opW", "plateW"}, 140.0, opId + ".coverWidth", "mm");
            spl.boltsPerSide = std::max(1, static_cast<int>(std::round(numOrTracked(v, {"fLines", "rows"}, 2.0, opId + ".boltsPerSide", ""))));
            spl.boltSpacing = numOrTracked(v, {"fGauge", "pitch"}, 55.0, opId + ".boltSpacing", "mm");
            spl.edgeDist = numOrTracked(v, {"edgeH", "edgeV"}, 35.0, opId + ".edgeDist", "mm");
            spl.bolt = bspec;
            nb.addSplice(spl);
        } else if (baseType == 4) {   // BasePlate (placa de base com chumbadores e concreto)
            tpl::BasePlateOp bp;
            bp.id = opId;
            bp.columnMember = beamName;
            bp.material = plateMatId;
            bp.thickness = numOrTracked(v, {"plateT"}, 20.0, opId + ".plateT", "mm");
            bp.width = numOrTracked(v, {"plateW", "B"}, 340.0, opId + ".plateW", "mm");
            bp.height = numOrTracked(v, {"plateH", "N"}, 340.0, opId + ".plateH", "mm");
            bp.weldThroat = numOrTracked(v, {"weldLeg", "weldW"}, 8.0, opId + ".weldLeg", "mm") * kThroat;
            bp.weldStrength = numOrTracked(v, {"weldFw"}, 485.0, opId + ".weldFw", "MPa");
            bp.anchorLength = numOrTracked(v, {"anchorL"}, std::max(200.0, 12.0 * bspec.diameter), opId + ".anchorL", "mm");
            bp.concreteBearingStrength = numOrTracked(v, {"fjd", "fcd"}, 15.0, opId + ".concreteBearingStrength", "MPa");
            bp.anchor = bspec;
            nb.addBasePlate(bp);
        } else if (baseType == 100) {   // Enrijecedor transversal no apoio
            tpl::StiffenerOp st;
            st.id = opId;
            st.member = supName;
            st.material = plateMatId;
            st.positionX = numOrTracked(v, {"positionX"}, 200.0, opId + ".positionX", "mm");
            st.thickness = numOrTracked(v, {"plateT", "stiffT"}, 10.0, opId + ".stiffT", "mm");
            st.chamfer = numOr(v, "chamfer", 15.0);
            st.weldThroat = numOrTracked(v, {"weldLeg"}, 6.0, opId + ".weldLeg", "mm") * kThroat;
            st.weldStrength = numOrTracked(v, {"weldFw"}, 485.0, opId + ".weldFw", "MPa");
            st.bothSides = !v.contains("bothSides") || v["bothSides"].get<double>() != 0.0;
            nb.addStiffener(st);
        }
    }

    std::vector<Issue> issues;
    JointModel model = nb.build(issues);
    model.assumptions.insert(model.assumptions.end(), nodeAssumptions.begin(), nodeAssumptions.end());
    model.numerics.stopAtUnitLoad = stopAtUnitLoad;
    if (!issues.empty()) {
        for (const Issue &issue : issues) {
            problems.push_back(issue.path + ": " + issue.message);
        }
        return false;
    }
    Input out;
    out.model = std::move(model);
    input = toJson(out);
    return true;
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
    const bool stopAtUnitLoad = request.contains("stopAtUnitLoad") && request["stopAtUnitLoad"].is_boolean() && request["stopAtUnitLoad"].get<bool>();
    if (wanted == "node") {
        return generateWholeNode(request, mode, stopAtUnitLoad, input, problems);
    }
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
        model.numerics.stopAtUnitLoad = stopAtUnitLoad;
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
