// C0/C2/C3 (Proposta C): ponte entre o MainWindow e o servico de estado da ligacao. Uma unica fonte de entradas (contexto, esforcos, comparacao com o requerido)
// para o dialogo de ligacoes, o gerenciador e o glifo 3D: nao ha dois calculos de estado.
#include "MainWindow.h"

#include "ConnectionForces.h"
#include "ConnectionManagerPanel.h"
#include "ConnectionMarks.h"
#include "NodeConnectionsDialog.h"
#include "ViewOptionsBar.h"
#include "ConnectionSheet.h"
#include "SelectionModel.h"
#include "DesignRunData.h"
#include "app/services/AnalysisService.h"
#include "app/services/ConnectionCatalog.h"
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

/// P6: lembra a ultima posicao/tamanho do painel flutuante (QSettings) quando o usuario o move ou redimensiona.
class GeometryRemember final : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Move || event->type() == QEvent::Resize) {
            if (auto *dock = qobject_cast<QDockWidget *>(watched); dock && dock->isVisible() && dock->isFloating()) {
                QSettings().setValue(QStringLiteral("connectionManager/geometry"), dock->geometry());
            }
        }
        return QObject::eventFilter(watched, event);
    }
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
        for (auto &c : m_extras.connections) {
            if (c.id == existing) {
                fresh.id = existing;
                c = fresh;
            }
        }
        m_connectionStates.remove(existing);
        syncConnectionVisuals();
        syncSolidVisuals();
        return existing;
    }
    fresh.id = m_extras.allocateConnectionId();   // C1: id nunca reutilizado (contador NEXT_ID)
    m_extras.connections.append(fresh);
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
    if (m_connectionManagerDock) {
        m_connectionManagerDock->show();
        m_connectionManagerDock->raise();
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
        int changed = 0;
        for (auto &c : m_extras.connections) {
            changed += ConnectionService::applyModelDimensions(c, [this](int memberId) { return connectionModelMember(memberId); }) > 0 ? 1 : 0;
        }
        if (changed > 0) {
            syncConnectionVisuals();
        }
        return changed;
    };
    cb.selectInModel = [this](const NodeConnection &c) {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == c.memberId) {
                m_selectionModel->selectBars({bar.id});   // seleciona sem enquadrar ("Ir para" enquadra)
                break;
            }
        }
    };
    cb.openSheet = [this](const NodeConnection &c, bool edit) { openConnectionSheet(c.id, edit); };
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
            if (ids.contains(c.id) && ConnectionService::applyModelDimensions(c, [this](int memberId) { return connectionModelMember(memberId); }) > 0) {
                changed.append(c.id);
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
            c = fresh;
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
    m_connectionManagerDock = new QDockWidget(tr("Gerenciador de ligações"), this);
    m_connectionManagerDock->setObjectName(QStringLiteral("connectionManagerDock"));
    m_connectionManagerDock->setWidget(m_connectionManagerPanel);
    m_connectionManagerDock->setAllowedAreas(Qt::RightDockWidgetArea | Qt::LeftDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, m_connectionManagerDock);
    m_connectionManagerDock->setFloating(true);   // flutuante e nao modal; o conteudo nao depende do conteiner
    const QScreen *screen = windowHandle() && windowHandle()->screen() ? windowHandle()->screen() : QGuiApplication::primaryScreen();
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1366, 768);
    const QSize size(std::min(640, static_cast<int>(avail.width() * 0.6)), std::min(460, static_cast<int>(avail.height() * 0.6)));
    // P6: encostado na lateral (nao no centro) e na ultima posicao usada, se ainda cabe na tela
    const QRect saved = QSettings().value(QStringLiteral("connectionManager/geometry")).toRect();
    const auto restored = ConnectionManagerPanel::restorePlacement(saved, avail);
    m_connectionManagerDock->setGeometry(restored ? *restored : ConnectionManagerPanel::defaultPlacement(frameGeometry(), size, avail));
    m_connectionManagerDock->installEventFilter(new GeometryRemember(m_connectionManagerDock));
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
    m_connectionManagerDock->show();
    refreshConnectionManager();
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
        for (auto &c : m_extras.connections) {
            if (c.id == updated.id) {
                c = updated;   // MESMO id
            }
        }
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
    auto *sheet = new ConnectionSheet(cb);
    auto *window = new QDialog(this);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setModal(false);
    window->setWindowTitle(tr("Ficha da ligação %1").arg(connectionId));
    m_connectionSheetWindows.append(QPointer<QDialog>(window));
    auto *layout = new QVBoxLayout(window);
    layout->addWidget(sheet);
    const QScreen *screen = QGuiApplication::primaryScreen();
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1366, 768);
    window->resize(std::min(760, static_cast<int>(avail.width() * 0.6)), std::min(640, static_cast<int>(avail.height() * 0.85)));
    sheet->showConnection(*found);
    if (edit) {
        sheet->beginEdit();
    }
    window->show();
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
    for (auto &window : m_connectionSheetWindows) {
        if (window) {
            window->close();   // uma ficha de outro projeto nao pode ficar aberta (WA_DeleteOnClose)
        }
    }
    m_connectionSheetWindows.clear();
    if (m_connectionManagerPanel) {
        m_connectionManagerPanel->reset();
    }
    syncConnectionVisuals();
}

bool MainWindow::confirmDiscardConnectionDrafts()
{
    QList<Structura::UI::ConnectionSheet *> sheets;
    for (const auto &window : m_connectionSheetWindows) {
        if (window) {
            if (auto *sheet = window->findChild<Structura::UI::ConnectionSheet *>()) {
                sheets.append(sheet);
            }
        }
    }
    return Structura::UI::ConnectionSheet::confirmDiscard(sheets, [this](const QString &text) {
        return QMessageBox::question(this, tr("Ligações"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    });
}

void MainWindow::notifyConnectionSheets()
{
    for (auto &window : m_connectionSheetWindows) {
        if (window) {
            if (auto *sheet = window->findChild<Structura::UI::ConnectionSheet *>()) {
                sheet->modelMayHaveChanged();
            }
        }
    }
}

void MainWindow::refreshConnectionManager()
{
    if (m_connectionManagerPanel) {
        m_connectionManagerPanel->reload();
    }
}
