#pragma once

// Grafico momento-rotacao da ligacao (tela Rigidez do CBFEM, INTERFACE_ESPEC.md), lendo o `rigidity` do result.json.
// Mesmo estilo do MechanicalCurveWidget (eixos graduados, linhas de 2/3 Mj,Rd e Mj,Rd, tangente inicial) e cores do Structura.
// A curva termina no criterio de capacidade (o mesmo que define Mj,Rd): nada alem do limite e desenhado.

#include "CbfemResult.h"

#include <QRectF>
#include <QString>
#include <QWidget>

#include <optional>
#include <vector>

namespace Structura::Cbfem {

class CbfemMomentRotationWidget final : public QWidget
{
public:
    struct DrawnText {
        QString text;
        QRectF rect;
    };

    explicit CbfemMomentRotationWidget(QWidget *parent = nullptr);

    /// Sem `rigidity` (ou sem curva): o widget mostra o motivo, nunca um grafico vazio.
    void setRigidity(const std::optional<RigidityData> &rigidity, const QString &unavailableReason = QString());

    // consultas dos testes (ultimo paint)
    [[nodiscard]] const std::vector<DrawnText> &drawnTexts() const { return m_drawn; }
    [[nodiscard]] QRectF plotRect() const { return m_plot; }
    [[nodiscard]] QPointF curveEndPixel() const { return m_end; }
    [[nodiscard]] QPointF designPointPixel() const { return m_design; }
    [[nodiscard]] bool showsCurve() const { return m_rigidity.has_value() && m_rigidity->points.size() >= 2; }

    static QColor curveColor();        ///< #0d7fb9
    static QColor limitColor();        ///< #0a6a9b
    static QColor backgroundColor();   ///< #f2f5fa

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    std::optional<RigidityData> m_rigidity;
    QString m_reason;
    mutable std::vector<DrawnText> m_drawn;
    mutable QRectF m_plot;
    mutable QPointF m_end, m_design;
};

} // namespace Structura::Cbfem
