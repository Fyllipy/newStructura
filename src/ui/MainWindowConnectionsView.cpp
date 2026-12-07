#include "app/services/ConnectionCatalog.h"
#include "app/services/TypologyCapabilityService.h"
#include "MainWindow.h"

#include "AxesPanel.h"
#include "ConnectionManagerPanel.h"
#include "ConnectionMarks.h"
#include "SectionPlacementPanel.h"
#include "PlacementController.h"
#include "PlacementOverlay.h"
#include "ViewOptionsBar.h"
#include "viz/postprocessor/PostProcessorRenderer.h"
#include "viz/SceneController.h"
#include "viz/construction/ConstructionScene.h"

#include "app/services/CombinationService.h"
#include "app/services/ConnectionPlacement.h"
#include "app/services/ConnectionSolids.h"
#include "design/Connections.h"
#include "app/services/DesignService.h"
#include "app/services/SectionPlacementService.h"
#include "viz/LocalCoordinateSystem.h"
#include "app/services/SectionPropertiesService.h"
#include <QHash>
#include <vtkCoordinate.h>
#include <vtkNew.h>
#include <vtkRenderer.h>
#include <QLabel>
#include <QRegularExpression>
#include <QVTKOpenGLNativeWidget.h>
#include <QToolButton>

#include <array>

QVector<MainWindow::ConnectionPlacementInfo> MainWindow::connectionPlacements() const
{
    QVector<ConnectionPlacementInfo> result;
    if (!m_sceneController) {
        return result;
    }
    QHash<QUuid, std::array<double, 3>> positionById;
    for (const auto &node : m_sceneController->nodeInfos()) {
        positionById.insert(node.id, {node.x, node.y, node.z});
    }
    const double lengthFactor = Structura::App::Services::SectionPropertiesService::unitFactors(m_materials).second;
    Structura::Geometry::DefaultLocalAxisProvider axisProvider;
    const auto allBars = m_sceneController->bars();
    QHash<int, const SceneController::BarInfo *> barByExt;
    barByExt.reserve(allBars.size());
    for (const auto &bar : allBars) {
        barByExt.insert(bar.externalId, &bar);
    }
    QHash<int, Structura::App::ProjectData::MemberPlacement> placementByMember;
    for (const auto &candidate : m_extras.placements) {
        placementByMember.insert(candidate.memberId, candidate);
    }
    QHash<int, std::optional<Structura::App::Services::ConnectionService::BeamInfo>> memberCache;
    auto cachedMember = [&](int memberId) -> std::optional<Structura::App::Services::ConnectionService::BeamInfo> {
        auto it = memberCache.constFind(memberId);
        if (it != memberCache.constEnd()) {
            return *it;
        }
        const auto info = connectionModelMember(memberId);
        memberCache.insert(memberId, info);
        return info;
    };
    QHash<QUuid, const SectionInfo *> sectionsById;
    for (const auto &section : m_sections) {
        sectionsById.insert(section.uuid, &section);
    }

    // Eixos locais e pontos do eixo da barra (com giro da secao e excentricidade, como no solver e nos solidos)
    struct BarFrame {
        std::array<double, 3> start {}, end {}, x {}, y {}, z {};
        const SectionInfo *section {nullptr};
    };
    auto frameOf = [&](const SceneController::BarInfo &bar) -> std::optional<BarFrame> {
        const auto start = positionById.constFind(bar.startNodeId);
        const auto end = positionById.constFind(bar.endNodeId);
        if (start == positionById.constEnd() || end == positionById.constEnd()) {
            return std::nullopt;
        }
        std::optional<std::array<double, 3>> kPoint;
        if (const auto *model = m_sceneController->findBar(bar.id)) {
            if (model->hasKPoint()) {
                const auto &k = *model->kPoint();
                kPoint = std::array<double, 3> {k.x(), k.y(), k.z()};
            }
        }
        const auto placement = placementByMember.value(bar.externalId);
        const auto lcs = Structura::Geometry::rotatedAboutX(axisProvider.computeLCS(*start, *end, kPoint), placement.rotationDeg);
        BarFrame frame;
        const auto sectionIt = sectionsById.constFind(bar.sectionId);
        frame.section = sectionIt == sectionsById.constEnd() ? nullptr : *sectionIt;
        const auto offset = Structura::App::Services::SectionPlacementService::axisOffset(frame.section, placement);
        for (std::size_t i = 0; i < 3; ++i) {
            const double shift = lcs.yPrime[i] * offset.dy + lcs.zPrime[i] * offset.dz;
            frame.start[i] = (*start)[i] + shift;
            frame.end[i] = (*end)[i] + shift;
        }
        frame.x = lcs.xPrime;
        frame.y = lcs.yPrime;
        frame.z = lcs.zPrime;
        return frame;
    };

    for (int index = 0; index < m_extras.connections.size(); ++index) {
        const auto &connection = m_extras.connections.at(index);
        // Perfil incompatível com a tipologia (F6): sem solido da ligacao e sem recuo das barras (o solido desenharia um perfil I que nao existe no modelo)
        if (!Structura::App::Services::ConnectionService::profileViolations(connection, cachedMember).isEmpty()) {
            continue;
        }
        const SceneController::BarInfo *bar = barByExt.value(connection.memberId, nullptr);
        if (!bar) {
            continue;
        }
        const auto beam = frameOf(*bar);
        if (!beam) {
            continue;
        }
        ConnectionPlacementInfo info;
        info.index = index;
        const double sign = connection.atEnd ? -1.0 : 1.0;   // s aponta do no para dentro da barra
        info.origin = connection.atEnd ? beam->end : beam->start;   // eixo da barra no no (ja com a excentricidade)
        for (std::size_t i = 0; i < 3; ++i) {
            info.s[i] = sign * beam->x[i];
            info.t[i] = beam->y[i];
            info.u[i] = beam->z[i];
        }
        // a barra termina na face do apoio (mais a folga de montagem da chapa de cisalhamento), nao no no
        const bool outsideNode = connection.values.value(QStringLiteral("outside"), 0.0) != 0.0;   // talas / flange fora do no: junta a `outDist` da face
        const bool bearsOnSupport = connection.type == Structura::App::ProjectData::NodeConnection::kShearTab
            || connection.type == Structura::App::ProjectData::NodeConnection::kDoubleAngle
            || connection.type == Structura::App::ProjectData::NodeConnection::kGusset
            || connection.type == Structura::App::ProjectData::NodeConnection::kEndPlate
            || (Structura::App::Services::ConnectionCatalog::find(connection.type) && Structura::App::Services::ConnectionCatalog::find(connection.type)->usesSupport
                && Structura::App::Services::ConnectionCatalog::find(connection.type)->legacyType < 0)
            || Structura::App::Services::ConnectionCatalog::baseType(connection.type) == Structura::App::ProjectData::NodeConnection::kEndPlate
            || Structura::App::Services::ConnectionCatalog::baseType(connection.type) == Structura::App::ProjectData::NodeConnection::kGusset
            || Structura::App::Services::ConnectionCatalog::baseType(connection.type) == Structura::App::ProjectData::NodeConnection::kShearTab
            || Structura::App::Services::ConnectionCatalog::baseType(connection.type) == Structura::App::ProjectData::NodeConnection::kDoubleAngle
            || outsideNode;
        // s = 0 fica na face do apoio: plano da mesa/alma da barra de apoio escolhida, na posicao real dela
        double supportOffset = connection.values.value(QStringLiteral("supOffset"), 0.0) / lengthFactor;
        int supportId = static_cast<int>(connection.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
        if (supportId <= 0 && supportOffset <= 0.0 && bearsOnSupport) {
            // sem barra de apoio escolhida: a ligacao ficava no eixo do no e a viga atravessava o pilar. Usa-se a barra do mesmo no, nao paralela
            // a viga, de maior altura de secao (pilar ou viga principal), para localizar a face de apoio.
            const QUuid nodeId = connection.atEnd ? bar->endNodeId : bar->startNodeId;
            std::vector<Structura::App::Services::SupportCandidate> candidates;
            for (const auto &candidate : allBars) {
                if (candidate.externalId == connection.memberId || (candidate.startNodeId != nodeId && candidate.endNodeId != nodeId)) {
                    continue;
                }
                const auto host = frameOf(candidate);
                if (!host || !host->section) {
                    continue;
                }
                const auto &g = host->section->geometry;
                candidates.push_back({candidate.externalId, host->x, g.value(QStringLiteral("d"), g.value(QStringLiteral("D"), 0.0))});
            }
            supportId = Structura::App::Services::pickSupportAutomatically(info.s, candidates);
        }
        if (supportId > 0) {
            for (const auto &candidate : allBars) {
                if (candidate.externalId != supportId) {
                    continue;
                }
                const auto host = frameOf(candidate);
                if (!host || !host->section) {
                    break;
                }
                const auto &g = host->section->geometry;
                Structura::App::Services::SupportSection support;
                support.axisPoint = host->start;
                support.y = host->y;
                support.z = host->z;
                support.depth = g.value(QStringLiteral("d"), g.value(QStringLiteral("D"), 0.0));
                support.width = g.value(QStringLiteral("bf"), g.value(QStringLiteral("b"), support.depth));
                support.webThickness = g.value(QStringLiteral("tw"), 0.0);
                support.isIShape = g.contains(QStringLiteral("tf")) && g.contains(QStringLiteral("tw"));
                double computed = 0.0;
                if (Structura::App::Services::supportFaceOffset(info.origin, info.s, support, 1.0 / lengthFactor, computed)) {
                    supportOffset = computed;   // viga quase paralela ao apoio: mantem o afastamento gravado
                }
                break;
            }
        }
        for (std::size_t i = 0; i < 3; ++i) {
            info.origin[i] += info.s[i] * supportOffset;
        }
        if (outsideNode && (supportId > 0 || supportOffset > 0.0)) {
            // ligacao fora do no: a junta fica a `outDist` da face do apoio, ao longo da viga (a viga continua ate o apoio)
            const double outDist = connection.values.value(QStringLiteral("outDist"), 0.0) / lengthFactor;
            for (std::size_t i = 0; i < 3; ++i) {
                info.origin[i] += info.s[i] * outDist;
            }
        }
        if (bearsOnSupport && (supportId > 0 || supportOffset > 0.0)) {
            // chapa de cisalhamento: folga de montagem; chapa de extremidade: a viga comeca na face da chapa
            const double setback = connection.type == Structura::App::ProjectData::NodeConnection::kShearTab ? connection.values.value(QStringLiteral("setback"), 0.0)
                                 : connection.type == Structura::App::ProjectData::NodeConnection::kEndPlate ? connection.values.value(QStringLiteral("plateT"), 0.0) : 0.0;
            info.trimMm = std::max(0.0, supportOffset * lengthFactor + setback);
        }
        result.append(info);
    }
    return result;
}

namespace {
using Bar = Structura::UI::ViewOptionsBar;
}

void MainWindow::updateConnectionMarks()
{
    // C5: um selo com SIMBOLO por ligacao sobre o 3D (mesma tabela visual da lista e da legenda); dica, clique e duplo clique
    if (!m_connectionMarks) {
        m_connectionMarks = new Structura::UI::ConnectionMarks(m_vtkWidget);
        connect(m_connectionMarks, &Structura::UI::ConnectionMarks::clicked, this, [this](int id) {
            onConnectionManager();   // abre (ou traz) o gerenciador
            if (m_connectionManagerPanel) {
                m_connectionManagerPanel->selectConnectionId(id);
            }
        });
        connect(m_connectionMarks, &Structura::UI::ConnectionMarks::doubleClicked, this, [this](int id) { openConnectionSheet(id, false); });
        connect(m_sceneController, &SceneController::cameraChanged, this, [this]() { repositionConnectionMarks(); });
    }
    QVector<Structura::UI::ConnectionMarks::Mark> marks;
    const double lengthFactor = Structura::App::Services::SectionPropertiesService::unitFactors(m_materials).second;
    Q_UNUSED(lengthFactor)
    for (const auto &info : connectionPlacements()) {
        const auto &connection = m_extras.connections.at(info.index);
        Structura::UI::ConnectionMarks::Mark mark;
        mark.connectionId = connection.id;
        mark.mechanicalValidated = Structura::App::Services::TypologyCapabilityService::mechanicalModelValidated(connection.type);
        mark.world = QVector3D(static_cast<float>(info.origin[0]), static_cast<float>(info.origin[1]), static_cast<float>(info.origin[2]));
        mark.title = tr("Ligação %1 — %2 (nó %3, viga %4)").arg(connection.id).arg(Structura::App::Services::ConnectionService::typeName(connection.type)).arg(connection.nodeId).arg(connection.memberId);
        const auto it = m_connectionStates.constFind(connection.id);
        if (it != m_connectionStates.constEnd()) {
            mark.state = it.value();
        } else {
            mark.state.connectionId = connection.id;   // sem estado calculado nesta sessao: ○ nao calculado
            mark.state.freshness = Structura::App::Services::Freshness::Current;
        }
        marks.append(mark);
    }
    m_connectionMarks->setMarks(marks);
    m_connectionMarks->setVisibleIds(m_connectionHighlightIds, m_connectionHighlightActive);
    m_connectionMarks->setShown(m_connectionMarksVisible && m_viewOptionsBar && m_viewOptionsBar->isChecked(Bar::kConnections));
    repositionConnectionMarks();
}

void MainWindow::repositionConnectionMarks()
{
    if (!m_connectionMarks || !m_sceneController || !m_sceneController->renderer()) {
        return;
    }
    vtkRenderer *renderer = m_sceneController->renderer();
    const double ratio = m_vtkWidget->devicePixelRatioF();
    const int height = m_sceneController->viewportHeight();
    m_connectionMarks->reposition([renderer, ratio, height](const QVector3D &world) -> std::optional<QPointF> {
        vtkNew<vtkCoordinate> coordinate;
        coordinate->SetCoordinateSystemToWorld();
        coordinate->SetValue(world.x(), world.y(), world.z());
        const double *display = coordinate->GetComputedDoubleDisplayValue(renderer);
        if (!display) {
            return std::nullopt;
        }
        return QPointF(display[0] / ratio, (height - 1 - display[1]) / ratio);
    });
}

void MainWindow::syncConnectionVisuals()
{
    using Structura::App::Services::ConnectionSolids;
    if (!m_sceneController || !m_viewOptionsBar || !m_viewOptionsBar->isChecked(Bar::kConnections)) {
        if (m_connectionLegend) {
            m_connectionLegend->hide();
        }
        if (m_connectionMarks) {
            m_connectionMarks->setShown(false);
        }
        return;
    }
    const double lengthFactor = Structura::App::Services::SectionPropertiesService::unitFactors(m_materials).second;
    // decisao 3: legenda com cor, simbolo e palavra enquanto as ligacoes estao visiveis
    if (!m_connectionLegend) {
        m_connectionLegend = new QLabel(m_vtkWidget);
        m_connectionLegend->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_connectionLegend->setTextFormat(Qt::RichText);
        m_connectionLegend->setStyleSheet(QStringLiteral("QLabel { background: rgba(255,255,255,235); border: 1px solid #cbd4e2; border-radius: 6px; padding: 6px 8px; color: #1e232b; font-size: 11px; }"));
    }
    {
        QString legend = Structura::App::Services::ConnectionStateService::legendHtml();
        if (std::any_of(m_extras.connections.cbegin(), m_extras.connections.cend(), [](const auto &c) { return c.values.value(QStringLiteral("doubler"), 0.0) > 0.0; })) {
            legend += QStringLiteral("<br><span style='color:#dc00dc'>■</span> ") + tr("Reforço de alma: ")
                      + QString::fromUtf8(Structura::Design::Connections::kIndicativeDoublerNote).toHtmlEscaped();
        }
        m_connectionLegend->setText(legend);
    }
    m_connectionLegend->adjustSize();
    m_connectionLegend->move(12, std::max(12, m_vtkWidget->height() - m_connectionLegend->height() - 12));
    m_connectionLegend->setVisible(!m_extras.connections.isEmpty());
    m_connectionLegend->raise();
    ConnectionSolids::Mesh mesh;
    for (const auto &info : connectionPlacements()) {
        const auto &connection = m_extras.connections.at(info.index);
        ConnectionSolids::Frame frame;
        frame.origin = info.origin;
        frame.s = info.s;
        frame.t = info.t;
        frame.u = info.u;
        frame.scale = 1.0 / lengthFactor;
        // CO1: o glifo le o MESMO estado da lista (C0): verde so se resistencia E requerido atendem; ambar se atende a resistencia mas nao ao requerido; vermelho so se reprova;
        // cinza para nao verificavel, nao calculada ou desatualizada. Sem estado calculado nesta sessao, vale o resultado guardado (so resistencia) e nunca verde por presuncao.
        double glyph = 0.0;
        const auto stateIt = m_connectionStates.constFind(connection.id);
        if (stateIt != m_connectionStates.constEnd()) {
            glyph = Structura::App::Services::ConnectionStateService::glyphValue(stateIt.value());
        } else if (!(Structura::App::Services::ConnectionService::resistanceState(connection) == Structura::App::Services::ConnectionService::ResistanceState::Unverifiable || !connection.verified
                     || !Structura::App::Services::ConnectionService::contextViolations(connection, [this](int memberId) { return connectionModelMember(memberId); }).isEmpty())) {
            glyph = std::max(connection.eta, 1e-6);   // so o resultado de resistencia guardado (requerido nao avaliado nesta sessao): escala de aproveitamento de sempre
        }
        if (m_connectionHighlightActive && !m_connectionHighlightIds.contains(connection.id)) {
            glyph = -4.0;   // fora do filtro do gerenciador: apagada (cinza claro)
        }
        ConnectionSolids::append(mesh, ConnectionSolids::build(connection), frame, glyph);
    }
    updateConnectionMarks();
    Structura::Visualization::ConnectionRenderer::Mesh out;
    out.points = std::move(mesh.points);
    out.normals = std::move(mesh.normals);
    out.colors = std::move(mesh.colors);
    out.triangles = std::move(mesh.triangles);
    m_sceneController->setConnectionMesh(out);
}
