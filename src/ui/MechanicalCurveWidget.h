#pragma once

// Grafico M-teta (curva do metodo dos componentes; so resistencia; indisponivel) COMPARTILHADO pelo dialogo "Comportamento do no" e pela ficha da ligacao.
// Extraido de NodeBehaviorDialog.cpp sem mudar o desenho nem os textos.

#include "app/services/ConnectionMechanicalResponseService.h"
#include "ui/DecimalDisplay.h"

#include <QPainter>
#include <QPaintEvent>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace Structura::UI {

/// Curva(s) M–θ do método dos componentes: eixos, curva, tangente inicial (Sj,ini) e os pontos de 2/3 Mj,Rd e Mj,Rd. Somente leitura. No modo DUPLO (Incremento 5) o
/// sentido positivo ocupa o 1º quadrante e o negativo o 3º, cada um só se foi CALCULADO; um sentido indisponível mostra a mensagem e nenhuma curva (nada é espelhado).
class MechanicalCurveWidget final : public QWidget
{
public:
    struct Series {
        std::vector<std::pair<double, double>> points;
        double sIni {0.0};
        double mjRd {0.0};
        bool available {false};
        QString message;
        bool resistanceOnly {false};   ///< so Mj,Rd (NBR, nivel C): distinto de indisponivel (ES2)
        [[nodiscard]] QString statusLine(bool positive) const
        {
            const QString dir = positive ? QObject::tr("Sentido positivo") : QObject::tr("Sentido negativo");
            if (resistanceOnly) {
                return dir + decimalComma(QObject::tr(": SÓ RESISTÊNCIA — Mj,Rd = %1 kN·m (NBR 8800:2024, nível C). Sem rigidez e sem curva M–θ.").arg(mjRd, 0, 'g', 4));
            }
            return dir + QObject::tr(" INDISPONÍVEL") + QStringLiteral(": ") + message;
        }
    };
    explicit MechanicalCurveWidget(QWidget *parent = nullptr) : QWidget(parent) { setMinimumHeight(210); }
    void setData(const std::vector<std::pair<double, double>> &points, double sIni, double mjRd, const QString &message)
    {
        m_dual = false;
        m_pos = {points, sIni, mjRd, points.size() >= 2, message};
        update();
    }
    void setDual(const Series &positive, const Series &negative)
    {
        m_dual = true;
        m_pos = positive;
        m_neg = negative;
        setAccessibleDescription(positive.available ? QString() : positive.statusLine(true));
        setAccessibleName(negative.available ? QString() : negative.statusLine(false));
        update();
    }
    /// U5 (05_resultados.html): retas-limite rigida (25 EIv/Lv) e rotulada (0,5 EIv/Lv) com faixas sombreadas.
    void setStiffnessLimits(double sMinKnm, double sMaxKnm)
    {
        m_sMin = sMinKnm;
        m_sMax = sMaxKnm;
        update();
    }
    /// U5 (05_resultados.html): sobreposicao de outra ligacao do mesmo no.
    void setOverlaySeries(const Series &positive, const Series &negative, const QString &label)
    {
        m_hasOverlay = positive.available || negative.available;
        m_overlayPos = positive;
        m_overlayNeg = negative;
        m_overlayLabel = label;
        update();
    }
    void clearOverlay()
    {
        m_hasOverlay = false;
        m_overlayLabel.clear();
        update();
    }
    [[nodiscard]] bool hasOverlay() const { return m_hasOverlay; }
    [[nodiscard]] QString overlayLabel() const { return m_overlayLabel; }

    /// Serie de um sentido a partir da resposta mecanica: curva (calculada), so resistencia (Mj,Rd da NBR, sem curva) ou indisponivel (ES2).
    static Series seriesOf(const Structura::App::Services::ConnectionMechanicalResult &x)
    {
        Series s;
        s.available = x.available && !x.response.curves.empty();
        s.message = x.message.empty() ? QObject::tr("sem modelo mecânico ou dado") : QString::fromStdString(x.message);
        if (s.available) {
            s.points = x.response.curves.front().points;
            s.sIni = x.initialStiffnessKnm;
            s.mjRd = x.resistanceKnm;
        } else if (x.resistanceOnly) {
            s.resistanceOnly = true;
            s.mjRd = x.resistanceKnm > 0.0 ? x.resistanceKnm : x.nbrResistanceKnm;
        }
        return s;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), palette().base());
        const bool showLegend = m_dual && m_hasOverlay && !m_overlayLabel.isEmpty();
        const double topMargin = showLegend ? 32.0 : 14.0;
        const QRectF plot(70, topMargin, width() - 90, height() - (topMargin + 26.0));
        if (showLegend) {
            // B2: legenda propria acima da area do grafico (nunca sobrepoe Mj,Rd+ nem as curvas)
            const double ly = 13.0;
            double lx = plot.left() + 4.0;
            p.setPen(QPen(QColor(30, 100, 190), 2.0, Qt::SolidLine));
            p.drawLine(QPointF(lx, ly), QPointF(lx + 20.0, ly));
            lx += 26.0;
            p.setPen(palette().color(QPalette::Text));
            const QString mainLbl = QObject::tr("Curva atual (+/−)");
            p.drawText(QRectF(lx, 2.0, 130.0, 22.0), Qt::AlignLeft | Qt::AlignVCenter, mainLbl);
            lx += p.fontMetrics().horizontalAdvance(mainLbl) + 20.0;
            p.setPen(QPen(QColor(0x6f, 0x42, 0xc1), 2.0, Qt::DashLine));
            p.drawLine(QPointF(lx, ly), QPointF(lx + 22.0, ly));
            lx += 28.0;
            p.setPen(QColor(0x6f, 0x42, 0xc1));
            p.drawText(QRectF(lx, 2.0, std::max(80.0, plot.right() - lx), 22.0), Qt::AlignLeft | Qt::AlignVCenter,
                       QObject::tr("Sobreposta: %1 (tracejada)").arg(m_overlayLabel));
        }
        p.setPen(palette().color(QPalette::Mid));
        p.drawRect(plot);
        if (!m_dual) {
            paintSingle(p, plot);
            return;
        }
        double maxTheta = 1e-12, maxM = 1e-12;
        for (const Series *s : {&m_pos, &m_neg, &m_overlayPos, &m_overlayNeg}) {
            if ((s == &m_overlayPos || s == &m_overlayNeg) && !m_hasOverlay) {
                continue;
            }
            if (s->available) {
                for (const auto &pt : s->points) {
                    maxTheta = std::max(maxTheta, pt.first);
                    maxM = std::max(maxM, pt.second);
                }
            }
        }
        const QPointF o = plot.center();
        const bool anySeries = m_pos.available || m_neg.available;
        const double sx = plot.width() / 2.0 * 0.96 / maxTheta, sy = plot.height() / 2.0 * 0.96 / maxM;
        // Faixas sombreadas e retas-limite rigida (sMax) / rotulada (sMin) no 1o e 3o quadrantes
        if (anySeries && std::isfinite(m_sMin) && std::isfinite(m_sMax) && m_sMin > 0.0 && m_sMax > m_sMin) {
            p.save();
            p.setClipRect(plot);
            for (const double sign : {1.0, -1.0}) {
                auto mapQ = [&](double theta, double m) { return QPointF(o.x() + sign * theta * sx, o.y() - sign * m * sy); };
                const double thRig = std::min(maxTheta, maxM / m_sMax);
                const double mRig = thRig * m_sMax;
                const double thPin = std::min(maxTheta, maxM / m_sMin);
                const double mPin = thPin * m_sMin;
                // Zona rigida (entre o eixo M e a reta sMax)
                QPolygonF rigZone;
                rigZone << mapQ(0, 0) << mapQ(0, maxM) << mapQ(thRig, mRig);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(0x27, 0xae, 0x60, 26));
                p.drawPolygon(rigZone);
                // Zona rotulada (entre a reta sMin e o eixo theta)
                QPolygonF pinZone;
                pinZone << mapQ(0, 0) << mapQ(thPin, mPin) << mapQ(maxTheta, 0);
                p.setBrush(QColor(0x7f, 0x8c, 0x8d, 26));
                p.drawPolygon(pinZone);
                p.setPen(QPen(QColor(0x27, 0xae, 0x60, 150), 1.0, Qt::DashDotLine));
                p.drawLine(mapQ(0, 0), mapQ(thRig, mRig));
                p.setPen(QPen(QColor(0x7f, 0x8c, 0x8d, 150), 1.0, Qt::DashDotLine));
                p.drawLine(mapQ(0, 0), mapQ(thPin, mPin));
            }
            p.restore();
        }
        p.setPen(QPen(palette().color(QPalette::Mid), 1, Qt::DotLine));
        p.drawLine(QPointF(plot.left(), o.y()), QPointF(plot.right(), o.y()));
        p.drawLine(QPointF(o.x(), plot.top()), QPointF(o.x(), plot.bottom()));
        p.setPen(palette().color(QPalette::Text));
        if (anySeries) {   // sem nenhuma curva calculada nao ha escala a mostrar
            p.drawText(QRectF(2, plot.top() - 4, 66, 18), Qt::AlignRight, decimalComma(QStringLiteral("+%1 kN·m").arg(maxM, 0, 'g', 4)));
            p.drawText(QRectF(2, plot.bottom() - 12, 66, 18), Qt::AlignRight, decimalComma(QStringLiteral("−%1").arg(maxM, 0, 'g', 4)));
            p.drawText(QRectF(plot.right() - 130, plot.bottom() + 4, 130, 18), Qt::AlignRight, decimalComma(QStringLiteral("+%1 rad").arg(maxTheta, 0, 'g', 4)));
            p.drawText(QRectF(plot.left(), plot.bottom() + 4, 130, 18), Qt::AlignLeft, decimalComma(QStringLiteral("−%1 rad").arg(maxTheta, 0, 'g', 4)));
        }
        for (int k = 0; k < 2; ++k) {
            const Series &s = k == 0 ? m_pos : m_neg;
            const double sign = k == 0 ? 1.0 : -1.0;
            const QColor color = k == 0 ? QColor(30, 100, 190) : QColor(217, 130, 43);
            auto map = [&](double theta, double m) { return QPointF(o.x() + sign * theta * sx, o.y() - sign * m * sy); };
            if (!s.available) {
                p.setPen(palette().color(QPalette::Text));
                const QRectF quadrant = k == 0 ? QRectF(o.x(), plot.top(), plot.width() / 2, plot.height() / 2) : QRectF(plot.left(), o.y(), plot.width() / 2, plot.height() / 2);
                p.drawText(quadrant.adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap,
                           s.statusLine(k == 0));
                continue;
            }
            p.setPen(QPen(QColor(120, 120, 120), 1, Qt::DashLine));
            const double thetaMax = std::min(maxTheta, maxM / std::max(s.sIni, 1e-12));
            p.drawLine(map(0, 0), map(thetaMax, thetaMax * s.sIni));
            p.setPen(QPen(color, 2));
            QPolygonF poly;
            for (const auto &pt : s.points) {
                poly << map(pt.first, pt.second);
            }
            p.drawPolyline(poly);
            p.setPen(QPen(color, 1));
            p.setBrush(color);
            for (const double ratio : {2.0 / 3.0, 1.0}) {
                const double m = ratio * s.mjRd;
                double theta = 0.0;
                for (std::size_t i = 1; i < s.points.size(); ++i) {
                    if (s.points[i].second >= m) {
                        const double t = (m - s.points[i - 1].second) / std::max(s.points[i].second - s.points[i - 1].second, 1e-12);
                        theta = s.points[i - 1].first + t * (s.points[i].first - s.points[i - 1].first);
                        break;
                    }
                }
                p.drawEllipse(map(theta, m), 3.5, 3.5);
            }
            const QPointF end = map(s.points.back().first, s.points.back().second);
            p.drawText(end + (k == 0 ? QPointF(-96, 16) : QPointF(6, -6)), decimalComma(QStringLiteral("Mj,Rd%1 = %2").arg(k == 0 ? QStringLiteral("+") : QStringLiteral("−")).arg(s.mjRd, 0, 'g', 4)));
        }
        // Sobreposicao de outra ligacao do mesmo no (U5)
        if (m_hasOverlay) {
            for (int k = 0; k < 2; ++k) {
                const Series &ov = k == 0 ? m_overlayPos : m_overlayNeg;
                if (!ov.available) {
                    continue;
                }
                const double sign = k == 0 ? 1.0 : -1.0;
                auto map = [&](double theta, double m) { return QPointF(o.x() + sign * theta * sx, o.y() - sign * m * sy); };
                p.setPen(QPen(QColor(0x6f, 0x42, 0xc1), 2.0, Qt::DashLine));
                QPolygonF poly;
                for (const auto &pt : ov.points) {
                    poly << map(pt.first, pt.second);
                }
                p.drawPolyline(poly);
            }
        }
    }

private:
    void paintSingle(QPainter &p, const QRectF &plot)
    {
        if (m_pos.points.size() < 2) {
            p.setPen(palette().color(QPalette::Text));
            p.drawText(plot, Qt::AlignCenter | Qt::TextWordWrap, m_pos.message.isEmpty() ? QObject::tr("Curva indisponível") : m_pos.message);
            return;
        }
        double maxTheta = 0.0, maxM = 0.0;
        for (const auto &pt : m_pos.points) {
            maxTheta = std::max(maxTheta, pt.first);
            maxM = std::max(maxM, pt.second);
        }
        maxTheta = std::max(maxTheta, 1e-12);
        maxM = std::max(maxM, 1e-12);
        auto map = [&](double theta, double m) { return QPointF(plot.left() + theta / maxTheta * plot.width(), plot.bottom() - m / maxM * plot.height()); };
        p.setPen(QPen(palette().color(QPalette::Text), 1));
        p.drawText(QRectF(2, plot.top() - 4, 66, 18), Qt::AlignRight, decimalComma(QStringLiteral("%1 kN·m").arg(maxM, 0, 'g', 4)));
        p.drawText(QRectF(2, plot.bottom() - 10, 66, 18), Qt::AlignRight, QStringLiteral("0"));
        p.drawText(QRectF(plot.right() - 120, plot.bottom() + 4, 120, 18), Qt::AlignRight, decimalComma(QStringLiteral("%1 rad").arg(maxTheta, 0, 'g', 4)));
        p.drawText(QRectF(plot.left(), plot.bottom() + 4, 60, 18), Qt::AlignLeft, QStringLiteral("0"));
        p.setPen(QPen(QColor(120, 120, 120), 1, Qt::DashLine));
        const double thetaMax = std::min(maxTheta, maxM / std::max(m_pos.sIni, 1e-12));
        p.drawLine(map(0, 0), map(thetaMax, thetaMax * m_pos.sIni));
        p.setPen(QPen(QColor(30, 100, 190), 2));
        QPolygonF poly;
        for (const auto &pt : m_pos.points) {
            poly << map(pt.first, pt.second);
        }
        p.drawPolyline(poly);
        p.setPen(QPen(QColor(200, 60, 40), 1));
        p.setBrush(QColor(200, 60, 40));
        for (const double ratio : {2.0 / 3.0, 1.0}) {
            const double m = ratio * m_pos.mjRd;
            double theta = 0.0;
            for (std::size_t i = 1; i < m_pos.points.size(); ++i) {
                if (m_pos.points[i].second >= m) {
                    const double t = (m - m_pos.points[i - 1].second) / std::max(m_pos.points[i].second - m_pos.points[i - 1].second, 1e-12);
                    theta = m_pos.points[i - 1].first + t * (m_pos.points[i].first - m_pos.points[i - 1].first);
                    break;
                }
            }
            p.drawEllipse(map(theta, m), 3.5, 3.5);
            p.drawText(map(theta, m) + (ratio < 1.0 ? QPointF(6, 14) : QPointF(-52, 16)), ratio < 1.0 ? QObject::tr("2/3 Mj,Rd") : QObject::tr("Mj,Rd"));
        }
    }

    bool m_dual {false};
    Series m_pos;
    Series m_neg;
    double m_sMin {0.0};
    double m_sMax {0.0};
    bool m_hasOverlay {false};
    Series m_overlayPos;
    Series m_overlayNeg;
    QString m_overlayLabel;
};

} // namespace Structura::UI
