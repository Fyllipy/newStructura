#pragma once

// P1/P11 (Fase 3) — chaves OBRIGATORIAS por tipologia (lista aprovada: docs/architecture/joint_engine/P1_LISTA_CHAVES_OBRIGATORIAS.md).
//   `file`  : dado da propria ligacao (aco, dimensao propria, geometria, escolha); ausente = NAO VERIFICAVEL "Dados ausentes" (nenhum valor presumido).
//   `model` : o MemberLookup pode entregar (secao da viga/apoio, aco da barra); ausente no arquivo + barra no modelo = usa o modelo, com origem visivel.
//   `warn`  : neutras com aviso visivel (valor presumido comprovadamente conservador).
// Tipologias ainda nao liberadas (`requiredKeysEnforced`) seguem o comportamento anterior.

#include <QHash>
#include <QSet>
#include <QStringList>

namespace Structura::App::Services {

struct RequiredKeySet {
    QStringList file;
    QStringList model;
    QStringList warn;
};

const QHash<int, RequiredKeySet> &requiredKeySets();   ///< gerado da lista aprovada (ConnectionRequiredKeysData.cpp)
bool requiredKeysEnforced(int type);
/// Liga/desliga a regra para um conjunto de tipologias (testes e auditoria); o produto usa o conjunto em vigor de ConnectionRequiredKeys.cpp.
void setRequiredKeysEnforcedTypes(const QSet<int> &types);

} // namespace Structura::App::Services
