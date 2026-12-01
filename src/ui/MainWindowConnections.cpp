#include "app/services/ConnectionCatalog.h"
#include "MainWindow.h"
#include "ViewOptionsBar.h"

#include "ConnectionCopyPanel.h"
#include "ConnectionDialog.h"
#include "ConnectionForces.h"
#include "DesignRunData.h"
#include "NodeConnectionsDialog.h"
#include "app/services/ConnectionCopyReport.h"
#include "app/services/ConnectionHistoryService.h"
#include "SelectionModel.h"
#include "app/services/ConnectionService.h"
#include "app/services/DesignService.h"
#include "viz/LocalCoordinateSystem.h"
#include "viz/SceneController.h"
#include "app/services/MaterialLibrary.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QLabel>
#include <QHash>
#include <QInputDialog>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

using Structura::App::Services::ConnectionService;

void MainWindow::onCheckConnections()
{
    if (!m_sceneController) {
        return;
    }
    using Structura::UI::NodeConnectionsDialog;
    using Structura::App::ProjectData::NodeConnection;

    // analise de dimensionamento reaproveitada enquanto o modelo analisado nao muda
    auto cache = std::make_shared<std::pair<QString, std::shared_ptr<DesignRunData>>>();
    auto currentRun = [this, cache]() -> std::shared_ptr<DesignRunData> {
        if (cache->second && cache->first == m_analysisFingerprint) {
            return cache->second;
        }
        auto run = std::make_shared<DesignRunData>();
        if (!buildDesignRun(*run)) {
            return nullptr;
        }
        cache->first = m_analysisFingerprint;
        cache->second = run;
        return run;
    };
    // ajudantes de posicao/secao/apoio compartilhados com a copia de ligacoes (membros da janela)
    using EndRef = ConnectionEndRef;
    auto barsAtNode = [this](int nodeExternalId) { return connectionBarsAtNode(nodeExternalId); };
    auto sectionInfoOf = [this](const QUuid &sectionId) { return connectionSectionInfo(sectionId); };
    auto memberInfo = [this](const Structura::App::ProjectData::SectionInfo &section, int memberId) { return connectionBeamInfo(section, memberId); };
    auto attachToSupport = [this](NodeConnection &connection, const SceneController::BarInfo &beamBar, int nodeId, int supportMemberId) {
        attachConnectionToSupport(connection, beamBar, nodeId, supportMemberId);
    };

    NodeConnectionsDialog::Callbacks callbacks;
    callbacks.forces = [this, currentRun](const NodeConnection &connection, const QVector<NodeConnection> &all) -> std::optional<ConnectionService::Forces> {
        const auto run = currentRun();
        if (!run) {
            return std::nullopt;
        }
        NodeConnection withNode = connection;   // copia em edicao no dialogo: acrescenta as barras do no para o equilibrio
        storeNodeMembers(withNode);
        return Structura::UI::connectionForces(*run, withNode, all);
    };
    callbacks.focus = [this](const NodeConnection &connection) {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == connection.memberId) {
                m_selectionModel->selectBars({bar.id});
                focusMember(connection.memberId);
                break;
            }
        }
    };
    callbacks.calculator = [this]() { onOpenConnectionCalculator(); };
    callbacks.modelMember = [this](int memberId) { return connectionModelMember(memberId); };
    callbacks.stateInputs = connectionStateInputsFactory();   // C0: contexto do modelo, E do aco e comparacao com o requerido
    callbacks.stateChanged = [this](const Structura::App::Services::ConnectionState &state) { m_connectionStates.insert(state.connectionId, state); };
    // Pede ao usuario a barra de apoio entre as que chegam ao no (exceto a propria), destacando-a no modelo enquanto escolhe.
    // Retorna false se cancelado.
    auto chooseSupport = [this](NodeConnection &connection, const SceneController::BarInfo &beamBar, int nodeId) -> bool { return chooseSupportOn(connection, beamBar, nodeId); };
    callbacks.chooseSupport = [this, chooseSupport](NodeConnection &connection) -> bool {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == connection.memberId) {
                return chooseSupport(connection, bar, connection.nodeId);
            }
        }
        return false;
    };
    callbacks.create = [this](int catalogType) -> NodeConnection { return createConnectionFlow(catalogType); };

    StateGuard guard(this, tr("Ligações"));
    NodeConnectionsDialog dialog(m_extras.connections, callbacks, this);
    if (m_pendingConnection.startsNewConnection()) {   // tipo 0 (chapa de cisalhamento) e valido: nao usar "type > 0" como sentinela
        const int pendingType = m_pendingConnection.type;
        QTimer::singleShot(0, &dialog, [&dialog, pendingType]() { dialog.startNewConnection(pendingType); });
    }
    const int dialogResult = dialog.exec();
    m_pendingConnection = {};
    if (dialogResult != QDialog::Accepted) {
        return;
    }
    m_extras.connections = dialog.connections();
    if (!m_extras.connections.isEmpty() && m_viewOptionsBar && !m_viewOptionsBar->isChecked(Structura::UI::ViewOptionsBar::kConnections)) {
        m_viewOptionsBar->setChecked(Structura::UI::ViewOptionsBar::kConnections, true);   // mostra as ligacoes recem aplicadas
        applyViewOption(Structura::UI::ViewOptionsBar::kConnections, true);
    }
    syncConnectionVisuals();
    syncSolidVisuals();   // as barras se recuam ate a face do apoio
    showStatusMessage(tr("%1 ligação(ões) gravada(s) no modelo.").arg(m_extras.connections.size()), 5000);
}

Structura::App::ProjectData::NodeConnection MainWindow::createConnectionFlow(int catalogType)
{
    using Structura::App::ProjectData::NodeConnection;
        NodeConnection none;
        const int type = Structura::App::Services::ConnectionCatalog::baseType(catalogType);   // tipologia de calculo das variantes
        const auto selected = m_selectionModel ? m_selectionModel->selectedBars() : QSet<QUuid>();
        QUuid barId;
        for (const auto &bar : m_sceneController->bars()) {
            if (selected.contains(bar.id)) {
                barId = bar.id;
                break;
            }
        }
        if (barId.isNull()) {
            const QString what = Structura::App::Services::ConnectionCatalog::usesBraces(catalogType) ? tr("o banzo (barra principal do nó de treliça)")
                               : type == NodeConnection::kGusset ? tr("a diagonal ou o contraventamento")
                               : type == NodeConnection::kBasePlate ? tr("o pilar")
                               : type == NodeConnection::kTubular ? tr("o banzo (tubo circular)")
                               : type == NodeConnection::kColdFormed ? tr("a barra de perfil formado a frio")
                               : type == NodeConnection::kEndPlate ? tr("a viga que se liga rigidamente ao pilar")
                               : type == NodeConnection::kSplice ? tr("a viga (um dos lados da emenda)")
                                                                 : tr("a viga que se liga ao apoio");
            QMessageBox::information(this, tr("Ligações"), tr("Selecione no modelo %1 e tente novamente.").arg(what));
            return none;
        }
        QHash<QUuid, int> nodeExternal;
        QHash<QUuid, QVector3D> nodePosition;
        for (const auto &node : m_sceneController->nodeInfos()) {
            nodeExternal.insert(node.id, node.externalId);
            nodePosition.insert(node.id, QVector3D(static_cast<float>(node.x), static_cast<float>(node.y), static_cast<float>(node.z)));
        }
        auto positionOfNode = [&nodePosition](const QUuid &id) -> std::optional<QVector3D> {
            const auto it = nodePosition.constFind(id);
            return it == nodePosition.constEnd() ? std::nullopt : std::optional<QVector3D>(*it);
        };
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.id != barId) {
                continue;
            }
            const QStringList ends {tr("Início (nó %1)").arg(nodeExternal.value(bar.startNodeId)), tr("Fim (nó %1)").arg(nodeExternal.value(bar.endNodeId))};
            const QString prompt = type == NodeConnection::kBasePlate ? tr("Barra %1: extremidade apoiada na fundação (base do pilar):")
                                 : type == NodeConnection::kTubular ? tr("Barra %1 (banzo): extremidade no nó da ligação:")
                                 : type == NodeConnection::kGusset ? tr("Barra %1 (diagonal): extremidade ligada à chapa de nó:")
                                 : type == NodeConnection::kColdFormed ? tr("Barra %1 (perfil formado a frio): extremidade da ligação:")
                                 : type == NodeConnection::kEndPlate ? tr("Barra %1 (viga): extremidade ligada rigidamente ao pilar:")
                                 : type == NodeConnection::kSplice ? tr("Barra %1: extremidade da emenda:")
                                                                   : tr("Barra %1: extremidade que se liga ao apoio:");
            // o no da extremidade escolhida fica marcado na tela enquanto o usuario decide
            const auto startPos = positionOfNode(bar.startNodeId), endPos = positionOfNode(bar.endNodeId);
            auto highlight = [this, startPos, endPos, &ends](const QString &text) {
                m_sceneController->setNodeHighlight(ends.indexOf(text) == 1 ? endPos : startPos);
            };
            const bool preset = m_pendingConnection.beamId > 0 && m_pendingConnection.beamId == bar.externalId
                && (nodeExternal.value(bar.startNodeId) == m_pendingConnection.nodeId || nodeExternal.value(bar.endNodeId) == m_pendingConnection.nodeId);
            bool atEnd = false;
            if (preset) {
                atEnd = nodeExternal.value(bar.endNodeId) == m_pendingConnection.nodeId;   // extremidade do no escolhido na janela de comportamento requerido
            } else {
                QInputDialog chooser(this);
                chooser.setWindowTitle(tr("Nova ligação"));
                chooser.setLabelText(prompt.arg(bar.externalId));
                chooser.setComboBoxItems(ends);
                chooser.setComboBoxEditable(false);
                highlight(ends.value(0));
                connect(&chooser, &QInputDialog::textValueChanged, this, highlight);
                const bool accepted = chooser.exec() == QDialog::Accepted;
                m_sceneController->setNodeHighlight(std::nullopt);
                if (!accepted) {
                    return none;
                }
                const QString choice = chooser.textValue();
                atEnd = ends.indexOf(choice) == 1;
            }
            const auto section = connectionSectionInfo(bar.sectionId);
            const ConnectionService::BeamInfo beam = connectionBeamInfo(section, bar.externalId);
            const auto defaultSteel = Structura::App::Services::MaterialLibrary::findSteel(m_extras.design.defaultSteel);
            const double plateFy = defaultSteel ? defaultSteel->fy : 250.0, plateFu = defaultSteel ? defaultSteel->fu : 400.0;
            const int nodeId = nodeExternal.value(atEnd ? bar.endNodeId : bar.startNodeId);
            NodeConnection connection;
            const bool trussNode = Structura::App::Services::ConnectionCatalog::usesBraces(catalogType);
            if (type == NodeConnection::kTubular || trussNode) {
                connection = makeBracedConnection(catalogType, bar, nodeId, true);
            } else {
                connection = ConnectionService::makeDefault(catalogType, beam, plateFy, plateFu);
                if (type == NodeConnection::kShearTab || type == NodeConnection::kDoubleAngle || type == NodeConnection::kGusset || type == NodeConnection::kEndPlate
                    || Structura::App::Services::ConnectionCatalog::find(type) != nullptr) {
                    if (!chooseSupportOn(connection, bar, nodeId)) {
                        return none;
                    }
                }
            }
            connection.id = 1;   // o dialogo renumera
            connection.memberId = bar.externalId;
            connection.atEnd = atEnd;
            connection.nodeId = nodeId;
            return connection;
        }
        return none;
}

bool MainWindow::chooseSupportOn(Structura::App::ProjectData::NodeConnection &connection, const Structura::App::SceneBarInfo &beamBar, int nodeId)
{
    using Structura::App::ProjectData::NodeConnection;
        // pedido da janela "Comportamento requerido do no": o apoio ja foi escolhido (o outro elemento do par viga-pilar)
        if (m_pendingConnection.beamId > 0 && m_pendingConnection.beamId == beamBar.externalId && m_pendingConnection.nodeId == nodeId && m_pendingConnection.supportId > 0) {
            attachConnectionToSupport(connection, beamBar, nodeId, m_pendingConnection.supportId);
            return true;
        }
        const auto refs = connectionBarsAtNode(nodeId);
        struct Candidate {
            int memberId {0};
            QUuid barId;
            QString text;
        };
        std::vector<Candidate> candidates;
        const auto sceneBars = m_sceneController->bars();
        for (const auto &r : refs) {
            if (r.memberId == beamBar.externalId) {
                continue;
            }
            QString section;
            for (const auto &bar : sceneBars) {
                if (bar.externalId == r.memberId) {
                    section = connectionSectionInfo(bar.sectionId).name;
                }
            }
            candidates.push_back({r.memberId, r.barId, tr("Barra %1 – %2").arg(r.memberId).arg(section.isEmpty() ? tr("sem seção") : section)});
        }
        if (candidates.empty()) {
            QMessageBox::information(this, tr("Barra de apoio"),
                                     tr("Nenhuma outra barra chega ao nó %1: a ligação fica sem barra de apoio (preencha o apoio à mão).").arg(nodeId));
            attachConnectionToSupport(connection, beamBar, nodeId, 0);
            return true;
        }
        QStringList items;
        for (const auto &c : candidates) {
            items << c.text;
        }
        const QString none = tr("Nenhuma (definir à mão)");
        items << none;
        // a escolha realca a barra no modelo; a selecao original e restaurada ao fechar
        const QSet<QUuid> previous = m_selectionModel ? m_selectionModel->selectedBars() : QSet<QUuid>();
        auto highlight = [this, &candidates](const QString &text) {
            if (!m_selectionModel) {
                return;
            }
            for (const auto &c : candidates) {
                if (c.text == text) {
                    m_selectionModel->selectBars({c.barId});
                    return;
                }
            }
            m_selectionModel->clear();
        };
        QInputDialog chooser(this);
        chooser.setWindowTitle(tr("Barra de apoio da ligação"));
        chooser.setLabelText(tr("Em qual barra a ligação se apoia? (barras que chegam ao nó %1; a escolhida fica destacada no modelo)").arg(nodeId));
        chooser.setComboBoxItems(items);
        chooser.setComboBoxEditable(false);
        highlight(items.value(0));
        connect(&chooser, &QInputDialog::textValueChanged, this, highlight);
        const bool accepted = chooser.exec() == QDialog::Accepted;
        const QString choice = chooser.textValue();
        if (m_selectionModel) {
            m_selectionModel->selectBars(QVector<QUuid>(previous.begin(), previous.end()));
        }
        if (!accepted) {
            return false;
        }
        int memberId = 0;
        for (const auto &c : candidates) {
            if (c.text == choice) {
                memberId = c.memberId;
            }
        }
        attachConnectionToSupport(connection, beamBar, nodeId, memberId);
        return true;
}

std::vector<MainWindow::ConnectionEndRef> MainWindow::connectionBarsAtNode(int nodeExternalId) const
{
QHash<QUuid, std::array<double, 3>> pos;
QUuid nodeUuid;
for (const auto &node : m_sceneController->nodeInfos()) {
    pos.insert(node.id, {node.x, node.y, node.z});
    if (node.externalId == nodeExternalId) {
        nodeUuid = node.id;
    }
}
std::vector<ConnectionEndRef> list;
if (nodeUuid.isNull()) {
    return list;
}
const auto origin = pos.value(nodeUuid);
for (const auto &bar : m_sceneController->bars()) {
    if (bar.startNodeId != nodeUuid && bar.endNodeId != nodeUuid) {
        continue;
    }
    ConnectionEndRef ref;
    ref.memberId = bar.externalId;
    ref.barId = bar.id;
    ref.atEnd = bar.endNodeId == nodeUuid;
    const auto other = pos.value(ref.atEnd ? bar.startNodeId : bar.endNodeId);
    ref.dx = other[0] - origin[0];
    ref.dy = other[1] - origin[1];
    ref.dz = other[2] - origin[2];
    list.push_back(ref);
}
return list;
}

Structura::App::ProjectData::SectionInfo MainWindow::connectionSectionInfo(const QUuid &sectionId) const
{
for (const auto &section : m_sections) {
    if (section.uuid == sectionId) {
        return section;
    }
}
return {};
}

std::optional<std::array<std::array<double, 3>, 3>> MainWindow::connectionBarAxes(const SceneController::BarInfo &bar) const
{
QHash<QUuid, std::array<double, 3>> pos;
for (const auto &node : m_sceneController->nodeInfos()) {
    pos.insert(node.id, {node.x, node.y, node.z});
}
const auto a = pos.constFind(bar.startNodeId), b = pos.constFind(bar.endNodeId);
if (a == pos.constEnd() || b == pos.constEnd()) {
    return std::nullopt;
}
std::optional<std::array<double, 3>> kPoint;
if (const auto *model = m_sceneController->findBar(bar.id)) {
    if (model->hasKPoint()) {
        const auto &k = *model->kPoint();
        kPoint = std::array<double, 3> {k.x(), k.y(), k.z()};
    }
}
double rotation = 0.0;
for (const auto &p : m_extras.placements) {
    if (p.memberId == bar.externalId) {
        rotation = p.rotationDeg;
    }
}
Structura::Geometry::DefaultLocalAxisProvider provider;
const auto lcs = Structura::Geometry::rotatedAboutX(provider.computeLCS(*a, *b, kPoint), rotation);
return std::array<std::array<double, 3>, 3> {lcs.xPrime, lcs.yPrime, lcs.zPrime};
}

std::optional<ConnectionService::BeamInfo> MainWindow::connectionModelMember(int memberId) const
{
    for (const auto &bar : m_sceneController->bars()) {
        if (bar.externalId == memberId) {
            return connectionBeamInfo(connectionSectionInfo(bar.sectionId), memberId);
        }
    }
    return std::nullopt;
}

void MainWindow::warnConnectionModelDivergences()
{
    QStringList lines;
    int affected = 0;
    for (const auto &c : m_extras.connections) {
        const auto divergences = ConnectionService::modelDivergences(c, [this](int memberId) { return connectionModelMember(memberId); });
        if (divergences.isEmpty()) {
            continue;
        }
        ++affected;
        if (lines.size() < 12) {
            lines << tr("Ligação %1 (nó %2, viga %3): %4").arg(c.id).arg(c.nodeId).arg(c.memberId).arg(divergences.first().message() + (divergences.size() > 1 ? tr(" (+%1)").arg(divergences.size() - 1) : QString()));
        }
    }
    // aco padrao nao declarado: as ligacoes sao comparadas com o MR250 inicial (so aviso; nada bloqueia)
    const bool steelUndeclared = !m_extras.connections.isEmpty() && !m_extras.design.defaultSteelDeclared;
    if (affected == 0 && steelUndeclared) {
        showStatusMessage(tr("O projeto não declara o aço padrão: as ligações usam %1 (valor inicial).").arg(m_extras.design.defaultSteel), 15000);
        auto *note = new QMessageBox(QMessageBox::Information, tr("Ligações"),
                                     tr("Este projeto não declara o aço padrão (DEFAULT_STEEL). As ligações usam %1 (valor inicial) como aço das barras sem aço próprio. "
                                        "Nada foi bloqueado; declare o aço em Dimensionamento > Configurações para que o valor passe a fazer parte do projeto.").arg(m_extras.design.defaultSteel),
                                     QMessageBox::Ok, this);
        note->setAttribute(Qt::WA_DeleteOnClose);
        note->open();
        return;
    }
    if (affected == 0) {
        return;
    }
    showStatusMessage(tr("%1 ligação(ões) com dimensões ou aço gravados diferentes do modelo.").arg(affected), 15000);
    // nao modal (open): nao bloqueia a abertura nem a automacao; nada e corrigido
    auto *box = new QMessageBox(QMessageBox::Warning, tr("Ligações"),
                                tr("%1 ligação(ões) gravada(s) neste projeto têm dimensões ou aço (fy/fu) da viga ou do apoio diferentes da seção e do aço atuais no modelo. Os dados gravados foram mantidos, "
                                   "sem correção; abra \"Ligações\" para ver e decidir.%3\n\n%2").arg(affected).arg(lines.join(QLatin1Char('\n'))).arg(steelUndeclared ? tr(" O projeto também não declara o aço padrão: as ligações usam %1 (valor inicial).").arg(m_extras.design.defaultSteel) : QString()),
                                QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

ConnectionService::BeamInfo MainWindow::connectionBeamInfo(const Structura::App::ProjectData::SectionInfo &section, int memberId) const
{
ConnectionService::BeamInfo beam;
beam.name = section.name;
beam.family = section.family;
beam.geometry = section.geometry;
beam.area = section.area;
beam.depth = section.geometry.value(QStringLiteral("d"), section.geometry.value(QStringLiteral("D"), 0.0));
beam.bf = section.geometry.value(QStringLiteral("bf"), section.geometry.value(QStringLiteral("b"), 0.0));
beam.tw = section.geometry.value(QStringLiteral("tw"), section.geometry.value(QStringLiteral("t"), 0.0));   // sem tw/t: 0 = nao informado (nao 6 mm)
beam.tf = section.geometry.value(QStringLiteral("tf"), section.geometry.value(QStringLiteral("t"), 0.0));   // sem tf/t: 0 = nao informado (nao 10 mm)
const auto params = m_extras.design.paramsFor(memberId);
const auto steel = Structura::App::Services::MaterialLibrary::findSteel(params.steel.isEmpty() ? m_extras.design.defaultSteel : params.steel);
if (steel) {
    beam.fy = steel->fy;
    beam.fu = steel->fu;
    beam.steelOrigin = params.steel.isEmpty() ? tr("padrão do projeto: %1").arg(steel->name) : tr("aço da barra: %1").arg(steel->name);
}
return beam;
}

void MainWindow::attachConnectionToSupport(Structura::App::ProjectData::NodeConnection &connection, const SceneController::BarInfo &beamBar, int nodeId,
                                           int supportMemberId) const
{
auto &v = connection.values;
v.remove(QStringLiteral("supMember"));
v.remove(QStringLiteral("supType"));
v.remove(QStringLiteral("skew"));
if (supportMemberId <= 0) {
    return;
}
const auto refs = connectionBarsAtNode(nodeId);
const ConnectionEndRef *beamRef = nullptr, *supRef = nullptr;
for (const auto &r : refs) {
    if (r.memberId == beamBar.externalId) {
        beamRef = &r;
    }
    if (r.memberId == supportMemberId) {
        supRef = &r;
    }
}
if (!beamRef || !supRef) {
    return;
}
auto unit = [](const ConnectionEndRef &r) {
    const double l = std::max(std::sqrt(r.dx * r.dx + r.dy * r.dy + r.dz * r.dz), 1e-12);
    return std::array<double, 3> {r.dx / l, r.dy / l, r.dz / l};
};
const auto s = unit(*beamRef);   // do no para dentro da viga
SceneController::BarInfo supBar;
Structura::App::ProjectData::SectionInfo section;
for (const auto &bar : m_sceneController->bars()) {
    if (bar.externalId == supportMemberId) {
        supBar = bar;
        section = connectionSectionInfo(bar.sectionId);
    }
}
const auto axes = connectionBarAxes(supBar);
if (!axes) {
    return;
}
const auto &y = (*axes)[1], &z = (*axes)[2];
const double ay = std::abs(s[0] * y[0] + s[1] * y[1] + s[2] * y[2]);
const double az = std::abs(s[0] * z[0] + s[1] * z[1] + s[2] * z[2]);
const bool onFlange = ay >= az;   // a viga chega pela direcao da altura do perfil: face externa da mesa
// inclinacao da viga (banzo de tesoura) em relacao a normal da face do apoio (mesa: eixo y do apoio; alma: eixo z)
{
    const double skew = ConnectionService::skewDegrees({s[0], s[1], s[2]}, onFlange ? y : z);
    if (skew > 0.5 && skew < 89.0) {
        v[QStringLiteral("skew")] = std::round(skew * 10.0) / 10.0;
    }
}
const auto &g = section.geometry;
const double d = g.value(QStringLiteral("d"), g.value(QStringLiteral("D"), 0.0));
const double bf = g.value(QStringLiteral("bf"), g.value(QStringLiteral("b"), 0.0));
const double tf = g.value(QStringLiteral("tf"), g.value(QStringLiteral("t"), 0.0));
const double tw = g.value(QStringLiteral("tw"), g.value(QStringLiteral("t"), 0.0));
// o apoio continua do outro lado do no?
const auto supportDir = unit(*supRef);
bool continues = false;
for (const auto &r : refs) {
    if (r.memberId == supportMemberId || r.memberId == beamBar.externalId) {
        continue;
    }
    const auto u = unit(r);
    continues = continues || (u[0] * supportDir[0] + u[1] * supportDir[1] + u[2] * supportDir[2]) < -0.985;
}
const auto info = connectionBeamInfo(section, supportMemberId);
storeNodeMembers(connection);
v[QStringLiteral("supMember")] = supportMemberId;
v[QStringLiteral("supD")] = d;
v[QStringLiteral("supBf")] = bf;
v[QStringLiteral("supTf")] = tf;
v[QStringLiteral("supTw")] = tw;
v[QStringLiteral("supR")] = g.value(QStringLiteral("r"), g.value(QStringLiteral("r1"), 0.0));
v[QStringLiteral("supEnd")] = continues ? 0.0 : 1.0;
v[QStringLiteral("supFy")] = info.fy;
v[QStringLiteral("supFu")] = info.fu;
// as verificacoes locais (mesa/alma) so existem para perfis I/H; a FAMILIA decide (F6), nunca a presenca das chaves tf/tw (U, caixao, T e duplo U tambem as tem).
// Apoio que nao e I/H nao recebe supType: com barra vinculada a verificacao fica NAO VERIFICAVEL (ConnectionService::contextViolations).
const auto supportClass = ConnectionService::sectionClass(section.family, g);
if (supportClass == ConnectionService::SectionClass::IHSymmetric || supportClass == ConnectionService::SectionClass::IRolled) {
    v[QStringLiteral("supType")] = onFlange ? 1.0 : 2.0;
    v[QStringLiteral("supOffset")] = onFlange ? d / 2.0 : tw / 2.0;
    v[QStringLiteral("supT")] = onFlange ? tf : tw;
} else {
    v[QStringLiteral("supOffset")] = onFlange ? d / 2.0 : bf / 2.0;
    v[QStringLiteral("supT")] = tf;   // sem tf informado: 0 (NAO VERIFICAVEL); nunca 10 mm presumido
}
}

Structura::App::ProjectData::NodeConnection MainWindow::makeBracedConnection(int catalogType, const SceneController::BarInfo &bar, int nodeId, bool announce)
{
    using Structura::App::ProjectData::NodeConnection;
    const int type = Structura::App::Services::ConnectionCatalog::baseType(catalogType);
    const bool trussNode = Structura::App::Services::ConnectionCatalog::usesBraces(catalogType);
    const auto section = connectionSectionInfo(bar.sectionId);
    const ConnectionService::BeamInfo beam = connectionBeamInfo(section, bar.externalId);
    const auto defaultSteel = Structura::App::Services::MaterialLibrary::findSteel(m_extras.design.defaultSteel);
    const double plateFy = defaultSteel ? defaultSteel->fy : 250.0, plateFu = defaultSteel ? defaultSteel->fu : 400.0;
    NodeConnection connection;
    Q_UNUSED(type)
    // diagonais: barras que chegam ao no e nao sao a continuacao do banzo
    const auto refs = connectionBarsAtNode(nodeId);
    const auto sceneBars = m_sceneController->bars();
    const ConnectionEndRef *chordRef = nullptr;
    for (const auto &r : refs) {
        if (r.memberId == bar.externalId) {
            chordRef = &r;
        }
    }
    QVector<ConnectionService::BraceInfo> braces;
    std::array<double, 3> firstSide {0, 0, 0};
    if (chordRef) {
        const double cl = std::sqrt(chordRef->dx * chordRef->dx + chordRef->dy * chordRef->dy + chordRef->dz * chordRef->dz);
        const std::array<double, 3> axis {chordRef->dx / cl, chordRef->dy / cl, chordRef->dz / cl};
        for (const auto &r : refs) {
            if (r.memberId == bar.externalId) {
                continue;
            }
            const double l = std::sqrt(r.dx * r.dx + r.dy * r.dy + r.dz * r.dz);
            const double dot = (r.dx * axis[0] + r.dy * axis[1] + r.dz * axis[2]) / l;
            if (std::abs(dot) > 0.985) {
                continue;   // continuacao do banzo
            }
            ConnectionService::BraceInfo brace;
            brace.memberId = r.memberId;
            brace.atEnd = r.atEnd;
            brace.angleDeg = std::acos(std::min(1.0, std::abs(dot))) * 180.0 / 3.14159265358979;
            brace.alongChord = dot > 0.0;
            // lado do banzo em que a diagonal esta (componente perpendicular)
            const std::array<double, 3> perp {r.dx / l - dot * axis[0], r.dy / l - dot * axis[1], r.dz / l - dot * axis[2]};
            if (braces.isEmpty()) {
                firstSide = perp;
            } else {
                brace.sameSideAsFirst = (perp[0] * firstSide[0] + perp[1] * firstSide[1] + perp[2] * firstSide[2]) > 0.0;
            }
            for (const auto &b2 : sceneBars) {
                if (b2.externalId == r.memberId) {
                    const auto sec = connectionSectionInfo(b2.sectionId);
                    brace.d = sec.geometry.value(QStringLiteral("D"), sec.geometry.value(QStringLiteral("d"), 0.0));
                    brace.family = sec.family;
                    brace.t = sec.geometry.value(QStringLiteral("t"), 0.0);   // sem "t" na secao nao ha espessura presumida (4 mm): a diagonal fica sem dado
                    const auto info = connectionBeamInfo(sec, r.memberId);
                    brace.fy = info.fy;
                    brace.fu = info.fu;
                    brace.area = info.area;
                    const auto &g = sec.geometry;
                    brace.legB = g.value(QStringLiteral("b"), std::max(g.value(QStringLiteral("bf"), 0.0), g.value(QStringLiteral("d"), 0.0) > 0.0 && !g.contains(QStringLiteral("bf")) ? g.value(QStringLiteral("d"), 0.0) : 0.0));
                    brace.legT = g.value(QStringLiteral("t"), g.value(QStringLiteral("tf"), 0.0));
                    if (brace.legB > 0.0 && brace.legT > 0.0) {
                        // cantoneira: distancia do centroide a face da aba ligada
                        brace.ec = (brace.legB * brace.legB + brace.legB * brace.legT - brace.legT * brace.legT) / (2.0 * (2.0 * brace.legB - brace.legT));
                    }
                }
            }
            braces.append(brace);
            if (braces.size() == (trussNode ? 3 : 2)) {
                break;
            }
        }
    }
    if (trussNode) {
        connection = Structura::App::Services::ConnectionCatalog::makeDefaultWithBraces(catalogType, beam, plateFy, plateFu, braces);
        if (announce && braces.isEmpty()) {
            QMessageBox::information(this, tr("Nó de treliça"),
                                     tr("Nenhuma outra barra chega a este nó além do banzo; os dados das barras foram preenchidos com valores padrão e podem ser editados."));
        }
    } else {
    connection = ConnectionService::makeTubular(beam, braces);
    if (catalogType != type) {
        // variante tubular do catalogo: aplica os valores da variante sobre os das diagonais encontradas
        const auto variant = ConnectionService::makeDefault(catalogType, beam, plateFy, plateFu);
        for (const auto *entry = Structura::App::Services::ConnectionCatalog::find(catalogType); entry;) {
            for (auto it = entry->preset.constBegin(); it != entry->preset.constEnd(); ++it) {
                connection.values[it.key()] = it.value();
            }
            break;
        }
        (void)variant;
        connection.type = catalogType;
    }
    connection.values["br1"] = braces.size() > 0 ? braces[0].memberId : 0;
    connection.values["br1End"] = braces.size() > 0 && braces[0].atEnd ? 1.0 : 0.0;
    connection.values["br2"] = braces.size() > 1 ? braces[1].memberId : 0;
    connection.values["br2End"] = braces.size() > 1 && braces[1].atEnd ? 1.0 : 0.0;
    if (announce && braces.isEmpty()) {
        QMessageBox::information(this, tr("Ligação tubular"),
                                 tr("Nenhuma diagonal chega a este nó além do banzo; os dados da diagonal foram preenchidos com valores padrão e podem ser editados."));
    }
    }
    connection.id = 1;
    connection.memberId = bar.externalId;
    connection.nodeId = nodeId;
    return connection;
}

void MainWindow::onOpenConnectionCalculator()
{
    if (!m_sceneController) {
        return;
    }
    Structura::UI::ConnectionDialog dialog([this](bool atEnd) {
        Structura::UI::EndForceEnvelope env;
        if (!m_selectionModel) {
            return env;
        }
        int memberId = 0;
        const auto selected = m_selectionModel->selectedBars();
        for (const auto &bar : m_sceneController->bars()) {
            if (selected.contains(bar.id)) {
                memberId = bar.externalId;
                break;
            }
        }
        if (memberId == 0) {
            return env;
        }
        DesignRunData run;
        if (!buildDesignRun(run)) {
            return env;
        }
        env = Structura::UI::envelopeAt(run, memberId, atEnd);
        env.label = QObject::tr("Barra %1, %2").arg(memberId).arg(atEnd ? QObject::tr("extremidade final") : QObject::tr("extremidade inicial"));
        return env;
    }, this);
    dialog.exec();
}

void MainWindow::storeNodeMembers(Structura::App::ProjectData::NodeConnection &connection) const
{
    auto &v = connection.values;
    for (int i = 0; i < 16; ++i) {
        v.remove(QStringLiteral("nm%1").arg(i));
        v.remove(QStringLiteral("ne%1").arg(i));
    }
    v.remove(QStringLiteral("nmCount"));
    if (!m_sceneController) {
        return;
    }
    QUuid nodeUuid;
    for (const auto &node : m_sceneController->nodeInfos()) {
        if (node.externalId == connection.nodeId) {
            nodeUuid = node.id;
        }
    }
    if (nodeUuid.isNull()) {
        return;
    }
    int count = 0;
    for (const auto &bar : m_sceneController->bars()) {
        if ((bar.startNodeId != nodeUuid && bar.endNodeId != nodeUuid) || count >= 16) {
            continue;
        }
        v[QStringLiteral("nm%1").arg(count)] = bar.externalId;
        v[QStringLiteral("ne%1").arg(count)] = bar.endNodeId == nodeUuid ? 1.0 : 0.0;
        ++count;
    }
    v[QStringLiteral("nmCount")] = count;
}

void MainWindow::refreshConnectionNodeMembers()
{
    for (auto &connection : m_extras.connections) {
        storeNodeMembers(connection);
    }
}

namespace {

/// A tipologia (id do catalogo ou legado) apoia-se em outra barra (face de mesa/alma), como as ligacoes viga-apoio, as chapas de no e as rigidas.
bool connectionUsesSupport(const Structura::App::ProjectData::NodeConnection &c)
{
    using Structura::App::ProjectData::NodeConnection;
    using Structura::App::Services::ConnectionCatalog;
    const int base = ConnectionCatalog::baseType(c.type);
    const auto *entry = ConnectionCatalog::find(c.type);
    return base == NodeConnection::kShearTab || base == NodeConnection::kDoubleAngle || base == NodeConnection::kGusset || base == NodeConnection::kEndPlate
        || (entry && entry->usesSupport);
}

/// Chaves da ligacao que descrevem o apoio, as barras do no e (nas trelicas) as diagonais: recalculadas para o novo no em vez de copiadas.
bool isNodeDerivedKey(const QString &key, bool braced)
{
    static const QRegularExpression pattern(QStringLiteral("^(nm|ne)\\d+$"));
    static const QRegularExpression braces(QStringLiteral("^br\\d+(End)?$"));
    return key.startsWith(QStringLiteral("sup")) || key == QStringLiteral("nmCount") || pattern.match(key).hasMatch() || (braced && braces.match(key).hasMatch());
}

} // namespace

void MainWindow::onCopyConnections()
{
    using Structura::App::ProjectData::NodeConnection;
    using Structura::App::Services::ConnectionCatalog;
    if (!m_sceneController || !m_selectionModel) {
        return;
    }
    if (m_extras.connections.isEmpty()) {
        QMessageBox::information(this, tr("Copiar ligações"), tr("Não há ligações no modelo. Crie a ligação de origem em “Ligações” e tente novamente."));
        return;
    }

    auto describe = [this](const NodeConnection &c) {
        return tr("%1 — nó %2, viga %3 (%4)").arg(ConnectionService::typeName(c.type)).arg(c.nodeId).arg(c.memberId).arg(c.atEnd ? tr("fim") : tr("início"));
    };
    auto barByMember = [this](int memberId) -> std::optional<SceneController::BarInfo> {
        for (const auto &bar : m_sceneController->bars()) {
            if (bar.externalId == memberId) {
                return bar;
            }
        }
        return std::nullopt;
    };
    auto unitOf = [](const ConnectionEndRef &r) {
        const double l = std::max(std::sqrt(r.dx * r.dx + r.dy * r.dy + r.dz * r.dz), 1e-12);
        return std::array<double, 3> {r.dx / l, r.dy / l, r.dz / l};
    };
    auto dotOf = [](const std::array<double, 3> &a, const std::array<double, 3> &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    // 0 = mesmo perfil; 0.5 = mesma familia; 2 = outro
    auto sectionScore = [this](const QUuid &a, const QUuid &b) {
        if (a == b) {
            return 0.0;
        }
        const auto sa = connectionSectionInfo(a), sb = connectionSectionInfo(b);
        if (sa.name == sb.name) {
            return 0.0;
        }
        return sa.family == sb.family ? 0.5 : 2.0;
    };
    // pergunta quais das possibilidades copiar (marcadas as de melhor correspondencia); devolve os indices escolhidos
    auto pickCandidates = [this](const QString &title, const QStringList &items, const QVector<bool> &checked) -> QVector<int> {
        QDialog dialog(this);
        dialog.setWindowTitle(title);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(new QLabel(tr("Há mais de uma possibilidade de correspondência neste nó. Marque as ligações a copiar:")));
        auto *list = new QListWidget;
        for (int i = 0; i < items.size(); ++i) {
            auto *item = new QListWidgetItem(items.at(i), list);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(checked.value(i) ? Qt::Checked : Qt::Unchecked);
        }
        layout->addWidget(list);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        QVector<int> chosen;
        if (dialog.exec() == QDialog::Accepted) {
            for (int i = 0; i < list->count(); ++i) {
                if (list->item(i)->checkState() == Qt::Checked) {
                    chosen.append(i);
                }
            }
        }
        return chosen;
    };

    // ---- ligacao de origem (clicada no modelo) -----------------------------------------------------------------------------------
    NodeConnection source;
    std::optional<SceneController::BarInfo> sourceBar;
    bool braced = false;               // nó de treliça ou ligação tubular: banzo + diagonais
    bool supportRequired = false;      // a origem se apoia numa barra definida
    const auto defaultSteel = Structura::App::Services::MaterialLibrary::findSteel(m_extras.design.defaultSteel);
    const double plateFy = defaultSteel ? defaultSteel->fy : 250.0, plateFu = defaultSteel ? defaultSteel->fu : 400.0;

    // ---- copias ja feitas nesta sessao (para nao duplicar) -------------------------------------------------------------------------
    QVector<NodeConnection> made;
    auto taken = [&](int nodeId, int memberId) {
        auto same = [&](const NodeConnection &c) { return c.nodeId == nodeId && c.memberId == memberId; };
        return std::any_of(m_extras.connections.cbegin(), m_extras.connections.cend(), same) || std::any_of(made.cbegin(), made.cend(), same);
    };

    // Parametros: o que o usuario definiu na origem (parafusos, chapas, soldas, acos) e copiado; o que a origem tem apenas como valor padrao
    // derivado do perfil/diagonais (dimensoes do perfil, angulos) e refeito para a viga/no de destino.
    auto mergeParameters = [&](const NodeConnection &sourceDefault, const NodeConnection &targetDefault) {
        NodeConnection copy = targetDefault;
        copy.type = source.type;
        copy.grade = source.grade;
        for (auto it = source.values.constBegin(); it != source.values.constEnd(); ++it) {
            if (isNodeDerivedKey(it.key(), braced)) {
                continue;
            }
            const bool derived = sourceDefault.values.contains(it.key()) && std::abs(sourceDefault.values.value(it.key()) - it.value()) < 1e-9
                                 && targetDefault.values.contains(it.key());
            copy.values[it.key()] = derived ? targetDefault.values.value(it.key()) : it.value();
        }
        for (auto it = copy.values.begin(); it != copy.values.end();) {
            it = (isNodeDerivedKey(it.key(), braced) && !targetDefault.values.contains(it.key())) ? copy.values.erase(it) : std::next(it);
        }
        copy.id = 0;
        copy.verified = false;
        copy.eta = 0.0;
        copy.governing.clear();
        return copy;
    };

    // liga viga/extremidade (e a barra de apoio, se houver) no no de destino
    auto buildPair = [&](const SceneController::BarInfo &beam, bool atEnd, int supportId, int nodeId, NodeConnection &out) {
        const auto targetSection = connectionSectionInfo(beam.sectionId);
        const auto sourceSection = connectionSectionInfo(sourceBar ? sourceBar->sectionId : beam.sectionId);
        const auto targetDefault = ConnectionService::makeDefault(source.type, connectionBeamInfo(targetSection, beam.externalId), plateFy, plateFu);
        const auto sourceDefault = ConnectionService::makeDefault(source.type, connectionBeamInfo(sourceSection, source.memberId), plateFy, plateFu);
        NodeConnection copy = mergeParameters(sourceDefault, targetDefault);
        copy.memberId = beam.externalId;
        copy.atEnd = atEnd;
        copy.nodeId = nodeId;
        attachConnectionToSupport(copy, beam, nodeId, supportId);
        storeNodeMembers(copy);
        out = copy;
    };

    // ---- copia para um no: identifica as barras ------------------------------------------------------------------------------------
    auto copyToNode = [&](int nodeId, QString &error) -> QVector<NodeConnection> {
        QVector<NodeConnection> result;
        const auto refs = connectionBarsAtNode(nodeId);
        if (refs.empty()) {
            error = tr("Nenhuma barra chega ao nó %1.").arg(nodeId);
            return result;
        }
        if (!sourceBar) {
            error = tr("A barra da ligação de origem não existe mais.");
            return result;
        }

        if (braced) {
            // banzo: barra do no com o perfil do banzo de origem; diagonais = as demais barras do no que nao continuam o banzo
            std::vector<const ConnectionEndRef *> chords;
            for (const auto &r : refs) {
                const auto bar = barByMember(r.memberId);
                if (bar && sectionScore(bar->sectionId, sourceBar->sectionId) == 0.0 && !taken(nodeId, r.memberId)) {
                    chords.push_back(&r);
                }
            }
            if (chords.empty()) {
                error = tr("Nenhuma barra com o perfil do banzo de origem (%1) chega ao nó %2 sem ligação.").arg(connectionSectionInfo(sourceBar->sectionId).name).arg(nodeId);
                return result;
            }
            const ConnectionEndRef *chord = chords.front();
            if (chords.size() > 1) {
                // dois trechos do mesmo banzo (colineares) equivalem: usa o de mesma extremidade da origem; se nao forem colineares, pergunta
                bool collinear = true;
                for (const auto *c : chords) {
                    collinear = collinear && std::abs(dotOf(unitOf(*c), unitOf(*chords.front()))) > 0.985;
                }
                if (collinear) {
                    for (const auto *c : chords) {
                        if (c->atEnd == source.atEnd) {
                            chord = c;
                            break;
                        }
                    }
                } else {
                    QStringList items;
                    QVector<bool> checked;
                    for (const auto *c : chords) {
                        items << tr("Banzo: barra %1 (%2)").arg(c->memberId).arg(c->atEnd ? tr("fim") : tr("início"));
                        checked << (items.size() == 1);
                    }
                    const QVector<int> chosen = pickCandidates(tr("Banzo do nó %1").arg(nodeId), items, checked);
                    if (chosen.isEmpty()) {
                        error = tr("Nenhum banzo escolhido.");
                        return result;
                    }
                    chord = chords.at(static_cast<std::size_t>(chosen.first()));
                }
            }
            const auto chordBar = barByMember(chord->memberId);
            // diagonais do no (as barras que nao continuam o banzo): sem elas nao ha o que copiar
            const auto axis = unitOf(*chord);
            int braces = 0;
            for (const auto &r : refs) {
                if (r.memberId != chord->memberId && std::abs(dotOf(unitOf(r), axis)) <= 0.985) {
                    ++braces;
                }
            }
            if (!chordBar || braces == 0) {
                error = tr("Nenhuma diagonal chega ao nó %1 além do banzo: não há o que copiar.").arg(nodeId);
                return result;
            }
            const NodeConnection targetDefault = makeBracedConnection(source.type, *chordBar, nodeId, false);
            const NodeConnection sourceDefault = makeBracedConnection(source.type, *sourceBar, source.nodeId, false);
            NodeConnection copy = mergeParameters(sourceDefault, targetDefault);
            copy.memberId = chordBar->externalId;
            copy.atEnd = chord->atEnd;
            copy.nodeId = nodeId;
            storeNodeMembers(copy);
            made.append(copy);
            result.append(copy);
            return result;
        }

        // viga/apoio: pares (viga, extremidade, barra de apoio) pontuados pela semelhanca com a origem
        const auto sourceRefs = connectionBarsAtNode(source.nodeId);
        const ConnectionEndRef *srcBeamRef = nullptr, *srcSupRef = nullptr;
        const int sourceSupport = static_cast<int>(source.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
        for (const auto &r : sourceRefs) {
            if (r.memberId == source.memberId) {
                srcBeamRef = &r;
            }
            if (r.memberId == sourceSupport) {
                srcSupRef = &r;
            }
        }
        const auto sourceSupBar = sourceSupport > 0 ? barByMember(sourceSupport) : std::nullopt;
        double srcCos = 0.0;
        bool srcContinues = false;
        std::array<double, 3> srcSupDir {0, 0, 0};
        if (srcBeamRef && srcSupRef && sourceSupBar) {
            srcSupDir = unitOf(*srcSupRef);
            srcCos = dotOf(unitOf(*srcBeamRef), srcSupDir);
            for (const auto &r : sourceRefs) {
                srcContinues = srcContinues || (r.memberId != sourceSupport && r.memberId != source.memberId && dotOf(unitOf(r), srcSupDir) < -0.985);
            }
        }
        const bool withSupport = supportRequired && srcBeamRef && srcSupRef && sourceSupBar;

        struct Candidate {
            const ConnectionEndRef *beam {nullptr};
            const ConnectionEndRef *support {nullptr};
            double score {0.0};
            double tie {0.0};   // desempate: mesma direcao global do apoio de origem (trechos do mesmo pilar)
        };
        std::vector<Candidate> candidates;
        for (const auto &b : refs) {
            const auto beamBar = barByMember(b.memberId);
            if (!beamBar || taken(nodeId, b.memberId)) {
                continue;
            }
            const double beamScore = sectionScore(beamBar->sectionId, sourceBar->sectionId);
            if (!withSupport) {
                candidates.push_back({&b, nullptr, beamScore + (b.atEnd == source.atEnd ? 0.0 : 0.1), 0.0});
                continue;
            }
            for (const auto &s : refs) {
                if (s.memberId == b.memberId) {
                    continue;
                }
                const auto supBar = barByMember(s.memberId);
                if (!supBar) {
                    continue;
                }
                const double cosBS = dotOf(unitOf(b), unitOf(s));
                if (std::abs(cosBS) > 0.985) {
                    continue;   // a viga nao pode ser prolongamento do apoio
                }
                bool continues = false;
                for (const auto &r : refs) {
                    continues = continues || (r.memberId != s.memberId && r.memberId != b.memberId && dotOf(unitOf(r), unitOf(s)) < -0.985);
                }
                const double score = beamScore + sectionScore(supBar->sectionId, sourceSupBar->sectionId) + std::abs(cosBS - srcCos) + (continues == srcContinues ? 0.0 : 1.0);
                candidates.push_back({&b, &s, score, dotOf(unitOf(s), srcSupDir)});
            }
        }
        if (candidates.empty()) {
            error = tr("Nenhuma viga sem ligação chega ao nó %1.").arg(nodeId);
            return result;
        }
        // melhor candidato por viga (os trechos de um mesmo pilar contam como um so apoio: vence o de mesma direcao do apoio de origem)
        std::sort(candidates.begin(), candidates.end(), [](const Candidate &x, const Candidate &y) {
            return x.score != y.score ? x.score < y.score : x.tie > y.tie;
        });
        std::vector<Candidate> perBeam;
        for (const auto &c : candidates) {
            if (std::none_of(perBeam.begin(), perBeam.end(), [&](const Candidate &p) { return p.beam->memberId == c.beam->memberId; })) {
                perBeam.push_back(c);
            }
        }
        const double best = perBeam.front().score;
        std::vector<Candidate> chosen;
        if (perBeam.size() == 1 || perBeam[1].score - best > 1e-9) {
            chosen.push_back(perBeam.front());   // correspondencia unica: copia direto
        } else {
            QStringList items;
            QVector<bool> checked;
            for (const auto &c : perBeam) {
                items << (c.support ? tr("Viga %1 (%2), apoiada na barra %3").arg(c.beam->memberId).arg(c.beam->atEnd ? tr("fim") : tr("início")).arg(c.support->memberId)
                                    : tr("Viga %1 (%2)").arg(c.beam->memberId).arg(c.beam->atEnd ? tr("fim") : tr("início")));
                checked << (c.score - best <= 1e-9);
            }
            const QVector<int> picked = pickCandidates(tr("Ligações do nó %1").arg(nodeId), items, checked);
            if (picked.isEmpty()) {
                error = tr("Nenhuma ligação escolhida para o nó %1.").arg(nodeId);
                return result;
            }
            for (const int i : picked) {
                chosen.push_back(perBeam[static_cast<std::size_t>(i)]);
            }
        }
        for (const auto &c : chosen) {
            const auto beamBar = barByMember(c.beam->memberId);
            NodeConnection copy;
            buildPair(*beamBar, c.beam->atEnd, c.support ? c.support->memberId : 0, nodeId, copy);
            made.append(copy);
            result.append(copy);
        }
        return result;
    };

    Structura::UI::ConnectionCopyPanel::Callbacks callbacks;
    callbacks.selectedMembers = [this]() {
        QVector<int> ids;
        const auto selected = m_selectionModel->selectedBars();
        for (const auto &bar : m_sceneController->bars()) {
            if (selected.contains(bar.id)) {
                ids.append(bar.externalId);
            }
        }
        return ids;
    };
    callbacks.selectedNodes = [this]() {
        QVector<int> ids;
        const auto selected = m_selectionModel->selectedNodes();
        for (const auto &node : m_sceneController->nodeInfos()) {
            if (selected.contains(node.id)) {
                ids.append(node.externalId);
            }
        }
        return ids;
    };
    callbacks.chooseSource = [&](int memberId, QString &error) -> std::optional<QString> {
        QVector<int> rows;
        for (int i = 0; i < m_extras.connections.size(); ++i) {
            if (m_extras.connections.at(i).memberId == memberId) {
                rows.append(i);
            }
        }
        if (rows.isEmpty()) {
            error = tr("A barra %1 não tem ligação. Clique em uma barra que tenha a ligação a copiar.").arg(memberId);
            return std::nullopt;
        }
        int row = rows.first();
        if (rows.size() > 1) {   // ligacoes nas duas extremidades da viga: pergunta qual
            QStringList items;
            for (const int i : rows) {
                items << describe(m_extras.connections.at(i));
            }
            bool ok = false;
            const QString choice = QInputDialog::getItem(this, tr("Copiar ligação"), tr("A barra %1 tem mais de uma ligação. Qual copiar?").arg(memberId), items, 0, false, &ok);
            if (!ok) {
                error = tr("Origem não escolhida: clique na barra novamente.");
                return std::nullopt;
            }
            row = rows.at(std::max(0, static_cast<int>(items.indexOf(choice))));
        }
        source = m_extras.connections.at(row);
        sourceBar = barByMember(source.memberId);
        braced = ConnectionCatalog::usesBraces(source.type) || ConnectionCatalog::baseType(source.type) == NodeConnection::kTubular;
        supportRequired = !braced && connectionUsesSupport(source) && source.values.value(QStringLiteral("supMember"), 0.0) > 0.0;
        QString text = describe(source);
        if (sourceBar) {
            text += tr(" — perfil %1").arg(connectionSectionInfo(sourceBar->sectionId).name);
        }
        return text;
    };
    callbacks.copyToNode = copyToNode;

    Structura::UI::ConnectionCopyPanel panel(callbacks, this);
    panel.move(mapToGlobal(QPoint(40, 140)));
    // enquanto a janela esta aberta, clicar numa barra escolhe a origem e clicar num no recebe a copia
    connect(m_selectionModel, &Structura::SelectionModel::selectionChanged, &panel, [this, &panel](const QSet<QUuid> &nodes, const QSet<QUuid> &) {
        panel.onSelectionChanged();
        if (!nodes.isEmpty() && panel.hasSource()) {
            QTimer::singleShot(0, &panel, [this]() { m_selectionModel->clear(); });   // permite clicar no mesmo no de novo
        }
    });
    const QVector<NodeConnection> copies = panel.run();
    if (copies.isEmpty()) {
        return;
    }

    // ---- grava e verifica com os esforcos dos nos de destino -----------------------------------------------------------------------
    StateGuard guard(this, tr("Copiar ligações"));
    QSet<int> touchedNodes;
    const int firstNew = m_extras.connections.size();
    for (auto copy : copies) {
        copy.id = m_extras.allocateConnectionId();
        copy.values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
        touchedNodes.insert(copy.nodeId);
        m_extras.connections.append(copy);
        Structura::App::Services::ConnectionHistoryService::recordVersion(
            m_extras, copy, Structura::App::Services::ConnectionHistoryService::originReplica(source.id));
    }
    refreshConnectionNodeMembers();

    DesignRunData run;
    const bool haveRun = buildDesignRun(run);   // roda a analise se ainda nao houver resultados
    Structura::App::Services::ConnectionCopyReport copyReport;   // reprovadas / NAO VERIFICAVEIS / sem esforcos, nunca misturadas
    for (int i = 0; i < m_extras.connections.size(); ++i) {
        auto &c = m_extras.connections[i];
        const bool isNew = i >= firstNew;
        if (!isNew && !touchedNodes.contains(c.nodeId)) {
            continue;   // as existentes so sao reverificadas se dividem o no (a barra de apoio soma a demanda das ligacoes do no)
        }
        const auto forces = haveRun ? Structura::UI::connectionForces(run, c, m_extras.connections) : std::nullopt;
        const auto evaluation = ConnectionService::evaluate(c, forces.value_or(ConnectionService::Forces {}), [this](int memberId) { return connectionModelMember(memberId); });
        c.eta = evaluation.maxRatio;
        c.governing = evaluation.governing;
        c.verified = forces.has_value();
        if (!isNew) {
            continue;
        }
        copyReport.add(c, c.verified, evaluation);
    }
    if (m_viewOptionsBar && !m_viewOptionsBar->isChecked(Structura::UI::ViewOptionsBar::kConnections)) {
        m_viewOptionsBar->setChecked(Structura::UI::ViewOptionsBar::kConnections, true);
        applyViewOption(Structura::UI::ViewOptionsBar::kConnections, true);
    }
    syncConnectionVisuals();   // as que nao atendem aparecem em vermelho
    syncSolidVisuals();
    const int failing = copyReport.count(Structura::App::Services::ConnectionCopyReport::Kind::Fails);
    const int notVerifiable = copyReport.count(Structura::App::Services::ConnectionCopyReport::Kind::NotVerifiable);
    QString summary = tr("%1 ligação(ões) copiada(s).").arg(copies.size());
    const QString details = copyReport.details(haveRun);
    if (!details.isEmpty()) {
        summary += QStringLiteral("\n\n") + details;
    }
    QStringList status {tr("%1 ligação(ões) copiada(s)").arg(copies.size())};
    if (failing > 0) {
        status << tr("%1 não atende(m) (em vermelho)").arg(failing);
    }
    if (notVerifiable > 0) {
        status << tr("%1 NÃO VERIFICÁVEL(is)").arg(notVerifiable);
    }
    showStatusMessage(status.join(QStringLiteral("; ")) + QLatin1Char('.'), 8000);
    if (copyReport.needsAttention(haveRun)) {
        QMessageBox::warning(this, tr("Copiar ligações"), summary);
    }
}
