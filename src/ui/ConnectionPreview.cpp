#include "ConnectionPreview.h"

#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionSolids.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>

namespace Structura::UI {

using Structura::App::ProjectData::NodeConnection;
using Structura::App::Services::ConnectionService;
using Structura::App::Services::ConnectionSolids;

ConnectionPreview::ConnectionPreview(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(260, 200);
    setToolTip(tr("Arraste para girar · roda do mouse: zoom"));
}

void ConnectionPreview::setConnection(const NodeConnection &connection, double eta)
{
    m_connection = connection;
    m_eta = eta;
    m_has = true;
    update();
}

void ConnectionPreview::setNotice(const QString &text)
{
    if (m_notice != text) {
        m_notice = text;
        update();
    }
}

void ConnectionPreview::setDimensioned2D(bool enabled)
{
    if (m_dimensioned2D != enabled) {
        m_dimensioned2D = enabled;
        update();
    }
}

bool ConnectionPreview::supportsDimensioned2D() const
{
    if (!m_has) {
        return false;
    }
    return m_connection.type == NodeConnection::kShearTab
        || m_connection.type == NodeConnection::kDoubleAngle
        || m_connection.type == NodeConnection::kEndPlate
        || m_connection.type == 147;
}

QStringList ConnectionPreview::dimensionCallouts() const
{
    QStringList out;
    if (!supportsDimensioned2D()) {
        return out;
    }
    const auto &v = m_connection.values;
    auto add = [&](const QString &sym, const QString &key, const QString &unit = QStringLiteral("mm")) {
        if (v.contains(key)) {
            const double val = v.value(key);
            const QString num = std::abs(val - std::round(val)) < 1e-6 ? QString::number(val, 'f', 0) : QString::number(val, 'f', 1);
            out << (unit.isEmpty() ? QStringLiteral("%1 = %2").arg(sym, num) : QStringLiteral("%1 = %2 %3").arg(sym, num, unit));
        }
    };
    if (m_connection.type == NodeConnection::kEndPlate || m_connection.type == 147) {
        add(QStringLiteral("d"), QStringLiteral("beamD"));
        add(QStringLiteral("bp"), QStringLiteral("plateW"));
        add(QStringLiteral("tp"), QStringLiteral("plateT"));
        add(QStringLiteral("g"), QStringLiteral("gauge"));
        add(QStringLiteral("pf"), QStringLiteral("firstRow"));
        add(QStringLiteral("p"), QStringLiteral("pitch"));
        add(QStringLiteral("ev"), QStringLiteral("edgeV"));
        add(QStringLiteral("Ø"), QStringLiteral("db"));
        add(QStringLiteral("wf"), QStringLiteral("weldF"));
        add(QStringLiteral("ww"), QStringLiteral("weldW"));
        if (m_connection.type == 147) {
            add(QStringLiteral("Lfora"), QStringLiteral("outDist"));
        }
    } else if (m_connection.type == NodeConnection::kShearTab) {
        add(QStringLiteral("d"), QStringLiteral("beamDepth"));
        add(QStringLiteral("tp"), QStringLiteral("plateT"));
        add(QStringLiteral("a"), QStringLiteral("a"));
        add(QStringLiteral("folga"), QStringLiteral("setback"));
        add(QStringLiteral("p"), QStringLiteral("pitch"));
        add(QStringLiteral("ev"), QStringLiteral("edgeV"));
        add(QStringLiteral("eh"), QStringLiteral("edgeH"));
        add(QStringLiteral("Ø"), QStringLiteral("db"));
        add(QStringLiteral("w"), QStringLiteral("weldLeg"));
    } else if (m_connection.type == NodeConnection::kDoubleAngle) {
        add(QStringLiteral("d"), QStringLiteral("beamDepth"));
        add(QStringLiteral("tL"), QStringLiteral("angleT"));
        add(QStringLiteral("p"), QStringLiteral("pitch"));
        add(QStringLiteral("ev"), QStringLiteral("edgeV"));
        add(QStringLiteral("ga"), QStringLiteral("gaugeWeb"));
        add(QStringLiteral("gp"), QStringLiteral("gaugeSupport"));
        add(QStringLiteral("eh,v"), QStringLiteral("webEnd"));
        add(QStringLiteral("eh,p"), QStringLiteral("supEdge"));
        add(QStringLiteral("Ø"), QStringLiteral("db"));
    }
    return out;
}

void ConnectionPreview::setHighlightedComponent(const QString &componentName)
{
    if (m_highlightedComponent != componentName) {
        m_highlightedComponent = componentName;
        if (!m_highlightedComponent.isEmpty()) {
            setToolTip(tr("Componente que limita: %1").arg(m_highlightedComponent));
        } else {
            setToolTip(tr("Arraste para girar · roda do mouse: zoom"));
        }
        update();
    }
}

void ConnectionPreview::clear()
{
    m_has = false;
    update();
}

void ConnectionPreview::paintConnection(QPainter &painter, const QRectF &area, const NodeConnection &connection, double eta, double yaw, double pitch, double zoom)
{
    ConnectionSolids::Frame frame;
    if (connection.type == NodeConnection::kBasePlate || Structura::App::Services::ConnectionCatalog::isVertical(connection.type)) {
        frame.s = {0, 0, 1};   // pilar para cima
        frame.t = {1, 0, 0};
        frame.u = {0, 1, 0};
    } else {
        frame.s = {1, 0, 0};
        frame.t = {0, 0, 1};
        frame.u = {0, 1, 0};
    }
    frame.scale = 1.0;
    ConnectionSolids::Mesh mesh;
    ConnectionSolids::append(mesh, ConnectionSolids::build(connection, true), frame, eta);
    if (mesh.triangles.empty()) {
        return;
    }
    const double cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    auto rotate = [&](double x, double y, double z) {
        const double x1 = cy * x - sy * y, y1 = sy * x + cy * y;
        return std::array<double, 3> {x1, cp * y1 - sp * z, sp * y1 + cp * z};   // x, profundidade, altura na tela
    };
    std::vector<std::array<double, 3>> pts(mesh.points.size());
    double minX = 1e18, maxX = -1e18, minZ = 1e18, maxZ = -1e18;
    for (std::size_t i = 0; i < mesh.points.size(); ++i) {
        pts[i] = rotate(mesh.points[i][0], mesh.points[i][1], mesh.points[i][2]);
        minX = std::min(minX, pts[i][0]);
        maxX = std::max(maxX, pts[i][0]);
        minZ = std::min(minZ, pts[i][2]);
        maxZ = std::max(maxZ, pts[i][2]);
    }
    const double k = zoom * 0.92 * std::min(area.width() / std::max(maxX - minX, 1.0), area.height() / std::max(maxZ - minZ, 1.0));
    const QPointF center = area.center();
    const double mx = (minX + maxX) / 2.0, mz = (minZ + maxZ) / 2.0;
    auto screen = [&](const std::array<double, 3> &p) { return QPointF(center.x() + (p[0] - mx) * k, center.y() - (p[2] - mz) * k); };

    struct Face {
        int index;
        double depth;
        bool member;
    };
    const auto memberColor = ConnectionSolids::color(ConnectionSolids::Role::Member, 0.0);
    const auto concreteColor = ConnectionSolids::color(ConnectionSolids::Role::Concrete, 0.0);
    std::vector<Face> order;
    order.reserve(mesh.triangles.size());
    for (std::size_t i = 0; i < mesh.triangles.size(); ++i) {
        const auto &t = mesh.triangles[i];
        const auto n = rotate(mesh.normals[static_cast<std::size_t>(t[0])][0], mesh.normals[static_cast<std::size_t>(t[0])][1], mesh.normals[static_cast<std::size_t>(t[0])][2]);
        if (n[1] > 0.12) {
            continue;   // face de costas
        }
        order.push_back({static_cast<int>(i), (pts[static_cast<std::size_t>(t[0])][1] + pts[static_cast<std::size_t>(t[1])][1] + pts[static_cast<std::size_t>(t[2])][1]) / 3.0,
                         mesh.colors[static_cast<std::size_t>(t[0])] == memberColor || mesh.colors[static_cast<std::size_t>(t[0])] == concreteColor});
    }
    // pecas ligadas (translucidas) primeiro, depois a ligacao por cima, cada grupo de tras para frente
    std::sort(order.begin(), order.end(), [](const Face &a, const Face &b) { return a.member != b.member ? a.member : a.depth > b.depth; });
    painter.save();
    painter.setClipRect(area);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const std::array<double, 3> light {-0.35, -0.55, 0.75};
    for (const auto &face : order) {
        const auto &t = mesh.triangles[static_cast<std::size_t>(face.index)];
        const auto n = rotate(mesh.normals[static_cast<std::size_t>(t[0])][0], mesh.normals[static_cast<std::size_t>(t[0])][1], mesh.normals[static_cast<std::size_t>(t[0])][2]);
        const double lambert = std::max(0.0, n[0] * light[0] + n[1] * light[1] + n[2] * light[2]);
        const double shade = 0.5 + 0.5 * lambert;
        const auto &c = mesh.colors[static_cast<std::size_t>(t[0])];
        const QColor color(std::min(255, static_cast<int>(c[0] * shade + 12)), std::min(255, static_cast<int>(c[1] * shade + 12)), std::min(255, static_cast<int>(c[2] * shade + 12)),
                           face.member ? 95 : 255);
        painter.setPen(QPen(color, 0.6));
        painter.setBrush(color);
        painter.drawPolygon(QPolygonF({screen(pts[static_cast<std::size_t>(t[0])]), screen(pts[static_cast<std::size_t>(t[1])]), screen(pts[static_cast<std::size_t>(t[2])])}));
    }
    painter.restore();
}

void ConnectionPreview::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(QStringLiteral("#f4f6f9")));
    painter.setPen(QColor(QStringLiteral("#c9d3de")));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
    if (!m_has) {
        painter.setPen(QColor(QStringLiteral("#5a6472")));
        painter.drawText(rect(), Qt::AlignCenter, tr("Selecione uma ligação"));
        return;
    }
    if (!m_notice.isEmpty()) {
        // perfil incompativel: o desenho de viga I seria falso; o aviso toma o lugar
        painter.setPen(QColor(QStringLiteral("#b9770e")));
        painter.drawText(rect().adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap, m_notice);
        return;
    }
    if (m_dimensioned2D && supportsDimensioned2D()) {
        // U4 (04_configuracao.html): desenho 2D em elevacao + cotas sobre o desenho com as chaves reais do rascunho
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(14, 14, -14, -22);
        const auto &v = m_connection.values;
        auto fmt = [&](const QString &key, double def) {
            const double val = v.value(key, def);
            return std::abs(val - std::round(val)) < 1e-6 ? QString::number(val, 'f', 0) : QString::number(val, 'f', 1);
        };
        auto drawDimH = [&](double x1, double x2, double y, const QString &text) {
            painter.setPen(QPen(QColor(0x0a, 0x6a, 0x9b), 1.0));
            painter.drawLine(QPointF(x1, y), QPointF(x2, y));
            painter.drawLine(QPointF(x1, y - 4), QPointF(x1, y + 4));
            painter.drawLine(QPointF(x2, y - 4), QPointF(x2, y + 4));
            painter.drawText(QRectF(std::min(x1, x2) - 24, y - 15, std::abs(x2 - x1) + 48, 14), Qt::AlignCenter, text);
        };
        auto drawDimV = [&](double x, double y1, double y2, const QString &text) {
            painter.setPen(QPen(QColor(0x0a, 0x6a, 0x9b), 1.0));
            painter.drawLine(QPointF(x, y1), QPointF(x, y2));
            painter.drawLine(QPointF(x - 4, y1), QPointF(x + 4, y1));
            painter.drawLine(QPointF(x - 4, y2), QPointF(x + 4, y2));
            painter.drawText(QRectF(x + 5, (y1 + y2) / 2.0 - 8, 92, 16), Qt::AlignLeft | Qt::AlignVCenter, text);
        };

        QFont f = painter.font();
        f.setPointSizeF(8.0);
        painter.setFont(f);

        const double cy = r.center().y();
        const double colX = r.left() + 18;
        const double colW = std::min(46.0, r.width() * 0.14);
        const double beamH = std::clamp(r.height() * 0.46, 56.0, 140.0);
        const double beamTop = cy - beamH / 2.0;
        const double beamBot = cy + beamH / 2.0;

        // Pilar / apoio a esquerda
        painter.setPen(QPen(QColor(0x4b, 0x55, 0x63), 1.2));
        painter.setBrush(QColor(0xdc, 0xe3, 0xed));
        painter.drawRect(QRectF(colX, r.top() + 10, colW, r.height() - 20));

        if (m_connection.type == NodeConnection::kEndPlate || m_connection.type == 147) {
            const double plateX = colX + colW + (m_connection.type == 147 ? 24.0 : 0.0);
            const double plateWpx = 10.0;
            const double ext = 18.0;
            // Chapa de extremidade
            painter.setBrush(QColor(0x7c, 0x9b, 0xbd));
            painter.drawRect(QRectF(plateX, beamTop - ext, plateWpx, beamH + 2 * ext));
            // Viga a direita
            const double beamX = plateX + plateWpx;
            const double beamLen = std::max(50.0, r.width() * 0.34);
            painter.setBrush(QColor(0xe6, 0xec, 0xf5));
            painter.drawRect(QRectF(beamX, beamTop, beamLen, beamH));
            painter.setBrush(QColor(0x94, 0xa3, 0xb8));
            painter.drawRect(QRectF(beamX, beamTop, beamLen, 8.0));
            painter.drawRect(QRectF(beamX, beamBot - 8.0, beamLen, 8.0));

            // Parafusos na elevacao
            const int tRows = std::clamp(static_cast<int>(v.value(QStringLiteral("tRows"), 2.0) + 0.5), 1, 5);
            painter.setPen(QPen(QColor(0x1b, 0x24, 0x30), 1.4));
            for (int i = 0; i < tRows; ++i) {
                const double by = beamTop + 14.0 + i * 16.0;
                painter.drawLine(QPointF(plateX - 8, by), QPointF(plateX + plateWpx + 8, by));
            }
            // Vista frontal da chapa (direita)
            const double fvX = beamX + beamLen + 26.0;
            const double fvW = std::min(72.0, std::max(36.0, r.right() - fvX - 42.0));
            if (fvW >= 34.0) {
                painter.setPen(QPen(QColor(0x4b, 0x55, 0x63), 1.2));
                painter.setBrush(QColor(0xe3, 0xeb, 0xf6));
                painter.drawRect(QRectF(fvX, beamTop - ext, fvW, beamH + 2 * ext));
                const double bx1 = fvX + fvW * 0.25;
                const double bx2 = fvX + fvW * 0.75;
                painter.setBrush(QColor(0x1b, 0x24, 0x30));
                for (int i = 0; i < tRows; ++i) {
                    const double by = beamTop + 14.0 + i * 16.0;
                    painter.drawEllipse(QPointF(bx1, by), 3.0, 3.0);
                    painter.drawEllipse(QPointF(bx2, by), 3.0, 3.0);
                }
                drawDimH(fvX, fvX + fvW, beamTop - ext - 10.0, QStringLiteral("bp=%1").arg(fmt(QStringLiteral("plateW"), 200.0)));
                drawDimH(bx1, bx2, beamBot + ext + 12.0, QStringLiteral("g=%1").arg(fmt(QStringLiteral("gauge"), 100.0)));
            }
            drawDimV(beamX + beamLen + 4.0, beamTop, beamBot, QStringLiteral("d=%1").arg(fmt(QStringLiteral("beamD"), 300.0)));
            drawDimH(plateX, plateX + plateWpx, beamBot + ext + 12.0, QStringLiteral("tp=%1").arg(fmt(QStringLiteral("plateT"), 16.0)));
            if (m_connection.type == 147) {
                drawDimH(colX + colW, plateX, beamTop - ext - 10.0, QStringLiteral("L=%1").arg(fmt(QStringLiteral("outDist"), 200.0)));
            }
        } else {
            // Tipo 0 (Chapa de cisalhamento) e Tipo 1 (Cantoneira dupla)
            const double gap = 10.0;
            const double beamX = colX + colW + gap;
            const double beamLen = std::max(70.0, r.width() * 0.56);
            painter.setBrush(QColor(0xe6, 0xec, 0xf5));
            painter.drawRect(QRectF(beamX, beamTop, beamLen, beamH));
            painter.setBrush(QColor(0x94, 0xa3, 0xb8));
            painter.drawRect(QRectF(beamX, beamTop, beamLen, 8.0));
            painter.drawRect(QRectF(beamX, beamBot - 8.0, beamLen, 8.0));
            // Chapa / cantoneira na alma
            const double plateH = beamH * 0.68;
            const double plateY = cy - plateH / 2.0;
            const double plateL = 44.0;
            painter.setBrush(QColor(0x7c, 0x9b, 0xbd));
            painter.drawRect(QRectF(colX + colW, plateY, plateL, plateH));
            const int rows = std::clamp(static_cast<int>(v.value(QStringLiteral("rows"), 3.0) + 0.5), 1, 8);
            const double bx = colX + colW + plateL * 0.65;
            painter.setBrush(QColor(0x1b, 0x24, 0x30));
            for (int i = 0; i < rows; ++i) {
                const double t = rows == 1 ? 0.5 : static_cast<double>(i) / (rows - 1);
                const double by = plateY + 10.0 + t * std::max(10.0, plateH - 20.0);
                painter.drawEllipse(QPointF(bx, by), 3.0, 3.0);
            }
            drawDimV(beamX + beamLen + 6.0, beamTop, beamBot, QStringLiteral("d=%1").arg(fmt(QStringLiteral("beamDepth"), 300.0)));
            if (m_connection.type == NodeConnection::kShearTab) {
                drawDimH(colX + colW, bx, plateY - 10.0, QStringLiteral("a=%1").arg(fmt(QStringLiteral("a"), 75.0)));
                drawDimH(colX + colW, beamX, beamBot + 12.0, QStringLiteral("folga=%1").arg(fmt(QStringLiteral("setback"), 15.0)));
            } else {
                drawDimH(colX + colW, bx, plateY - 10.0, QStringLiteral("ga=%1").arg(fmt(QStringLiteral("gaugeWeb"), 55.0)));
                drawDimH(colX + colW, colX + colW + plateL, beamBot + 12.0, QStringLiteral("tL=%1").arg(fmt(QStringLiteral("angleT"), 9.5)));
            }
        }

        // Linha inferior com o resumo das cotas (ex. p, ev, Ø, solda)
        painter.setPen(QColor(0x40, 0x4a, 0x58));
        painter.drawText(rect().adjusted(8, 4, -8, -4), Qt::AlignLeft | Qt::AlignBottom,
                         tr("Elevação 2D cotada · ") + dimensionCallouts().join(QStringLiteral(" · ")));
        painter.restore();
    } else {
        paintConnection(painter, QRectF(rect()).adjusted(6, 6, -6, -6), m_connection, m_eta, m_yaw, m_pitch, m_zoom);
        painter.setPen(QColor(QStringLiteral("#5a6472")));
        painter.drawText(rect().adjusted(8, 4, -8, -4), Qt::AlignLeft | Qt::AlignBottom, tr("Desenho esquemático (arraste para girar)"));
    }
    if (!m_highlightedComponent.isEmpty()) {
        painter.save();
        painter.setPen(QPen(QColor(0xc0, 0x39, 0x2b), 1.5));
        painter.setBrush(QColor(0xfd, 0xed, 0xec, 235));
        const QString fullTag = tr("Limitante: %1").arg(m_highlightedComponent);
        const int maxW = std::max(80, rect().width() - 16);
        const QString elided = painter.fontMetrics().elidedText(fullTag, Qt::ElideRight, maxW - 14);
        const int boxW = std::min(maxW, painter.fontMetrics().horizontalAdvance(elided) + 16);
        const QRectF tagRect(rect().left() + 8, rect().top() + 8, boxW, 24);
        painter.drawRoundedRect(tagRect, 4, 4);
        painter.drawText(tagRect.adjusted(7, 0, -7, 0), Qt::AlignLeft | Qt::AlignVCenter, elided);
        painter.restore();
    }
}

void ConnectionPreview::mousePressEvent(QMouseEvent *event)
{
    m_last = event->pos();
}

void ConnectionPreview::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
        m_yaw += (event->pos().x() - m_last.x()) * 0.01;
        m_pitch = std::clamp(m_pitch + (event->pos().y() - m_last.y()) * 0.01, -1.5, 1.5);
        m_last = event->pos();
        update();
    }
}

void ConnectionPreview::wheelEvent(QWheelEvent *event)
{
    m_zoom = std::clamp(m_zoom * std::pow(1.15, event->angleDelta().y() / 120.0), 0.4, 6.0);
    update();
    event->accept();
}

QPixmap ConnectionPreview::example(int type, const QSize &size)
{
    ConnectionService::BeamInfo beam;
    beam.depth = 310.0;
    beam.bf = 165.0;
    beam.tf = 9.7;
    beam.tw = 5.8;
    beam.area = 4000.0;
    beam.fy = 345.0;
    beam.fu = 450.0;
    NodeConnection connection = type == NodeConnection::kTubular ? ConnectionService::makeTubular(beam, {}) : ConnectionService::makeDefault(type, beam, 250.0, 400.0);
    connection.type = type;
    if (type == NodeConnection::kTubular) {
        connection.values[QStringLiteral("kindT")] = 2.0;
        connection.values[QStringLiteral("d0")] = 140.0;
        connection.values[QStringLiteral("d1")] = connection.values[QStringLiteral("d2")] = 80.0;
        connection.values[QStringLiteral("th1")] = connection.values[QStringLiteral("th2")] = 45.0;
        connection.values[QStringLiteral("gap")] = 30.0;
    } else if (Structura::App::Services::ConnectionCatalog::baseType(type) == NodeConnection::kTubular) {
        // miniatura de uma variante tubular: dimensoes de exemplo; tipo, angulos e afastamento vem da variante
        connection.values[QStringLiteral("d0")] = 140.0;
        connection.values[QStringLiteral("d1")] = connection.values[QStringLiteral("d2")] = 80.0;
    }
    const qreal ratio = 2.0;
    QPixmap pixmap(size * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(QColor(QStringLiteral("#f4f6f9")));
    QPainter painter(&pixmap);
    paintConnection(painter, QRectF(QPointF(2, 2), QSizeF(size) - QSizeF(4, 4)), connection, 0.0, -0.75, 0.45, 1.0);
    return pixmap;
}

} // namespace Structura::UI
