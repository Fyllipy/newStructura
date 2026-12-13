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

FieldMapView::FieldMapView(QWidget *parent) : QWidget(parent), m_arrays(new QComboBox), m_scale(new QDoubleSpinBox), m_picture(new QLabel)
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
    connect(m_arrays, &QComboBox::currentIndexChanged, this, [this] { render(); });
    connect(m_scale, &QDoubleSpinBox::valueChanged, this, [this] { render(); });
}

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
    m_path = path;
    m_azimuth = m_elevation = 0.0;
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
    m_elevation = std::clamp(m_elevation + elevation, -85.0, 85.0);
    render();
}

bool FieldMapView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_picture && !m_path.isEmpty()) {
        if (event->type() == QEvent::MouseButtonPress) {
            m_press = static_cast<QMouseEvent *>(event)->position();
            return true;
        }
        if (event->type() == QEvent::MouseButtonRelease) {
            const QPointF moved = static_cast<QMouseEvent *>(event)->position() - m_press;
            rotate(-0.5 * moved.x(), 0.5 * moved.y());
            return true;
        }
        if (event->type() == QEvent::Wheel) {
            m_zoom = std::clamp(m_zoom * (static_cast<QWheelEvent *>(event)->angleDelta().y() > 0 ? 1.2 : 1.0 / 1.2), 0.2, 20.0);
            render();
            return true;
        }
        if (event->type() == QEvent::Resize) {
            render();
        }
    }
    return QWidget::eventFilter(watched, event);
}

bool FieldMapView::render()
{
#ifdef CBFEM_APP_VTK
    if (m_path.isEmpty() || !m_dir.isValid()) {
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
    const QString png = m_dir.filePath(QStringLiteral("mapa.png"));
    const std::string error = cbfem_viewer::renderToPng(m_path.toStdString(), options, png.toStdString());
    if (!error.empty() || !m_image.load(png)) {
        m_picture->setText(QStringLiteral("⊘ mapa não desenhado: ") + QString::fromStdString(error));
        return false;
    }
    m_picture->setPixmap(QPixmap::fromImage(m_image));
    return true;
#else
    return false;
#endif
}

} // namespace Structura::Cbfem
