#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace Structura::Cbfem {

/// Icone do modulo CBFEM, carregado de `:/cbfem-icons/<name>.svg` (ex.: "cbfem-bolts"). Os SVGs usam `currentColor`
/// (traco), `#ACCENT` (azul) e o laranja fixo #f2992e. Vazio se o nome nao existir. Rasteriza em 1x e 2x.
QIcon cbfemIcon(const QString &name, const QColor &stroke = QColor(QStringLiteral("#1e232b")),
                const QColor &accent = QColor(QStringLiteral("#0d7fb9")), int size = 24);

/// Icone sugerido para o texto de um botao da faixa de comandos (quebras de linha tratadas como espaco); vazio se nao houver.
QString cbfemIconNameForCommand(const QString &text);

} // namespace Structura::Cbfem
