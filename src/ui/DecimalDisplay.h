#pragma once

// Virgula decimal NA EXIBICAO: o calculo, o golden e os arquivos continuam com ponto.

#include <QRegularExpression>
#include <QString>

namespace Structura::UI {

/// Troca o ponto por virgula apenas em numeros com UM ponto ("22.4" -> "22,4"); numeracao de itens ("6.3.5") e nomes ("A5.1") ficam como estao.
[[nodiscard]] inline QString decimalComma(QString text)
{
    static const QRegularExpression number(QStringLiteral("(?<![\\w.])(\\d+)\\.(\\d+)(?![\\d]|\\.\\d)"));
    return text.replace(number, QStringLiteral("\\1,\\2"));
}

} // namespace Structura::UI
