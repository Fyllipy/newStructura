#pragma once
// Argumentos do cbfem_app (Adendo 10, 2.2). Sem shell: a lista vem pronta do sistema, nunca de um texto concatenado.
#include <QString>
#include <QStringList>

namespace Structura::Cbfem {

struct AppArgs {
    QString modelPath;     ///< --model arquivo.cbfem.json
    QString resultFolder;  ///< --result pasta com result.json
    bool tokenStdin {false};   ///< --token-stdin: o token de direito chega pelo stdin (nunca por argumento nem arquivo)
    QString error;         ///< vazio = argumentos validos
};

/// `arguments` sem o nome do executavel.
AppArgs parseAppArgs(const QStringList &arguments);

} // namespace Structura::Cbfem
