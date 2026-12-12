#include "CbfemLauncher.h"

#include <QAction>
#include <QFileInfo>
#include <QProcess>

namespace Structura::Cbfem {

QAction *createLauncherAction(QObject *parent, const QString &applicationDir)
{
    auto *action = new QAction(QStringLiteral("CBFEM"), parent);
    action->setObjectName(QStringLiteral("cbfemOpenAction"));
    const QString program = applicationDir + QStringLiteral("/cbfem_app.exe");
    const bool installed = QFileInfo(program).isFile();
    action->setEnabled(installed);
    action->setToolTip(installed ? QStringLiteral("Abre o módulo de verificação por elementos finitos (CBFEM), em janela própria; nenhum dado do projeto é enviado")
                                 : QStringLiteral("módulo CBFEM não instalado"));
    QObject::connect(action, &QAction::triggered, action, [program, applicationDir] {
        if (QFileInfo(program).isFile()) {
            QProcess::startDetached(program, {}, applicationDir);   // CreateProcess, sem shell e sem argumentos
        }
    });
    return action;
}

} // namespace Structura::Cbfem
