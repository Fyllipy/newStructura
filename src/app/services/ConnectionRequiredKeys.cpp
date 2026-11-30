#include "ConnectionRequiredKeys.h"

#include <QSet>
#include <QtGlobal>

namespace Structura::App::Services {

namespace {
/// Tipologias com a regra EM VIGOR no produto. Vazio ate o responsavel autorizar a atualizacao dos arquivos de referencia que hoje nao trazem as chaves
/// (ver docs/architecture/joint_engine/P1_IMPACTO_ARQUIVOS.md). 5 (tubular) tem a propria regra (`tubularMissingKeys`).
const QSet<int> &shipped()
{
    // grupo 1: tipologias legadas; grupo 2: catalogo 101-192 exceto os tubulares 181-186 (rodada 5). A tubular (5 e 181-186) segue a regra propria (`tubularMissingKeys`).
    static const QSet<int> on = [] {
        QSet<int> s = {0, 1, 2, 3, 4, 6, 7};
        for (const int type : {101, 102, 103, 104, 105, 106, 107, 108, 111, 112, 113, 114, 115, 116, 121, 122, 123, 124, 125, 131, 132, 133, 134, 135, 136, 137, 143, 144, 145, 146, 147, 148, 152,
                               161, 162, 163, 164, 165, 166, 167, 172, 173, 191, 192}) {
            s.insert(type);
        }
        return s;
    }();
    return on;
}
/// Grupo 1 (legadas 0-4, 6, 7): ligado pela variavel de ambiente STRUCTURA_REQUIRED_KEYS=1 (auditoria e testes) ou por `setRequiredKeysEnforcedTypes`.
QSet<int> &override_()
{
    static QSet<int> set;
    return set;
}
const QSet<int> &group1()
{
    static const QSet<int> g = {0, 1, 2, 3, 4, 6, 7};
    return g;
}
} // namespace

void setRequiredKeysEnforcedTypes(const QSet<int> &types)
{
    override_() = types;
}

bool requiredKeysEnforced(int type)
{
    if (shipped().contains(type) || override_().contains(type)) {
        return true;
    }
    return qEnvironmentVariableIsSet("STRUCTURA_REQUIRED_KEYS") && group1().contains(type);
}

} // namespace Structura::App::Services
