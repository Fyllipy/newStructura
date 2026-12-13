// cbfem_app [--model arquivo.cbfem.json] [--result pasta] [--token-stdin]
// O token de direito do modulo (D9) so chega por stdin, e fica em memoria: nunca em argumento, arquivo ou log.
#include "CbfemMainWindow.h"

#include <QApplication>
#include <QFile>
#include <QPalette>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Structura CBFEM"));
    app.setOrganizationName(QStringLiteral("Structura"));
    app.setStyle(QStringLiteral("Fusion"));
    QPalette light(QColor(0xf2, 0xf5, 0xfa), QColor(0xf2, 0xf5, 0xfa));   // identidade clara do Structura, tambem com o Windows no escuro
    light.setColor(QPalette::Base, Qt::white);
    light.setColor(QPalette::Text, QColor(0x1b, 0x24, 0x30));
    light.setColor(QPalette::WindowText, QColor(0x1b, 0x24, 0x30));
    light.setColor(QPalette::ButtonText, QColor(0x1b, 0x24, 0x30));
    light.setColor(QPalette::Highlight, QColor(0x0d, 0x7f, 0xb9));
    light.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(light);
    const Structura::Cbfem::AppArgs args = Structura::Cbfem::parseAppArgs(app.arguments().mid(1));
    if (!args.error.isEmpty()) {
        QFile err;
        err.open(stderr, QIODevice::WriteOnly);
        err.write(("cbfem_app: " + args.error + "\nuso: cbfem_app [--model arquivo.cbfem.json] [--result pasta] [--token-stdin]\n").toUtf8());
        return 2;
    }
    Structura::Cbfem::LicenseGate license;
    if (args.tokenStdin) {
        QFile in;
        in.open(stdin, QIODevice::ReadOnly);
        license = Structura::Cbfem::LicenseGate::fromStdinText(in.readAll());
    }
#if defined(STRUCTURA_DEV_BUILD)
    license = Structura::Cbfem::LicenseGate::development();   // como o Structura de desenvolvimento, que dispensa o login
#endif
    Structura::Cbfem::CbfemMainWindow window(args, license);
    window.resize(1440, 900);
    window.showMaximized();
    return app.exec();
}
