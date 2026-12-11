#include "CbfemMomentRotationWidget.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPaintEvent>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace Structura::Cbfem {

QColor CbfemMomentRotationWidget::curveColor() { return QColor(0x0d, 0x7f, 0xb9); }
QColor CbfemMomentRotationWidget::limitColor() { return QColor(0x0a, 0x6a, 0x9b); }
QColor CbfemMomentRotationWidget::backgroundColor() { return QColor(0xf2, 0xf5, 0xfa); }

namespace {

/// Passo "redondo" (1, 2, 5 x 10^n) para a graduacao
double niceStep(double range, int divisions)
{
    const double raw = range / std::max(divisions, 1);
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    const double fraction = raw / magnitude;
    const double nice = fraction <= 1.0 ? 1.0 : (fraction <= 2.0 ? 2.0 : (fraction <= 5.0 ? 5.0 : 10.0));
    return nice * magnitude;
}

QString number(double value, int digits = 4)
{
    return QString::number(value, 'g', digits).replace('.', ',');
}

} // namespace

CbfemMomentRotationWidget::CbfemMomentRotationWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(420, 260);
    setAutoFillBackground(false);
}

void CbfemMomentRotationWidget::setRigidity(const std::optional<RigidityData> &rigidity, const QString &unavailableReason)
{
    m_rigidity = rigidity;
    m_reason = unavailableReason;
    update();
}

void CbfemMomentRotationWidget::paintEvent(QPaintEvent *)
{
    m_drawn.clear();
    m_end = m_design = QPointF();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), backgroundColor());
    const QFontMetricsF fm(p.font());
    const auto text = [&](const QString &s, const QPointF &at) {
        p.drawText(at, s);
        m_drawn.push_back({s, QRectF(at.x(), at.y() - fm.ascent(), fm.horizontalAdvance(s), fm.height())});
    };
    if (!showsCurve()) {
        p.setPen(QColor(0x5b, 0x67, 0x77));
        text(QStringLiteral("⊘ Curva momento–rotação indisponível: ") + (m_reason.isEmpty() ? QStringLiteral("o resultado não traz momento aplicado") : m_reason), QPointF(16.0, 28.0));
        return;
    }
    const RigidityData &r = *m_rigidity;
    // unidades de tela: kN·m e mrad (o resultado traz N·mm e rad)
    const auto toKnm = [](double nmm) { return nmm / 1.0e6; };
    const auto toMrad = [](double rad) { return rad * 1.0e3; };
    double maxM = 0.0, maxPhi = 0.0;
    for (const auto &pt : r.points) {
        maxM = std::max(maxM, toKnm(pt.moment));
        maxPhi = std::max(maxPhi, toMrad(pt.rotation));
    }
    maxM = std::max(maxM, toKnm(r.mjRd)) * 1.08;
    maxPhi = std::max(maxPhi, toMrad(r.phiCd)) * 1.08;
    const double marginL = 62.0, marginR = 20.0, marginT = 18.0, marginB = 44.0;
    m_plot = QRectF(marginL, marginT, width() - marginL - marginR, height() - marginT - marginB);
    const auto px = [&](double mrad) { return m_plot.left() + m_plot.width() * mrad / maxPhi; };
    const auto py = [&](double knm) { return m_plot.bottom() - m_plot.height() * knm / maxM; };

    p.setPen(QPen(QColor(0xcb, 0xd4, 0xe2), 1.0));
    p.setBrush(Qt::white);
    p.drawRect(m_plot);
    // graduacao
    p.setPen(QColor(0x5b, 0x67, 0x77));
    const double stepM = niceStep(maxM, 5), stepPhi = niceStep(maxPhi, 6);
    for (double m = 0.0; m <= maxM + 1e-9; m += stepM) {
        p.setPen(QPen(QColor(0xe3, 0xe8, 0xf0), 1.0));
        p.drawLine(QPointF(m_plot.left(), py(m)), QPointF(m_plot.right(), py(m)));
        p.setPen(QColor(0x5b, 0x67, 0x77));
        text(number(m), QPointF(8.0, py(m) + 4.0));
    }
    for (double f = 0.0; f <= maxPhi + 1e-9; f += stepPhi) {
        p.setPen(QPen(QColor(0xe3, 0xe8, 0xf0), 1.0));
        p.drawLine(QPointF(px(f), m_plot.top()), QPointF(px(f), m_plot.bottom()));
        p.setPen(QColor(0x5b, 0x67, 0x77));
        text(number(f), QPointF(px(f) - 8.0, m_plot.bottom() + 16.0));
    }
    p.setPen(QColor(0x1b, 0x24, 0x30));
    text(QStringLiteral("Rotação φ (mrad)"), QPointF(m_plot.center().x() - 40.0, height() - 8.0));
    text(QStringLiteral("M (kN·m)"), QPointF(8.0, 12.0));

    // Mj,Rd e 2/3 Mj,Rd
    p.setPen(QPen(limitColor(), 1.2, Qt::DashLine));
    p.drawLine(QPointF(m_plot.left(), py(toKnm(r.mjRd))), QPointF(m_plot.right(), py(toKnm(r.mjRd))));
    text(QStringLiteral("Mj,Rd = ") + number(toKnm(r.mjRd)) + QStringLiteral(" kN·m"), QPointF(m_plot.left() + 6.0, py(toKnm(r.mjRd)) - 4.0));
    p.setPen(QPen(QColor(0x8a, 0x94, 0xa3), 1.0, Qt::DotLine));
    p.drawLine(QPointF(m_plot.left(), py(toKnm(r.mjRd) * 2.0 / 3.0)), QPointF(m_plot.right(), py(toKnm(r.mjRd) * 2.0 / 3.0)));
    text(QStringLiteral("2/3 Mj,Rd"), QPointF(m_plot.right() - 62.0, py(toKnm(r.mjRd) * 2.0 / 3.0) - 4.0));

    // tangente inicial Sj,ini
    if (r.sjIni > 0.0) {
        const double phiEnd = std::min(maxPhi, maxM * 1.0e6 / r.sjIni * 1.0e3);
        p.setPen(QPen(QColor(0x8a, 0x94, 0xa3), 1.0, Qt::DashDotLine));
        p.drawLine(QPointF(px(0.0), py(0.0)), QPointF(px(phiEnd), py(toKnm(r.sjIni * phiEnd * 1.0e-3))));
    }
    // curva
    QPainterPath path;
    for (std::size_t i = 0; i < r.points.size(); ++i) {
        const QPointF at(px(toMrad(r.points[i].rotation)), py(toKnm(r.points[i].moment)));
        i == 0 ? path.moveTo(at) : path.lineTo(at);
        m_end = at;
    }
    p.setPen(QPen(curveColor(), 2.4));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    // MEd
    if (r.medReached && r.phiEd) {
        m_design = QPointF(px(toMrad(*r.phiEd)), py(toKnm(r.med)));
        p.setBrush(Qt::white);
        p.setPen(QPen(limitColor(), 2.0));
        p.drawEllipse(m_design, 4.5, 4.5);
        p.setPen(QColor(0x1b, 0x24, 0x30));
        text(QStringLiteral("MEd = ") + number(toKnm(r.med)) + QStringLiteral(" kN·m · φ = ") + number(toMrad(*r.phiEd)) + QStringLiteral(" mrad"), QPointF(m_design.x() + 8.0, m_design.y() + 16.0));
    }
    // legenda e classificacao
    p.setPen(QColor(0x1b, 0x24, 0x30));
    text(QStringLiteral("Sj,ini = ") + number(r.sjIni * 1.0e-9) + QStringLiteral(" kN·m/mrad"), QPointF(m_plot.right() - 190.0, m_plot.bottom() - 30.0));
    text(QStringLiteral("φCd = ") + number(toMrad(r.phiCd)) + QStringLiteral(" mrad (fim: critério de capacidade)"), QPointF(m_plot.right() - 270.0, m_plot.bottom() - 14.0));
    if (r.hasClassification) {
        text(QStringLiteral("INDICATIVO · ") + r.className, QPointF(m_plot.left() + 6.0, m_plot.top() + 16.0));
    } else {
        text(QStringLiteral("INDICATIVO"), QPointF(m_plot.left() + 6.0, m_plot.top() + 16.0));
    }
}

} // namespace Structura::Cbfem
