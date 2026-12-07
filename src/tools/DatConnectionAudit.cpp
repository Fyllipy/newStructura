// StructuraDatAudit: utilitario SOMENTE LEITURA que audita as ligacoes gravadas em arquivos .dat.
//
//   StructuraDatAudit [--all] [--shear-kn V] [--moment-knm M] [--tension-kn T] arquivo.dat [arquivo2.dat ...]
//
// Para cada ligacao grava (nada e escrito nem corrigido):
//   1. dimensoes gravadas que DIVERGEM da secao atual da barra no modelo (viga e apoio vinculado);
//   2. campos numericos fora do dominio do formulario da tipologia (bloqueiam a verificacao);
//   3. com esforcos de referencia (padrao V = 20 kN, M = 20 kN.m): o estado da verificacao e as verificacoes com resistencia <= 0 ou nao finita
//      (geometria invalida), e as de razao >= 1e8.
// Codigo de saida: 0 = nada a sinalizar; 1 = ha divergencia, violacao de dominio ou verificacao invalida; 2 = erro de leitura/uso.
#include "app/ISceneModelGateway.h"
#include "app/services/AnalysisService.h"
#include "app/services/ConnectionDuplicateService.h"
#include "app/services/ConnectionMechanicalResponseService.h"
#include "app/services/ConnectionRequirementService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/DatModelIoService.h"
#include "app/services/MaterialLibrary.h"
#include "app/services/NodeBehaviorService.h"
#include "app/services/SectionPropertiesService.h"
#include "app/services/TypologyCapabilityService.h"
#include "design/Connections.h"

#include <QCoreApplication>
#include <QHash>
#include <QSet>
#include <QTextStream>

#include <cmath>
#include <deque>

using namespace Structura::App;
using namespace Structura::App::Services;
namespace D = Structura::Design::Connections;

namespace {

/// Gateway minimo em memoria (mesmo padrao de TestDatPreservation) para carregar um .dat sem VTK.
class MemoryGateway : public ISceneModelGateway
{
public:
    std::vector<SceneNodeInfo> nodeInfos() const override
    {
        std::vector<SceneNodeInfo> result;
        for (const auto &node : m_nodes) {
            SceneNodeInfo info;
            info.id = node.id();
            info.externalId = node.externalId();
            info.x = node.x();
            info.y = node.y();
            info.z = node.z();
            result.push_back(info);
        }
        return result;
    }
    std::vector<SceneBarInfo> bars() const override { return m_bars; }
    QUuid addPointWithId(double x, double y, double z, int externalId) override
    {
        m_nodes.emplace_back(QUuid::createUuid(), externalId, x, y, z);
        return m_nodes.back().id();
    }
    Structura::Model::Node *findNode(const QUuid &id) override
    {
        for (auto &node : m_nodes) {
            if (node.id() == id) {
                return &node;
            }
        }
        return nullptr;
    }
    QUuid addBar(const QUuid &startNodeId, const QUuid &endNodeId, const QUuid &materialId, const QUuid &sectionId) override
    {
        SceneBarInfo info;
        info.id = QUuid::createUuid();
        info.startNodeId = startNodeId;
        info.endNodeId = endNodeId;
        info.materialId = materialId;
        info.sectionId = sectionId;
        m_bars.push_back(info);
        return info.id;
    }
    void setBarExternalId(const QUuid &barId, int externalId) override
    {
        for (auto &bar : m_bars) {
            if (bar.id == barId) {
                bar.externalId = externalId;
            }
        }
    }

private:
    std::deque<Structura::Model::Node> m_nodes;
    std::vector<SceneBarInfo> m_bars;
};

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    double shearKn = 20.0, momentKnm = 20.0, tensionKn = 0.0;
    bool listAll = false;
    bool duplicatesOnly = false;   // --duplicates: so a auditoria de ligacoes iguais/orfas (frente 3), sem verificar nada
    QStringList files;
    const QStringList args = app.arguments().mid(1);
    for (int i = 0; i < args.size(); ++i) {
        if (args[i] == QLatin1String("--shear-kn") && i + 1 < args.size()) {
            shearKn = args[++i].toDouble();
        } else if (args[i] == QLatin1String("--moment-knm") && i + 1 < args.size()) {
            momentKnm = args[++i].toDouble();
        } else if (args[i] == QLatin1String("--duplicates")) {
            duplicatesOnly = true;
        } else if (args[i] == QLatin1String("--all")) {
            listAll = true;
        } else if (args[i] == QLatin1String("--tension-kn") && i + 1 < args.size()) {
            tensionKn = args[++i].toDouble();
        } else {
            files << args[i];
        }
    }
    if (files.isEmpty()) {
        out << "uso: StructuraDatAudit [--all] [--shear-kn V] [--moment-knm M] [--tension-kn T] arquivo.dat [...]\n";
        return 2;
    }
    int exitCode = 0;
    for (const QString &path : files) {
        MemoryGateway gateway;
        QVector<ProjectData::MaterialInfo> materials;
        QVector<ProjectData::SectionInfo> sections;
        QVector<ProjectData::NodeSupport> supports;
        QVector<ProjectData::NodalLoad> nodal;
        QVector<ProjectData::MemberLoad> member;
        ProjectData::ProjectExtras extras;
        QUuid lastMaterial, lastSection;
        QString error;
        QStringList warnings;
        DatModelIoService service(true);
        if (!service.load(path, &gateway, materials, sections, supports, nodal, member, extras, lastMaterial, lastSection, &error, &warnings)) {
            out << path << ": ERRO de leitura: " << error << "\n";
            exitCode = 2;
            continue;
        }
        out << "== " << path << " — " << extras.connections.size() << " ligacao(oes)\n";
        if (duplicatesOnly) {
            ConnectionDuplicateService::ModelRefs refs;
            QSet<int> members, nodes;
            for (const auto &bar : gateway.bars()) {
                members.insert(bar.externalId);
            }
            for (const auto &node : gateway.nodeInfos()) {
                nodes.insert(node.externalId);
            }
            refs.memberExists = [members](int id) { return members.contains(id); };
            refs.nodeExists = [nodes](int id) { return nodes.contains(id); };
            const auto audit = ConnectionDuplicateService::audit(extras, refs);
            out << "   duplicadas removiveis: " << audit.removableCount() << " em " << audit.duplicates.size() << " grupo(s); mesmo par com outra tipologia: " << audit.otherTypes.size()
                << "; mesma ligacao por nos diferentes: " << audit.otherNodes.size() << "; orfas: " << audit.orphans.size() << "\n";
            if (!audit.empty()) {
                out << ConnectionDuplicateService::previewText(audit) << "\n";
                exitCode = std::max(exitCode, 1);
            }
            continue;
        }
        auto lookup = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            for (const auto &bar : gateway.bars()) {
                if (bar.externalId != memberId) {
                    continue;
                }
                for (const auto &section : sections) {
                    if (section.uuid == bar.sectionId) {
                        ConnectionService::BeamInfo info;
                        info.name = section.name;
                        info.family = section.family;
                        info.geometry = section.geometry;
                        info.tw = section.geometry.value(QStringLiteral("tw"), section.geometry.value(QStringLiteral("t"), 0.0));   // como connectionBeamInfo: sem presumir
                        info.tf = section.geometry.value(QStringLiteral("tf"), section.geometry.value(QStringLiteral("t"), 0.0));
                        if (const auto steel = MaterialLibrary::findSteel(extras.design.paramsFor(memberId).steel.isEmpty() ? extras.design.defaultSteel : extras.design.paramsFor(memberId).steel)) {
                            info.fy = steel->fy;
                            info.fu = steel->fu;
                            info.steelOrigin = extras.design.paramsFor(memberId).steel.isEmpty() ? QStringLiteral("padrao do projeto: ") + steel->name : QStringLiteral("aco da barra: ") + steel->name;
                        }
                        return info;
                    }
                }
            }
            return std::nullopt;
        };
        const auto [forceFactor, lengthFactor] = SectionPropertiesService::unitFactors(materials);
        const double stressToMPa = (lengthFactor > 0.0) ? (forceFactor / (lengthFactor * lengthFactor)) : 1.0;
        const double forceToKn = forceFactor / 1000.0;
        AnalysisService analysis;
        const auto build = analysis.buildModel(&gateway, materials, sections, supports, nodal, member, extras);
        QHash<int, Structura::Design::JointEngine::RequiredBehaviorAssessment> assessments;
        auto youngMPaOf = [&](int memberId) -> double {
            for (const auto &bar : gateway.bars()) {
                if (bar.externalId != memberId) {
                    continue;
                }
                for (const auto &mat : materials) {
                    if (mat.uuid == bar.materialId) {
                        return mat.youngModulus * stressToMPa;
                    }
                }
            }
            return 0.0;
        };

        for (const auto &c : extras.connections) {
            out << "-- ligacao " << c.id << " tipo " << c.type << " (" << ConnectionService::typeName(c.type) << ") no " << c.nodeId << " viga " << c.memberId
                << " | gravado: eta=" << QString::number(c.eta, 'g', 6) << " verificada=" << (c.verified ? 1 : 0) << "\n";
            for (const auto &d : ConnectionService::modelDivergences(c, lookup)) {
                out << "   DIVERGE DO MODELO: " << d.message() << "\n";
                exitCode = std::max(exitCode, 1);
            }
            for (const auto &v : ConnectionService::domainViolations(c)) {
                out << "   FORA DO DOMINIO: " << v.key << " = " << v.value << " (dominio [" << v.min << "; " << v.max << "])\n";
                exitCode = std::max(exitCode, 1);
            }
            // chaves do formulario da tipologia que o .dat NAO traz: o calculo as le com o valor padrao do codigo (presumido) enquanto nao houver bloqueio por chave ausente
            {
                QStringList absent;
                int total = 0;
                for (const auto &def : ConnectionService::fields(c.type)) {
                    if (!def.options.isEmpty() && def.key.isEmpty()) {
                        continue;
                    }
                    ++total;
                    if (!c.values.contains(def.key)) {
                        absent << def.key;
                    }
                }
                if (!absent.isEmpty()) {
                    out << "   CHAVES AUSENTES tipo " << c.type << " (" << absent.size() << "/" << total << "): " << absent.join(", ") << "\n";
                    exitCode = std::max(exitCode, 1);
                }
            }
            ConnectionService::Forces forces;
            forces.shear = shearKn * 1.0e3;
            forces.moment = momentKnm * 1.0e6;
            forces.tension = tensionKn * 1.0e3;
            // esforcos exatos (sem o minimo de 45 kN) e SEM os bloqueios, para enxergar cada verificacao; depois o estado com os bloqueios
            const auto raw = ConnectionService::evaluateExact(c, forces);
            for (const auto &check : raw.checks) {
                if (listAll) {
                    out << "   . " << QString::fromStdString(check.name) << " | " << QString::fromStdString(check.statusLabel()) << " | demanda " << check.demand << " resistencia "
                        << check.resistance << " " << QString::fromStdString(check.unit) << " razao " << QString::number(check.ratio(), 'g', 5) << "\n";
                }
                const bool invalid = check.status == D::CheckStatus::Evaluated && !check.minimumRule && !check.rangeRule && (!std::isfinite(check.resistance) || check.resistance <= 0.0);
                if (invalid) {
                    out << "   RESISTENCIA " << (check.resistance < 0.0 ? "NEGATIVA" : "NULA/NAO FINITA") << ": \"" << QString::fromStdString(check.name) << "\" ("
                        << QString::fromStdString(check.clause) << ") demanda " << check.demand << " resistencia " << check.resistance << " " << QString::fromStdString(check.unit) << "\n";
                    exitCode = std::max(exitCode, 1);
                }
            }
            const auto gated = ConnectionService::evaluateExactGated(c, forces, lookup);
            const auto summary = gated.summary();
            out << "   estado (V=" << shearKn << " kN, M=" << momentKnm << " kN.m): " << gated.statusText() << " | reprovadas " << summary.failed << ", nao verificaveis "
                << summary.unverifiable << ", razao reportada " << QString::number(gated.maxRatio, 'g', 6) << "\n";
            if (build.success && c.nodeId > 0) {
                if (!assessments.contains(c.nodeId)) {
                    NodeBehaviorService::Options opt;
                    opt.structuralSystem = extras.design.structuralSystem;
                    opt.bracing = extras.design.bracingCondition;
                    assessments.insert(c.nodeId, NodeBehaviorService::assess(build.model, c.nodeId, forceToKn, opt));
                }
                const auto &assess = assessments[c.nodeId];
                const double youngMPa = youngMPaOf(c.memberId);
                StateInputs stIn;
                stIn.context.lookup = lookup;
                stIn.forces = forces;
                stIn.youngMPa = youngMPa;
                stIn.withMechanical = true;
                stIn.requirement = [&](const ConnectionMechanicalBoth &both) {
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(
                        ConnectionRequirementService::evaluateBoth(c, assess, both));
                };
                const auto st = ConnectionStateService::compute(c, stIn);
                const auto mech = youngMPa > 0.0 ? ConnectionMechanicalResponseService::evaluateBoth(c, youngMPa, 40) : ConnectionMechanicalBoth {};
                const auto comp = ConnectionRequirementService::evaluateBoth(c, assess, mech);
                if (!Structura::App::Services::TypologyCapabilityService::mechanicalModelValidated(c.type)) {
                    out << "   [uso interno: nao e o que o usuario ve - tipologia sem modelo mecanico validado; a tela nao mostra rigidez, classe nem curva]\n";
                }
                out << "   requerido: " << ConnectionStateService::requirementText(st)
                    << " | classe: (+ " << (st.positiveClass.isEmpty() ? QStringLiteral("—") : st.positiveClass)
                    << " / - " << (st.negativeClass.isEmpty() ? QStringLiteral("—") : st.negativeClass) << ")"
                    << " | Si+: " << QString::number(mech.positive.initialStiffnessKnm, 'f', 1) << " kN.m/rad"
                    << " | meta rigida: " << QString::number(comp.positive.real.limits.sMax, 'f', 1) << " kN.m/rad\n";
            }
        }
    }
    return exitCode;
}
