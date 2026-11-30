#include "ConnectionRequiredKeys.h"

#include <QSet>
#include <QtGlobal>

namespace Structura::App::Services {

namespace {
/// Tipologias com a regra EM VIGOR no produto. Vazio ate o responsavel autorizar a atualizacao dos arquivos de referencia que hoje nao trazem as chaves
/// (ver docs/architecture/joint_engine/P1_IMPACTO_ARQUIVOS.md). 5 (tubular) tem a propria regra (`tubularMissingKeys`).
const QSet<int> &shipped()
{
    static const QSet<int> on = {0, 1, 2, 3, 4, 6, 7};   // grupo 1: tipologias legadas (liberado na rodada 5)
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
