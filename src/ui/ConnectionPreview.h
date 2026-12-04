#pragma once

#include "app/ProjectDataTypes.h"

#include <QPixmap>
#include <QVector>
#include <QWidget>

namespace Structura::UI {

/// Vista 3D esquematica de uma ligacao (projecao paralela, sombreada), girada com o mouse.
class ConnectionPreview final : public QWidget
{
    Q_OBJECT

public:
    explicit ConnectionPreview(QWidget *parent = nullptr);
    void setConnection(const Structura::App::ProjectData::NodeConnection &connection, double eta = 0.0);
    void clear();
    /// Aviso que toma o lugar do desenho (ex.: perfil incompativel: a viga nao e uma I). Vazio = desenha normalmente.
    void setNotice(const QString &text);
    [[nodiscard]] QString notice() const { return m_notice; }
    /// U4 (04_configuracao.html): elevacao 2D com cotas sobre o desenho para tipologias 0, 1, 7 e 147; demais seguem no 3D + legenda.
    void setDimensioned2D(bool enabled);
    [[nodiscard]] bool isDimensioned2D() const { return m_dimensioned2D; }
    [[nodiscard]] bool supportsDimensioned2D() const;
    [[nodiscard]] QStringList dimensionCallouts() const;
    /// IM-3: geometria REAL da elevacao (mm), pelas mesmas formulas das pecas; `faithful` falso = sem dados para ser fiel (esquema sem cotas).
    struct Elevation {
        bool faithful {false};
        double beamDepthMm {0.0};
        double plateHeightMm {0.0};
        double plateTopMm {0.0};          ///< topo da chapa acima do meio da viga
        int plates {1};                    ///< chapas de extremidade iguais (2 na ligacao flangeada fora do no)
        int boltsPerRow {1};
        QVector<double> boltRowsMm;        ///< cota de cada fileira em relacao ao meio da viga (positivo para cima)
    };
    [[nodiscard]] static Elevation elevation(const Structura::App::ProjectData::NodeConnection &connection);
    /// U5 (05_resultados.html): destaca o componente que limita a resposta mecanica no desenho.
    void setHighlightedComponent(const QString &componentName);
    [[nodiscard]] QString highlightedComponent() const { return m_highlightedComponent; }

    /// Desenho de exemplo de uma tipologia (para listas e seletores).
    [[nodiscard]] static QPixmap example(int type, const QSize &size);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    QSize sizeHint() const override { return {360, 260}; }

private:
    static void paintConnection(QPainter &painter, const QRectF &area, const Structura::App::ProjectData::NodeConnection &connection, double eta, double yaw, double pitch,
                                double zoom);

    Structura::App::ProjectData::NodeConnection m_connection;
    bool m_has {false};
    bool m_dimensioned2D {false};
    QString m_notice;
    QString m_highlightedComponent;
    double m_eta {0.0};
    double m_yaw {-0.75}, m_pitch {0.45}, m_zoom {1.0};
    QPoint m_last;
};

} // namespace Structura::UI
