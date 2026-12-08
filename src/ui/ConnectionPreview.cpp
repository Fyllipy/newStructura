#include "ConnectionPreview.h"
#include "ui/DecimalDisplay.h"

#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionSolids.h"
#include "design/Connections.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <QScopeGuard>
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

ConnectionPreview::Elevation ConnectionPreview::elevation(const NodeConnection &c)
{
    Elevation out;
    const bool endPlate = c.type == NodeConnection::kEndPlate || c.type == 147;
    const bool shear = c.type == NodeConnection::kShearTab || c.type == NodeConnection::kDoubleAngle;
    if (!endPlate && !shear) {
        return out;
    }
    const auto &v = c.values;
    auto has = [&v](const char *key) { return v.value(QString::fromLatin1(key), 0.0) > 0.0; };
    const double pitch = v.value(QStringLiteral("pitch"), 0.0);
    if (endPlate) {
        if (!has("beamD") || !has("pitch") || !has("firstRow") || !has("edgeV") || !has("tRows")) {
            return out;
        }
        const double d = v.value(QStringLiteral("beamD"));
        const double firstRow = v.value(QStringLiteral("firstRow"));
        const double edge = v.value(QStringLiteral("edgeV"));
        const int tRows = std::max(1, static_cast<int>(v.value(QStringLiteral("tRows")) + 0.5));
        const int sRows = std::max(1, static_cast<int>(v.value(QStringLiteral("sRows"), 1.0) + 0.5));
        const auto input = Structura::App::Services::ConnectionService::endPlateInput(c);
        out.beamDepthMm = d;
        out.plateHeightMm = Structura::Design::Connections::endPlateHeight(input);
        out.plateTopMm = d / 2.0 + firstRow + (tRows - 1) * pitch + edge;
        out.plates = c.type == 147 ? 2 : 1;
        out.boltsPerRow = 2;
        for (int i = tRows - 1; i >= 0; --i) {
            out.boltRowsMm.append(d / 2.0 + firstRow + i * pitch);
        }
        for (int j = 0; j < sRows; ++j) {
            out.boltRowsMm.append(-(d / 2.0 + firstRow + j * pitch));
        }
    } else {
        if (!has("beamDepth") || !has("pitch") || !has("edgeV") || !has("rows")) {
            return out;
        }
        const int rows = std::max(1, static_cast<int>(v.value(QStringLiteral("rows")) + 0.5));
        out.beamDepthMm = v.value(QStringLiteral("beamDepth"));
        out.plateHeightMm = (rows - 1) * pitch + 2.0 * v.value(QStringLiteral("edgeV"));
        out.plateTopMm = out.plateHeightMm / 2.0;
        out.boltsPerRow = 1;
        for (int i = 0; i < rows; ++i) {
            out.boltRowsMm.append((rows - 1) * pitch / 2.0 - i * pitch);
        }
    }
    out.faithful = out.plateHeightMm > 0.0;
    return out;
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
            const QString num = decimalComma(std::abs(val - std::round(val)) < 1e-6 ? QString::number(val, 'f', 0) : QString::number(val, 'f', 1));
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
    // reforco de alma: aviso sobre qualquer desenho desta ligacao
    auto doublerWarning = [this, &painter]() {
        if (m_has && m_connection.values.value(QStringLiteral("doubler"), 0.0) > 0.0) {
            painter.setPen(QColor(220, 0, 220));
            painter.drawText(rect().adjusted(8, 6, -8, -6), Qt::AlignTop | Qt::AlignHCenter | Qt::TextWordWrap,
                             tr("Reforço de alma: ") + QString::fromUtf8(Structura::Design::Connections::kIndicativeDoublerNote));
        }
    };
    const auto warnOnExit = qScopeGuard(doublerWarning);
    const QString illustrative = m_has && m_notice.isEmpty() ? ConnectionSolids::illustrativeNote(m_connection) : QString();
    setProperty("illustrativeNote", illustrative);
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
        // legenda: no painel estreito (resumo do gerenciador) fica curta e sem os valores (as cotas ja estao no desenho); quebra linha e nunca e cortada
        const bool compact = width() < 360;
        const Elevation captionModel = elevation(m_connection);
        QString caption = !captionModel.faithful ? tr("Esquema sem cotas: ver a prancha")
                        : compact ? tr("Cotas em mm; vertical em escala")
                                  : tr("Elevação cotada (vertical em escala) · ") + dimensionCallouts().join(QStringLiteral(" · "));
        if (!illustrative.isEmpty()) {
            caption += QStringLiteral(" · ") + illustrative;
        }
        QFont captionFont = painter.font();
        const QFontMetrics captionMetrics(captionFont);
        const int captionHeight = captionMetrics.boundingRect(QRect(0, 0, std::max(1, width() - 16), 1000), Qt::TextWordWrap, caption).height();
        const QRect captionRect(8, height() - 4 - captionHeight, std::max(1, width() - 16), captionHeight);
        setProperty("captionText", caption);
        setProperty("captionRect", captionRect);
        const QRectF r = QRectF(rect()).adjusted(14, 14, -14, -(captionHeight + 8));
        const auto &v = m_connection.values;
        auto fmt = [&](const QString &key, double def) {
            const double val = v.value(key, def);
            return decimalComma(std::abs(val - std::round(val)) < 1e-6 ? QString::number(val, 'f', 0) : QString::number(val, 'f', 1));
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

        const Elevation model = elevation(m_connection);
        if (!model.faithful) {
            // sem dados para ser fiel: nenhuma cota (um desenho cotado errado engana)
            painter.setPen(QColor(0x7a, 0x4b, 0x00));
            painter.drawText(r, Qt::AlignCenter | Qt::TextWordWrap, tr("Elevação indisponível: faltam dados da ligação para desenhar em escala. Esquema e cotas: ver a prancha."));
        } else {
            const bool endPlate = m_connection.type == NodeConnection::kEndPlate || m_connection.type == 147;
            const double d = model.beamDepthMm;
            const double topMm = std::max(model.plateTopMm, d / 2.0);
            const double bottomMm = std::min(model.plateTopMm - model.plateHeightMm, -d / 2.0);
            const double scale = std::max(0.02, (r.height() - 56.0) / (topMm - bottomMm));   // MESMA escala vertical para viga, chapa e fileiras
            const double y0 = r.top() + 24.0;
            auto py = [&](double mm) { return y0 + (topMm - mm) * scale; };
            const double colW = std::min(26.0, r.width() * 0.07);
            const double colX = r.left() + 6.0;
            const double face = colX + colW;
            painter.setPen(QPen(QColor(0x4b, 0x55, 0x63), 1.0));
            painter.setBrush(QColor(0xdc, 0xe3, 0xed));
            painter.drawRect(QRectF(colX, r.top() + 10, colW, r.height() - 20));
            const double beamLen = std::max(46.0, r.width() * (endPlate ? 0.24 : 0.36));
            const double tf = std::max(2.0, v.value(QStringLiteral("tfl"), 10.0) * scale);
            auto beam = [&](double bx) {
                painter.setPen(QPen(QColor(0x4b, 0x55, 0x63), 1.0));
                painter.setBrush(QColor(0xe6, 0xec, 0xf5));
                painter.drawRect(QRectF(bx, py(d / 2.0), beamLen, d * scale));
                painter.setBrush(QColor(0x94, 0xa3, 0xb8));
                painter.drawRect(QRectF(bx, py(d / 2.0), beamLen, tf));
                painter.drawRect(QRectF(bx, py(-d / 2.0) - tf, beamLen, tf));
            };
            const double plateTopY = py(model.plateTopMm);
            const double plateH = model.plateHeightMm * scale;
            double beamX = 0.0;
            double boltX = 0.0;
            if (endPlate) {
                const double tp = std::max(4.0, v.value(QStringLiteral("plateT"), 16.0) * scale);
                const double gapPx = m_connection.type == 147 ? 22.0 : 0.0;   // trecho fora do no: comprimento indicado, nao em escala
                const double plateX = face + gapPx;
                beamX = plateX + model.plates * tp;
                beam(beamX);
                painter.setBrush(QColor(0x7c, 0x9b, 0xbd));
                for (int i = 0; i < model.plates; ++i) {
                    painter.drawRect(QRectF(plateX + i * tp, plateTopY, tp - 0.6, plateH));
                }
                painter.setPen(QPen(QColor(0x1b, 0x24, 0x30), 1.6));
                for (const double row : model.boltRowsMm) {
                    painter.drawLine(QPointF(plateX - 6, py(row)), QPointF(beamX + 6, py(row)));
                }
                drawDimH(plateX, beamX, py(bottomMm) + 14.0, model.plates > 1 ? QStringLiteral("2 x tp=%1").arg(fmt(QStringLiteral("plateT"), 16.0)) : QStringLiteral("tp=%1").arg(fmt(QStringLiteral("plateT"), 16.0)));
                if (m_connection.type == 147 && !compact) {
                    drawDimH(face, plateX, plateTopY - 8.0, QStringLiteral("L=%1").arg(fmt(QStringLiteral("outDist"), 0.0)));
                }
                boltX = plateX;
                // vista frontal da chapa, na mesma escala (largura limitada ao espaco disponivel)
                const double bp = v.value(QStringLiteral("plateW"), 0.0);
                const double frontX = beamX + beamLen + 62.0;
                const double widthScale = bp > 0.0 ? std::min(scale, std::max(0.02, (r.right() - 52.0 - frontX) / bp)) : scale;
                if (bp > 0.0 && r.right() - 40.0 - frontX > 24.0) {
                    const double fw = bp * widthScale;
                    painter.setPen(QPen(QColor(0x4b, 0x55, 0x63), 1.0));
                    painter.setBrush(QColor(0xe3, 0xeb, 0xf6));
                    painter.drawRect(QRectF(frontX, plateTopY, fw, plateH));
                    const double g = v.value(QStringLiteral("gauge"), 0.0) * widthScale;
                    const double radius = std::max(1.8, v.value(QStringLiteral("db"), 20.0) * scale / 2.0);
                    painter.setBrush(QColor(0x1b, 0x24, 0x30));
                    for (const double row : model.boltRowsMm) {
                        painter.drawEllipse(QPointF(frontX + fw / 2.0 - g / 2.0, py(row)), radius, radius);
                        painter.drawEllipse(QPointF(frontX + fw / 2.0 + g / 2.0, py(row)), radius, radius);
                    }
                    drawDimH(frontX, frontX + fw, plateTopY - 8.0, QStringLiteral("bp=%1").arg(fmt(QStringLiteral("plateW"), 0.0)));
                    drawDimH(frontX + fw / 2.0 - g / 2.0, frontX + fw / 2.0 + g / 2.0, py(bottomMm) + 14.0, QStringLiteral("g=%1").arg(fmt(QStringLiteral("gauge"), 0.0)));
                    drawDimV(frontX + fw + 5.0, plateTopY, plateTopY + plateH, QStringLiteral("hp=%1").arg(model.plateHeightMm, 0, 'f', 0));
                }
                drawDimV(beamX + beamLen + 5.0, py(d / 2.0), py(-d / 2.0), QStringLiteral("d=%1").arg(fmt(QStringLiteral("beamD"), 0.0)));
            } else {
                const double a = v.value(QStringLiteral("a"), v.value(QStringLiteral("gaugeSupport"), 50.0));
                const double eh = v.value(QStringLiteral("edgeH"), v.value(QStringLiteral("webEnd"), 35.0));
                const double plateL = std::max(12.0, (a + eh) * scale);
                beamX = face + std::max(3.0, v.value(QStringLiteral("setback"), 10.0) * scale);
                beam(beamX);
                painter.setBrush(QColor(0x7c, 0x9b, 0xbd));
                painter.setOpacity(0.85);
                painter.drawRect(QRectF(face, plateTopY, plateL, plateH));
                painter.setOpacity(1.0);
                boltX = face + a * scale;
                painter.setBrush(QColor(0x1b, 0x24, 0x30));
                const double radius = std::max(1.8, v.value(QStringLiteral("db"), 20.0) * scale / 2.0);
                for (const double row : model.boltRowsMm) {
                    painter.drawEllipse(QPointF(boltX, py(row)), radius, radius);
                }
                if (m_connection.type == NodeConnection::kShearTab) {
                    drawDimH(face, boltX, plateTopY - 8.0, QStringLiteral("a=%1").arg(fmt(QStringLiteral("a"), 0.0)));
                }
                drawDimV(face + plateL + 5.0, plateTopY, plateTopY + plateH, QStringLiteral("hp=%1").arg(model.plateHeightMm, 0, 'f', 0));
                drawDimV(beamX + beamLen + 5.0, py(d / 2.0), py(-d / 2.0), QStringLiteral("d=%1").arg(fmt(QStringLiteral("beamDepth"), 0.0)));
            }
            if (!compact && model.boltRowsMm.size() > 1 && std::abs(model.boltRowsMm.at(0) - model.boltRowsMm.at(1) - v.value(QStringLiteral("pitch"))) < 1e-6) {
                drawDimV(boltX - 34.0, py(model.boltRowsMm.at(0)), py(model.boltRowsMm.at(1)), QStringLiteral("p=%1").arg(fmt(QStringLiteral("pitch"), 0.0)));
            }
        }

        // Linha inferior com o resumo das cotas (ex. p, ev, Ø, solda)
        painter.setFont(captionFont);
        painter.setPen(QColor(0x40, 0x4a, 0x58));
        painter.drawText(captionRect, Qt::TextWordWrap | Qt::AlignLeft, caption);
        painter.restore();
    } else {
        paintConnection(painter, QRectF(rect()).adjusted(6, 6, -6, -6), m_connection, m_eta, m_yaw, m_pitch, m_zoom);
        painter.setPen(QColor(QStringLiteral("#5a6472")));
        painter.drawText(rect().adjusted(8, 4, -8, -4), Qt::AlignLeft | Qt::AlignBottom | Qt::TextWordWrap,
                         illustrative.isEmpty() ? tr("Desenho esquemático (arraste para girar)") : tr("Desenho esquemático (arraste para girar)") + QLatin1Char('\n') + illustrative);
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
