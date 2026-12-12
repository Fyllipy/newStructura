#pragma once
// Acao "CBFEM" do Structura (Adendo 10-B): so ABRE o cbfem_app que estiver ao lado do Structura.exe. Sem shell, sem argumentos, sem dados do projeto.
#include <QString>

class QAction;
class QObject;

namespace Structura::Cbfem {

/// `applicationDir`: QCoreApplication::applicationDirPath(). O caminho nunca vem de projeto, variavel de ambiente ou entrada do usuario.
QAction *createLauncherAction(QObject *parent, const QString &applicationDir);

} // namespace Structura::Cbfem
