#pragma once
// Vista 3D do no vindo do Structura (mockup, aba Modelo): as barras saem do no com a secao I do projeto. Desenho proprio por QPainter
// (projecao ortografica, faces ordenadas por profundidade). Arrastar gira; a roda aproxima. So leitura, nada e calculado.
#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointF>
#include <QWidget>

#include <array>
#include <vector>

namespace Structura::Cbfem {

class NodeView final : public QWidget
{
public:
    explicit NodeView(QWidget *parent = nullptr);

    /// `members` = source.members do arquivo exportado (memberId, section, direction, depthAxis, geometry, lengthMm).
    /// `option` = a ligacao escolhida (source.options): desenha a malha dela, encurta o perfil ligado e aplica os recortes.
    void setMembers(const QJsonArray &members, const QJsonObject &option = {});
    /// O no inteiro: todas as ligacoes escolhidas ao mesmo tempo, cada barra com o seu recuo e os seus recortes.
    void setMembers(const QJsonArray &members, const QJsonArray &options);
    [[nodiscard]] int memberCount() const { return m_count; }
    [[nodiscard]] int faceCount() const { return static_cast<int>(m_faces.size()); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    using Point = std::array<double, 3>;
    struct Face {
        std::vector<Point> corners;
        QColor color;   ///< das pecas da ligacao; invalida = perfil
    };
    void addTriangle(const Point &a, const Point &b, const Point &c, const QColor &color, int depth);
    struct Label {
        Point at;
        QString text;
    };
    std::vector<Face> m_faces;
    std::vector<Label> m_labels;
    double m_extent {1.0}, m_azimuth {-35.0}, m_elevation {22.0}, m_zoom {1.0};
    int m_count {0};
    QPointF m_press;
};

} // namespace Structura::Cbfem
