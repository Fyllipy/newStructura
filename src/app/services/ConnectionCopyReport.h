#pragma once

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionService.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace Structura::App::Services {

/// Resultado da verificacao das ligacoes recem copiadas, em quatro grupos que nunca se misturam:
/// reprovadas (com razao), NAO VERIFICAVEIS (com a causa: geometria fora do dominio, resistencia invalida, dado ausente), sem esforcos (barra sem resultado de analise) e aprovadas.
/// Reprovacao tem precedencia sobre nao verificavel (como em summarize); nao verificavel por causa propria vale mesmo sem esforcos.
class ConnectionCopyReport
{
public:
    enum class Kind { Passes, Fails, NotVerifiable, NoForces };

    struct Entry {
        int nodeId {0};
        int memberId {0};
        Kind kind {Kind::Passes};
        double eta {0.0};
        QString governing;
        QString cause;   ///< NotVerifiable: primeira causa (ocorrencias completas na avaliacao)
    };

    /// `haveForces`: a barra de destino tem esforcos da analise; `evaluation`: resultado de `ConnectionService::evaluate` (com ou sem esforcos).
    void add(const Structura::App::ProjectData::NodeConnection &connection, bool haveForces, const ConnectionService::Evaluation &evaluation);

    [[nodiscard]] int count(Kind kind) const;
    [[nodiscard]] const QVector<Entry> &entries() const { return m_entries; }
    /// O usuario precisa ser avisado: ha reprovada, nao verificavel ou sem esforcos, ou a analise nao rodou.
    [[nodiscard]] bool needsAttention(bool analysisRan) const;
    /// Texto do alerta (grupos separados e listados), sem o cabecalho "N copiadas".
    [[nodiscard]] QString details(bool analysisRan) const;

private:
    QVector<Entry> m_entries;
};

} // namespace Structura::App::Services
