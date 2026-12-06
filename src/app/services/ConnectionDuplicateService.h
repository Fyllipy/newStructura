#pragma once

// Auditoria e limpeza de ligacoes iguais ou redundantes (Fase 9, frente 3).
//
// Categorias (so a primeira e removivel, e sempre com previa e confirmacao; nada e apagado sozinho):
//   1. duplicadas: mesmo par de barras (em qualquer ordem), mesmo no, mesma tipologia e dados que nao se contradizem
//      (os valores das chaves que ambas trazem sao iguais; uma pode ter chaves a mais que a outra);
//   2. mesmo par com tipologias diferentes (so informa: o projetista decide);
//   3. a mesma ligacao fisica registrada por nos diferentes (so informa);
//   4. orfas: barra ou no que nao existe mais no modelo (so informa).
// Em cada grupo de duplicadas a PRESERVADA e a mais completa: (1) mais campos preenchidos, (2) resultado mais recente, (3) com historico,
// (4) nao-proposta, (5) menor numero. As removidas so entregam a ela os dados que ela nao tem (mostrados na previa).

#include "app/ProjectDataTypes.h"

#include <QMap>
#include <QString>
#include <QVector>

#include <functional>

namespace Structura::App::Services {

class ConnectionDuplicateService
{
public:
    struct ModelRefs {
        std::function<bool(int memberId)> memberExists;   ///< vazio = nao verifica orfas por barra
        std::function<bool(int nodeId)> nodeExists;       ///< vazio = nao verifica orfas por no
    };

    struct DuplicateGroup {
        int type {0};
        int nodeId {0};
        int memberA {0};
        int memberB {0};                 ///< 0 = ligacao sem barra de apoio
        int keepId {0};
        QString keepReason;              ///< por que esta e a preservada (texto para a previa)
        QVector<int> removeIds;
        QMap<QString, double> mergedValues;   ///< dados que a preservada nao tem e que virao das removidas (chave -> valor)
        QStringList mergedLabels;             ///< os mesmos dados por rotulo legivel (para a previa)
    };
    struct SamePairGroup {
        QVector<int> ids;
        QString description;
    };

    struct Audit {
        QVector<DuplicateGroup> duplicates;
        QVector<SamePairGroup> otherTypes;     ///< mesmo par, tipologias diferentes
        QVector<SamePairGroup> otherNodes;     ///< mesma ligacao fisica por nos diferentes
        QVector<int> orphans;
        [[nodiscard]] int removableCount() const
        {
            int n = 0;
            for (const auto &g : duplicates) {
                n += static_cast<int>(g.removeIds.size());
            }
            return n;
        }
        [[nodiscard]] bool empty() const { return duplicates.isEmpty() && otherTypes.isEmpty() && otherNodes.isEmpty() && orphans.isEmpty(); }
    };

    [[nodiscard]] static Audit audit(const Structura::App::ProjectData::ProjectExtras &extras, const ModelRefs &refs = {});
    /// Texto da previa (sem codigos internos), grupo a grupo.
    [[nodiscard]] static QString previewText(const Audit &audit);
    /// Aplica a limpeza SOBRE `extras`: mescla os dados que faltam na preservada, registra no historico dela as removidas e as tira da lista.
    /// Devolve os numeros removidos. Quem chama cuida do "desfazer" (um passo so) e de guardar as removidas para "Desfazer exclusao".
    static QList<int> apply(Structura::App::ProjectData::ProjectExtras &extras, const Audit &audit, QVector<QPair<int, Structura::App::ProjectData::NodeConnection>> *removedOut = nullptr);
};

} // namespace Structura::App::Services
