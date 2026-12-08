#include "app/services/TypologyCapabilityService.h"

#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionService.h"
#include "app/services/JointTopologyAdapter.h"

#include <QCoreApplication>

#include <algorithm>

namespace Structura::App::Services {

namespace JE = Structura::Design::JointEngine;
using NC = Structura::App::ProjectData::NodeConnection;

namespace {

QString legacyGroup(int type)
{
    switch (type) {
    case NC::kShearTab:
    case NC::kDoubleAngle: return QCoreApplication::translate("TypologyCapabilityService", "Viga–apoio");
    case NC::kGusset: return QCoreApplication::translate("TypologyCapabilityService", "Treliça e contraventamento");
    case NC::kTubular: return QCoreApplication::translate("TypologyCapabilityService", "Treliça tubular");
    case NC::kEndPlate: return QCoreApplication::translate("TypologyCapabilityService", "Viga–pilar (rígida)");
    case NC::kSplice: return QCoreApplication::translate("TypologyCapabilityService", "Continuidade de viga");
    case NC::kBasePlate: return QCoreApplication::translate("TypologyCapabilityService", "Fundação");
    case NC::kColdFormed: return QCoreApplication::translate("TypologyCapabilityService", "Perfis formados a frio");
    }
    return {};
}

TypologyRow build(int type, const QString &name, const QString &group, bool normative, const QMap<QString, double> &preset = {})
{
    TypologyRow r;
    r.type = type;
    r.name = name;
    r.group = group;
    r.configurable = true;   // aparece no configurador existente
    r.normativeDesign = normative;
    NC probe;
    probe.type = type;
    probe.values = preset;   // a variante do catalogo define o modo das mesas (soldadas x perfis T) no preset: sem ele a capacidade seria superestimada
    const JE::MechanicalCapability cap = JointTopologyAdapter::mechanicalCapability(probe);
    r.mechanical = cap.status;
    r.mechanicalModelId = cap.modelId;
    r.justification = cap.justification;
    r.missingFoundations = cap.missingFoundations;
    r.momentRotation = cap.status == JE::ValidityStatus::ValidWithCaveats && cap.modelId == "EnComponentMethod";
    r.mechanicalValidated = TypologyCapabilityService::mechanicalModelValidated(type);
    return r;
}

} // namespace

std::string TypologyCapabilityService::familyOf(int type)
{
    auto in = [type](std::initializer_list<int> ids) { return std::find(ids.begin(), ids.end(), type) != ids.end(); };
    if (in({7, 135, 144, 145, 146, 147})) {
        return "viga-pilar completa";
    }
    if (in({4, 172, 173})) {
        return "bases sem tracao";
    }
    if (type == 143) {
        return "perfis T";
    }
    if (in({0, 1, 152}) || (type >= 101 && type <= 116)) {
        return "cisalhamento";
    }
    if (in({3, 131, 132, 133, 134, 136, 137, 148})) {
        return "emendas";
    }
    if (type >= 161 && type <= 167) {
        return "mistas";
    }
    if (type == 5 || (type >= 181 && type <= 186)) {
        return "tubulares";
    }
    if (type == 2 || (type >= 121 && type <= 125)) {
        return "gusset e trelica";
    }
    if (type == 6) {
        return "formados a frio";
    }
    return "outras";
}

std::map<std::string, bool> &TypologyCapabilityService::mechanicalFamilyFlags()
{
    // pontos de controle EXPLICITOS: so as duas familias com modelo mecanico validado sao verdadeiras (decisao do dono, rodada R)
    static std::map<std::string, bool> flags {
        {"viga-pilar completa", true}, {"bases sem tracao", true}, {"perfis T", false}, {"cisalhamento", false}, {"emendas", false},
        {"mistas", false}, {"tubulares", false}, {"gusset e trelica", false}, {"formados a frio", false}, {"outras", false}};
    return flags;
}

std::map<std::string, bool> &TypologyCapabilityService::numericalFamilyFlags()
{
    // reservado: nenhuma familia liberada na analise numerica
    static std::map<std::string, bool> flags {
        {"viga-pilar completa", false}, {"bases sem tracao", false}, {"perfis T", false}, {"cisalhamento", false}, {"emendas", false},
        {"mistas", false}, {"tubulares", false}, {"gusset e trelica", false}, {"formados a frio", false}, {"outras", false}};
    return flags;
}

bool TypologyCapabilityService::mechanicalModelValidated(int type)
{
    const auto &flags = mechanicalFamilyFlags();
    const auto it = flags.find(familyOf(type));
    return it != flags.end() && it->second;
}

AnalysisMethod TypologyCapabilityService::methodOf(int type)
{
    // a analise numerica de uma tipologia do catalogo e um bloco complementar da ficha (numericalFamilyFlags) e nao muda o grupo;
    // AnalysisMethod::Numerical fica reservado a ligacoes que so existam numericamente (nenhuma no catalogo)
    return mechanicalModelValidated(type) ? AnalysisMethod::MechanicalModel : AnalysisMethod::AnalyticalNbr;
}

QString TypologyCapabilityService::methodTitle(AnalysisMethod method)
{
    switch (method) {
    case AnalysisMethod::MechanicalModel:
        return QCoreApplication::translate("TypologyCapabilityService", "Modelo mecânico completo (resistência, rigidez e curva M–θ)");
    case AnalysisMethod::AnalyticalNbr:
        return QCoreApplication::translate("TypologyCapabilityService", "Verificação analítica (NBR e normas de referência)");
    case AnalysisMethod::Numerical:
        return QCoreApplication::translate("TypologyCapabilityService", "Análise numérica (CBFEM)");
    }
    return {};
}

QString TypologyCapabilityService::deliversText(int type)
{
    switch (methodOf(type)) {
    case AnalysisMethod::MechanicalModel:
        if (familyOf(type) == "bases sem tracao") {
            return QCoreApplication::translate("TypologyCapabilityService",
                "Atenção: rigidez inicial apenas (sem tração). Entrega: verificação de resistência e rigidez inicial Sj,ini sem tração nos chumbadores; sem curva M–θ. A resistência com tração nos chumbadores continua não liberada.");
        }
        return QCoreApplication::translate("TypologyCapabilityService", "Entrega: verificação de resistência, rigidez inicial Sj,ini, Mj,Rd, curva M–θ e classificação.");
    case AnalysisMethod::AnalyticalNbr: {
        const QString none = QCoreApplication::translate("TypologyCapabilityService", "Não entrega rigidez, curva M–θ nem classificação.");
        return (row(type).normativeDesign ? QCoreApplication::translate("TypologyCapabilityService", "Entrega: verificação de resistência por formulação analítica.")
                                          : QCoreApplication::translate("TypologyCapabilityService", "Sem verificação de resistência disponível.")) + QLatin1Char(' ') + none;
    }
    case AnalysisMethod::Numerical:
        return QCoreApplication::translate("TypologyCapabilityService", "Entrega: análise numérica (CBFEM).");
    }
    return {};
}

std::vector<TypologyRow> TypologyCapabilityService::list()
{
    std::vector<TypologyRow> rows;
    // mesma lista da escolha de tipologia (TypologySelectionDialog): tipos legados e depois o catálogo
    for (const int type : {NC::kShearTab, NC::kDoubleAngle, NC::kGusset, NC::kTubular, NC::kEndPlate, NC::kSplice, NC::kBasePlate, NC::kColdFormed}) {
        rows.push_back(build(type, ConnectionService::typeName(type), legacyGroup(type), true));   // verificações em ConnectionService
    }
    for (const auto &entry : ConnectionCatalog::entries()) {
        const bool normative = entry.legacyType >= 0 || static_cast<bool>(ConnectionCatalog::ops(entry.family).evaluate);
        rows.push_back(build(entry.id, entry.name, entry.group, normative, entry.preset));
    }
    return rows;
}

TypologyRow TypologyCapabilityService::row(int type)
{
    for (const TypologyRow &r : list()) {
        if (r.type == type) {
            return r;
        }
    }
    TypologyRow unknown;
    unknown.type = type;
    unknown.configurable = false;
    unknown.mechanical = JE::ValidityStatus::Unsupported;
    unknown.justification = "tipologia desconhecida";
    return unknown;
}

std::vector<DefinedConnection> TypologyCapabilityService::describeAtNode(const QVector<NC> &connections, int nodeId, const std::vector<int> &memberIdsAtNode, double beamYoungModulusMPa)
{
    std::vector<DefinedConnection> out;
    for (const NC &c : connections) {
        if (c.nodeId != nodeId) {
            continue;
        }
        DefinedConnection d;
        d.id = c.id;
        d.memberId = c.memberId;
        d.type = c.type;
        const TypologyRow r = row(c.type);
        d.typeName = r.name.isEmpty() ? ConnectionService::typeName(c.type) : r.name;
        const JE::JointTopology topology = JointTopologyAdapter::derive(c, memberIdsAtNode);
        d.topologyStatus = JE::topologyStatusName(topology.status);
        d.topologyGaps = static_cast<int>(topology.gaps.size());
        d.mechanical = r.mechanical;
        d.momentRotation = r.momentRotation;
        d.mechanicalModelId = r.mechanicalModelId;
        d.fingerprint = JointTopologyAdapter::configurationFingerprint(c, memberIdsAtNode, beamYoungModulusMPa).substr(0, 12);
        out.push_back(d);
    }
    return out;
}

} // namespace Structura::App::Services
