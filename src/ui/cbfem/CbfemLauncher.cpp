#include "CbfemLauncher.h"

#include <QAction>
#include <QFileInfo>
#include <QProcess>

namespace Structura::Cbfem {

QAction *createLauncherAction(QObject *parent, const QString &applicationDir, std::function<std::optional<QString>()> provider)
{
    auto *action = new QAction(QStringLiteral("CBFEM"), parent);
    action->setObjectName(QStringLiteral("cbfemOpenAction"));
    const QString program = applicationDir + QStringLiteral("/cbfem_app.exe");
    const bool installed = QFileInfo(program).isFile();
    action->setEnabled(installed);
    action->setToolTip(installed ? QStringLiteral("Abre o módulo de verificação por elementos finitos (CBFEM), em janela própria; nenhum dado do projeto é enviado")
                                 : QStringLiteral("módulo CBFEM não instalado"));
    QObject::connect(action, &QAction::triggered, action, [program, applicationDir, provider] {
        if (!QFileInfo(program).isFile()) {
            return;
        }
        QStringList arguments;
        if (provider) {
            const std::optional<QString> model = provider();
            if (!model) {
                return;   // o usuario desistiu
            }
            if (!model->isEmpty()) {
                arguments = {QStringLiteral("--model"), *model};
            }
        }
        QProcess::startDetached(program, arguments, applicationDir);   // CreateProcess, sem shell
    });
    return action;
}

} // namespace Structura::Cbfem
