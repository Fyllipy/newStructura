#include "AppArgs.h"

namespace Structura::Cbfem {

AppArgs parseAppArgs(const QStringList &arguments)
{
    AppArgs a;
    for (qsizetype i = 0; i < arguments.size(); ++i) {
        const QString &arg = arguments[i];
        if (arg == QLatin1String("--model") || arg == QLatin1String("--result")) {
            if (i + 1 >= arguments.size() || arguments[i + 1].startsWith(QLatin1String("--"))) {
                a.error = QStringLiteral("%1 exige um caminho").arg(arg);
                return a;
            }
            (arg == QLatin1String("--model") ? a.modelPath : a.resultFolder) = arguments[++i];
        } else if (arg == QLatin1String("--token-stdin")) {
            a.tokenStdin = true;
        } else {
            a.error = QStringLiteral("argumento desconhecido: %1").arg(arg);
            return a;
        }
    }
    return a;
}

} // namespace Structura::Cbfem
