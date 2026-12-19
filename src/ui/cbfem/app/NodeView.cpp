#include "NodeView.h"

#include <QImage>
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

void NodeView::addTriangle(const Point &a, const Point &b, const Point &c, const QColor &color, int depth)
{
    // triangulos grandes sao divididos: a ordenacao por profundidade erra com faces longas
    const auto size = [](const Point &p, const Point &q) { return std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]); };
    const double ab = size(a, b), bc = size(b, c), ca = size(c, a), longest = std::max({ab, bc, ca});
    if (depth >= 5 || longest <= 90.0) {
        m_faces.push_back({{a, b, c}, color});
        return;
    }
    const auto middle = [](const Point &p, const Point &q) { return Point {(p[0] + q[0]) / 2, (p[1] + q[1]) / 2, (p[2] + q[2]) / 2}; };
    if (longest == ab) {
        addTriangle(a, middle(a, b), c, color, depth + 1);
        addTriangle(middle(a, b), b, c, color, depth + 1);
    } else if (longest == bc) {
        addTriangle(a, b, middle(b, c), color, depth + 1);
        addTriangle(a, middle(b, c), c, color, depth + 1);
    } else {
        addTriangle(a, b, middle(c, a), color, depth + 1);
        addTriangle(middle(c, a), b, c, color, depth + 1);
    }
}

void NodeView::setMembers(const QJsonArray &members, const QJsonObject &option)
{
    setMembers(members, option.isEmpty() ? QJsonArray() : QJsonArray {option});
}

void NodeView::setMembers(const QJsonArray &members, const QJsonArray &options)
{
    m_faces.clear();
    m_labels.clear();
    m_memberEnds.clear();
    m_count = 0;
    double deepest = 200.0;
    for (const QJsonValue &v : members) {
        deepest = std::max(deepest, v.toObject().value(QLatin1String("geometry")).toObject().value(QLatin1String("d")).toDouble());
    }
    m_extent = 2.5 * deepest;
    double radius = 0.0;
    for (const QJsonValue &o : options) {
        const QJsonArray points = o.toObject().value(QLatin1String("mesh")).toObject().value(QLatin1String("points")).toArray();
        for (int i = 0; i + 2 < points.size(); i += 3) {
            const Point p {points[i].toDouble(), points[i + 1].toDouble(), points[i + 2].toDouble()};
            radius = std::max(radius, std::sqrt(dot(p, p)));
        }
    }
    if (radius > 0.0) {
        m_extent = std::max(1.25 * radius, 1.2 * deepest);
    }
    const auto axisOf = [&members](int memberId) {
        for (const QJsonValue &v : members) {
            if (v.toObject().value(QLatin1String("memberId")).toInt() == memberId) {
                return read(v.toObject().value(QLatin1String("direction")));
            }
        }
        return Point {};
    };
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
        // a ligacao desta barra; sem ela, a emenda da barra colinear tambem encurta este lado
        const int id = member.value(QLatin1String("memberId")).toInt();
        QJsonObject own, splice;
        for (const QJsonValue &o : options) {
            const QJsonObject candidate = o.toObject();
            const int connected = candidate.value(QLatin1String("memberId")).toInt();
            if (connected == id) {
                own = candidate;
            } else if (candidate.value(QLatin1String("baseType")).toInt() == 3 && dot(x, axisOf(connected)) < -0.985) {
                splice = candidate;
            }
        }
        const double start = !own.isEmpty() ? own.value(QLatin1String("trimMm")).toDouble() : splice.value(QLatin1String("trimMm")).toDouble();
        const double length = std::min(drawn > 0.0 ? drawn : m_extent, std::max(m_extent, start + 300.0));
        double copeTop = 0.0, copeBottom = 0.0, depthTop = 0.0, depthBottom = 0.0;
        if (!own.isEmpty()) {
            for (const QJsonValue &c : own.value(QLatin1String("copes")).toArray()) {
                const QJsonObject cope = c.toObject();
                const bool top = cope.value(QLatin1String("top")).toBool();
                (top ? copeTop : copeBottom) = cope.value(QLatin1String("length")).toDouble();
                (top ? depthTop : depthBottom) = cope.value(QLatin1String("depth")).toDouble();
            }
        }
        const Point offset = read(member.value(QLatin1String("offsetMm")));
        const auto at = [&](double s, double h, double b) {
            return Point {offset[0] + s * x[0] + h * y[0] + b * z[0],
                          offset[1] + s * x[1] + h * y[1] + b * z[1],
                          offset[2] + s * x[2] + h * y[2] + b * z[2]};
        };
        const QJsonObject g = member.value(QLatin1String("geometry")).toObject();
        const double d = g.value(QLatin1String("d")).toDouble(), bf = g.value(QLatin1String("bf")).toDouble();
        const double tf = g.value(QLatin1String("tf")).toDouble(), tw = g.value(QLatin1String("tw")).toDouble();
        if (d > 0.0 && bf > 0.0 && tf > 0.0 && tw > 0.0) {
            // tres prismas (duas mesas e a alma), fatiados para a ordenacao por profundidade
            const double boxes[3][4] = {{d / 2 - tf, d / 2, -bf / 2, bf / 2}, {-d / 2, -d / 2 + tf, -bf / 2, bf / 2}, {-d / 2 + tf, d / 2 - tf, -tw / 2, tw / 2}};
            constexpr int kSlices = 8;
            const auto prism = [&](double from, double to, double h0, double h1, double b0, double b1) {
                for (int k = 0; k < kSlices && to > from; ++k) {
                    const double s0 = from + (to - from) * k / kSlices, s1 = from + (to - from) * (k + 1) / kSlices;
                    m_faces.push_back({{at(s0, h1, b0), at(s1, h1, b0), at(s1, h1, b1), at(s0, h1, b1)}, {}});
                    m_faces.push_back({{at(s0, h0, b0), at(s1, h0, b0), at(s1, h0, b1), at(s0, h0, b1)}, {}});
                    m_faces.push_back({{at(s0, h0, b0), at(s1, h0, b0), at(s1, h1, b0), at(s0, h1, b0)}, {}});
                    m_faces.push_back({{at(s0, h0, b1), at(s1, h0, b1), at(s1, h1, b1), at(s0, h1, b1)}, {}});
                }
                m_faces.push_back({{at(to, h0, b0), at(to, h0, b1), at(to, h1, b1), at(to, h1, b0)}, {}});
            };
            prism(start + copeTop, length, boxes[0][0], boxes[0][1], boxes[0][2], boxes[0][3]);         // mesa superior, sem o trecho recortado
            prism(start + copeBottom, length, boxes[1][0], boxes[1][1], boxes[1][2], boxes[1][3]);
            const double web = std::max(copeTop, copeBottom);
            prism(start + web, length, boxes[2][0], boxes[2][1], boxes[2][2], boxes[2][3]);
            if (web > 0.0) {   // no trecho recortado a alma fica mais baixa
                prism(start, start + web, -d / 2 + std::max(depthBottom, tf), d / 2 - std::max(depthTop, tf), -tw / 2, tw / 2);
            }
        } else {
            m_faces.push_back({{at(0, 0, 0), at(length, 0, 0)}});   // secao sem geometria: so o eixo
        }
        const QString section = member.value(QLatin1String("section")).toString();
        m_labels.push_back({at(length * 1.08, 0, 0), QStringLiteral("%1 · %2").arg(member.value(QLatin1String("memberId")).toInt())
                                                         .arg(section.isEmpty() ? QStringLiteral("⊘ seção") : section)});
        m_memberEnds.push_back({id, at(length, 0, 0), x, y, z});
        ++m_count;
    }
    for (const QJsonValue &o : options) {
        const QJsonObject mesh = o.toObject().value(QLatin1String("mesh")).toObject();
        const QJsonArray points = mesh.value(QLatin1String("points")).toArray();
        const QJsonArray triangles = mesh.value(QLatin1String("triangles")).toArray();
        const QJsonArray colors = mesh.value(QLatin1String("colors")).toArray();
        const auto vertex = [&points](int i) { return Point {points[3 * i].toDouble(), points[3 * i + 1].toDouble(), points[3 * i + 2].toDouble()}; };
        for (int t = 0; t + 2 < triangles.size(); t += 3) {
            const int i = triangles[t].toInt(), j = triangles[t + 1].toInt(), k = triangles[t + 2].toInt();
            if (std::max({i, j, k}) * 3 + 2 >= points.size() || std::min({i, j, k}) < 0) {
                continue;
            }
            const QColor color = t + 2 < colors.size() ? QColor(colors[t].toInt(), colors[t + 1].toInt(), colors[t + 2].toInt()) : QColor(0xd8, 0x8a, 0x2c);
            addTriangle(vertex(i), vertex(j), vertex(k), color, 0);
        }
    }
    rebuildArrows();
    update();
}

void NodeView::setLoads(const QJsonArray &memberLoads)
{
    m_loads = memberLoads;
    rebuildArrows();
    update();
}

void NodeView::setBearingMember(int memberId)
{
    m_bearingMemberId = memberId;
    update();
}

void NodeView::rebuildArrows()
{
    m_arrows.clear();
    if (m_memberEnds.empty() || m_loads.isEmpty()) {
        return;
    }
    const double arrowLen = std::max(60.0, 0.22 * m_extent);
    const auto fmtVal = [](double v) {
        return QString::number(v, 'f', std::abs(v) >= 100.0 ? 0 : 1).replace(QLatin1Char('.'), QLatin1Char(','));
    };
    const auto addVec = [&](const Point &origin, const Point &dir, double sign, double len, const QColor &color, const QString &label, bool isMoment) {
        const Point to {origin[0] + sign * len * dir[0], origin[1] + sign * len * dir[1], origin[2] + sign * len * dir[2]};
        m_arrows.push_back({origin, to, color, label, isMoment});
    };
    for (const QJsonValue &lv : m_loads) {
        const QJsonObject lo = lv.toObject();
        const int mid = lo.value(QLatin1String("memberId")).toInt();
        const MemberEnd *end = nullptr;
        for (const MemberEnd &me : m_memberEnds) {
            if (me.id == mid) {
                end = &me;
                break;
            }
        }
        if (!end) {
            continue;
        }
        const double s = lo.value(QLatin1String("end")).toString() == QLatin1String("I") ? -1.0 : 1.0;
        const double N = s * lo.value(QLatin1String("N")).toDouble();
        const double Vy = s * lo.value(QLatin1String("Vy")).toDouble();
        const double Vz = s * lo.value(QLatin1String("Vz")).toDouble();
        const double T = s * lo.value(QLatin1String("T")).toDouble();
        const double My = s * lo.value(QLatin1String("My")).toDouble();
        const double Mz = s * lo.value(QLatin1String("Mz")).toDouble();

        if (std::abs(N) >= 100.0) {
            addVec(end->tip, end->x, N >= 0.0 ? 1.0 : -1.0, arrowLen, QColor(0xd6, 0x36, 0x38),
                   QStringLiteral("N %1 kN").arg(fmtVal(N / 1.0e3)), false);
        }
        if (std::abs(Vy) >= 100.0) {
            addVec(end->tip, end->y, Vy >= 0.0 ? 1.0 : -1.0, arrowLen, QColor(0xe6, 0x5c, 0x00),
                   QStringLiteral("Vy %1 kN").arg(fmtVal(Vy / 1.0e3)), false);
        }
        if (std::abs(Vz) >= 100.0) {
            addVec(end->tip, end->z, Vz >= 0.0 ? 1.0 : -1.0, arrowLen, QColor(0xe6, 0x5c, 0x00),
                   QStringLiteral("Vz %1 kN").arg(fmtVal(Vz / 1.0e3)), false);
        }
        if (std::abs(Mz) >= 1.0e5) {
            addVec(end->tip, end->z, Mz >= 0.0 ? 1.0 : -1.0, arrowLen * 0.85, QColor(0x8e, 0x24, 0xaa),
                   QStringLiteral("Mz %1 kN·m").arg(fmtVal(Mz / 1.0e6)), true);
        }
        if (std::abs(My) >= 1.0e5) {
            addVec(end->tip, end->y, My >= 0.0 ? 1.0 : -1.0, arrowLen * 0.85, QColor(0x8e, 0x24, 0xaa),
                   QStringLiteral("My %1 kN·m").arg(fmtVal(My / 1.0e6)), true);
        }
        if (std::abs(T) >= 1.0e5) {
            addVec(end->tip, end->x, T >= 0.0 ? 1.0 : -1.0, arrowLen * 0.85, QColor(0x8e, 0x24, 0xaa),
                   QStringLiteral("T %1 kN·m").arg(fmtVal(T / 1.0e6)), true);
        }
    }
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
    // profundidade por pixel (as pecas se atravessam: ordenar faces inteiras erra), com o dobro da resolucao para suavizar as bordas
    constexpr int kSample = 2;
    const int w = std::max(1, width() * kSample), h = std::max(1, height() * kSample);
    QImage image(w, h, QImage::Format_RGB32);
    image.fill(QColor(0xee, 0xf2, 0xf8));
    std::vector<float> zbuffer(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 1e30f);
    const auto put = [&](int x, int y, double z, QRgb color) {
        if (x >= 0 && y >= 0 && x < w && y < h && z < zbuffer[static_cast<std::size_t>(y) * w + x]) {
            zbuffer[static_cast<std::size_t>(y) * w + x] = static_cast<float>(z);
            reinterpret_cast<QRgb *>(image.scanLine(y))[x] = color;
        }
    };
    const auto triangle = [&](const Point &a, const Point &b, const Point &cc, QRgb color) {
        const double area = (b[0] - a[0]) * (cc[1] - a[1]) - (cc[0] - a[0]) * (b[1] - a[1]);
        if (std::abs(area) < 1e-9) {
            return;
        }
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min({a[0], b[0], cc[0]})))), x1 = std::min(w - 1, static_cast<int>(std::ceil(std::max({a[0], b[0], cc[0]}))));
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min({a[1], b[1], cc[1]})))), y1 = std::min(h - 1, static_cast<int>(std::ceil(std::max({a[1], b[1], cc[1]}))));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const double px = x + 0.5, py = y + 0.5;
                const double u = ((b[0] - px) * (cc[1] - py) - (cc[0] - px) * (b[1] - py)) / area;
                const double v = ((cc[0] - px) * (a[1] - py) - (a[0] - px) * (cc[1] - py)) / area;
                if (u >= -1e-9 && v >= -1e-9 && u + v <= 1.0 + 1e-9) {
                    put(x, y, u * a[2] + v * b[2] + (1.0 - u - v) * cc[2], color);
                }
            }
        }
    };
    const auto line = [&](const Point &a, const Point &b, QRgb color) {
        const int steps = static_cast<int>(std::max(std::abs(b[0] - a[0]), std::abs(b[1] - a[1]))) + 1;
        for (int k = 0; k <= steps; ++k) {
            const double t = static_cast<double>(k) / steps;
            const double z = a[2] + t * (b[2] - a[2]) - 0.02 / std::max(scale, 1e-6);   // a aresta fica um pouco a frente da face
            put(static_cast<int>(a[0] + t * (b[0] - a[0])), static_cast<int>(a[1] + t * (b[1] - a[1])), z, color);
        }
    };
    Point light {0.4, -0.7, 0.6};
    normalize(light);
    for (const Face &face : m_faces) {
        std::vector<Point> screen;
        for (const Point &p : face.corners) {
            Point q = view(p);
            screen.push_back({q[0] * kSample, q[1] * kSample, q[2]});
        }
        if (screen.size() < 3) {
            line(screen.front(), screen.back(), qRgb(0x1b, 0x24, 0x30));
            continue;
        }
        const Point &o = face.corners[0];
        Point n = cross({face.corners[1][0] - o[0], face.corners[1][1] - o[1], face.corners[1][2] - o[2]},
                        {face.corners[2][0] - o[0], face.corners[2][1] - o[1], face.corners[2][2] - o[2]});
        normalize(n);
        const double facing = std::abs(dot(n, light));
        const int tone = static_cast<int>(150 + 70 * facing);
        const double lit = 0.55 + 0.45 * facing;
        const QColor fill = face.color.isValid()
                                ? QColor(static_cast<int>(face.color.red() * lit), static_cast<int>(face.color.green() * lit), static_cast<int>(face.color.blue() * lit))
                                : QColor(tone - 12, tone, std::min(255, tone + 16));
        for (std::size_t k = 1; k + 1 < screen.size(); ++k) {
            triangle(screen[0], screen[k], screen[k + 1], fill.rgb());
        }
        if (!face.color.isValid()) {   // arestas so nos perfis (as pecas vem trianguladas)
            const QRgb edge = fill.darker(122).rgb();
            for (std::size_t k = 0; k < screen.size(); ++k) {
                line(screen[k], screen[(k + 1) % screen.size()], edge);
            }
        }
    }
    painter.drawImage(rect(), image.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x0d, 0x7f, 0xb9));
    const Point node = view({0, 0, 0});
    painter.drawEllipse(QPointF(node[0], node[1]), 5, 5);
    painter.setPen(QColor(0x1b, 0x24, 0x30));
    for (const Label &label : m_labels) {
        const Point s = view(label.at);
        painter.drawText(QPointF(s[0], s[1]), label.text);
    }
    // Setas de esforcos (N, Vy, Vz, T, My, Mz) na ponta livre das barras
    if (width() > 260 && !m_arrows.empty()) {
        QFont af = painter.font();
        af.setPointSize(8);
        af.setBold(true);
        painter.setFont(af);
        for (const ForceArrow &ar : m_arrows) {
            const Point p0 = view(ar.from), p1 = view(ar.to);
            const QPointF a(p0[0], p0[1]), b(p1[0], p1[1]);
            const QPointF d = b - a;
            const double len = std::hypot(d.x(), d.y());
            if (len < 4.0) {
                continue;
            }
            const QPointF u(d.x() / len, d.y() / len);
            const QPointF n(-u.y(), u.x());
            painter.setPen(QPen(ar.color, 2.4, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(a, b);
            const auto drawHead = [&](const QPointF &tip) {
                QPolygonF head;
                head << tip << (tip - u * 10.0 + n * 4.5) << (tip - u * 10.0 - n * 4.5);
                painter.setPen(Qt::NoPen);
                painter.setBrush(ar.color);
                painter.drawPolygon(head);
            };
            drawHead(b);
            if (ar.isMoment) {
                drawHead(b - u * 7.0);   // seta dupla = vetor momento
            }
            painter.setPen(ar.color.darker(115));
            painter.drawText(b + u * 5.0 + QPointF(3.0, -3.0), ar.label);
        }
    }
    // Simbolo visual de apoio/engaste na extremidade da barra de apoio (base)
    if (width() > 260 && m_bearingMemberId >= 0) {
        for (const MemberEnd &me : m_memberEnds) {
            if (me.id != m_bearingMemberId) {
                continue;
            }
            const double span = std::max(75.0, 0.18 * m_extent);
            const double hatch = std::max(30.0, 0.07 * m_extent);
            const Point pA {me.tip[0] - span * me.y[0], me.tip[1] - span * me.y[1], me.tip[2] - span * me.y[2]};
            const Point pB {me.tip[0] + span * me.y[0], me.tip[1] + span * me.y[1], me.tip[2] + span * me.y[2]};
            const Point pC {me.tip[0] - span * me.z[0], me.tip[1] - span * me.z[1], me.tip[2] - span * me.z[2]};
            const Point pD {me.tip[0] + span * me.z[0], me.tip[1] + span * me.z[1], me.tip[2] + span * me.z[2]};
            const Point sA = view(pA), sB = view(pB), sC = view(pC), sD = view(pD);
            const QColor baseColor(0xc6, 0x28, 0x28);
            painter.setPen(QPen(baseColor, 3.0, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(sA[0], sA[1]), QPointF(sB[0], sB[1]));
            painter.drawLine(QPointF(sC[0], sC[1]), QPointF(sD[0], sD[1]));
            // Hachuras de engaste saindo da base ao longo do eixo da barra (+x)
            painter.setPen(QPen(baseColor, 1.8, Qt::SolidLine, Qt::RoundCap));
            for (int k = -2; k <= 2; ++k) {
                const double f = 0.42 * k;
                const Point h0 {me.tip[0] + f * span * me.y[0], me.tip[1] + f * span * me.y[1], me.tip[2] + f * span * me.y[2]};
                const Point h1 {h0[0] + hatch * me.x[0] + 0.35 * hatch * me.y[0],
                                h0[1] + hatch * me.x[1] + 0.35 * hatch * me.y[1],
                                h0[2] + hatch * me.x[2] + 0.35 * hatch * me.y[2]};
                const Point q0 = view(h0), q1 = view(h1);
                painter.drawLine(QPointF(q0[0], q0[1]), QPointF(q1[0], q1[1]));
            }
            const Point sTip = view({me.tip[0] + 1.5 * hatch * me.x[0], me.tip[1] + 1.5 * hatch * me.x[1], me.tip[2] + 1.5 * hatch * me.x[2]});
            QFont bf = painter.font();
            bf.setPointSize(8);
            bf.setBold(true);
            painter.setFont(bf);
            const QString tag = QStringLiteral("APOIO (BASE)");
            const QRectF box(sTip[0] - 42.0, sTip[1] - 10.0, 88.0, 18.0);
            painter.setPen(QPen(baseColor, 1.2));
            painter.setBrush(QColor(255, 240, 240, 230));
            painter.drawRoundedRect(box, 4.0, 4.0);
            painter.setPen(baseColor.darker(120));
            painter.drawText(box, Qt::AlignCenter, tag);
            break;
        }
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
