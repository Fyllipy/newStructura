// A1 (Fase 3): modelo de dados do gerenciador de ligacoes (sem widgets): colunas do mockup 01, busca, filtros salvos com contagens, agrupamento, linhas "proposta"
// para pares sem ligacao e exportacao do quadro.
#include "ui/ConnectionManagerModel.h"

#include <QDateTime>
#include <QtTest/QtTest>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using Structura::UI::ConnectionManagerModel;

namespace {

NodeConnection conn(int id, int node, int member, int type)
{
    NodeConnection c;
    c.id = id;
    c.nodeId = node;
    c.memberId = member;
    c.type = type;
    c.values["supMember"] = 100 + member;
    return c;
}

ConnectionState st(ResistanceStatus r, RequirementStatus q, Freshness f = Freshness::Current, const QString &required = QStringLiteral("Rígida"), const QString &category = {})
{
    ConnectionState s;
    s.resistance = r;
    s.requirement = q;
    s.freshness = f;
    s.requiredKind = required;
    s.category = category;
    s.fingerprint = QStringLiteral("x");
    s.eta = 0.5;
    return s;
}

ConnectionManagerModel makeModel()
{
    ConnectionManagerModel m;
    QVector<NodeConnection> list = {conn(1, 10, 14, NodeConnection::kEndPlate), conn(2, 10, 15, NodeConnection::kShearTab), conn(3, 11, 16, NodeConnection::kEndPlate), conn(4, 12, 17, NodeConnection::kSplice)};
    QHash<int, ConnectionState> states;
    states.insert(1, st(ResistanceStatus::Passes, RequirementStatus::Meets));
    states.insert(2, st(ResistanceStatus::Fails, RequirementStatus::Meets, Freshness::Current, QStringLiteral("Rotulada")));
    states.insert(3, st(ResistanceStatus::Passes, RequirementStatus::DoesNotMeet, Freshness::Stale));
    states.insert(4, st(ResistanceStatus::Unverifiable, RequirementStatus::NotAssessed, Freshness::Current, QStringLiteral("Semirrígida"), QStringLiteral("PERFIL INCOMPATÍVEL")));
    QVector<ConnectionManagerModel::Pair> pairs = {{10, 14, 114}, {10, 15, 115}, {11, 16, 116}, {12, 17, 117}, {13, 18, 118}, {13, 19, 119}};   // 2 pares sem ligacao
    m.setData(list, states, pairs, [](int node) { return node <= 11 ? QStringLiteral("Nível 1 (z = 3,0 m)") : QStringLiteral("Nível 2 (z = 6,0 m)"); });
    return m;
}

} // namespace

class TestConnectionManagerModel : public QObject
{
    Q_OBJECT

private slots:
    // Ajuste 0.4: coluna "Alterada" = data da ultima alteracao conhecida (hoje / ontem / dd/mm); "—" de proposito quando nao ha registro
    void changedColumnShowsTheLastKnownChange()
    {
        ConnectionManagerModel m;
        QVector<NodeConnection> list = {conn(1, 10, 14, NodeConnection::kEndPlate), conn(2, 10, 15, NodeConnection::kShearTab), conn(3, 11, 16, NodeConnection::kEndPlate), conn(4, 12, 17, NodeConnection::kEndPlate)};
        const QDateTime now = QDateTime::currentDateTime();
        list[0].values["modifiedAt"] = static_cast<double>(now.toSecsSinceEpoch());
        list[1].values["modifiedAt"] = static_cast<double>(now.addDays(-1).toSecsSinceEpoch());
        list[2].values["modifiedAt"] = static_cast<double>(now.addDays(-20).toSecsSinceEpoch());
        QHash<int, ConnectionState> states;
        states.insert(1, st(ResistanceStatus::Passes, RequirementStatus::Meets));
        states.insert(2, st(ResistanceStatus::Passes, RequirementStatus::Meets));
        states.insert(3, st(ResistanceStatus::Passes, RequirementStatus::Meets, Freshness::Stale));
        m.setData(list, states, {}, nullptr);
        const auto rows = m.rows();
        QCOMPARE(m.cell(rows.at(0), 8), QStringLiteral("hoje"));
        QCOMPARE(m.cell(rows.at(1), 8), QStringLiteral("ontem"));
        QCOMPARE(m.cell(rows.at(2), 8).left(5), now.addDays(-20).toString(QStringLiteral("dd/MM")));
        QVERIFY2(m.cell(rows.at(2), 8).contains(QStringLiteral("desatualizada")), "a marca de desatualizada continua junto da data");
        QCOMPARE(m.cell(rows.at(3), 8), QStringLiteral("—"));   // sem registro: traco de proposito
    }

    // Ajuste 0.1 da conferencia: a causa principal considera TODOS os eixos; "sem pendencia" so quando de fato nao ha nenhuma
    void summaryCauseNeverSaysNoPendingWhenSomethingIsPending()
    {
        auto causeOf = [](const ConnectionState &s) {
            ConnectionManagerModel m;
            QVector<NodeConnection> list = {conn(1, 10, 14, NodeConnection::kEndPlate)};
            QHash<int, ConnectionState> states;
            states.insert(1, s);
            m.setData(list, states, {}, nullptr);
            return m.summary(m.rows().first()).cause;
        };
        const QString none = QStringLiteral("Sem pendência");
        // requerido nao atendido (resistencia ok): usa o texto do calculo
        ConnectionState req = st(ResistanceStatus::Passes, RequirementStatus::DoesNotMeet);
        req.requirementSummary = QStringLiteral("Si = 12 kN·m/rad abaixo da meta de 40");
        QVERIFY2(!causeOf(req).contains(none), qPrintable(causeOf(req)));
        QVERIFY2(causeOf(req).contains(QStringLiteral("Si = 12")), qPrintable(causeOf(req)));
        // requerido indeterminado
        ConnectionState ind = st(ResistanceStatus::Passes, RequirementStatus::Indeterminate);
        ind.requirementSummary = QStringLiteral("sem resposta mecânica no sentido negativo");
        QVERIFY2(!causeOf(ind).contains(none) && causeOf(ind).contains(QStringLiteral("sem resposta mecânica")), qPrintable(causeOf(ind)));
        // reprova
        ConnectionState fails = st(ResistanceStatus::Fails, RequirementStatus::Meets);
        fails.cause = QStringLiteral("Cisalhamento no parafuso: razão 1,20");
        QVERIFY2(!causeOf(fails).contains(none) && causeOf(fails).contains(QStringLiteral("Cisalhamento")), qPrintable(causeOf(fails)));
        // nao verificavel com categoria
        ConnectionState unv = st(ResistanceStatus::Unverifiable, RequirementStatus::NotAssessed, Freshness::Current, QStringLiteral("Rígida"), QStringLiteral("PERFIL INCOMPATÍVEL"));
        unv.cause = QStringLiteral("a viga não é um perfil I");
        QVERIFY2(!causeOf(unv).contains(none) && causeOf(unv).contains(QStringLiteral("perfil")), qPrintable(causeOf(unv)));
        // desatualizada
        QVERIFY2(!causeOf(st(ResistanceStatus::Passes, RequirementStatus::Meets, Freshness::Stale)).contains(none), "desatualizada tem pendencia: reverificar");
        // nao calculada
        QVERIFY2(!causeOf(st(ResistanceStatus::NotRun, RequirementStatus::NotAssessed)).contains(none), "nao calculada tem pendencia: calcular");
        // resistencia ok e requerido ok e atual: ai sim nao ha pendencia
        QVERIFY(causeOf(st(ResistanceStatus::Passes, RequirementStatus::Meets)).contains(none));
        // varias causas juntas aparecem todas
        ConnectionState both = st(ResistanceStatus::Fails, RequirementStatus::DoesNotMeet);
        both.cause = QStringLiteral("Cisalhamento: razão 1,20");
        both.requirementSummary = QStringLiteral("Si abaixo da meta");
        QVERIFY(causeOf(both).contains(QStringLiteral("Cisalhamento")) && causeOf(both).contains(QStringLiteral("Si abaixo")));
    }

    // Bloco 1, item 3: causa do requerido em uma frase so, sem "Nao atende ao requerido: Nao atende: ... ao requerido" nem "Requerido indeterminado: Indeterminado: ..."
    void b1_3_summaryCauseHasSingleNonRedundantSentenceForRequirement()
    {
        auto causeOf = [](const ConnectionState &s) {
            ConnectionManagerModel m;
            QVector<NodeConnection> list = {conn(1, 10, 14, NodeConnection::kEndPlate)};
            QHash<int, ConnectionState> states;
            states.insert(1, s);
            m.setData(list, states, {}, nullptr);
            return m.summary(m.rows().first()).cause;
        };
        ConnectionState req = st(ResistanceStatus::Passes, RequirementStatus::DoesNotMeet);
        req.requirementSummary = QStringLiteral("Não atende: nenhum dos dois sentidos atende ao requerido.");
        const QString reqCause = causeOf(req);
        QVERIFY2(!reqCause.contains(QStringLiteral("Não atende ao requerido: Não atende"), Qt::CaseInsensitive), qPrintable(reqCause));
        QCOMPARE(reqCause.count(QStringLiteral("não atende"), Qt::CaseInsensitive), 1);
        QCOMPARE(reqCause.count(QStringLiteral("requerido"), Qt::CaseInsensitive), 1);

        ConnectionState ind = st(ResistanceStatus::Passes, RequirementStatus::Indeterminate);
        ind.requirementSummary = QStringLiteral("Indeterminado: sem resposta mecânica no sentido negativo.");
        const QString indCause = causeOf(ind);
        QVERIFY2(!indCause.contains(QStringLiteral("Requerido indeterminado: Indeterminado"), Qt::CaseInsensitive), qPrintable(indCause));
        QCOMPARE(indCause.count(QStringLiteral("indeterminado"), Qt::CaseInsensitive), 1);
    }

    void columnsFollowTheMockup()
    {
        QCOMPARE(ConnectionManagerModel::columnTitles(),
                 (QStringList {QStringLiteral("ID"), QStringLiteral("Nó"), QStringLiteral("Par"), QStringLiteral("Tipologia"), QStringLiteral("Requerido"), QStringLiteral("Resistência"),
                               QStringLiteral("Resposta mecânica"), QStringLiteral("Ao requerido"), QStringLiteral("Alterada")}));
        const auto m = makeModel();
        const auto rows = m.rows();
        QCOMPARE(rows.size(), 4 + 2);   // 4 ligacoes + 2 propostas
        const auto &first = rows.first();
        QCOMPARE(m.cell(first, 0), QStringLiteral("L-001"));
        QCOMPARE(m.cell(first, 1), QStringLiteral("10"));
        QVERIFY2(m.cell(first, 2).contains(QStringLiteral("14")) && m.cell(first, 2).contains(QStringLiteral("114")), qPrintable(m.cell(first, 2)));
        QCOMPARE(m.cell(first, 4), QStringLiteral("Rígida"));
        QVERIFY(m.cell(first, 5).contains(QStringLiteral("✔")));
        QVERIFY(m.cell(first, 7).contains(QStringLiteral("✔")));
        QCOMPARE(m.cell(first, 8), QStringLiteral("—"));   // sem registro de alteracao: traco de proposito (ajuste 0.4)   // atual: "Alterada" vazio
        QVERIFY2(m.cell(rows.at(2), 8).contains(QStringLiteral("⟳")), "desatualizada = Alterada");
    }

    void proposalRowsForPairsWithoutConnection()
    {
        const auto m = makeModel();
        int proposals = 0;
        for (const auto &row : m.rows()) {
            if (row.proposal) {
                ++proposals;
                QVERIFY2(m.cell(row, 3).contains(QStringLiteral("proposta"), Qt::CaseInsensitive), qPrintable(m.cell(row, 3)));
                QVERIFY(row.id == 0);   // ainda nao e ligacao: nao tem id
                QVERIFY(m.cell(row, 5).contains(QStringLiteral("—")));   // sem resistencia
            }
        }
        QCOMPARE(proposals, 2);
        for (const auto &row : makeModel().rows()) {
            QVERIFY(!(row.proposal && (row.nodeId == 10 || row.nodeId == 11 || row.nodeId == 12)));   // pares com ligacao nao viram proposta
        }
    }

    void searchMatchesAnyColumnIgnoringCaseAndAccents()
    {
        auto m = makeModel();
        m.setSearch(QStringLiteral("splice"));
        m.setSearch(QStringLiteral("17"));   // viga 17
        QCOMPARE(m.rows().size(), 1);
        m.setSearch(QStringLiteral("rigida"));   // sem acento
        QVERIFY(m.rows().size() >= 2);
        for (const auto &row : m.rows()) {
            QVERIFY(m.cell(row, 4).contains(QStringLiteral("Rígida")) || row.proposal == false);
        }
        m.setSearch(QStringLiteral("PERFIL"));   // causa
        QCOMPARE(m.rows().size(), 1);
        m.setSearch(QString());
        QCOMPARE(m.rows().size(), 6);
        m.setSearch(QStringLiteral("zzz-nao-existe"));
        QCOMPARE(m.rows().size(), 0);
    }

    void savedFiltersWithCounts()
    {
        auto m = makeModel();
        const auto filters = m.savedFilters();
        QMap<QString, int> counts;
        for (const auto &f : filters) {
            counts.insert(f.key, f.count);
        }
        QCOMPARE(counts.value(QStringLiteral("all")), 4);   // so ligacoes (propostas a parte)
        QCOMPARE(counts.value(QStringLiteral("passes")), 1);   // atende aos dois e esta atual
        QCOMPARE(counts.value(QStringLiteral("fails")), 1);
        QCOMPARE(counts.value(QStringLiteral("unverifiable")), 1);
        QCOMPARE(counts.value(QStringLiteral("stale")), 1);
        QCOMPARE(counts.value(QStringLiteral("requirementFails")), 1);
        QCOMPARE(counts.value(QStringLiteral("proposals")), 2);
        m.setFilter(QStringLiteral("fails"));
        QCOMPARE(m.rows().size(), 1);
        QCOMPARE(m.rows().first().id, 2);
        m.setFilter(QStringLiteral("proposals"));
        QCOMPARE(m.rows().size(), 2);
        m.setFilter(QStringLiteral("all"));
        QCOMPARE(m.rows().size(), 6);
        // as contagens nao dependem do filtro nem da busca ativos
        m.setSearch(QStringLiteral("17"));
        QCOMPARE(m.savedFilters().first().count, counts.value(filters.first().key));
    }

    void groupingByNodeTypeAndLevel()
    {
        auto m = makeModel();
        QCOMPARE(m.groupings(), (QStringList {QStringLiteral("method"), QStringLiteral("none"), QStringLiteral("node"), QStringLiteral("type"), QStringLiteral("level")}));
        m.setGrouping(QStringLiteral("node"));
        auto groups = m.groups();
        QVERIFY2(groups.size() >= 4, qPrintable(QString::number(groups.size())));
        int total = 0;
        for (const auto &g : groups) {
            total += g.rows.size();
            QVERIFY(g.title.contains(QStringLiteral("Nó")));
        }
        QCOMPARE(total, 6);
        m.setGrouping(QStringLiteral("type"));
        groups = m.groups();
        total = 0;
        for (const auto &g : groups) {
            total += g.rows.size();
        }
        QCOMPARE(total, 6);
        m.setGrouping(QStringLiteral("level"));
        groups = m.groups();
        QCOMPARE(groups.size(), 2);   // nivel 1 e nivel 2
        QVERIFY(groups.first().title.contains(QStringLiteral("Nível 1")));
        m.setGrouping(QStringLiteral("none"));
        QCOMPARE(m.groups().size(), 1);
        QCOMPARE(m.groups().first().rows.size(), 6);
    }

    void summaryOfARowHasStateAndMainCause()
    {
        const auto m = makeModel();
        const auto rows = m.rows();
        const auto s = m.summary(rows.at(3));   // ligacao 4: nao verificavel
        QVERIFY(s.state.contains(QStringLiteral("não verificável")));
        QVERIFY2(s.cause.contains(QStringLiteral("PERFIL INCOMPATÍVEL")), qPrintable(s.cause));
        QVERIFY(s.canOpenSheet && s.canShowInModel);
        const auto proposal = m.summary(rows.at(4));
        QVERIFY(!proposal.canOpenSheet);   // proposta: ainda nao ha ficha
        QVERIFY(proposal.canShowInModel);
        QVERIFY(proposal.cause.contains(QStringLiteral("sem ligação")));
    }

    void exportTableIsCsvWithHeaderAndTheVisibleRows()
    {
        auto m = makeModel();
        m.setFilter(QStringLiteral("fails"));
        const QString csv = m.exportCsv();
        const QStringList lines = csv.split(QChar(10), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 2);   // cabecalho + 1 linha
        QVERIFY(lines.first().startsWith(QStringLiteral("ID;Nó;Par;Tipologia;Requerido;Resistência;Resposta mecânica;Ao requerido;Alterada")));
        QVERIFY(lines.at(1).startsWith(QStringLiteral("L-002;10;")));
        // campos com ponto e virgula/aspas sao protegidos
        QVERIFY(ConnectionManagerModel::csvField(QStringLiteral("a;b\"c")).startsWith(QChar('"')));
    }

    void navigationFollowsTheVisibleOrder()
    {
        auto m = makeModel();
        m.setFilter(QStringLiteral("all"));
        QCOMPARE(m.neighbourOf(1, -1), 0);   // primeira: sem anterior
        QCOMPARE(m.neighbourOf(1, +1), 2);
        QCOMPARE(m.neighbourOf(4, +1), 0);   // ultima ligacao (as propostas nao entram na navegacao): sem proxima
        QCOMPARE(m.neighbourOf(3, -1), 2);
        m.setFilter(QStringLiteral("passes"));   // so a 1 e a 3? a 3 esta desatualizada: so a 1
        QCOMPARE(m.neighbourOf(1, +1), 0);
    }
};

QTEST_APPLESS_MAIN(TestConnectionManagerModel)
#include "TestConnectionManagerModel.moc"
