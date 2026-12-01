#pragma once

// U3 (Fase 3, Bloco 2) — Regua logaritmica Rotulada – Semirrigida – Rigida (mockup 06_classificacao.html).
// Desenha os tres trechos com os limites REALMENTE calculados (sMin = 0,5 EIv/Lv e sMax = 25 EIv/Lv)
// e marca Si (+) e Si (-) na posicao logaritmica correspondente. Sem dados ou limites, mostra aviso limpo.

#include <QColor>
#include <QPainter>
#include <QPen>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Structura::UI {

class StiffnessRulerWidget final : public QWidget
{
public:
    explicit StiffnessRulerWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("stiffnessRuler"));
        setMinimumHeight(86);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    void setData(double sMinKnm, double sMaxKnm, double siPosKnm, double siNegKnm, const QString &requiredLabel = {})
    {
        m_sMin = sMinKnm;
        m_sMax = sMaxKnm;
        m_siPos = siPosKnm;
        m_siNeg = siNegKnm;
        m_requiredLabel = requiredLabel;
        update();
    }

    [[nodiscard]] double sMin() const { return m_sMin; }
    [[nodiscard]] double sMax() const { return m_sMax; }
    [[nodiscard]] double siPositive() const { return m_siPos; }
    [[nodiscard]] double siNegative() const { return m_siNeg; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor(0xff, 0xff, 0xff));
        p.setPen(QPen(QColor(0xd5, 0xdc, 0xe6), 1.0));
        p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 4, 4);

        const bool hasLimits = std::isfinite(m_sMin) && std::isfinite(m_sMax) && m_sMin > 0.0 && m_sMax > m_sMin;
        if (!hasLimits) {
            p.setPen(QColor(0x5b, 0x67, 0x77));
            p.drawText(rect().adjusted(10, 8, -10, -8), Qt::AlignCenter | Qt::TextWordWrap,
                       QObject::tr("Limites de rigidez (0,5·EIv/Lv e 25·EIv/Lv) indisponíveis para este par."));
            return;
        }

        // Intervalo logaritmico: uma decada abaixo de sMin ate uma decada acima de sMax (cobrindo Si se estiver fora)
        double lo = m_sMin / 5.0;
        double hi = m_sMax * 5.0;
        if (std::isfinite(m_siPos) && m_siPos > 0.0) {
            lo = std::min(lo, m_siPos * 0.6);
            hi = std::max(hi, m_siPos * 1.6);
        }
        if (std::isfinite(m_siNeg) && m_siNeg > 0.0) {
            lo = std::min(lo, m_siNeg * 0.6);
            hi = std::max(hi, m_siNeg * 1.6);
        }
        const double logLo = std::log10(std::max(1e-3, lo));
        const double logHi = std::log10(std::max(lo * 10.0, hi));

        const int marginX = 18;
        const int barY = 36;
        const int barH = 18;
        const int barW = std::max(40, width() - 2 * marginX);
        auto xOf = [&](double v) -> int {
            const double t = std::clamp((std::log10(std::max(1e-3, v)) - logLo) / (logHi - logLo), 0.0, 1.0);
            return marginX + static_cast<int>(std::round(t * barW));
        };

        const int xMin = xOf(m_sMin);
        const int xMax = xOf(m_sMax);

        // Tres zonas: Rotulada (cinza-azulado), Semirrigida (ambar claro), Rigida (verde claro)
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xe8, 0xee, 0xf6));
        p.drawRect(marginX, barY, std::max(1, xMin - marginX), barH);
        p.setBrush(QColor(0xfd, 0xf2, 0xd8));
        p.drawRect(xMin, barY, std::max(1, xMax - xMin), barH);
        p.setBrush(QColor(0xe1, 0xf5, 0xe8));
        p.drawRect(xMax, barY, std::max(1, marginX + barW - xMax), barH);

        p.setPen(QPen(QColor(0xb8, 0xc3, 0xd1), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRect(marginX, barY, barW, barH);
        p.drawLine(xMin, barY - 3, xMin, barY + barH + 3);
        p.drawLine(xMax, barY - 3, xMax, barY + barH + 3);

        QFont small = font();
        small.setPointSizeF(8.0);
        p.setFont(small);
        p.setPen(QColor(0x40, 0x4a, 0x58));
        p.drawText(QRect(marginX, barY, std::max(1, xMin - marginX), barH), Qt::AlignCenter, QObject::tr("Rotulada"));
        p.drawText(QRect(xMin, barY, std::max(1, xMax - xMin), barH), Qt::AlignCenter, QObject::tr("Semirrígida"));
        p.drawText(QRect(xMax, barY, std::max(1, marginX + barW - xMax), barH), Qt::AlignCenter, QObject::tr("Rígida"));

        auto fmt = [](double v) { return QString::number(v, 'f', 0); };
        p.setPen(QColor(0x5b, 0x67, 0x77));
        p.drawText(QRect(xMin - 55, barY + barH + 4, 110, 16), Qt::AlignCenter, QStringLiteral("%1").arg(fmt(m_sMin)));
        p.drawText(QRect(xMax - 55, barY + barH + 4, 110, 16), Qt::AlignCenter, QStringLiteral("%1").arg(fmt(m_sMax)));

        if (!m_requiredLabel.isEmpty()) {
            p.drawText(QRect(marginX, 4, barW, 14), Qt::AlignRight | Qt::AlignVCenter,
                       QObject::tr("Requerido: %1 (escala log, kN·m/rad)").arg(m_requiredLabel));
        }

        // Marcadores de Si (+) e Si (-)
        auto drawMarker = [&](double si, const QString &tag, const QColor &color, bool top) {
            if (!std::isfinite(si) || si <= 0.0) {
                return;
            }
            const int x = xOf(si);
            p.setPen(QPen(color, 2.0));
            p.drawLine(x, barY - 6, x, barY + barH + 2);
            p.setBrush(color);
            p.drawEllipse(QPoint(x, barY + barH / 2), 4, 4);
            QFont bf = small;
            bf.setBold(true);
            p.setFont(bf);
            const int yText = top ? 14 : (barY + barH + 14);
            const int xBox = std::clamp(x - 60, marginX, marginX + barW - 120);
            p.drawText(QRect(xBox, yText, 120, 16), Qt::AlignCenter, QStringLiteral("%1 = %2").arg(tag, fmt(si)));
        };
        drawMarker(m_siPos, QStringLiteral("Si (+)"), QColor(0x0d, 0x7f, 0xb9), true);
        if (std::isfinite(m_siNeg) && m_siNeg > 0.0 && (!std::isfinite(m_siPos) || std::abs(m_siNeg - m_siPos) > 1e-3 * std::max(1.0, m_siPos))) {
            drawMarker(m_siNeg, QStringLiteral("Si (−)"), QColor(0xc0, 0x56, 0x21), false);
        }
    }

private:
    double m_sMin {std::numeric_limits<double>::quiet_NaN()};
    double m_sMax {std::numeric_limits<double>::quiet_NaN()};
    double m_siPos {std::numeric_limits<double>::quiet_NaN()};
    double m_siNeg {std::numeric_limits<double>::quiet_NaN()};
    QString m_requiredLabel;
};

} // namespace Structura::UI
