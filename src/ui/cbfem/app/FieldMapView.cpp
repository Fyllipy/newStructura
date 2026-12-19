#include "FieldMapView.h"

#include <QHBoxLayout>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <QWheelEvent>

#ifdef CBFEM_APP_VTK
#include "viewer.h"
#endif

#include <algorithm>

namespace Structura::Cbfem {

FieldMapView::FieldMapView(QWidget *parent)
    : QWidget(parent), m_arrays(new QComboBox), m_scale(new QDoubleSpinBox), m_picture(new QLabel), m_resizeTimer(new QTimer(this))
{
    auto *layout = new QVBoxLayout(this);
    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel(QStringLiteral("Campo")));
    row->addWidget(m_arrays, 1);
    row->addWidget(new QLabel(QStringLiteral("Deformada ×")));
    row->addWidget(m_scale);
    layout->addLayout(row);
    layout->addWidget(m_picture, 1);
    m_scale->setRange(0.0, 1000.0);
    m_picture->setAlignment(Qt::AlignCenter);
    m_picture->setMinimumSize(320, 240);
    m_picture->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_picture->setWordWrap(true);
    m_picture->installEventFilter(this);
    m_picture->setText(QStringLiteral("Abra um resultado para ver o mapa."));
    m_picture->setToolTip(QStringLiteral("Arrastar (esq. ou dir.): girar (Z para cima) · Botão do meio (ou Shift+arrastar): mover · Roda: zoom · Duplo clique: centralizar"));
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(60);
    connect(m_resizeTimer, &QTimer::timeout, this, [this] { render(); });
    connect(m_arrays, &QComboBox::currentIndexChanged, this, [this] { render(); });
    connect(m_scale, &QDoubleSpinBox::valueChanged, this, [this] { render(); });
}

FieldMapView::~FieldMapView() = default;

bool FieldMapView::available()
{
#ifdef CBFEM_APP_VTK
    return true;
#else
    return false;
#endif
}

bool FieldMapView::load(const QString &path)
{
    m_path.clear();
    m_image = {};
    m_session.reset();
    {
        const QSignalBlocker blocker(m_arrays);
        m_arrays->clear();
    }
#ifdef CBFEM_APP_VTK
    const cbfem_viewer::Summary summary = cbfem_viewer::summarize(path.toStdString());
    if (!summary.error.empty() || summary.cellArrays.empty()) {
        m_picture->setText(QStringLiteral("⊘ sem campos para mostrar: ") + QString::fromStdString(summary.error));
        return false;
    }
    auto session = std::make_unique<cbfem_viewer::Session>();
    std::string loadError;
    if (!session->load(path.toStdString(), loadError)) {
        m_picture->setText(QStringLiteral("⊘ sem campos para mostrar: ") + QString::fromStdString(loadError));
        return false;
    }
    m_session = std::move(session);
    m_path = path;
    m_azimuth = m_elevation = m_panX = m_panY = 0.0;
    m_zoom = 1.0;
    {
        const QSignalBlocker blocker(m_arrays);
        for (const std::string &name : summary.cellArrays) {
            if (name.rfind("component", 0) != 0) {   // identificadores, nao grandezas
                m_arrays->addItem(QString::fromStdString(name));
            }
        }
        m_arrays->setCurrentIndex(std::max(0, m_arrays->findText(QStringLiteral("equivalentPlasticStrain"))));
    }
    return render();
#else
    Q_UNUSED(path);
    m_picture->setText(QStringLiteral("⊘ mapa de cor não disponível neste build (sem o VTK)."));
    return false;
#endif
}

bool FieldMapView::show(const QString &array, double deformationScale)
{
    if (m_path.isEmpty() || (!array.isEmpty() && m_arrays->findText(array) < 0)) {
        return false;
    }
    {
        const QSignalBlocker a(m_arrays), s(m_scale);
        if (!array.isEmpty()) {
            m_arrays->setCurrentText(array);
        }
        m_scale->setValue(deformationScale);
    }
    return render();
}

void FieldMapView::rotate(double azimuth, double elevation)
{
    m_azimuth += azimuth;
    m_elevation = std::clamp(m_elevation + elevation, -110.0, 64.0);   // com base +25°: [-85°, +89°] sem inverter nos polos
    render();
}

bool FieldMapView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_picture && !m_path.isEmpty()) {
        if (event->type() == QEvent::MouseButtonDblClick) {
            m_azimuth = m_elevation = m_panX = m_panY = 0.0;
            m_zoom = 1.0;
            render();
            return true;
        }
        if (event->type() == QEvent::MouseButtonPress) {
            const auto *me = static_cast<QMouseEvent *>(event);
            m_press = me->position();
            m_panning = (me->button() == Qt::MiddleButton) || (me->modifiers() & Qt::ShiftModifier);
            m_dragging = (me->button() == Qt::LeftButton || me->button() == Qt::RightButton || me->button() == Qt::MiddleButton);
            m_dragThrottle.start();
            return true;
        }
        if (event->type() == QEvent::MouseMove && m_dragging) {
            if (!m_dragThrottle.isValid() || m_dragThrottle.elapsed() >= 25) {
                const QPointF cur = static_cast<QMouseEvent *>(event)->position();
                const QPointF moved = cur - m_press;
                m_press = cur;
                m_dragThrottle.restart();
                if (m_panning) {
                    const double scale = 2.0 / std::max(1, std::min(m_picture->width(), m_picture->height()));
                    m_panX -= moved.x() * scale;
                    m_panY += moved.y() * scale;
                    render();
                } else {
                    rotate(-0.45 * moved.x(), 0.45 * moved.y());
                }
            }
            return true;
        }
        if (event->type() == QEvent::MouseButtonRelease && m_dragging) {
            const QPointF cur = static_cast<QMouseEvent *>(event)->position();
            const QPointF moved = cur - m_press;
            const bool wasPan = m_panning;
            m_dragging = false;
            m_panning = false;
            if (moved.manhattanLength() > 0.5) {
                if (wasPan) {
                    const double scale = 2.0 / std::max(1, std::min(m_picture->width(), m_picture->height()));
                    m_panX -= moved.x() * scale;
                    m_panY += moved.y() * scale;
                    render();
                } else {
                    rotate(-0.45 * moved.x(), 0.45 * moved.y());
                }
            }
            return true;
        }
        if (event->type() == QEvent::Wheel) {
            m_zoom = std::clamp(m_zoom * (static_cast<QWheelEvent *>(event)->angleDelta().y() > 0 ? 1.18 : 1.0 / 1.18), 0.2, 20.0);
            render();
            return true;
        }
        if (event->type() == QEvent::Resize) {
            m_resizeTimer->start();
        }
    }
    return QWidget::eventFilter(watched, event);
}

bool FieldMapView::render()
{
#ifdef CBFEM_APP_VTK
    if (m_path.isEmpty() || !m_session) {
        return false;
    }
    cbfem_viewer::RenderOptions options;
    options.array = m_arrays->currentText().toStdString();
    options.deformationScale = m_scale->value();
    options.width = std::max(m_picture->width(), 320);
    options.height = std::max(m_picture->height(), 240);
    options.azimuth = m_azimuth;
    options.elevation = m_elevation;
    options.zoom = m_zoom;
    options.panX = m_panX;
    options.panY = m_panY;
    int w = 0, h = 0;
    std::string error;
    if (!m_session->renderRgba(options, m_rgba, w, h, error)) {
        m_picture->setText(QStringLiteral("⊘ mapa não desenhado: ") + QString::fromStdString(error));
        return false;
    }
    m_image = QImage(m_rgba.data(), w, h, w * 4, QImage::Format_RGBA8888).copy();
    m_picture->setPixmap(QPixmap::fromImage(m_image));
    return true;
#else
    return false;
#endif
}

} // namespace Structura::Cbfem
