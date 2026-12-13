// cbfem_app [--model arquivo.cbfem.json] [--result pasta] [--token-stdin]
// O token de direito do modulo (D9) so chega por stdin, e fica em memoria: nunca em argumento, arquivo ou log.
#include "CbfemMainWindow.h"

#include <QApplication>
#include <QFile>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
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
    window.resize(1100, 760);
    window.show();
    return app.exec();
}
