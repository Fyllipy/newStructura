#include "NodeView.h"

#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace Structura::Cbfem {

namespace {

using Point = std::array<double, 3>;

Point read(const QJsonValue &v)
{
    const QJsonArray a = v.toArray();
    return a.size() == 3 ? Point {a[0].toDouble(), a[1].toDouble(), a[2].toDouble()} : Point {};
}

double dot(const Point &a, const Point &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Point cross(const Point &a, const Point &b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }

bool normalize(Point &p)
{
    const double n = std::sqrt(dot(p, p));
    if (n < 1e-9) {
        return false;
    }
    p = {p[0] / n, p[1] / n, p[2] / n};
    return true;
}

} // namespace

NodeView::NodeView(QWidget *parent) : QWidget(parent) { setMinimumSize(150, 96); }

void NodeView::setMembers(const QJsonArray &members)
{
    m_faces.clear();
    m_labels.clear();
    m_count = 0;
    double deepest = 200.0;
    for (const QJsonValue &v : members) {
        deepest = std::max(deepest, v.toObject().value(QLatin1String("geometry")).toObject().value(QLatin1String("d")).toDouble());
    }
    m_extent = 2.5 * deepest;
    for (const QJsonValue &v : members) {
        const QJsonObject member = v.toObject();
        Point x = read(member.value(QLatin1String("direction")));
        if (!normalize(x)) {
            continue;   // sem direcao nao ha como desenhar
        }
        Point y = read(member.value(QLatin1String("depthAxis")));
        const double along = dot(x, y);
        y = {y[0] - along * x[0], y[1] - along * x[1], y[2] - along * x[2]};
        if (!normalize(y)) {
            y = std::abs(x[2]) < 0.9 ? cross(cross(x, {0, 0, 1}), x) : cross(cross(x, {1, 0, 0}), x);
            normalize(y);
        }
        const Point z = cross(x, y);
        const double drawn = member.value(QLatin1String("lengthMm")).toDouble(m_extent);
        const double length = std::min(drawn > 0.0 ? drawn : m_extent, m_extent);
        const auto at = [&](double s, double h, double b) {
            return Point {s * x[0] + h * y[0] + b * z[0], s * x[1] + h * y[1] + b * z[1], s * x[2] + h * y[2] + b * z[2]};
        };
        const QJsonObject g = member.value(QLatin1String("geometry")).toObject();
        const double d = g.value(QLatin1String("d")).toDouble(), bf = g.value(QLatin1String("bf")).toDouble();
        const double tf = g.value(QLatin1String("tf")).toDouble(), tw = g.value(QLatin1String("tw")).toDouble();
        if (d > 0.0 && bf > 0.0 && tf > 0.0 && tw > 0.0) {
            // tres prismas (duas mesas e a alma), fatiados para a ordenacao por profundidade
            const double boxes[3][4] = {{d / 2 - tf, d / 2, -bf / 2, bf / 2}, {-d / 2, -d / 2 + tf, -bf / 2, bf / 2}, {-d / 2 + tf, d / 2 - tf, -tw / 2, tw / 2}};
            constexpr int kSlices = 8;
            for (const auto &b : boxes) {
                for (int k = 0; k < kSlices; ++k) {
                    const double s0 = length * k / kSlices, s1 = length * (k + 1) / kSlices;
                    m_faces.push_back({{at(s0, b[1], b[2]), at(s1, b[1], b[2]), at(s1, b[1], b[3]), at(s0, b[1], b[3])}});
                    m_faces.push_back({{at(s0, b[0], b[2]), at(s1, b[0], b[2]), at(s1, b[0], b[3]), at(s0, b[0], b[3])}});
                    m_faces.push_back({{at(s0, b[0], b[2]), at(s1, b[0], b[2]), at(s1, b[1], b[2]), at(s0, b[1], b[2])}});
                    m_faces.push_back({{at(s0, b[0], b[3]), at(s1, b[0], b[3]), at(s1, b[1], b[3]), at(s0, b[1], b[3])}});
                }
                m_faces.push_back({{at(length, b[0], b[2]), at(length, b[0], b[3]), at(length, b[1], b[3]), at(length, b[1], b[2])}});
            }
        } else {
            m_faces.push_back({{at(0, 0, 0), at(length, 0, 0)}});   // secao sem geometria: so o eixo
        }
        const QString section = member.value(QLatin1String("section")).toString();
        m_labels.push_back({at(length * 1.08, 0, 0), QStringLiteral("%1 · %2").arg(member.value(QLatin1String("memberId")).toInt())
                                                         .arg(section.isEmpty() ? QStringLiteral("⊘ seção") : section)});
        ++m_count;
    }
    update();
}

void NodeView::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0xee, 0xf2, 0xf8));
    painter.setRenderHint(QPainter::Antialiasing);
    if (m_count == 0) {
        painter.setPen(QColor(0x5b, 0x67, 0x77));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("Sem nó importado.\nNo Structura, selecione um nó e clique em CBFEM."));
        return;
    }
    const double a = m_azimuth * M_PI / 180.0, e = m_elevation * M_PI / 180.0;
    const double scale = m_zoom * 0.42 * std::min(width(), height()) / m_extent;
    const auto view = [&](const Point &p) {   // {tela x, tela y, profundidade}: Z para cima
        const double x = p[0] * std::cos(a) - p[1] * std::sin(a), y = p[0] * std::sin(a) + p[1] * std::cos(a);
        return Point {width() / 2.0 + scale * x, height() / 2.0 - scale * (p[2] * std::cos(e) + y * std::sin(e)), y * std::cos(e) - p[2] * std::sin(e)};
    };
    std::vector<std::pair<double, const Face *>> order;
    for (const Face &f : m_faces) {
        double depth = 0.0;
        for (const Point &p : f.corners) {
            depth += view(p)[2];
        }
        order.emplace_back(depth / static_cast<double>(f.corners.size()), &f);
    }
    std::sort(order.begin(), order.end(), [](const auto &l, const auto &r) { return l.first > r.first; });
    Point light {0.4, -0.7, 0.6};
    normalize(light);
    for (const auto &[depth, face] : order) {
        QPolygonF polygon;
        for (const Point &p : face->corners) {
            const Point s = view(p);
            polygon << QPointF(s[0], s[1]);
        }
        if (face->corners.size() < 3) {
            painter.setPen(QPen(QColor(0x1b, 0x24, 0x30), 4));
            painter.drawPolyline(polygon);
            continue;
        }
        const Point &o = face->corners[0];
        Point n = cross({face->corners[1][0] - o[0], face->corners[1][1] - o[1], face->corners[1][2] - o[2]},
                        {face->corners[2][0] - o[0], face->corners[2][1] - o[1], face->corners[2][2] - o[2]});
        normalize(n);
        const int tone = static_cast<int>(150 + 70 * std::abs(dot(n, light)));
        const QColor fill(tone - 12, tone, std::min(255, tone + 16));
        painter.setPen(QPen(fill.darker(108), 1.0));
        painter.setBrush(fill);
        painter.drawPolygon(polygon);
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x0d, 0x7f, 0xb9));
    const Point node = view({0, 0, 0});
    painter.drawEllipse(QPointF(node[0], node[1]), 5, 5);
    painter.setPen(QColor(0x1b, 0x24, 0x30));
    for (const Label &label : m_labels) {
        const Point s = view(label.at);
        painter.drawText(QPointF(s[0], s[1]), label.text);
    }
    if (width() > 300) {   // triedro e dica so na vista grande
        const std::pair<Point, const char *> axes[] = {{{1, 0, 0}, "X"}, {{0, 1, 0}, "Y"}, {{0, 0, 1}, "Z"}};
        const QPointF origin(40, height() - 40);
        for (const auto &[direction, name] : axes) {
            const Point s = view({direction[0] * 28 / scale, direction[1] * 28 / scale, direction[2] * 28 / scale});
            const QPointF tip = origin + QPointF(s[0] - width() / 2.0, s[1] - height() / 2.0);
            painter.setPen(QPen(QColor(0x0a, 0x6a, 0x9b), 2));
            painter.drawLine(origin, tip);
            painter.drawText(tip, QLatin1String(name));
        }
        painter.setPen(QColor(0x5b, 0x67, 0x77));
        painter.drawText(QPointF(90, height() - 12), QStringLiteral("Arrastar: girar · Roda: aproximar"));
    }
}

void NodeView::mousePressEvent(QMouseEvent *event) { m_press = event->position(); }

void NodeView::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF delta = event->position() - m_press;
    m_press = event->position();
    m_azimuth += 0.4 * delta.x();
    m_elevation = std::clamp(m_elevation + 0.4 * delta.y(), -89.0, 89.0);
    update();
}

void NodeView::wheelEvent(QWheelEvent *event)
{
    m_zoom = std::clamp(m_zoom * (event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15), 0.2, 8.0);
    update();
}

} // namespace Structura::Cbfem
