#pragma once

// Miniatura em isometrica das barras do modelo, com o no em analise destacado (mockup 02_no). Somente leitura.
// Cada barra pode trazer o numero do modelo (rotulo desenhado no meio dela) e ser destacada (par selecionado).

#include <QFontMetrics>
#include <QPaintEvent>
#include <QPainter>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <algorithm>
#include <array>
#include <cmath>

namespace Structura::UI {

class NodeMiniature final : public QWidget
{
public:
    using Point3 = std::array<double, 3>;
    struct Bar {
        Point3 a {};
        Point3 b {};
        int memberId {0};   ///< numero da barra no modelo; 0 = sem rotulo
    };

    explicit NodeMiniature(QWidget *parent = nullptr) : QWidget(parent)
    {
        setObjectName(QStringLiteral("nodeMiniature"));
        setMinimumSize(260, 200);
    }

    void setBars(const QVector<Bar> &bars, const Point3 &node, const QString &caption)
    {
        m_bars = bars;
        m_node = node;
        setProperty("segmentCount", static_cast<int>(bars.size()));
        setProperty("caption", caption);
        setProperty("barLabels", barLabels());
        update();
    }
    /// Compatibilidade: barras sem numero.
    void setModel(const QVector<QPair<Point3, Point3>> &bars, const Point3 &node, const QString &caption)
    {
        QVector<Bar> labeled;
        for (const auto &b : bars) {
            labeled.append({b.first, b.second, 0});
        }
        setBars(labeled, node, caption);
    }
    /// Numeros das barras rotuladas, em ordem crescente e sem repeticao.
    [[nodiscard]] QStringList barLabels() const
    {
        QSet<int> ids;
        for (const Bar &b : m_bars) {
            if (b.memberId > 0) {
                ids.insert(b.memberId);
            }
        }
        QList<int> sorted(ids.begin(), ids.end());
        std::sort(sorted.begin(), sorted.end());
        QStringList out;
        for (const int id : sorted) {
            out << QString::number(id);
        }
        return out;
    }
    /// Barras do par selecionado (desenhadas mais grossas e em azul).
    void setHighlightedMembers(const QSet<int> &ids)
    {
        m_highlighted = ids;
        QStringList text;
        QList<int> sorted(ids.begin(), ids.end());
        std::sort(sorted.begin(), sorted.end());
        for (const int id : sorted) {
            text << QString::number(id);
        }
        setProperty("highlightedMembers", text);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor(Qt::white));
        p.setPen(QColor(0xd5, 0xdc, 0xe6));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        if (m_bars.isEmpty()) {
            p.setPen(QColor(0x6b, 0x77, 0x88));
            p.drawText(rect(), Qt::AlignCenter, QObject::tr("sem geometria do modelo"));
            return;
        }
        // isometrica com Z vertical (convencao do modelo): u = (x - y) cos30; para baixo = (x + y) sen30 - z
        const auto project = [](const Point3 &q) { return QPointF((q[0] - q[1]) * 0.866, (q[0] + q[1]) * 0.5 - q[2]); };
        QRectF box(project(m_node), QSizeF(0, 0));
        for (const auto &bar : m_bars) {
            for (const QPointF &q : {project(bar.a), project(bar.b)}) {
                box.setLeft(std::min(box.left(), q.x()));
                box.setRight(std::max(box.right(), q.x()));
                box.setTop(std::min(box.top(), q.y()));
                box.setBottom(std::max(box.bottom(), q.y()));
            }
        }
        const double margin = 18.0;
        const double scale = std::min((width() - 2 * margin) / std::max(box.width(), 1e-9), (height() - 2 * margin) / std::max(box.height(), 1e-9));
        const QPointF shift(width() / 2.0 - box.center().x() * scale, height() / 2.0 - box.center().y() * scale);
        const auto map = [&](const Point3 &q) { return project(q) * scale + shift; };
        for (const auto &bar : m_bars) {
            const bool on = bar.memberId > 0 && m_highlighted.contains(bar.memberId);
            p.setPen(on ? QPen(QColor(0x1f, 0x6f, 0xe0), 3.2) : QPen(QColor(0x7d, 0x8d, 0xa6), 1.4));
            p.drawLine(map(bar.a), map(bar.b));
        }
        // numero de cada barra no meio dela
        const QFontMetrics fm(p.font());
        for (const auto &bar : m_bars) {
            if (bar.memberId <= 0) {
                continue;
            }
            const QPointF mid = (map(bar.a) + map(bar.b)) / 2.0;
            const QString text = QString::number(bar.memberId);
            const QRectF tag(mid.x() - fm.horizontalAdvance(text) / 2.0 - 3.0, mid.y() - fm.height() / 2.0 - 1.0, fm.horizontalAdvance(text) + 6.0, fm.height() + 2.0);
            const bool on = m_highlighted.contains(bar.memberId);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 225));
            p.drawRoundedRect(tag, 3.0, 3.0);
            p.setPen(on ? QColor(0x1f, 0x6f, 0xe0) : QColor(0x1b, 0x24, 0x30));
            p.drawText(tag, Qt::AlignCenter, text);
        }
        const QPointF mark = map(m_node);
        p.setPen(QPen(QColor(0xf2, 0x91, 0x00), 3.0));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(mark, 9.0, 9.0);
        p.setBrush(QColor(0x5b, 0x67, 0x77));
        p.setPen(Qt::NoPen);
        p.drawEllipse(mark, 3.5, 3.5);
        setProperty("highlightPixel", mark.toPoint());
        const QString caption = property("caption").toString();
        QRectF tag(mark.x() + 14.0, mark.y() - fm.height(), fm.horizontalAdvance(caption) + 12.0, fm.height() + 6.0);
        if (tag.right() > width() - 2) {
            tag.moveRight(mark.x() - 14.0);
        }
        tag.moveTop(std::clamp(tag.top(), 2.0, std::max(2.0, height() - tag.height() - 2.0)));
        p.setPen(QColor(0xd5, 0xdc, 0xe6));
        p.setBrush(QColor(Qt::white));
        p.drawRect(tag);
        p.setPen(QColor(0x1b, 0x24, 0x30));
        p.drawText(tag, Qt::AlignCenter, caption);
    }

private:
    QVector<Bar> m_bars;
    QSet<int> m_highlighted;
    Point3 m_node {0.0, 0.0, 0.0};
};

} // namespace Structura::UI
