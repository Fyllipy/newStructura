#pragma once

// Grafico M-teta (curva do metodo dos componentes; so resistencia; indisponivel) COMPARTILHADO pelo dialogo "Comportamento do no" e pela ficha da ligacao.
// Extraido de NodeBehaviorDialog.cpp sem mudar o desenho nem os textos.

#include "app/services/ConnectionMechanicalResponseService.h"
#include "ui/DecimalDisplay.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPaintEvent>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace Structura::UI {

/// Curva(s) M–θ do método dos componentes: eixos graduados, limites de classificação, tangente inicial (Sj,ini) e os pontos de 2/3 Mj,Rd e Mj,Rd. Somente leitura. No modo
/// DUPLO (Incremento 5) os dois sentidos são desenhados em módulo no 1º quadrante (mockup 05), cada um só se foi CALCULADO (nada é espelhado de um para o outro).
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
    /// Texto efetivamente desenhado no ultimo paint (retangulo em coordenadas do widget): usado pelos testes.
    struct DrawnText {
        QString text;
        QRectF rect;
    };
    [[nodiscard]] const std::vector<DrawnText> &drawnTexts() const { return m_drawn; }
    [[nodiscard]] QRectF plotRect() const { return m_plot; }
    /// Pixel do ultimo ponto da curva de um sentido no ultimo paint (nulo se nao desenhada).
    [[nodiscard]] QPointF curveEndPixel(bool positive) const { return positive ? m_endPos : m_endNeg; }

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
    // IM-6 (mockup 05_resultados): eixos graduados (mrad, kN·m), limites rotulados, 2/3 Mj,Rd, legenda e os dois sentidos em modulo no 1o quadrante.
    void paintEvent(QPaintEvent *) override
    {
        m_drawn.clear();
        m_endPos = m_endNeg = QPointF();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), palette().base());
        QFont small = font();
        small.setPointSizeF(std::max(7.0, small.pointSizeF() - 1.0));
        p.setFont(small);
        const QFontMetricsF fm(small);
        const double h = fm.height();
        const bool overlay = m_hasOverlay;
        const std::vector<const Series *> shown {&m_pos, &m_neg};
        double maxTheta = 0.0, maxM = 0.0;
        for (const Series *s : {&m_pos, &m_neg, &m_overlayPos, &m_overlayNeg}) {
            if ((s == &m_overlayPos || s == &m_overlayNeg) && !overlay) {
                continue;
            }
            if (s->available) {
                for (const auto &pt : s->points) {
                    maxTheta = std::max(maxTheta, std::abs(pt.first) * 1000.0);
                    maxM = std::max(maxM, std::abs(pt.second));
                }
            }
        }
        const bool anyCurve = maxTheta > 0.0 && maxM > 0.0;
        const double left = std::max(46.0, fm.horizontalAdvance(QStringLiteral("0000,0")) + h + 6.0);
        const QRectF plot(left, h * 0.6, std::max(40.0, width() - left - 14.0), std::max(30.0, height() - h * 0.6 - 2.0 * h - 8.0));
        m_plot = plot;
        p.setPen(palette().color(QPalette::Mid));
        p.drawRect(plot);
        const QColor ink = palette().color(QPalette::Text);
        const QColor grid(0xe6, 0xe9, 0xee);
        if (!anyCurve) {   // sem nenhuma curva calculada nao ha escala a mostrar
            QStringList messages;
            if (m_dual) {
                messages << m_pos.statusLine(true) << m_neg.statusLine(false);
            } else {
                messages << (m_pos.message.isEmpty() ? QObject::tr("Curva indisponível") : m_pos.message);
            }
            p.setPen(ink);
            text(p, plot.adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWordWrap, messages.join(QStringLiteral("\n\n")));
            return;
        }
        const double stepX = niceStep(maxTheta * 1.05 / std::max(2.0, std::floor(plot.width() / 70.0)));
        const double stepY = niceStep(maxM * 1.15 / std::max(2.0, std::floor(plot.height() / (h * 2.0))));
        const double xMax = std::ceil(maxTheta * 1.05 / stepX) * stepX;
        const double yMax = std::ceil(maxM * 1.15 / stepY) * stepY;
        const auto map = [&](double mrad, double m) { return QPointF(plot.left() + mrad / xMax * plot.width(), plot.bottom() - m / yMax * plot.height()); };

        // marcas e grade
        for (double v = 0.0; v <= xMax + stepX * 1e-6; v += stepX) {
            const double px = map(v, 0).x();
            p.setPen(QPen(grid, 1));
            p.drawLine(QPointF(px, plot.top()), QPointF(px, plot.bottom()));
            p.setPen(ink);
            const QString label = number(v);
            const double w = fm.horizontalAdvance(label) + 4.0;
            text(p, QRectF(std::min(px - w / 2.0, width() - w - 1.0), plot.bottom() + 2.0, w, h), Qt::AlignCenter, label);
        }
        for (double v = 0.0; v <= yMax + stepY * 1e-6; v += stepY) {
            const double py = map(0, v).y();
            p.setPen(QPen(grid, 1));
            p.drawLine(QPointF(plot.left(), py), QPointF(plot.right(), py));
            p.setPen(ink);
            text(p, QRectF(h + 2.0, std::clamp(py - h / 2.0, 0.0, height() - h), left - h - 6.0, h), Qt::AlignRight | Qt::AlignVCenter, number(v));
        }
        // titulos dos eixos
        p.setPen(ink);
        const QString xTitle = QObject::tr("Rotação θ (mrad)");
        text(p, QRectF(plot.left(), std::min(plot.bottom() + h + 3.0, height() - h), plot.width(), h), Qt::AlignCenter, xTitle);
        const QString yTitle = QObject::tr("|M| (kN·m)");
        p.save();
        p.translate(1.0, plot.center().y());
        p.rotate(-90.0);
        const double yw = fm.horizontalAdvance(yTitle) + 4.0;
        p.drawText(QRectF(-yw / 2.0, 0.0, yw, h), Qt::AlignCenter, yTitle);
        p.restore();
        m_drawn.push_back({yTitle, QRectF(1.0, std::clamp(plot.center().y() - yw / 2.0, 0.0, std::max(0.0, height() - yw)), h, std::min(yw, double(height())))});

        // limites de classificacao: M = S theta (S em kN.m/rad, theta em mrad)
        const bool limits = std::isfinite(m_sMin) && std::isfinite(m_sMax) && m_sMin > 0.0 && m_sMax > m_sMin;
        if (limits) {
            const auto exitPoint = [&](double s) {
                const double xAtTop = yMax / s * 1000.0;
                return xAtTop <= xMax ? QPointF(xAtTop, yMax) : QPointF(xMax, s * xMax / 1000.0);
            };
            const QPointF rig = exitPoint(m_sMax), pin = exitPoint(m_sMin);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x2f, 0x6f, 0xb0, 28));
            p.drawPolygon(QPolygonF() << map(0, 0) << map(0, yMax) << map(rig.x(), rig.y()));
            QPolygonF pinZone;
            pinZone << map(0, 0) << map(pin.x(), pin.y());
            if (pin.x() < xMax) {
                pinZone << map(xMax, yMax);
            }
            pinZone << map(xMax, 0);
            p.setBrush(QColor(0x7f, 0x8c, 0x8d, 28));
            p.drawPolygon(pinZone);
            p.setPen(QPen(QColor(0x4a, 0x6d, 0x95), 1.0, Qt::DashLine));
            p.drawLine(map(0, 0), map(rig.x(), rig.y()));
            p.setPen(QPen(QColor(0x7f, 0x8c, 0x8d), 1.0, Qt::DashLine));
            p.drawLine(map(0, 0), map(pin.x(), pin.y()));
            p.setPen(QColor(0x4a, 0x6d, 0x95));
            const QString rigText = QObject::tr("limite rígida %1").arg(number(m_sMax));
            const double rw = fm.horizontalAdvance(rigText) + 4.0;
            text(p, QRectF(std::min(map(rig.x(), rig.y()).x() + 4.0, plot.right() - rw), plot.top() + 1.0, rw, h), Qt::AlignLeft | Qt::AlignVCenter, rigText);
            p.setPen(QColor(0x6b, 0x77, 0x88));
            const QString pinText = QObject::tr("limite rotulada %1").arg(number(m_sMin));
            const double pw = fm.horizontalAdvance(pinText) + 4.0;
            const double pinY = map(pin.x(), pin.y()).y();
            if (pin.x() < xMax) {   // reta que sai pelo topo: rotulo junto da saida (nao disputa o canto do Mj,Rd)
                text(p, QRectF(std::min(map(pin.x(), pin.y()).x() + 4.0, plot.right() - pw), plot.top() + 1.0, pw, h), Qt::AlignLeft | Qt::AlignVCenter, pinText);
            } else {
                text(p, QRectF(plot.right() - pw - 2.0, std::clamp(pinY - h - 1.0, plot.top() + h + 1.0, plot.bottom() - h), pw, h), Qt::AlignRight | Qt::AlignVCenter, pinText);
            }
        }

        // curvas
        const QColor colors[2] = {QColor(30, 100, 190), QColor(217, 130, 43)};
        const auto polyOf = [&](const Series &s) {
            QPolygonF poly;
            if (!s.points.empty() && (std::abs(s.points.front().first) > 0.0 || std::abs(s.points.front().second) > 0.0)) {
                poly << map(0, 0);
            }
            for (const auto &pt : s.points) {
                poly << map(std::abs(pt.first) * 1000.0, std::abs(pt.second));
            }
            return poly;
        };
        for (int k = 0; k < 2; ++k) {
            const Series &s = *shown[static_cast<std::size_t>(k)];
            if (!s.available) {
                continue;
            }
            if (s.sIni > 0.0) {   // tangente inicial (Sj,ini)
                const double mTop = std::min(s.mjRd, s.sIni * xMax / 1000.0);
                p.setPen(QPen(QColor(150, 150, 150), 1, Qt::DotLine));
                p.drawLine(map(0, 0), map(mTop / s.sIni * 1000.0, mTop));
            }
            p.setPen(QPen(colors[k], 2.0, k == 0 ? Qt::SolidLine : Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            const QPolygonF poly = polyOf(s);
            p.drawPolyline(poly);
            if (!poly.isEmpty()) {
                (k == 0 ? m_endPos : m_endNeg) = poly.back();
            }
        }
        if (overlay) {
            p.setPen(QPen(QColor(0x6f, 0x42, 0xc1), 1.6, Qt::DashDotLine));
            for (const Series *s : {&m_overlayPos, &m_overlayNeg}) {
                if (s->available) {
                    p.drawPolyline(polyOf(*s));
                }
            }
        }
        // 2/3 Mj,Rd e Mj,Rd (um rotulo quando os dois sentidos coincidem)
        const bool both = m_pos.available && m_neg.available;
        const bool same = both && std::abs(m_pos.mjRd - m_neg.mjRd) <= 1e-3 * std::max(m_pos.mjRd, 1e-9);
        int labelled = 0;
        for (int k = 0; k < 2; ++k) {
            const Series &s = *shown[static_cast<std::size_t>(k)];
            if (!s.available || !(s.mjRd > 0.0)) {
                continue;
            }
            p.setPen(QPen(ink, 1, Qt::DotLine));
            p.drawLine(map(0, s.mjRd), map(xMax, s.mjRd));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x1d, 0x24, 0x30));
            const double twoThirds = 2.0 / 3.0 * s.mjRd;
            const QPointF knee = map(thetaAt(s, twoThirds) * 1000.0, twoThirds);
            p.drawEllipse(knee, 3.5, 3.5);
            p.drawEllipse(map(thetaAt(s, s.mjRd) * 1000.0, s.mjRd), 3.5, 3.5);
            if (k == 1 && same) {
                continue;
            }
            p.setPen(ink);
            const QString kneeText = QObject::tr("2/3 Mj,Rd");
            const double kw = fm.horizontalAdvance(kneeText) + 4.0;
            if (labelled == 0) {
                text(p, QRectF(std::min(knee.x() + 6.0, plot.right() - kw), std::min(knee.y() + 2.0, plot.bottom() - h), kw, h), Qt::AlignLeft | Qt::AlignVCenter, kneeText);
            }
            const QString name = same || !both ? QStringLiteral("Mj,Rd") : QStringLiteral("Mj,Rd%1").arg(k == 0 ? QStringLiteral("+") : QStringLiteral("−"));
            const QString mText = QStringLiteral("%1 = %2").arg(name, number(s.mjRd));
            const double mw = fm.horizontalAdvance(mText) + 4.0;
            const double my = map(0, s.mjRd).y();
            // rotulo acima da linha; o segundo (valores diferentes) vai abaixo para nao sobrepor
            const double top = labelled == 0 ? my - h - 1.0 : my + 2.0;
            text(p, QRectF(plot.right() - mw - 2.0, std::clamp(top, plot.top(), plot.bottom() - h), mw, h), Qt::AlignRight | Qt::AlignVCenter, mText);
            ++labelled;
        }
        paintLegend(p, plot, h, colors);
    }

private:
    static double niceStep(double raw)
    {
        const double base = std::pow(10.0, std::floor(std::log10(std::max(raw, 1e-12))));
        for (const double f : {1.0, 2.0, 2.5, 5.0, 10.0}) {
            if (raw <= f * base) {
                return f * base;
            }
        }
        return 10.0 * base;
    }
    static QString number(double v) { return decimalComma(QString::number(v, 'f', std::abs(v) >= 100.0 || std::abs(v - std::round(v)) < 1e-9 ? 0 : (std::abs(v * 10.0 - std::round(v * 10.0)) < 1e-9 ? 1 : 2))); }
    /// Rotacao (rad, em modulo) na qual a curva alcanca o momento `m`.
    static double thetaAt(const Series &s, double m)
    {
        double prevTheta = 0.0, prevM = 0.0;
        for (const auto &pt : s.points) {
            const double theta = std::abs(pt.first), moment = std::abs(pt.second);
            if (moment >= m - 1e-9) {
                return prevTheta + (m - prevM) / std::max(moment - prevM, 1e-12) * (theta - prevTheta);
            }
            prevTheta = theta;
            prevM = moment;
        }
        return prevTheta;
    }
    void paintLegend(QPainter &p, const QRectF &plot, double h, const QColor (&colors)[2])
    {
        struct Entry {
            QString label;
            QPen pen;
        };
        std::vector<Entry> entries;
        const auto entry = [](const QString &name, const Series &s) { return s.available ? name : (s.resistanceOnly ? QObject::tr("%1: só resistência").arg(name) : QObject::tr("%1: indisponível").arg(name)); };
        entries.push_back({m_dual ? entry(QObject::tr("Positivo"), m_pos) : QObject::tr("Curva"), QPen(colors[0], 2.0)});
        if (m_dual) {
            entries.push_back({entry(QObject::tr("Negativo"), m_neg), QPen(colors[1], 2.0, Qt::DashLine)});
        }
        if (m_hasOverlay && !m_overlayLabel.isEmpty()) {
            entries.push_back({QObject::tr("Sobreposta: %1").arg(m_overlayLabel), QPen(QColor(0x6f, 0x42, 0xc1), 1.6, Qt::DashDotLine)});
        }
        double widest = 0.0;
        for (const Entry &e : entries) {
            widest = std::max(widest, QFontMetricsF(p.font()).horizontalAdvance(e.label));
        }
        const double w = std::min(widest + 40.0, plot.width() - 4.0);
        const double height = h * static_cast<double>(entries.size()) + 4.0;
        // canto inferior direito, acima do rotulo do limite rotulada (a curva sobe a partir da origem: o canto fica livre)
        const QRectF box(plot.right() - w - 3.0, std::max(plot.top() + 1.0, plot.bottom() - height - h - 4.0), w, height);
        p.setPen(QPen(QColor(0xcf, 0xd6, 0xe0), 1));
        p.setBrush(QColor(255, 255, 255, 225));
        p.drawRect(box);
        double y = box.top() + 2.0;
        for (const Entry &e : entries) {
            p.setPen(e.pen);
            p.drawLine(QPointF(box.left() + 6.0, y + h / 2.0), QPointF(box.left() + 28.0, y + h / 2.0));
            p.setPen(palette().color(QPalette::Text));
            text(p, QRectF(box.left() + 34.0, y, box.width() - 36.0, h), Qt::AlignLeft | Qt::AlignVCenter, e.label);
            y += h;
        }
    }
    void text(QPainter &p, const QRectF &box, int flags, const QString &value)
    {
        m_drawn.push_back({value, p.boundingRect(box, flags, value)});
        p.drawText(box, flags, value);
    }

    bool m_dual {false};
    std::vector<DrawnText> m_drawn;
    QRectF m_plot;
    QPointF m_endPos, m_endNeg;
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
