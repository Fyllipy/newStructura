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
#include "NodeConnectionsDialog.h"
#include "NodeRequirementPanel.h"
#include "TypologySelectionDialog.h"
#include "ViewOptionsBar.h"
#include "ConnectionSheet.h"
#include "SelectionModel.h"
#include "DesignRunData.h"
#include "app/services/AnalysisService.h"
#include "app/services/ConnectionCatalog.h"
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

using Structura::App::ProjectData::NodeConnection;
using Structura::App::Services::ConnectionService;
using Structura::App::Services::ConnectionState;
using Structura::App::Services::StateInputs;

namespace {

/// Modelo montado UMA vez por operacao (dialogo aberto, "Verificar todas"): a avaliacao do requerido de cada no reaproveita a montagem.
struct StateSession {
    bool built {false};
    bool ok {false};
    Structura::App::Services::AnalysisService::BuildResult build;
    double forceToKn {1.0};
    QHash<int, Structura::Design::JointEngine::RequiredBehaviorAssessment> assessments;
};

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
        ctx.lookup = [this](int memberId) { return connectionModelMember(memberId); };
        ctx.structuralSystem = m_extras.design.structuralSystem;
        ctx.bracingCondition = m_extras.design.bracingCondition;
        ctx.defaultSteel = m_extras.design.defaultSteel;
        ctx.defaultSteelDeclared = m_extras.design.defaultSteelDeclared;
        ctx.analysisFingerprint = m_analysisFingerprint;
        for (const auto &other : all) {
            if (other.nodeId == c.nodeId && other.id != c.id) {
                ctx.sameNode.append(other);
            }
        }
        if (!m_sceneController) {
            return in;
        }
        const double lengthFactor = SectionPropertiesService::unitFactors(m_materials).second;
        QHash<QUuid, std::array<double, 3>> position;
        QUuid nodeUuid;
        double nodeZ = 0.0;
        for (const auto &node : m_sceneController->nodeInfos()) {
            position.insert(node.id, {node.x, node.y, node.z});
            if (node.externalId == c.nodeId) {
                nodeUuid = node.id;
                nodeZ = node.z;
            }
        }
        auto stampOf = [&](const SceneController::BarInfo &bar) {
            MemberStamp m;
            m.memberId = bar.externalId;
            const auto section = connectionSectionInfo(bar.sectionId);
            QStringList geometry;
            QStringList keys = section.geometry.keys();
            std::sort(keys.begin(), keys.end());
            for (const QString &k : keys) {
                geometry << QStringLiteral("%1=%2").arg(k).arg(section.geometry.value(k), 0, 'g', 8);
            }
            m.section = section.name + QLatin1Char(' ') + section.family + QLatin1Char(' ') + geometry.join(QLatin1Char(','));
            for (const auto &material : m_materials) {
                if (material.uuid == bar.materialId) {
                    m.material = material.name;
                    m.youngMPa = material.youngModulus;
                    break;
                }
            }
            const auto info = connectionBeamInfo(section, bar.externalId);
            m.fy = info.fy;
            m.fu = info.fu;
            const auto params = m_extras.design.paramsFor(bar.externalId);
            m.steelName = params.steel.isEmpty() ? m_extras.design.defaultSteel : params.steel;
            const auto a = position.constFind(bar.startNodeId);
            const auto b = position.constFind(bar.endNodeId);
            if (a != position.constEnd() && b != position.constEnd()) {
                m.lengthMm = std::sqrt(std::pow((*a)[0] - (*b)[0], 2) + std::pow((*a)[1] - (*b)[1], 2) + std::pow((*a)[2] - (*b)[2], 2)) * lengthFactor;
            }
            m.continuousAtNode = !nodeUuid.isNull() && bar.startNodeId != nodeUuid && bar.endNodeId != nodeUuid;
            m.skewDeg = c.values.value(QStringLiteral("skew"), 0.0);
            return m;
        };
        const int supportId = static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == c.memberId || (supportId > 0 && bar.externalId == supportId)) {
                ctx.members.append(stampOf(bar));
            }
            // barras do andar do no (Kv/Kp): as que tocam o mesmo nivel
            const auto a = position.constFind(bar.startNodeId);
            const auto b = position.constFind(bar.endNodeId);
            const bool onStorey = (a != position.constEnd() && std::abs((*a)[2] - nodeZ) < 1e-6) || (b != position.constEnd() && std::abs((*b)[2] - nodeZ) < 1e-6);
            if (onStorey && bar.externalId != c.memberId && bar.externalId != supportId) {
                ctx.storeyMembers.append(stampOf(bar));
            }
        }
        // resposta mecanica e requerido: o modelo e montado uma vez; o E vem do aco da viga NO MODELO (nada e presumido)
        if (!session->built) {
            session->built = true;
            AnalysisService analysis;
            session->build = analysis.buildModel(m_sceneController, m_materials, m_sections, m_supports, m_nodalLoads, m_memberLoads, m_extras);
            session->ok = session->build.success;
            session->forceToKn = SectionPropertiesService::unitFactors(m_materials).first / 1000.0;
        }
        if (!session->ok) {
            return in;
        }
        auto assessmentIt = session->assessments.find(c.nodeId);
        if (assessmentIt == session->assessments.end()) {
            NodeBehaviorService::Options options;
            options.structuralSystem = m_extras.design.structuralSystem;
            options.bracing = m_extras.design.bracingCondition;
            for (const auto &bar : m_sceneController->bars()) {
                if (bar.externalId > 0) {
                    options.memberLabels[bar.externalId] = connectionSectionInfo(bar.sectionId).name.toStdString();
                }
            }
            assessmentIt = session->assessments.insert(c.nodeId, NodeBehaviorService::assess(session->build.model, c.nodeId, session->forceToKn, options));
        }
        const auto assessment = assessmentIt.value();
        for (const auto &member : assessment.members) {
            if (member.memberId == c.memberId && !std::isnan(member.youngKnM2)) {
                in.youngMPa = member.youngKnM2 / 1000.0;
            }
        }
        for (auto &m : ctx.members) {
            if (m.memberId == c.memberId && in.youngMPa > 0.0) {
                m.youngMPa = in.youngMPa;
            }
        }
        in.requirement = [c, assessment](const Structura::App::Services::ConnectionMechanicalBoth &both) {
            return std::optional<Structura::Design::JointEngine::DirectionalComparison>(Structura::App::Services::ConnectionRequirementService::evaluateBoth(c, assessment, both));
        };
        return in;
    };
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
            m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originReplaceTypology(), {}, {}, 0, prevSnap);
        m_connectionStates.remove(existing);
        syncConnectionVisuals();
        syncSolidVisuals();
        return existing;
    }
    fresh.id = m_extras.allocateConnectionId();   // C1: id nunca reutilizado (contador NEXT_ID)
    fresh.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());   // coluna "Alterada"
    m_extras.connections.append(fresh);
    Structura::App::Services::ConnectionHistoryService::recordVersion(
        m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originCreation());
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
                    m_extras, c, Structura::App::Services::ConnectionHistoryService::originModelDimensions(), {}, {}, 0, prev);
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
    // Parte 1A: pares viga -> pilar aplicaveis e sem ligacao (linhas "proposta") nos nos que ja tem ligacao,
    // usando a mesma fonte unica de verdade da tela do no (NodeBehaviorService::assess + ConnectionPairRules::uncoveredApplicablePairs).
    cb.pairs = [this]() {
        QVector<Structura::UI::ConnectionManagerModel::Pair> pairs;
        if (!m_sceneController || m_extras.connections.isEmpty()) {
            return pairs;
        }
        QList<int> nodesWithConnection;
        for (const auto &c : m_extras.connections) {
            if (c.nodeId > 0 && !nodesWithConnection.contains(c.nodeId)) {
                nodesWithConnection.append(c.nodeId);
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
                    m_extras, c, Structura::App::Services::ConnectionHistoryService::originModelDimensions(), {}, {}, 0, prev);
                m_connectionStates.remove(c.id);
            }
        }
        if (!changed.isEmpty()) {
            syncConnectionVisuals();
        }
        return changed;
    };
    cb.memorial = [this](const NodeConnection &c, const ConnectionState &state) {
        const auto forces = connectionForcesFor(c, m_extras.connections);
        const auto evaluation = ConnectionService::evaluate(c, forces.value_or(ConnectionService::Forces {}), [this](int memberId) { return connectionModelMember(memberId); });
        return ConnectionService::memorialText(c, forces, evaluation, Structura::App::Services::ConnectionStateService::requirementVerdict(state));
    };
    cb.progress = [this](int done, int total) {
        // lote longo: barra de progresso com Cancelar; o resto da interface continua respondendo (processEvents)
        static QPointer<QProgressDialog> dialog;
        if (!dialog) {
            dialog = new QProgressDialog(tr("Calculando ligações…"), tr("Cancelar"), 0, std::max(1, total), this);
            dialog->setWindowModality(Qt::NonModal);
            dialog->setMinimumDuration(400);   // so aparece se o lote passar de ~0,4 s
            dialog->setAttribute(Qt::WA_DeleteOnClose);
        }
        dialog->setMaximum(std::max(1, total));
        dialog->setValue(done);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::ExcludeSocketNotifiers);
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
            NodeConnection fresh = ConnectionService::makeDefault(type, beam, steel ? steel->fy : 250.0, steel ? steel->fu : 400.0);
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
                m_extras, c, Structura::App::Services::ConnectionHistoryService::originReplaceTypology(), {}, {}, 0, prev);
            m_connectionStates.remove(id);
            syncConnectionVisuals();
            syncSolidVisuals();
            return true;
        }
        return false;
    };
    auto pickTypeFn = [this]() -> int { return Structura::UI::NodeConnectionsDialog::pickConnectionType(this); };
    cb.pickType = pickTypeFn;
    cb.confirm = [this](const QString &text) { return QMessageBox::question(this, tr("Ligações"), text) == QMessageBox::Yes; };
    cb.copyConnections = [this]() { onCopyConnections(); };
    cb.calculator = [this]() { onOpenConnectionCalculator(); };
    cb.createConnection = [this, pickTypeFn]() -> int {
        const int type = pickTypeFn();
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
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Nó %1 — análise do requisito").arg(nodeId));
        dlg.resize(980, 620);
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
            m_extras.design.structuralSystem = sys;
            m_extras.design.bracingCondition = br;
            options.structuralSystem = sys;
            options.bracing = br;
            if (panel) {
                panel->setNodeData(Structura::App::Services::NodeBehaviorService::assess(build.model, nodeId, forceToKn, options),
                                   sys, br, m_extras.connections, m_connectionStates);
            }
        };
        ncb.createForPairs = [this, &dlg, &createdFirstId](int targetNodeId, const QVector<QPair<int, int>> &pairs) {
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
                targets.append(tp);
            }
            Structura::UI::TypologySelectionDialog picker(targets, &dlg);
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
                NodeConnection fresh = ConnectionService::makeDefault(type, beam, steel ? steel->fy : 250.0, steel ? steel->fu : 400.0);
                fresh.nodeId = targetNodeId;
                fresh.memberId = beamId;
                fresh.atEnd = false;
                for (const auto &bar : m_sceneController->bars()) {
                    if (bar.externalId == beamId && externalOf.value(bar.endNodeId) == targetNodeId) {
                        fresh.atEnd = true;
                        break;
                    }
                }
                if (supportId > 0) {
                    fresh.values[QStringLiteral("supMember")] = static_cast<double>(supportId);
                    fresh.values[QStringLiteral("supConfirmed")] = 1.0;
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
                        m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originReplaceTypology(), {}, {}, 0, prevSnap);
                    m_connectionStates.remove(existing);
                } else {
                    fresh.id = m_extras.allocateConnectionId();
                    m_extras.connections.append(fresh);
                    Structura::App::Services::ConnectionHistoryService::recordVersion(
                        m_extras, fresh, Structura::App::Services::ConnectionHistoryService::originCreation());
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
    // altura do topo: a LEMBRADA do usuario para esta pagina; senao a que o conteudo pede (gerenciador 35-60%; ficha ate 65%)
    const QString key = page == 0 ? QStringLiteral("workSplitter/topFraction/manager") : QStringLiteral("workSplitter/topFraction/sheet");
    const double remembered = QSettings().value(key, 0.0).toDouble();
    int top = 0;
    if (remembered >= 0.2 && remembered <= 0.8) {
        top = static_cast<int>(total * remembered);
    } else if (page == 0 && m_connectionManagerPanel) {
        top = Structura::UI::ConnectionManagerPanel::topHeightFor(total, m_connectionManagerPanel->preferredHeight(), 0.35, 0.60);
    } else {
        top = Structura::UI::ConnectionManagerPanel::topHeightFor(total, total, 0.50, 0.65);
    }
    if (!m_workTop->isVisible()) {
        m_workTop->show();
    }
    m_workSplitter->setSizes({top, total - top});
    m_workPage = page;
    if (!m_workSplitterConnected) {
        m_workSplitterConnected = true;
        connect(m_workSplitter, &QSplitter::splitterMoved, this, [this]() {   // a divisao fica lembrada, por pagina
            const int all = m_workSplitter->height();
            if (all > 0 && m_workTop->isVisible()) {
                const QString k = m_workPage == 0 ? QStringLiteral("workSplitter/topFraction/manager") : QStringLiteral("workSplitter/topFraction/sheet");
                QSettings().setValue(k, static_cast<double>(m_workSplitter->sizes().value(0)) / all);
            }
        });
    }
}

void MainWindow::hideWorkTop()
{
    if (m_workTop) {
        m_workTop->hide();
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
        const auto stIt = m_connectionStates.constFind(updated.id);
        const auto era = Structura::App::Services::ConnectionHistoryService::eraFromState(
            stIt != m_connectionStates.constEnd() ? &stIt.value() : nullptr, nullptr, m_connectionRunFingerprint);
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
    if (!m_connectionSheet) {
        m_connectionSheet = new ConnectionSheet(cb);
        m_workStack->insertWidget(1, m_connectionSheet);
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
        m_connectionManagerPanel->verifyAll();
    }
}
