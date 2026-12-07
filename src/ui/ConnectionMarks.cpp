#include "ConnectionMarks.h"

#include <QLabel>
#include <QMouseEvent>
#include <QSet>
#include <algorithm>
#include <QTimer>
#include <QToolTip>
#include <QEnterEvent>

namespace Structura::UI {

using namespace Structura::App::Services;

/// Um selo: circulo com a cor do estado e o simbolo (✔ ▲ ✖ ⊘ ○ ⟳ ⁇) em branco, 22 px, fonte 14 px: legivel em zoom normal.
class ConnectionMarks::Badge final : public QLabel
{
public:
    Badge(int id, QWidget *parent, ConnectionMarks *owner)
        : QLabel(parent)
        , m_id(id)
        , m_owner(owner)
    {
        setAlignment(Qt::AlignCenter);
        setFixedSize(22, 22);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
    }

    int connectionId() const { return m_id; }
    ConnectionStateService::VisualState visual {ConnectionStateService::VisualState::NotCalculated};

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QLabel::enterEvent(event);
        m_hover = true;
        // dica ao passar o mouse, sem depender do mouse parado nem da entrega do evento de dica pelo widget do VTK
        QTimer::singleShot(250, this, [this]() {
            if (m_hover) {
                QToolTip::showText(mapToGlobal(QPoint(width() / 2, height())), toolTip(), this);
            }
        });
    }
    void leaveEvent(QEvent *event) override
    {
        QLabel::leaveEvent(event);
        m_hover = false;
        QToolTip::hideText();
    }
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            emit m_owner->clicked(m_id);
            event->accept();
            return;
        }
        QLabel::mousePressEvent(event);
    }
    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            emit m_owner->doubleClicked(m_id);
            event->accept();
            return;
        }
        QLabel::mouseDoubleClickEvent(event);
    }

private:
    int m_id;
    ConnectionMarks *m_owner;
    bool m_hover {false};
};

ConnectionMarks::ConnectionMarks(QWidget *parent)
    : QObject(parent)
    , m_parent(parent)
{
}

void ConnectionMarks::setMarks(const QVector<Mark> &marks)
{
    QSet<int> keep;
    for (const Mark &mark : marks) {
        keep.insert(mark.connectionId);
        Badge *badge = m_badges.value(mark.connectionId, nullptr);
        if (!badge) {
            badge = new Badge(mark.connectionId, m_parent, this);
            m_badges.insert(mark.connectionId, badge);
        }
        const auto visual = ConnectionStateService::visualState(mark.state);
        badge->visual = visual;
        badge->setText(ConnectionStateService::visualSymbol(visual));
        badge->setStyleSheet(QStringLiteral("QLabel { background:%1; color:white; border:1px solid white; border-radius:11px; font-size:14px; font-weight:700; }").arg(ConnectionStateService::visualColorHex(visual)));
        QString tip = QStringLiteral("<b>%1</b><br>%2<br>%3").arg(mark.title.toHtmlEscaped(), ConnectionStateService::resistanceText(mark.state).toHtmlEscaped(), mark.mechanicalValidated ? ConnectionStateService::requirementText(mark.state).toHtmlEscaped() : tr("Modelo mecânico: não disponível").toHtmlEscaped());
        const QString cause = !mark.state.category.isEmpty() ? ConnectionStateService::unverifiableLabel(mark.state) + (mark.state.cause.isEmpty() ? QString() : QStringLiteral(" — ") + mark.state.cause) : mark.state.cause;
        if (!cause.isEmpty()) {
            tip += QStringLiteral("<br>") + tr("Causa: %1").arg(cause.toHtmlEscaped());
        }
        badge->setToolTip(tip);
        badge->setProperty("world", QVariant::fromValue(mark.world));
    }
    for (auto it = m_badges.begin(); it != m_badges.end();) {
        if (!keep.contains(it.key())) {
            it.value()->deleteLater();
            it = m_badges.erase(it);
        } else {
            ++it;
        }
    }
    applyVisibility();
}

void ConnectionMarks::reposition(const Projector &projector)
{
    // 1b: ligacoes no mesmo no caem no mesmo ponto da tela: os selos sao afastados (espiral de posicoes livres) para nenhum cobrir outro
    QList<int> ids = m_badges.keys();
    std::sort(ids.begin(), ids.end());
    QVector<QRect> placed;
    for (const int id : ids) {
        Badge *badge = m_badges.value(id);
        const auto point = projector ? projector(badge->property("world").value<QVector3D>()) : std::nullopt;
        badge->setProperty("onScreen", point.has_value());
        if (!point) {
            continue;
        }
        const int w = badge->width(), h = badge->height();
        const int gap = 3;
        const QPoint center(static_cast<int>(point->x()), static_cast<int>(point->y()));
        QRect rect(center.x() - w / 2, center.y() - h / 2, w, h);
        // candidatos: o proprio ponto, depois para a direita/esquerda e para cima/baixo, em aneis crescentes
        QVector<QPoint> offsets {QPoint(0, 0)};
        for (int ring = 1; ring <= 8; ++ring) {
            const int step = ring * (w + gap);
            offsets << QPoint(step, 0) << QPoint(-step, 0) << QPoint(0, -step) << QPoint(0, step) << QPoint(step, -step) << QPoint(-step, -step) << QPoint(step, step) << QPoint(-step, step);
        }
        for (const QPoint &offset : offsets) {
            const QRect candidate = rect.translated(offset);
            bool free = true;
            for (const QRect &other : placed) {
                if (candidate.adjusted(-gap, -gap, gap, gap).intersects(other)) {
                    free = false;
                    break;
                }
            }
            if (free) {
                rect = candidate;
                break;
            }
        }
        placed.append(rect);
        badge->move(rect.topLeft());
    }
    applyVisibility();
}

void ConnectionMarks::setShown(bool shown)
{
    m_shown = shown;
    applyVisibility();
}

void ConnectionMarks::setOnlyState(std::optional<ConnectionStateService::VisualState> only)
{
    m_only = only;
    applyVisibility();
}

void ConnectionMarks::setVisibleIds(const QSet<int> &ids, bool active)
{
    m_visibleIds = ids;
    m_filterActive = active;
    applyVisibility();
}

void ConnectionMarks::applyVisibility()
{
    for (auto it = m_badges.begin(); it != m_badges.end(); ++it) {
        Badge *badge = it.value();
        bool show = m_shown;
        if (show && m_only && badge->visual != *m_only) {
            show = false;
        }
        if (show && m_filterActive && !m_visibleIds.contains(it.key())) {
            show = false;
        }
        const QVariant onScreen = badge->property("onScreen");
        if (show && onScreen.isValid() && !onScreen.toBool()) {
            show = false;   // fora da tela
        }
        badge->setVisible(show);
        if (show) {
            badge->raise();
        }
    }
}

int ConnectionMarks::visibleCount() const
{
    int n = 0;
    for (const auto *badge : m_badges) {
        n += badge->isVisibleTo(m_parent) ? 1 : 0;
    }
    return n;
}

QString ConnectionMarks::symbolOf(int connectionId) const
{
    const auto *badge = m_badges.value(connectionId, nullptr);
    return badge ? badge->text() : QString();
}

QString ConnectionMarks::tooltipOf(int connectionId) const
{
    const auto *badge = m_badges.value(connectionId, nullptr);
    return badge ? badge->toolTip() : QString();
}

QWidget *ConnectionMarks::badgeOf(int connectionId) const
{
    return m_badges.value(connectionId, nullptr);
}

QSize ConnectionMarks::badgeSize() const
{
    return QSize(22, 22);
}

int ConnectionMarks::badgeFontPixels() const
{
    return 14;
}

} // namespace Structura::UI
