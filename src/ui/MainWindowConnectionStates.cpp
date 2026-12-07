// C0/C2/C3 (Proposta C): ponte entre o MainWindow e o servico de estado da ligacao. Uma unica fonte de entradas (contexto, esforcos, comparacao com o requerido)
// para o dialogo de ligacoes, o gerenciador e o glifo 3D: nao ha dois calculos de estado.
#include <QDateTime>
#include <QLabel>
#include <QSplitter>
#include <QStackedWidget>
#include "MainWindow.h"

#include "ConnectionForces.h"
#include "ConnectionManagerPanel.h"
#include "ConnectionMarks.h"
#include "NodeRequirementPanel.h"
#include "TypologySelectionDialog.h"
#include "WorkSplitter.h"
#include "ViewOptionsBar.h"
#include "ConnectionSheet.h"
#include "SelectionModel.h"
#include "DesignRunData.h"
#include "app/services/TypologyCapabilityService.h"
#include "app/services/AnalysisService.h"
#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionDuplicateService.h"
#include "app/services/ConnectionHistoryService.h"
#include "app/services/ConnectionPairRules.h"
#include "app/services/ConnectionRequirementService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/MaterialLibrary.h"
#include "app/services/NodeBehaviorService.h"
#include "app/services/SectionPropertiesService.h"
#include "viz/SceneController.h"

#include <QDialog>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QInputDialog>
#include <QProgressDialog>
#include <QMessageBox>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QEvent>
#include <QGuiApplication>
#include <QSettings>
#include <QWindow>
#include <QScreen>

#include <cmath>
#include <memory>
#include <mutex>

using Structura::App::ProjectData::NodeConnection;
using Structura::App::Services::ConnectionService;
using Structura::App::Services::ConnectionState;
using Structura::App::Services::StateInputs;

namespace {

/// Modelo e indices montados UMA vez por operacao (dialogo aberto, "Verificar todas"): elimina O(N^2) em lotes grandes.
struct StateSession {
    std::mutex mutex;
    bool indexed {false};
    double lengthFactor {1000.0};
    QHash<QUuid, std::array<double, 3>> nodePositions;
    QHash<int, std::pair<QUuid, double>> nodeByExt;
    QHash<int, Structura::App::Services::MemberStamp> baseStampByBarExt;
    QHash<int, Structura::App::Services::BaseColumnData> baseColumnByBarExt;   ///< pilar do modelo para a classificacao de base (5.2.2.5(2))
    QHash<int, std::pair<QUuid, QUuid>> barNodesByExt;
    QHash<qint64, QVector<int>> barsByLevelKey;
    QHash<qint64, QString> storeyFpByLevel;
    QHash<int, std::optional<ConnectionService::BeamInfo>> memberLookupCache;
    std::map<int, std::string> memberLabels;
    int indexedConnectionsCount {-1};
    QHash<int, QVector<NodeConnection>> connectionsByNode;

    bool built {false};
    bool ok {false};
    Structura::App::Services::AnalysisService::BuildResult build;
    double forceToKn {1.0};
    QHash<int, Structura::Design::JointEngine::RequiredBehaviorAssessment> assessments;
};

qint64 levelKeyOf(double z)
{
    return static_cast<qint64>(std::llround(z * 1000.0));
}

} // namespace

std::optional<ConnectionService::Forces> MainWindow::connectionForcesFor(const NodeConnection &connection, const QVector<NodeConnection> &all)
{
    // analise de dimensionamento reaproveitada enquanto o modelo analisado nao muda
    if (!m_connectionRun || m_connectionRunFingerprint != m_analysisFingerprint) {
        auto run = std::make_shared<DesignRunData>();
        if (!buildDesignRun(*run)) {
            m_connectionRun.reset();
            return std::nullopt;
        }
        m_connectionRun = run;
        m_connectionRunFingerprint = m_analysisFingerprint;
    }
    NodeConnection withNode = connection;
    storeNodeMembers(withNode);
    return Structura::UI::connectionForces(*m_connectionRun, withNode, all);
}

std::function<StateInputs(const NodeConnection &, const QVector<NodeConnection> &)> MainWindow::connectionStateInputsFactory()
{
    using namespace Structura::App::Services;
    auto session = std::make_shared<StateSession>();
    return [this, session](const NodeConnection &c, const QVector<NodeConnection> &all) -> StateInputs {
        StateInputs in;
        StateContext &ctx = in.context;
        ctx.structuralSystem = m_extras.design.structuralSystem;
        ctx.bracingCondition = m_extras.design.bracingCondition;
        ctx.defaultSteel = m_extras.design.defaultSteel;
        ctx.defaultSteelDeclared = m_extras.design.defaultSteelDeclared;
        ctx.analysisFingerprint = m_analysisFingerprint;
        if (!m_sceneController) {
            ctx.lookup = [this](int memberId) { return connectionModelMember(memberId); };
            return in;
        }
        // Indexa nos, barras, selos por barra, andares e secoes UMA unica vez por sessao (elimina O(N^2) em 1.000 ligacoes)
        if (!session->indexed) {
            session->indexed = true;
            const auto [forceFactor, lengthFactor] = SectionPropertiesService::unitFactors(m_materials);
            session->lengthFactor = lengthFactor;
            const double stressToMPa = SectionPropertiesService::stressToMPaFactor(m_materials);
            const auto nodes = m_sceneController->nodeInfos();
            session->nodePositions.reserve(nodes.size());
            session->nodeByExt.reserve(nodes.size());
            for (const auto &node : nodes) {
                session->nodePositions.insert(node.id, {node.x, node.y, node.z});
                session->nodeByExt.insert(node.externalId, {node.id, node.z});
            }
            QHash<QUuid, const MaterialInfo *> matById;
            for (const auto &material : m_materials) {
                matById.insert(material.uuid, &material);
            }
            QHash<QUuid, QString> sectionStampById;
            QHash<QUuid, SectionInfo> sectionById;
            for (const auto &sec : m_sections) {
                sectionById.insert(sec.uuid, sec);
                QStringList geometry;
                QStringList keys = sec.geometry.keys();
                std::sort(keys.begin(), keys.end());
                for (const QString &k : keys) {
                    geometry << QStringLiteral("%1=%2").arg(k).arg(sec.geometry.value(k), 0, 'g', 8);
                }
                sectionStampById.insert(sec.uuid, sec.name + QLatin1Char(' ') + sec.family + QLatin1Char(' ') + geometry.join(QLatin1Char(',')));
            }
            const auto bars = m_sceneController->bars();
            session->baseStampByBarExt.reserve(bars.size());
            session->barNodesByExt.reserve(bars.size());
            session->memberLookupCache.reserve(bars.size());
            for (const auto &bar : bars) {
                MemberStamp m;
                m.memberId = bar.externalId;
                const auto section = sectionById.contains(bar.sectionId) ? sectionById.value(bar.sectionId) : connectionSectionInfo(bar.sectionId);
                m.section = sectionStampById.value(bar.sectionId);
                if (m.section.isEmpty()) {
                    QStringList geometry;
                    QStringList keys = section.geometry.keys();
                    std::sort(keys.begin(), keys.end());
                    for (const QString &k : keys) {
                        geometry << QStringLiteral("%1=%2").arg(k).arg(section.geometry.value(k), 0, 'g', 8);
                    }
                    m.section = section.name + QLatin1Char(' ') + section.family + QLatin1Char(' ') + geometry.join(QLatin1Char(','));
                }
                if (const auto *mat = matById.value(bar.materialId, nullptr)) {
                    m.material = mat->name;
                    m.youngMPa = mat->youngModulus * stressToMPa;
                }
                const auto info = connectionBeamInfo(section, bar.externalId);
                m.fy = info.fy;
                m.fu = info.fu;
                const auto params = m_extras.design.paramsFor(bar.externalId);
                m.steelName = params.steel.isEmpty() ? m_extras.design.defaultSteel : params.steel;
                const auto a = session->nodePositions.constFind(bar.startNodeId);
                const auto b = session->nodePositions.constFind(bar.endNodeId);
                if (a != session->nodePositions.constEnd() && b != session->nodePositions.constEnd()) {
                    m.lengthMm = std::sqrt(std::pow((*a)[0] - (*b)[0], 2) + std::pow((*a)[1] - (*b)[1], 2) + std::pow((*a)[2] - (*b)[2], 2)) * session->lengthFactor;
                    const qint64 ka = levelKeyOf((*a)[2]);
                    const qint64 kb = levelKeyOf((*b)[2]);
                    session->barsByLevelKey[ka].append(bar.externalId);
                    if (kb != ka) {
                        session->barsByLevelKey[kb].append(bar.externalId);
                    }
                }
                session->baseStampByBarExt.insert(bar.externalId, m);
                session->baseColumnByBarExt.insert(bar.externalId, BaseStiffnessService::columnFromModel(m.lengthMm, section.area, section.iz, section.iy, info.fy));
                session->barNodesByExt.insert(bar.externalId, {bar.startNodeId, bar.endNodeId});
                session->memberLookupCache.insert(bar.externalId, info);
                if (bar.externalId > 0) {
                    session->memberLabels[bar.externalId] = section.name.toStdString();
                }
            }
            // Pre-calcula o texto canonico de cada andar (1x por andar em vez de 150.000x)
            for (auto it = session->barsByLevelKey.constBegin(); it != session->barsByLevelKey.constEnd(); ++it) {
                QVector<MemberStamp> storey;
                storey.reserve(it.value().size());
                for (const int extId : it.value()) {
                    const auto stIt = session->baseStampByBarExt.constFind(extId);
                    if (stIt != session->baseStampByBarExt.constEnd()) {
                        storey.append(*stIt);
                    }
                }
                session->storeyFpByLevel.insert(it.key(), ConnectionStateService::storeyStampText(storey));
            }
        }
        if (session->indexedConnectionsCount != all.size()) {
            session->indexedConnectionsCount = all.size();
            session->connectionsByNode.clear();
            for (const auto &other : all) {
                session->connectionsByNode[other.nodeId].append(other);
            }
        }
        // Lookup em cache da sessao (thread-safe para calculo em segundo plano)
        // inclinacao do banzo pela geometria do no: so quando o arquivo nao a grava (arquivo antigo); calculada aqui, na thread da interface, e entregue ao calculo
        std::optional<double> modelSkew;
        if (!c.values.contains(QStringLiteral("skew")) && c.values.value(QStringLiteral("supMember"), 0.0) > 0.5) {
            modelSkew = connectionModelSkew(c.nodeId, c.memberId, static_cast<int>(c.values.value(QStringLiteral("supMember")) + 0.5));
        }
        const int skewMemberId = c.memberId;
        ctx.lookup = [session, modelSkew, skewMemberId](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            const auto it = session->memberLookupCache.constFind(memberId);
            if (it == session->memberLookupCache.constEnd()) {
                return std::nullopt;
            }
            auto info = *it;
            if (modelSkew && info && memberId == skewMemberId) {
                info->skewToSupport = [modelSkew](int, int) { return modelSkew; };
            }
            return info;
        };
        const auto sameNodeList = session->connectionsByNode.value(c.nodeId);
        for (const auto &other : sameNodeList) {
            if (other.id != c.id) {
                ctx.sameNode.append(other);
            }
        }
        const auto nodePair = session->nodeByExt.value(c.nodeId, {QUuid {}, 0.0});
        const QUuid nodeUuid = nodePair.first;
        const double nodeZ = nodePair.second;
        const double skewDeg = c.values.value(QStringLiteral("skew"), 0.0);
        const int supportId = static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
        auto appendMemberStamp = [&](int extId) {
            const auto stIt = session->baseStampByBarExt.constFind(extId);
            if (stIt == session->baseStampByBarExt.constEnd()) {
                return;
            }
            MemberStamp m = *stIt;
            const auto endpoints = session->barNodesByExt.value(extId);
            m.continuousAtNode = !nodeUuid.isNull() && endpoints.first != nodeUuid && endpoints.second != nodeUuid;
            m.skewDeg = skewDeg;
            ctx.members.append(m);
            if (extId == c.memberId && m.youngMPa > 0.0) {
                in.youngMPa = m.youngMPa;
            }
        };
        appendMemberStamp(c.memberId);
        in.baseColumn = session->baseColumnByBarExt.value(c.memberId);   // so a classificacao de base 5.2.2.5(2) usa; vazio = nao informado
        if (supportId > 0 && supportId != c.memberId) {
            appendMemberStamp(supportId);
        }
        ctx.storeyFingerprint = session->storeyFpByLevel.value(levelKeyOf(nodeZ));

        // Requerido sob demanda (lazy): buildModel + NodeBehaviorService::assess so rodam quando `in.requirement` e realmente chamado
        // (nunca no modo rapido de resistencia!). Protegido por mutex para permitir execucao em segundo plano real (QThread).
        const int structuralSystem = m_extras.design.structuralSystem;
        const int bracingCondition = m_extras.design.bracingCondition;
        in.requirement = [this, session, c, structuralSystem, bracingCondition](const Structura::App::Services::ConnectionMechanicalBoth &both)
            -> std::optional<Structura::Design::JointEngine::DirectionalComparison> {
            Structura::Design::JointEngine::RequiredBehaviorAssessment assessment;
            {
                std::lock_guard<std::mutex> lock(session->mutex);
                if (!session->built) {
                    session->built = true;
                    AnalysisService analysis;
                    session->build = analysis.buildModel(m_sceneController, m_materials, m_sections, m_supports, m_nodalLoads, m_memberLoads, m_extras);
                    session->ok = session->build.success;
                    session->forceToKn = SectionPropertiesService::unitFactors(m_materials).first / 1000.0;
                }
                if (!session->ok) {
                    return std::nullopt;
                }
                auto assessmentIt = session->assessments.find(c.nodeId);
                if (assessmentIt == session->assessments.end()) {
                    NodeBehaviorService::Options options;
                    options.structuralSystem = structuralSystem;
                    options.bracing = bracingCondition;
                    options.memberLabels = session->memberLabels;
                    assessmentIt = session->assessments.insert(c.nodeId, NodeBehaviorService::assess(session->build.model, c.nodeId, session->forceToKn, options));
                }
                assessment = assessmentIt.value();
            }
            return std::optional<Structura::Design::JointEngine::DirectionalComparison>(
                Structura::App::Services::ConnectionRequirementService::evaluateBoth(c, assessment, both));
        };
        return in;
    };
}

Structura::App::ProjectData::ConnectionEraSummary MainWindow::computeConnectionEra(const NodeConnection &c)
{
    using namespace Structura::App::Services;
    auto factory = connectionStateInputsFactory();
    StateInputs in = factory(c, m_extras.connections);
    in.forces = connectionForcesFor(c, m_extras.connections);
    in.withMechanical = true;
    const ConnectionState st = ConnectionStateService::compute(c, in);
    ConnectionMechanicalBoth mech;
    if (in.youngMPa > 0.0) {
        mech = ConnectionMechanicalResponseService::evaluateBoth(c, in.youngMPa, 40);
    }
    return ConnectionHistoryService::eraFromState(&st, &mech, in.context.analysisFingerprint);
}

int MainWindow::createAndAddConnection(int type)
{
    using Structura::App::ProjectData::NodeConnection;
    using Structura::App::Services::ConnectionService;
StateGuard guard(this, tr("Nova ligação"));
    NodeConnection fresh = createConnectionFlow(type);   // fluxo atual: seleciona no modelo, extremidade e barra de apoio
    if (fresh.memberId <= 0) {
        return 0;
    }
    // uma ligacao por (no, viga): como no dialogo antigo, pergunta antes de substituir (a nova herda o numero da existente)
    const int existing = ConnectionService::duplicateOf(m_extras.connections, fresh.nodeId, fresh.memberId);
    if (existing > 0) {
        if (QMessageBox::question(this, tr("Ligações"), tr("Já existe a ligação %1 nesse nó para essa viga. Substituir (a nova herda o número %1)?").arg(existing)) != QMessageBox::Yes) {
            return 0;
        }
        std::optional<NodeConnection> prevSnap;
        for (auto &c : m_extras.connections) {
            if (c.id == existing) {
                prevSnap = c;
                fresh.id = existing;
                fresh.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
                c = fresh;
            }
        }
        Structura::App::Services::ConnectionHistoryService::recordVersion(
            m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originReplaceTypology(), computeConnectionEra(fresh), {}, 0, prevSnap);
        m_connectionStates.remove(existing);
        syncConnectionVisuals();
        syncSolidVisuals();
        return existing;
    }
    fresh.id = m_extras.allocateConnectionId();   // C1: id nunca reutilizado (contador NEXT_ID)
    fresh.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());   // coluna "Alterada"
    m_extras.connections.append(fresh);
    Structura::App::Services::ConnectionHistoryService::recordVersion(
        m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originCreation(), computeConnectionEra(fresh));
    syncConnectionVisuals();
    syncSolidVisuals();
    return fresh.id;
}

void MainWindow::onNewConnectionFromPending()
{
    // pedido da janela "Comportamento requerido do no": cria pelo fluxo atual (no, viga, apoio e tipologia ja escolhidos) e abre a ficha em edicao
    const bool starts = m_pendingConnection.startsNewConnection();
    const int type = m_pendingConnection.type;
    const int id = starts ? createAndAddConnection(type) : 0;
    m_pendingConnection = {};
    onConnectionManager();
    refreshConnectionManager();
    if (id > 0) {
        openConnectionSheet(id, true);
    }
}

void MainWindow::onConnectionManager()
{
    if (m_connectionManagerPanel) {
        showWorkPage(0);
        refreshConnectionManager();
        return;
    }
    using Structura::UI::ConnectionManagerPanel;
    ConnectionManagerPanel::Callbacks cb;
    cb.connections = [this]() { return m_extras.connections; };
    cb.forces = [this](const NodeConnection &c, const QVector<NodeConnection> &all) { return connectionForcesFor(c, all); };
    cb.stateInputsFactory = [this]() { return connectionStateInputsFactory(); };
    cb.modelMember = [this](int memberId) { return connectionModelMember(memberId); };
    cb.focus = [this](const NodeConnection &c) {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == c.memberId) {
                m_selectionModel->selectBars({bar.id});
                focusMember(c.memberId);
                break;
            }
        }
    };
    // o dialogo antigo foi retirado da interface: "Abrir ligacao" abre a ficha
    cb.openDialog = nullptr;
    cb.applyModelDimensions = [this]() {
        // acao em lote (decisao 5): grava as dimensoes e o aco das secoes do modelo nas ligacoes que divergem; o resto continua valendo
        StateGuard guard(this, tr("Usar as dimensões do modelo"));
        int changed = 0;
        for (auto &c : m_extras.connections) {
            const NodeConnection prev = c;
            if (ConnectionService::applyModelDimensions(c, [this](int memberId) { return connectionModelMember(memberId); }) > 0) {
                ++changed;
                c.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
                Structura::App::Services::ConnectionHistoryService::recordVersion(
                    m_extras, c, Structura::App::Services::ConnectionHistoryService::originModelDimensions(), computeConnectionEra(c), {}, 0, prev);
            }
        }
        if (changed > 0) {
            syncConnectionVisuals();
        }
        return changed;
    };
    cb.selectInModel = [this](const NodeConnection &c) {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == c.memberId) {
                m_selectionModel->selectBars({bar.id});   // A1: o modelo fica embaixo (o gerenciador nao o cobre): seleciona E centraliza a camera na ligacao
                m_sceneController->focusOnBars({bar.id});
                break;
            }
        }
    };
    cb.openSheet = [this](const NodeConnection &c, bool edit) { openConnectionSheet(c.id, edit); };
    cb.goToMissingField = [this](const NodeConnection &c) {
        openConnectionSheet(c.id, true);
        if (m_connectionSheet) {
            m_connectionSheet->goToField();
        }
    };
    // Parte 1A: pares viga -> pilar aplicaveis e sem ligacao (linhas "proposta") nos nos que ja tem ligacao,
    // usando a mesma fonte unica de verdade da tela do no (NodeBehaviorService::assess + ConnectionPairRules::uncoveredApplicablePairs).
    cb.pairs = [this]() {
        QVector<Structura::UI::ConnectionManagerModel::Pair> pairs;
        if (!m_sceneController || m_extras.connections.isEmpty()) {
            return pairs;
        }
        QSet<int> nodesWithConnection;
        for (const auto &c : m_extras.connections) {
            if (c.nodeId > 0) {
                nodesWithConnection.insert(c.nodeId);
            }
        }
        if (nodesWithConnection.isEmpty()) {
            return pairs;
        }
        Structura::App::Services::AnalysisService analysis;
        const auto build = analysis.buildModel(m_sceneController, m_materials, m_sections, m_supports, m_nodalLoads, m_memberLoads, m_extras);
        if (!build.success) {
            return pairs;
        }
        const double forceToKn = Structura::App::Services::SectionPropertiesService::unitFactors(m_materials).first / 1000.0;
        Structura::App::Services::NodeBehaviorService::Options options;
        options.structuralSystem = m_extras.design.structuralSystem;
        options.bracing = m_extras.design.bracingCondition;
        for (const int nodeId : nodesWithConnection) {
            const auto assessment = Structura::App::Services::NodeBehaviorService::assess(build.model, nodeId, forceToKn, options);
            for (const auto &ap : Structura::App::Services::uncoveredApplicablePairs(assessment, m_extras.connections)) {
                pairs.append({ap.nodeId, ap.beamId, ap.supportId});
            }
        }
        return pairs;
    };
    cb.levelOf = [this](int nodeId) {
        if (m_sceneController) {
            for (const auto &node : m_sceneController->nodeInfos()) {
                if (node.externalId == nodeId) {
                    return tr("Nível z = %1").arg(node.z, 0, 'f', 2);
                }
            }
        }
        return QString();
    };
    // ---- C5: lote ----
    cb.auditDuplicates = [this]() {
        Structura::App::Services::ConnectionDuplicateService::ModelRefs refs;
        QSet<int> members, nodes;
        for (const auto &bar : m_sceneController->bars()) {
            members.insert(bar.externalId);
        }
        for (const auto &node : m_sceneController->nodeInfos()) {
            nodes.insert(node.externalId);
        }
        refs.memberExists = [members](int id) { return members.contains(id); };
        refs.nodeExists = [nodes](int id) { return nodes.contains(id); };
        return Structura::App::Services::ConnectionDuplicateService::audit(m_extras, refs);
    };
    cb.cleanDuplicates = [this](const Structura::App::Services::ConnectionDuplicateService::Audit &audit) {
        StateGuard guard(this, tr("Limpar ligações duplicadas"));   // um passo so no Desfazer
        QVector<QPair<int, NodeConnection>> removed;
        const QList<int> ids = Structura::App::Services::ConnectionDuplicateService::apply(m_extras, audit, &removed);
        for (const auto &r : removed) {
            m_removedConnections.append(r);
        }
        if (!removed.isEmpty()) {
            m_removedGroups.append(static_cast<int>(removed.size()));
        }
        for (const auto &g : audit.duplicates) {
            m_connectionStates.remove(g.keepId);   // a preservada pode ter recebido dados: recalcula
        }
        for (const int id : ids) {
            m_connectionStates.remove(id);
        }
        if (!ids.isEmpty()) {
            syncConnectionVisuals();
            syncSolidVisuals();
        }
        return ids;
    };
    cb.removeConnections = [this](const QList<int> &ids) {
        StateGuard guard(this, tr("Excluir ligações"));
        int removed = 0;
        for (const int id : ids) {
            for (int i = 0; i < m_extras.connections.size(); ++i) {
                if (m_extras.connections.at(i).id == id) {
                    m_removedConnections.append({i, m_extras.connections.at(i)});
                m_extras.noteConnectionRemoved(id);
                    m_extras.connections.removeAt(i);
                    m_connectionStates.remove(id);
                    ++removed;
                    break;
                }
            }
        }
        if (removed > 0) {
            m_removedGroups.append(removed);
            syncConnectionVisuals();
            syncSolidVisuals();
        }
        return removed;
    };
    cb.applyModelDimensionsTo = [this](const QList<int> &ids) {
        StateGuard guard(this, tr("Usar as dimensões do modelo nas ligações selecionadas"));
        QList<int> changed;
        for (auto &c : m_extras.connections) {
            const NodeConnection prev = c;
            if (ids.contains(c.id) && ConnectionService::applyModelDimensions(c, [this](int memberId) { return connectionModelMember(memberId); }) > 0) {
                changed.append(c.id);
                c.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
                Structura::App::Services::ConnectionHistoryService::recordVersion(
                    m_extras, c, Structura::App::Services::ConnectionHistoryService::originModelDimensions(), computeConnectionEra(c), {}, 0, prev);
                m_connectionStates.remove(c.id);
            }
        }
        if (!changed.isEmpty()) {
            syncConnectionVisuals();
        }
        return changed;
    };
    cb.fillDefaultsTo = [this](const QList<int> &ids) {
        StateGuard guard(this, tr("Preencher com o padrão para revisar"));   // o lote inteiro e UMA entrada no desfazer
        QList<int> changed;
        const auto lookup = [this](int memberId) { return connectionModelMember(memberId); };
        for (auto &c : m_extras.connections) {
            if (!ids.contains(c.id)) {
                continue;
            }
            const NodeConnection prev = c;
            if (ConnectionService::fillMissingWithDefaults(c, lookup).isEmpty()) {
                continue;
            }
            changed.append(c.id);
            c.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
            Structura::App::Services::ConnectionHistoryService::recordVersion(
                m_extras, c, Structura::App::Services::ConnectionHistoryService::originDefaultsToReview(), computeConnectionEra(c), {}, 0, prev);
            m_connectionStates.remove(c.id);
        }
        if (!changed.isEmpty()) {
            syncConnectionVisuals();
        }
        return changed;
    };
    cb.memorial = [this](const NodeConnection &c, const ConnectionState &state) {
        const auto forces = connectionForcesFor(c, m_extras.connections);
        const auto evaluation = ConnectionService::evaluate(c, forces.value_or(ConnectionService::Forces {}), [this](int memberId) { return connectionModelMember(memberId); });
        const auto vers = Structura::App::Services::ConnectionHistoryService::versionsOf(m_extras, c);
        const int curVer = vers.isEmpty() ? 1 : vers.last().versionNumber;
        const QString header = QStringLiteral("L-%1 · v%2\n").arg(c.id, 3, 10, QLatin1Char('0')).arg(curVer);
        // R7: tipologia sem modelo mecanico validado: o memorial traz so a resistencia (NBR 8800:2024) e uma linha dizendo que nao ha modelo mecanico
        if (!Structura::App::Services::TypologyCapabilityService::mechanicalModelValidated(c.type)) {
            return header + ConnectionService::memorialText(c, forces, evaluation, ConnectionService::RequirementVerdict::NotCalculated);   // so resistencia + a linha do modelo mecanico (memorialText)
        }
        const QString method = Structura::App::Services::ConnectionStateService::stiffnessMethodNote(state);
        return header + ConnectionService::memorialText(c, forces, evaluation, Structura::App::Services::ConnectionStateService::requirementVerdict(state))
               + (method.isEmpty() ? QString() : QStringLiteral("\n%1\n").arg(method));
    };
    cb.progress = [this](int done, int total) {
        // lote longo: barra de progresso com Cancelar; atualiza a cada ~50 ms (evita 2.000 processEvents em 1.000 ligacoes)
        static QPointer<QProgressDialog> dialog;
        static QElapsedTimer throttle;
        if (done == 0 || !throttle.isValid()) {
            throttle.restart();
        }
        if (done > 0 && done < total && throttle.elapsed() < 50) {
            return !(dialog && dialog->wasCanceled());
        }
        throttle.restart();
        if (!dialog) {
            dialog = new QProgressDialog(tr("Calculando ligações…"), tr("Cancelar"), 0, std::max(1, total), this);
            dialog->setWindowModality(Qt::NonModal);
            dialog->setMinimumDuration(400);   // so aparece se o lote passar de ~0,4 s
            dialog->setAttribute(Qt::WA_DeleteOnClose);
        }
        dialog->setMaximum(std::max(1, total));
        dialog->setValue(done);
        QCoreApplication::processEvents();
        const bool canceled = dialog && dialog->wasCanceled();
        if (done >= total || canceled) {
            if (dialog) {
                dialog->close();
            }
        }
        return !canceled;
    };
    cb.marksVisibleChanged = [this](bool visible) {
        m_connectionMarksVisible = visible;
        if (m_connectionMarks) {
            m_connectionMarks->setShown(visible && m_viewOptionsBar && m_viewOptionsBar->isChecked(Structura::UI::ViewOptionsBar::kConnections));
        }
    };
    cb.filterChanged = [this](const QList<int> &visibleIds, bool filtering) {
        m_connectionHighlightIds = QSet<int>(visibleIds.begin(), visibleIds.end());
        m_connectionHighlightActive = filtering;
        syncConnectionVisuals();   // filtros do gerenciador refletidos no 3D: as nao filtradas ficam apagadas (cor) e sem marca
    };
    cb.removeConnection = [this](int id) {
        StateGuard guard(this, tr("Excluir ligação"));
        for (int i = 0; i < m_extras.connections.size(); ++i) {
            if (m_extras.connections.at(i).id == id) {
                m_removedConnections.append({i, m_extras.connections.at(i)});
                m_extras.noteConnectionRemoved(id);   // guarda para "Desfazer exclusao" (mesmo id)
                m_removedGroups.append(1);
                m_extras.connections.removeAt(i);
                m_connectionStates.remove(id);
                syncConnectionVisuals();
                syncSolidVisuals();
                return true;
            }
        }
        return false;
    };
    cb.canRestore = [this]() { return !m_removedConnections.isEmpty(); };
    cb.restoreLastRemoved = [this]() {
        if (m_removedConnections.isEmpty()) {
            return false;
        }
        StateGuard guard(this, tr("Desfazer exclusão de ligação"));
        const int groupSize = m_removedGroups.isEmpty() ? 1 : m_removedGroups.takeLast();   // exclusao em lote volta inteira
        for (int n = 0; n < groupSize && !m_removedConnections.isEmpty(); ++n) {
            const auto last = m_removedConnections.takeLast();
            m_extras.connections.insert(std::min(last.first, static_cast<int>(m_extras.connections.size())), last.second);
        }
        syncConnectionVisuals();
        syncSolidVisuals();
        return true;
    };
    cb.replaceConnection = [this](int id, int type) {
        StateGuard guard(this, tr("Substituir tipologia da ligação"));
        for (auto &c : m_extras.connections) {
            if (c.id != id) {
                continue;
            }
            ConnectionService::BeamInfo beam = connectionModelMember(c.memberId).value_or(ConnectionService::BeamInfo {});
            const auto steel = Structura::App::Services::MaterialLibrary::findSteel(m_extras.design.defaultSteel);
            NodeConnection fresh = ConnectionService::interactiveDefaults(type, beam, steel ? steel->fy : 250.0, steel ? steel->fu : 400.0);
            fresh.id = c.id;   // id herdado
            fresh.nodeId = c.nodeId;
            fresh.memberId = c.memberId;
            fresh.atEnd = c.atEnd;
            for (auto it = c.values.constBegin(); it != c.values.constEnd(); ++it) {
                if (it.key().startsWith(QStringLiteral("sup")) && it.key() != QStringLiteral("supConfirmed") && it.key() != QStringLiteral("supConfirmedSig")) {
                    fresh.values[it.key()] = it.value();   // barra de apoio e dimensoes dela
                }
            }
            const NodeConnection prev = c;
            fresh.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
            c = fresh;
            Structura::App::Services::ConnectionHistoryService::recordVersion(
                m_extras, c, Structura::App::Services::ConnectionHistoryService::originReplaceTypology(), computeConnectionEra(c), {}, 0, prev);
            m_connectionStates.remove(id);
            syncConnectionVisuals();
            syncSolidVisuals();
            return true;
        }
        return false;
    };
    auto pickTypeFn = [this]() -> int { return Structura::UI::TypologySelectionDialog::pickConnectionType(this); };
    cb.pickType = pickTypeFn;
    cb.confirm = [this](const QString &text) { return QMessageBox::question(this, tr("Ligações"), text) == QMessageBox::Yes; };
    cb.copyConnections = [this]() { onCopyConnections(); };
    cb.calculator = [this]() { onOpenConnectionCalculator(); };
    cb.createConnection = [this]() -> int {
        // X3(a): sem viga selecionada no modelo, "Aplicar tipologia" fica desabilitado (a escolha nao se perde num aviso depois do clique)
        const auto selected = m_selectionModel ? m_selectionModel->selectedBars() : QSet<QUuid>();
        const QString reason = selected.isEmpty() ? tr("Selecione no modelo a viga que se liga ao apoio para poder aplicar; enquanto isso você pode navegar pelas tipologias.") : QString();
        QString context;
        if (selected.size() == 1) {
            for (const auto &bar : m_sceneController->bars()) {
                if (selected.contains(bar.id)) {
                    context = tr("barra %1 selecionada no modelo (o nó é escolhido a seguir)").arg(bar.externalId);
                }
            }
        }
        static int lastChoice = -1;   // X3(a): a escolha nao se perde quando o dialogo e fechado para selecionar a viga
        const int type = Structura::UI::TypologySelectionDialog::pickConnectionType(this, reason, context, &lastChoice);
        return type < 0 ? 0 : createAndAddConnection(type);
    };
    cb.openNodeScreen = [this, pickTypeFn](int nodeId) -> bool {
        if (nodeId <= 0 || !m_sceneController) {
            return false;
        }
        Structura::App::Services::AnalysisService analysis;
        const auto build = analysis.buildModel(m_sceneController, m_materials, m_sections, m_supports, m_nodalLoads, m_memberLoads, m_extras);
        if (!build.success) {
            return false;
        }
        const double forceToKn = Structura::App::Services::SectionPropertiesService::unitFactors(m_materials).first / 1000.0;
        Structura::App::Services::NodeBehaviorService::Options options;
        options.structuralSystem = m_extras.design.structuralSystem;
        options.bracing = m_extras.design.bracingCondition;
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId > 0) {
                options.memberLabels[bar.externalId] = connectionSectionInfo(bar.sectionId).name.toStdString();
            }
        }
        // barras do modelo com o numero de cada uma (rotulo da miniatura); `nodePoint` recebe a posicao do no
        const auto labeledMiniatureBars = [this](int targetNodeId, Structura::UI::NodeMiniature::Point3 *nodePoint, int *barsAtNode = nullptr) {
            using Point3 = Structura::UI::NodeMiniature::Point3;
            QHash<QUuid, Point3> position;
            QUuid target;
            for (const auto &node : m_sceneController->nodeInfos()) {
                position.insert(node.id, Point3 {node.x, node.y, node.z});
                if (node.externalId == targetNodeId) {
                    target = node.id;
                }
            }
            QVector<Structura::UI::NodeMiniature::Bar> bars;
            int atNode = 0;
            for (const auto &bar : m_sceneController->bars()) {
                if (position.contains(bar.startNodeId) && position.contains(bar.endNodeId)) {
                    bars.append({position.value(bar.startNodeId), position.value(bar.endNodeId), bar.externalId});
                    atNode += (bar.startNodeId == target || bar.endNodeId == target) ? 1 : 0;
                }
            }
            if (barsAtNode) {
                *barsAtNode = atNode;
            }
            if (nodePoint && position.contains(target)) {
                *nodePoint = position.value(target);
            }
            return position.contains(target) ? bars : QVector<Structura::UI::NodeMiniature::Bar> {};
        };
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Nó %1 — análise do requisito").arg(nodeId));
        dlg.resize(1180, 700);
        auto *layout = new QVBoxLayout(&dlg);
        layout->setContentsMargins(0, 0, 0, 0);
        int createdFirstId = 0;
        Structura::UI::NodeRequirementPanel *panel = nullptr;
        Structura::UI::NodeRequirementPanel::Callbacks ncb;
        ncb.back = [&dlg]() { dlg.reject(); };
        ncb.findSimilarNodes = [this](int targetNodeId) -> int {
            if (!m_sceneController) {
                return 0;
            }
            QHash<QUuid, int> extOf;
            for (const auto &n : m_sceneController->nodeInfos()) {
                extOf.insert(n.id, n.externalId);
            }
            QHash<int, int> degreeOf;
            for (const auto &b : m_sceneController->bars()) {
                if (extOf.contains(b.startNodeId)) {
                    degreeOf[extOf.value(b.startNodeId)] += 1;
                }
                if (extOf.contains(b.endNodeId)) {
                    degreeOf[extOf.value(b.endNodeId)] += 1;
                }
            }
            const int targetDeg = degreeOf.value(targetNodeId, 0);
            QList<QUuid> similarUuids;
            for (const auto &n : m_sceneController->nodeInfos()) {
                if (n.externalId != targetNodeId && degreeOf.value(n.externalId, 0) == targetDeg && targetDeg >= 2) {
                    similarUuids.append(n.id);
                }
            }
            if (m_selectionModel && !similarUuids.isEmpty()) {
                m_selectionModel->selectNodes(similarUuids);
            }
            showStatusMessage(tr("Encontrados %1 nó(s) semelhante(s) ao nó %2 (%3 barras).").arg(similarUuids.size()).arg(targetNodeId).arg(targetDeg), 5000);
            return static_cast<int>(similarUuids.size());
        };
        ncb.declarationsChanged = [&](int sys, int br) {
            if (m_extras.design.structuralSystem == sys && m_extras.design.bracingCondition == br) {
                return;
            }
            {
                StateGuard guard(this, tr("Alterar declaração estrutural do projeto"));
                m_extras.design.structuralSystem = sys;
                m_extras.design.bracingCondition = br;
            }
            options.structuralSystem = sys;
            options.bracing = br;
            if (panel) {
                panel->setNodeData(Structura::App::Services::NodeBehaviorService::assess(build.model, nodeId, forceToKn, options),
                                   sys, br, m_extras.connections, m_connectionStates);
            }
            notifyConnectionSheets();
            if (m_connectionManagerPanel) {
                m_connectionManagerPanel->reload();
            }
        };
        ncb.createForPairs = [this, &dlg, &createdFirstId, &panel, labeledMiniatureBars](int targetNodeId, const QVector<QPair<int, int>> &pairs) {
            if (pairs.isEmpty()) {
                return;
            }
            QVector<Structura::UI::TypologySelectionDialog::TargetPair> targets;
            targets.reserve(pairs.size());
            for (const auto &p : pairs) {
                Structura::UI::TypologySelectionDialog::TargetPair tp;
                tp.connectionId = ConnectionService::duplicateOf(m_extras.connections, targetNodeId, p.first);
                tp.nodeId = targetNodeId;
                tp.beamMemberId = p.first;
                tp.supportMemberId = p.second;
                tp.beam = connectionModelMember(p.first);
                tp.support = p.second > 0 ? connectionModelMember(p.second) : std::nullopt;
                tp.requiresRigid = panel && panel->pairRequiresRigid(p.first, p.second);
                targets.append(tp);
            }
            // barras do par: numero, papel, perfil, comprimento e grupo (do projeto); a miniatura do no traz os numeros
            const auto groupOf = [this](int memberId) {
                for (const auto &group : m_extras.groups) {
                    if (group.members.contains(memberId)) {
                        return group.name;
                    }
                }
                return QString();
            };
            for (auto &tp : targets) {
                const auto facts = [&](int id, const std::optional<ConnectionService::BeamInfo> &info, const QString &fallbackRole) {
                    Structura::UI::TypologySelectionDialog::MemberFacts f;
                    f.id = id;
                    f.role = panel && !panel->memberRole(id).isEmpty() ? panel->memberRole(id) : fallbackRole;
                    f.profile = panel && !panel->memberProfile(id).isEmpty() ? panel->memberProfile(id) : (info ? info->name : QString());
                    const double length = panel ? panel->memberLengthM(id) : std::nan("");
                    f.lengthM = std::isfinite(length) ? length : -1.0;
                    f.group = groupOf(id);
                    return f;
                };
                tp.beamFacts = facts(tp.beamMemberId, tp.beam, tr("viga"));
                if (tp.supportMemberId > 0) {
                    tp.supportFacts = facts(tp.supportMemberId, tp.support, tr("apoio"));
                }
            }
            Structura::UI::TypologySelectionDialog picker(targets, &dlg);
            {
                Structura::UI::NodeMiniature::Point3 nodePoint {};
                const auto bars = labeledMiniatureBars(targetNodeId, &nodePoint);
                if (!bars.isEmpty()) {
                    picker.setMiniature(bars, nodePoint, tr("Nó %1").arg(targetNodeId));
                }
            }
            // enquanto o dialogo esta aberto, as barras do par selecionado ficam destacadas no modelo 3D; ao fechar volta a selecao anterior
            const QSet<QUuid> previousSelection = m_selectionModel ? m_selectionModel->selectedBars() : QSet<QUuid> {};
            picker.setHighlightCallback(Structura::UI::TypologySelectionDialog::highlightCallback(*m_sceneController, [this] { return m_sceneController->bars(); }, previousSelection));
            if (picker.exec() != QDialog::Accepted || picker.selectedType() < 0) {
                return;
            }
            const int type = picker.selectedType();
            StateGuard guard(this, tr("Nova ligação no nó %1").arg(targetNodeId));
            const auto steel = Structura::App::Services::MaterialLibrary::findSteel(m_extras.design.defaultSteel);
            QHash<QUuid, int> externalOf;
            for (const auto &node : m_sceneController->nodeInfos()) {
                externalOf.insert(node.id, node.externalId);
            }
            for (const auto &p : pairs) {
                const int beamId = p.first;
                const int supportId = p.second;
                const auto beam = connectionModelMember(beamId).value_or(ConnectionService::BeamInfo {});
                NodeConnection fresh = ConnectionService::interactiveDefaults(type, beam, steel ? steel->fy : 250.0, steel ? steel->fu : 400.0);
                fresh.nodeId = targetNodeId;
                fresh.memberId = beamId;
                fresh.atEnd = false;
                const auto allBars = m_sceneController->bars();
                const SceneController::BarInfo *beamBar = nullptr;
                for (const auto &bar : allBars) {
                    if (bar.externalId == beamId) {
                        beamBar = &bar;
                        fresh.atEnd = (externalOf.value(bar.endNodeId) == targetNodeId);
                        break;
                    }
                }
                if (supportId > 0) {
                    if (beamBar) {
                        attachConnectionToSupport(fresh, *beamBar, targetNodeId, supportId);
                    } else {
                        fresh.values[QStringLiteral("supMember")] = static_cast<double>(supportId);
                        fresh.values[QStringLiteral("supConfirmed")] = 1.0;
                    }
                    ConnectionService::applyModelDimensions(fresh, [this](int memberId) { return connectionModelMember(memberId); });
                }
                fresh.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
                const int existing = ConnectionService::duplicateOf(m_extras.connections, fresh.nodeId, fresh.memberId);
                if (existing > 0) {
                    fresh.id = existing;
                    std::optional<NodeConnection> prevSnap;
                    for (auto &c : m_extras.connections) {
                        if (c.id == existing) {
                            prevSnap = c;
                            c = fresh;
                        }
                    }
                    Structura::App::Services::ConnectionHistoryService::recordVersion(
                        m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originReplaceTypology(), computeConnectionEra(fresh), {}, 0, prevSnap);
                    m_connectionStates.remove(existing);
                } else {
                    fresh.id = m_extras.allocateConnectionId();
                    m_extras.connections.append(fresh);
                    Structura::App::Services::ConnectionHistoryService::recordVersion(
                        m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originCreation(), computeConnectionEra(fresh));
                }
                if (createdFirstId <= 0) {
                    createdFirstId = fresh.id;
                }
            }
            syncConnectionVisuals();
            syncSolidVisuals();
            dlg.accept();
        };
        panel = new Structura::UI::NodeRequirementPanel(ncb, &dlg);
        panel->setNodeData(Structura::App::Services::NodeBehaviorService::assess(build.model, nodeId, forceToKn, options),
                           options.structuralSystem, options.bracing, m_extras.connections, m_connectionStates);
        {   // IM-15: miniatura do modelo com o no destacado e o numero de cada barra
            Structura::UI::NodeMiniature::Point3 nodePoint {};
            int atNode = 0;
            const auto bars = labeledMiniatureBars(nodeId, &nodePoint, &atNode);
            if (!bars.isEmpty()) {
                panel->setMiniature(bars, nodePoint, atNode);
            }
        }
        layout->addWidget(panel);
        dlg.exec();
        refreshConnectionManager();
        if (createdFirstId > 0) {
            openConnectionSheet(createdFirstId, true);
        }
        return true;
    };
    cb.selectedNodeId = [this]() {
        const auto selected = m_selectionModel ? m_selectionModel->selectedNodes() : QSet<QUuid> {};
        if (selected.size() != 1) {
            return 0;
        }
        for (const auto &node : m_sceneController->nodeInfos()) {
            if (selected.contains(node.id)) {
                return node.externalId;
            }
        }
        return 0;
    };
    cb.stateChanged = [this](const ConnectionState &state) {
        m_connectionStates.insert(state.connectionId, state);
    };
    cb.finished = [this]() { syncConnectionVisuals(); };
    cb.statusMessage = [this](const QString &msg) { showStatusMessage(msg, 6000); };
    cb.returnToDraft = [this]() {
        if (m_connectionSheet && m_connectionSheet->hasUnsavedDraft()) {
            m_connectionSheet->modelMayHaveChanged();
            showWorkPage(1);
        }
    };
    m_connectionManagerPanel = new ConnectionManagerPanel(cb);
    m_workStack->insertWidget(0, m_connectionManagerPanel);   // A1: area de trabalho no topo do splitter (o modelo continua embaixo)
    // modelo -> gerenciador: a selecao de uma barra ou de um no no modelo seleciona a linha correspondente
    connect(m_selectionModel, &Structura::SelectionModel::selectionChanged, m_connectionManagerPanel, [this](const QSet<QUuid> &nodes, const QSet<QUuid> &bars) {
        if (!m_connectionManagerPanel || !m_sceneController) {
            return;
        }
        QList<int> memberIds;
        for (const auto &bar : m_sceneController->bars()) {
            if (bars.contains(bar.id)) {
                memberIds.append(bar.externalId);
            }
        }
        int nodeId = 0;
        if (nodes.size() == 1) {
            for (const auto &node : m_sceneController->nodeInfos()) {
                if (nodes.contains(node.id)) {
                    nodeId = node.externalId;
                }
            }
        }
        m_connectionManagerPanel->syncFromModel(memberIds, nodeId);
    });
    showWorkPage(0);
    refreshConnectionManager();
}

void MainWindow::showWorkPage(int page)
{
    if (!m_workTop || !m_workStack) {
        return;
    }
    m_workStack->setCurrentIndex(std::min(page, static_cast<int>(m_workStack->count()) - 1));
    m_workTitle->setText(page == 0 ? tr("Gerenciador de ligações") : tr("Ficha da ligação"));
    const int total = std::max(400, m_workSplitter->height());
    // empilhado: altura que o conteudo pede (gerenciador 35-60%; ficha 80%); lado a lado: ficha ~55 %. A fracao escolhida pelo usuario e lembrada por pagina.
    int top = Structura::UI::ConnectionSheet::preferredTopHeight(total);
    if (page == 0 && m_connectionManagerPanel) {
        // X3(f): vazio ocupa menos altura
        const bool empty = m_connectionManagerPanel->isEmptyList();
        top = Structura::UI::ConnectionManagerPanel::topHeightFor(total, m_connectionManagerPanel->preferredHeight(), empty ? 0.22 : 0.35, empty ? 0.30 : 0.60);
    }
    m_workTop->show();
    const QWidget *current = m_workStack->currentWidget();
    static_cast<Structura::UI::WorkSplitter *>(m_workSplitter)->setPage(page == 0 ? QStringLiteral("manager") : QStringLiteral("sheet"),
                                                                       current ? current->minimumSizeHint().width() : 0, static_cast<double>(top) / total);
    m_workPage = page;
    if (m_connectionManagerPanel) {
        const int draftId = (page == 0 && m_connectionSheet && m_connectionSheet->hasUnsavedDraft()) ? m_connectionSheet->currentConnectionId() : 0;
        m_connectionManagerPanel->setActiveDraftConnectionId(draftId);
    }
}

void MainWindow::hideWorkTop()
{
    if (m_workTop) {
        m_workTop->hide();
        static_cast<Structura::UI::WorkSplitter *>(m_workSplitter)->applyModelVisibility();
    }
}

void MainWindow::openConnectionSheet(int connectionId, bool edit)
{
    using Structura::UI::ConnectionSheet;
    const NodeConnection *found = nullptr;
    for (const auto &c : m_extras.connections) {
        if (c.id == connectionId) {
            found = &c;
        }
    }
    if (!found) {
        return;
    }
    ConnectionSheet::Callbacks cb;
    cb.forces = [this](const NodeConnection &c) { return connectionForcesFor(c, m_extras.connections); };
    // contexto FRESCO a cada chamada: a regra de mudanca do modelo compara com o do inicio da edicao
    cb.stateInputs = [this](const NodeConnection &c) { return connectionStateInputsFactory()(c, m_extras.connections); };
    cb.modelMember = [this](int memberId) { return connectionModelMember(memberId); };
    cb.apply = [this](const NodeConnection &updated) {
        StateGuard guard(this, tr("Editar ligação"));
        std::optional<NodeConnection> prevSnap;
        NodeConnection savedCopy = updated;
        for (auto &c : m_extras.connections) {
            if (c.id == updated.id) {
                prevSnap = c;
                c = updated;   // MESMO id
                c.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
                savedCopy = c;
            }
        }
        const auto era = computeConnectionEra(savedCopy);
        Structura::App::Services::ConnectionHistoryService::recordVersion(
            m_extras, savedCopy, Structura::App::Services::ConnectionHistoryService::originEdit(), era, {}, 0, prevSnap);
        m_connectionStates.remove(updated.id);
        syncConnectionVisuals();
        syncSolidVisuals();
        refreshConnectionManager();
        showStatusMessage(tr("Ligação %1 atualizada.").arg(updated.id), 5000);
    };
    cb.reload = [this](int id) -> std::optional<NodeConnection> {
        for (const auto &c : m_extras.connections) {
            if (c.id == id) {
                return c;
            }
        }
        return std::nullopt;
    };
    cb.focus = [this](const NodeConnection &c) {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == c.memberId) {
                m_selectionModel->selectBars({bar.id});
                focusMember(c.memberId);
                break;
            }
        }
    };
    // "Barra de apoio..." ligado: o mesmo trecho que o dialogo usa (extraido de onCheckConnections)
    cb.chooseSupport = [this](NodeConnection &c) -> bool {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == c.memberId) {
                return chooseSupportOn(c, bar, c.nodeId);
            }
        }
        return false;
    };
    cb.back = [this]() {
        const int id = m_connectionSheet ? m_connectionSheet->currentConnectionId() : 0;
        showWorkPage(0);
        if (m_connectionManagerPanel && id > 0) {
            m_connectionManagerPanel->reload();
            m_connectionManagerPanel->selectConnectionId(id);
        }
    };
    cb.neighbour = [this](int id, int direction) { return m_connectionManagerPanel ? m_connectionManagerPanel->neighbourOf(id, direction) : 0; };
    cb.openConnection = [this](int id) {
        openConnectionSheet(id, false);
        if (m_connectionManagerPanel) {
            m_connectionManagerPanel->selectConnectionId(id);   // a tabela e o modelo 3D acompanham a navegacao
        }
    };
    cb.confirm = [this](const QString &text) {
        return QMessageBox::question(this, tr("Ligações"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    };
    cb.versions = [this](int id) {
        for (const auto &c : m_extras.connections) {
            if (c.id == id) {
                return Structura::App::Services::ConnectionHistoryService::versionsOf(m_extras, c);
            }
        }
        return QVector<Structura::App::ProjectData::ConnectionVersion> {};
    };
    cb.restoreVersion = [this](int id, int targetVersion) -> std::optional<NodeConnection> {
        StateGuard guard(this, tr("Restaurar versão v%1 da ligação %2").arg(targetVersion).arg(id));
        NodeConnection targetSnap;
        if (const auto *h = Structura::App::Services::ConnectionHistoryService::findHistory(m_extras, id)) {
            for (const auto &v : h->versions) {
                if (v.versionNumber == targetVersion) {
                    targetSnap = v.snapshot;
                    targetSnap.id = id;
                    break;
                }
            }
        }
        const auto era = targetSnap.id == id ? computeConnectionEra(targetSnap) : Structura::App::ProjectData::ConnectionEraSummary {};
        if (!Structura::App::Services::ConnectionHistoryService::restoreVersion(m_extras, id, targetVersion, era)) {
            return std::nullopt;
        }
        m_connectionStates.remove(id);
        syncConnectionVisuals();
        syncSolidVisuals();
        if (m_connectionManagerPanel) {
            m_connectionManagerPanel->reload();
        }
        for (const auto &c : m_extras.connections) {
            if (c.id == id) {
                showStatusMessage(tr("Versão v%1 da ligação %2 restaurada como nova versão.").arg(targetVersion).arg(id), 5000);
                return c;
            }
        }
        return std::nullopt;
    };
    cb.setVersionNote = [this](int id, int versionNumber, const QString &note) -> bool {
        StateGuard guard(this, tr("Editar observação da versão v%1").arg(versionNumber));
        auto *h = Structura::App::Services::ConnectionHistoryService::findHistory(m_extras, id);
        if (!h) {
            // Se era v1 implicita, materializa apenas quando o usuario edita explicitamente a observacao
            for (const auto &c : m_extras.connections) {
                if (c.id == id) {
                    Structura::App::Services::ConnectionHistoryService::recordVersion(
                        m_extras, c, Structura::App::Services::ConnectionHistoryService::originCreation(), {}, note);
                    return true;
                }
            }
            return false;
        }
        for (auto &v : h->versions) {
            if (v.versionNumber == versionNumber) {
                v.note = note;
                return true;
            }
        }
        return false;
    };
    cb.setVersionPinned = [this](int id, int versionNumber, bool pinned) -> bool {
        StateGuard guard(this, pinned ? tr("Fixar marco v%1").arg(versionNumber) : tr("Desafixar marco v%1").arg(versionNumber));
        auto *h = Structura::App::Services::ConnectionHistoryService::findHistory(m_extras, id);
        if (!h) {
            for (const auto &c : m_extras.connections) {
                if (c.id == id) {
                    Structura::App::Services::ConnectionHistoryService::recordVersion(
                        m_extras, c, Structura::App::Services::ConnectionHistoryService::originCreation());
                    h = Structura::App::Services::ConnectionHistoryService::findHistory(m_extras, id);
                    break;
                }
            }
        }
        if (!h) {
            return false;
        }
        for (auto &v : h->versions) {
            if (v.versionNumber == versionNumber) {
                v.pinned = pinned;
                return true;
            }
        }
        return false;
    };
    if (!m_connectionSheet) {
        m_connectionSheet = new ConnectionSheet(cb);
        m_workStack->insertWidget(1, m_connectionSheet);
    } else if (m_connectionSheet->hasUnsavedDraft() && m_connectionSheet->currentConnectionId() == connectionId) {
        // A1: abrir a ficha da MESMA ligacao que tem rascunho ativo retorna direto ao rascunho sem perguntar nem descartar
        m_connectionSheet->modelMayHaveChanged();
        showWorkPage(1);
        return;
    } else if (!ConnectionSheet::confirmDiscard({m_connectionSheet.data()}, [this](const QString &text) {
                   return QMessageBox::question(this, tr("Ligações"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
               })) {
        return;   // rascunho alterado e o usuario nao quis descartar
    }
    m_connectionSheet->showConnection(*found);
    if (edit) {
        m_connectionSheet->beginEdit();
    }
    showWorkPage(1);
}

void MainWindow::onConnectionProjectReplaced()
{
    m_connectionStates.clear();
    m_removedConnections.clear();
    m_removedGroups.clear();
    m_connectionHighlightActive = false;
    m_connectionHighlightIds.clear();
    m_connectionRun.reset();
    m_connectionRunFingerprint.clear();
    if (m_connectionSheet) {
        m_connectionSheet->deleteLater();   // uma ficha de outro projeto nao pode ficar aberta
        m_connectionSheet = nullptr;
    }
    if (m_workStack && m_workStack->currentIndex() == 1) {
        showWorkPage(0);
    }
    if (m_connectionManagerPanel) {
        m_connectionManagerPanel->reset();
    }
    syncConnectionVisuals();
}

bool MainWindow::confirmDiscardConnectionDrafts()
{
    QList<Structura::UI::ConnectionSheet *> sheets;
    if (m_connectionSheet) {
        sheets.append(m_connectionSheet.data());
    }
    return Structura::UI::ConnectionSheet::confirmDiscard(sheets, [this](const QString &text) {
        return QMessageBox::question(this, tr("Ligações"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    });
}

void MainWindow::notifyConnectionSheets()
{
    if (m_connectionSheet) {
        m_connectionSheet->modelMayHaveChanged();
    }
}

void MainWindow::refreshConnectionManager()
{
    if (m_connectionManagerPanel) {
        m_connectionManagerPanel->reload();
        const int draftId = (m_workPage == 0 && m_connectionSheet && m_connectionSheet->hasUnsavedDraft()) ? m_connectionSheet->currentConnectionId() : 0;
        m_connectionManagerPanel->setActiveDraftConnectionId(draftId);
    }
    if (m_connectionSheet && !m_connectionSheet->hasUnsavedDraft()) {
        const int id = m_connectionSheet->currentConnectionId();
        bool found = false;
        for (const auto &c : m_extras.connections) {
            if (c.id == id) {
                m_connectionSheet->showConnection(c);
                found = true;
                break;
            }
        }
        if (!found && m_workStack && m_workStack->currentIndex() == 1) {
            showWorkPage(0);
        }
    }
}

void MainWindow::onNewConnectionFromRibbon()
{
    onConnectionManager();
    if (m_connectionManagerPanel) {
        m_connectionManagerPanel->createRequested();
    }
}

void MainWindow::onAnalyzeNodeFromRibbon()
{
    onConnectionManager();
    if (m_connectionManagerPanel && !m_connectionManagerPanel->analyzeSelectedNode()) {
        showStatusMessage(tr("Selecione um nó no modelo ou uma ligação/proposta no gerenciador para analisar o requisito do nó."), 5000);
    }
}

void MainWindow::onVerifyAllConnectionsFromRibbon()
{
    onConnectionManager();
    if (m_connectionManagerPanel) {
        m_connectionManagerPanel->verifyAll(m_extras.connections.size() <= 50);
    }
}
