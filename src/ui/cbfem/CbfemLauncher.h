#pragma once
// Acao "CBFEM" do Structura (Adendo 10-B): so ABRE o cbfem_app que estiver ao lado do Structura.exe. Sem shell, sem argumentos, sem dados do projeto.
#include <QString>

#include <functional>
#include <optional>

class QAction;
class QObject;

namespace Structura::Cbfem {

/// `applicationDir`: QCoreApplication::applicationDirPath(). O caminho nunca vem de projeto, variavel de ambiente ou entrada do usuario.
/// `provider` (Fase D): o que entregar ao modulo. nullopt = desistiu; vazio = abrir sem arquivo; senao o caminho do .cbfem.json.
QAction *createLauncherAction(QObject *parent, const QString &applicationDir, std::function<std::optional<QString>()> provider = {});

} // namespace Structura::Cbfem
