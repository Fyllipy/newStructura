#pragma once
// Mapa de cor embutido (Adendo 11, C2-a): o desenho e o do cbfem_viewer (VTK, fora da tela), mostrado dentro do aplicativo.
// Arrastar gira; a roda aproxima. Sem VTK no build (CBFEM_APP_VTK ausente) a aba diz que o mapa nao esta disponivel.
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QImage>
#include <QLabel>
#include <QTimer>
#include <QWidget>

#include <memory>
#include <vector>

namespace cbfem_viewer {
class Session;
}

namespace Structura::Cbfem {

class FieldMapView final : public QWidget
{
    Q_OBJECT
public:
    explicit FieldMapView(QWidget *parent = nullptr);
    ~FieldMapView() override;

    /// Pasta de resultados (com fields.pvd) ou arquivo .vtu. Falso, com o motivo na tela, se nao houver campos.
    bool load(const QString &path);
    /// Escolhe o campo e a escala da deformada (0 = sem deformada). `array` vazio mantem o campo atual.
    bool show(const QString &array, double deformationScale);

    [[nodiscard]] static bool available();   ///< o build tem o VTK
    [[nodiscard]] QComboBox *arrays() const { return m_arrays; }
    [[nodiscard]] const QImage &image() const { return m_image; }
    [[nodiscard]] QString message() const { return m_picture->text(); }
    void rotate(double azimuth, double elevation);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool render();

    QComboBox *m_arrays;
    QDoubleSpinBox *m_scale;
    QLabel *m_picture;
    QImage m_image;
    std::vector<unsigned char> m_rgba;
    QString m_path;
    std::unique_ptr<cbfem_viewer::Session> m_session;
    QPointF m_press;
    bool m_dragging {false};
    bool m_panning {false};
    QElapsedTimer m_dragThrottle;
    QTimer *m_resizeTimer;
    double m_azimuth {0.0}, m_elevation {0.0}, m_zoom {1.0}, m_panX {0.0}, m_panY {0.0};
};

} // namespace Structura::Cbfem
