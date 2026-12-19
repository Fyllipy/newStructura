#include "CbfemIcons.h"

#include <QFile>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

// Q_INIT_RESOURCE precisa do escopo global. O recurso vive numa biblioteca estatica: sem isto o vinculador o descarta.
static void initCbfemIconResources() { Q_INIT_RESOURCE(cbfem_icons); }

namespace Structura::Cbfem {

QIcon cbfemIcon(const QString &name, const QColor &stroke, const QColor &accent, int size)
{
    initCbfemIconResources();
    QFile file(QStringLiteral(":/cbfem-icons/") + name + QStringLiteral(".svg"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QByteArray data = file.readAll();
    data.replace("currentColor", stroke.name(QColor::HexRgb).toUtf8());
    data.replace("#ACCENT", accent.name(QColor::HexRgb).toUtf8());
    QSvgRenderer renderer(data);
    if (!renderer.isValid()) {
        return {};
    }
    QIcon icon;
    for (const int scale : {1, 2}) {
        const int pixels = size * scale;
        QPixmap pixmap(pixels, pixels);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        renderer.render(&painter, QRectF(0, 0, pixels, pixels));
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

QString cbfemIconNameForCommand(const QString &text)
{
    static const QHash<QString, QString> table = {
        {QStringLiteral("Atualizar do Structura"), QStringLiteral("cbfem-refresh")},
        {QStringLiteral("Devolver ao Structura"), QStringLiteral("cbfem-return")},
        {QStringLiteral("Aço da barra na chapa"), QStringLiteral("cbfem-steel")},
        {QStringLiteral("Chapa"), QStringLiteral("cbfem-plate")},
        {QStringLiteral("Corte"), QStringLiteral("cbfem-cope")},
        {QStringLiteral("Furo"), QStringLiteral("cbfem-hole")},
        {QStringLiteral("Enrijecedor"), QStringLiteral("cbfem-stiffener")},
        {QStringLiteral("Parafusos"), QStringLiteral("cbfem-bolts")},
        {QStringLiteral("Solda"), QStringLiteral("cbfem-weld")},
        {QStringLiteral("Contato"), QStringLiteral("cbfem-contact")},
        {QStringLiteral("Chumbadores"), QStringLiteral("cbfem-anchors")},
        {QStringLiteral("Tipologia do nó"), QStringLiteral("cbfem-node")},
        {QStringLiteral("Ligação em branco"), QStringLiteral("cbfem-blank")},
        {QStringLiteral("DXF das chapas"), QStringLiteral("cbfem-dxf")},
        {QStringLiteral("Exportar DXF"), QStringLiteral("cbfem-dxf")},
        {QStringLiteral("Exportar CSV"), QStringLiteral("cbfem-report")},
        {QStringLiteral("Tensão equivalente"), QStringLiteral("cbfem-stress")},
        {QStringLiteral("Deformação plástica"), QStringLiteral("cbfem-plastic")},
        {QStringLiteral("Deslocamento"), QStringLiteral("cbfem-displacement")},
        {QStringLiteral("Malha"), QStringLiteral("cbfem-mesh")},
        {QStringLiteral("Deformada"), QStringLiteral("cbfem-deformed")},
        {QStringLiteral("Forças nos parafusos"), QStringLiteral("cbfem-boltforce")},
        {QStringLiteral("Imagem"), QStringLiteral("cbfem-image")},
        {QStringLiteral("Momento"), QStringLiteral("cbfem-rigidity")},
        {QStringLiteral("Aplicar rigidez ao nó no Structura"), QStringLiteral("cbfem-check")},
    };
    return table.value(QString(text).replace(QLatin1Char('\n'), QLatin1Char(' ')).simplified());
}

} // namespace Structura::Cbfem
