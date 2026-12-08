#pragma once

// A1 (Fase 3) — modelo de dados do gerenciador de ligacoes (sem widgets): as 9 colunas do mockup 01, busca, filtros salvos com contagens, agrupamento por no / tipologia /
// portico-nivel, linhas "proposta" para pares sem ligacao, resumo da linha selecionada, navegacao anterior/proxima e exportacao do quadro (CSV).
// Tudo vem do estado C0 (ConnectionStateService): simbolo + palavra + cor unicos; nenhum calculo novo.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionStateService.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

namespace Structura::UI {

class ConnectionManagerModel
{
public:
    struct Pair {
        int nodeId {0};
        int memberId {0};     ///< viga
        int supportId {0};    ///< barra de apoio (0 = nenhuma)
    };
    struct Row {
        int id {0};           ///< 0 = linha "proposta" (par sem ligacao)
        int nodeId {0};
        int memberId {0};
        int supportId {0};
        int type {-1};
        bool proposal {false};
        Structura::App::Services::ConnectionState state;
        QString level;
        qint64 modifiedAt {0};   ///< ultima alteracao conhecida (segundos desde 1970); 0 = sem registro
    };
    struct Group {
        QString title;
        QVector<Row> rows;
    };
    struct SavedFilter {
        QString key;
        QString title;
        int count {0};
    };
    struct Summary {
        QString title;
        QString state;
        QString cause;
        QStringList stateLines;   ///< bloco "Estado": Resistencia, Resposta mecanica, Classificacao, Ao requerido
        bool canOpenSheet {false};
        bool canShowInModel {false};
        QString delivers;         ///< o que a ligacao entrega (vazio em linha "proposta")
    };

    void setData(const QVector<Structura::App::ProjectData::NodeConnection> &connections, const QHash<int, Structura::App::Services::ConnectionState> &states, const QVector<Pair> &pairs,
                 const std::function<QString(int nodeId)> &levelOf);
    void setSearch(const QString &text);
    void setFilter(const QString &key);
    void setGrouping(const QString &key);   ///< "method" | "none" | "node" | "type" | "level"
    [[nodiscard]] QString filter() const { return m_filter; }
    [[nodiscard]] QString grouping() const { return m_grouping; }

    [[nodiscard]] QVector<Row> rows() const;          ///< linhas visiveis (filtro + busca)
    [[nodiscard]] QVector<Group> groups() const;      ///< as mesmas linhas agrupadas
    [[nodiscard]] QVector<SavedFilter> savedFilters() const;   ///< contagens sobre TODAS as ligacoes (nao dependem do filtro nem da busca)
    [[nodiscard]] static QStringList columnTitles();
    [[nodiscard]] static QStringList groupings();
    [[nodiscard]] QString cell(const Row &row, int column) const;
    [[nodiscard]] Summary summary(const Row &row) const;
    [[nodiscard]] QString exportCsv() const;
    [[nodiscard]] static QString csvField(const QString &text);
    /// Id da ligacao anterior (-1) ou proxima (+1) na ordem visivel (propostas nao entram); 0 = nao ha.
    [[nodiscard]] int neighbourOf(int connectionId, int direction) const;

private:
    [[nodiscard]] bool matchesFilter(const Row &row, const QString &filter) const;
    [[nodiscard]] static QString simplified(const QString &text);
    [[nodiscard]] QString rowSearchText(const Row &row) const;

    QVector<Row> m_all;
    QString m_search;
    QString m_filter {QStringLiteral("all")};
    QString m_grouping {QStringLiteral("none")};
};

} // namespace Structura::UI
