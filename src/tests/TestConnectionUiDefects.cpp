// Regressao dos defeitos funcionais F1-F6 da auditoria de UI/UX do modulo de ligacoes
// (docs/architecture/joint_engine/ux_audit/RELATORIO_AUDITORIA_UI_UX.md, secao 6). Um grupo de slots por defeito.
#include "app/ISceneModelGateway.h"
#include "app/services/ConnectionCopyReport.h"
#include "app/services/ConnectionService.h"
#include "app/services/DatModelIoService.h"
#include "app/services/IntegrityService.h"
#include "design/Connections.h"
#include "ui/ConnectionPreview.h"
#include "ui/NodeConnectionsDialog.h"
#include "ui/PendingConnectionRequest.h"

#include <QApplication>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QClipboard>
#include <QRegularExpression>
#include <QHeaderView>
#include <QWheelEvent>
#include <QComboBox>
#include <QFormLayout>
#include <QScrollBar>
#include <QScrollArea>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <deque>
#include <memory>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using Structura::UI::ConnectionPreview;
using Structura::UI::NodeConnectionsDialog;
using Structura::UI::PendingConnectionRequest;

namespace {

ConnectionService::BeamInfo ipe300()
{
    ConnectionService::BeamInfo b;
    b.fy = 250.0;   // aco e espessuras EXPLICITOS (antes presumidos pelo programa: 250/400 e 6/10)
    b.fu = 400.0;
    b.tw = 6.0;
    b.tf = 10.0;
    b.name = "IPE300";
    b.family = "W Laminado";
    b.geometry = {{"d", 300.0}, {"bf", 150.0}, {"tw", 7.1}, {"tf", 10.7}};
    b.depth = 300.0;
    b.bf = 150.0;
    b.tw = 7.1;
    b.tf = 10.7;
    return b;
}

ConnectionService::Forces someForces()
{
    ConnectionService::Forces f;
    f.shear = 20.0e3;
    f.moment = 20.0e6;
    return f;
}

/// Dialogo com callbacks minimos: `create` devolve a ligacao pedida (id 1; o dialogo renumera), `forces` devolve esforcos fixos.
std::unique_ptr<NodeConnectionsDialog> openDialog(const QVector<NodeConnection> &initial, std::function<NodeConnection(int)> create = {})
{
    NodeConnectionsDialog::Callbacks cb;
    cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
    cb.modelMember = ConnectionService::withoutModel();   // sem modelo declarado (lookup vazio seria NAO VERIFICAVEL: modelo indisponivel)
    cb.create = std::move(create);
    auto dlg = std::make_unique<NodeConnectionsDialog>(initial, cb);
    dlg->resize(1400, 900);
    dlg->show();
    QApplication::processEvents();
    return dlg;
}

/// Gateway minimo em memoria (mesmo padrao de TestDatPreservation) para carregar um .dat sem VTK.
class MemoryGateway : public Structura::App::ISceneModelGateway
{
public:
    std::vector<Structura::App::SceneNodeInfo> nodeInfos() const override
    {
        std::vector<Structura::App::SceneNodeInfo> result;
        for (const auto &node : m_nodes) {
            Structura::App::SceneNodeInfo info;
            info.id = node.id();
            info.externalId = node.externalId();
            info.x = node.x();
            info.y = node.y();
            info.z = node.z();
            result.push_back(info);
        }
        return result;
    }
    std::vector<Structura::App::SceneBarInfo> bars() const override { return m_bars; }
    QUuid addPointWithId(double x, double y, double z, int externalId) override
    {
        m_nodes.emplace_back(QUuid::createUuid(), externalId, x, y, z);
        return m_nodes.back().id();
    }
    Structura::Model::Node *findNode(const QUuid &id) override
    {
        for (auto &node : m_nodes) {
            if (node.id() == id) {
                return &node;
            }
        }
        return nullptr;
    }
    QUuid addBar(const QUuid &startNodeId, const QUuid &endNodeId, const QUuid &materialId, const QUuid &sectionId) override
    {
        Structura::App::SceneBarInfo info;
        info.id = QUuid::createUuid();
        info.startNodeId = startNodeId;
        info.endNodeId = endNodeId;
        info.materialId = materialId;
        info.sectionId = sectionId;
        m_bars.push_back(info);
        return info.id;
    }
    void setBarExternalId(const QUuid &barId, int externalId) override
    {
        for (auto &bar : m_bars) {
            if (bar.id == barId) {
                bar.externalId = externalId;
            }
        }
    }

private:
    std::deque<Structura::Model::Node> m_nodes;
    std::vector<Structura::App::SceneBarInfo> m_bars;
};

NodeConnection smallBeamEndPlate()
{
    NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 10;
    c.memberId = 14;
    c.values["beamD"] = 60.0;
    c.values["bfl"] = 30.0;
    c.values["tfl"] = 3.0;
    c.values["tw"] = 3.0;
    return c;
}

bool anyLabelContains(QWidget *w, const QString &text)
{
    for (auto *l : w->findChildren<QLabel *>()) {
        if (l->text().contains(text)) {
            return true;
        }
    }
    return false;
}

} // namespace

class TestConnectionUiDefects : public QObject
{
    Q_OBJECT
private slots:
    // ------------------------------------------------------------------------------------------------------- F4
    // A chapa de cisalhamento e o tipo 0. O gatilho `type > 0` a tratava como "nenhum pedido" e abria o configurador vazio.
    void f4_shearTabRequestIsAValidPendingRequest()
    {
        const PendingConnectionRequest none;
        QVERIFY(!none.startsNewConnection());
        const auto shearTab = PendingConnectionRequest::make(10, 14, 18, NodeConnection::kShearTab);
        QCOMPARE(shearTab.type, 0);
        QVERIFY(shearTab.startsNewConnection());
        const auto endPlate = PendingConnectionRequest::make(10, 14, 18, NodeConnection::kEndPlate);
        QVERIFY(endPlate.startsNewConnection());
    }

    void f4_startingAShearTabCreatesAConnectionWithItsForm()
    {
        auto create = [](int type) {
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 14;
            return c;
        };
        auto dlg = openDialog({}, create);
        dlg->startNewConnection(NodeConnection::kShearTab);
        QApplication::processEvents();
        QCOMPARE(dlg->connections().size(), 1);
        QCOMPARE(dlg->connections().first().type, NodeConnection::kShearTab);
        QVERIFY(anyLabelContains(dlg.get(), ConnectionService::typeName(NodeConnection::kShearTab)));
        QVERIFY(!dlg->findChildren<QDoubleSpinBox *>().isEmpty());   // o formulario existe (antes: configurador vazio)
    }

    // ------------------------------------------------------------------------------------------------------- F2
    // Substituir a unica ligacao do dialogo por outra tipologia deixava cabecalho e formulario da anterior e gravava seus valores na nova
    // (a linha selecionada nao muda, entao selectRow() nao era disparado). O resultado precisa ser o mesmo de criar a nova do zero.
    void f2_replacingTheOnlyConnectionEqualsCreatingItFromScratch()
    {
        auto makeCreate = [](int type) {
            return [type](int) {
                NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
                c.id = 1;
                c.nodeId = 10;
                c.memberId = 14;
                return c;
            };
        };
        // referencia: criar a ligacao do tipo B em um dialogo vazio
        auto fresh = openDialog({}, makeCreate(NodeConnection::kEndPlate));
        fresh->startNewConnection(NodeConnection::kEndPlate);
        QApplication::processEvents();
        QCOMPARE(fresh->connections().size(), 1);
        const NodeConnection expected = fresh->connections().first();

        // substituicao: ja existe uma chapa de cisalhamento no mesmo no/viga; o usuario escolhe a chapa de extremidade e confirma "Substituir?"
        NodeConnection old = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        old.id = 7;
        old.nodeId = 10;
        old.memberId = 14;
        auto replaced = openDialog({old}, makeCreate(NodeConnection::kEndPlate));
        QTimer answerYes;
        answerYes.setInterval(20);
        connect(&answerYes, &QTimer::timeout, &answerYes, []() {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                if (auto *yes = box->button(QMessageBox::Yes)) {
                    yes->click();
                }
            }
        });
        answerYes.start();
        replaced->startNewConnection(NodeConnection::kEndPlate);
        answerYes.stop();
        QApplication::processEvents();

        QCOMPARE(replaced->connections().size(), 1);
        const NodeConnection got = replaced->connections().first();
        QCOMPARE(got.type, NodeConnection::kEndPlate);
        QVERIFY(anyLabelContains(replaced.get(), ConnectionService::typeName(NodeConnection::kEndPlate)));
        QVERIFY(!anyLabelContains(replaced.get(), ConnectionService::typeName(NodeConnection::kShearTab)));
        // nenhum valor da tipologia anterior foi gravado na nova: mesmas chaves e mesmos valores da criacao do zero
        QCOMPARE(got.values.keys(), expected.values.keys());
        for (auto it = expected.values.constBegin(); it != expected.values.constEnd(); ++it) {
            QVERIFY2(qFuzzyCompare(1.0 + got.values.value(it.key()), 1.0 + it.value()), qPrintable(it.key()));
        }
    }

    // o mesmo vale quando a ligacao substituida nao e a unica: a nova ocupa a ultima linha
    void f2_replacingOneOfSeveralKeepsTheOthersUntouched()
    {
        auto create = [](int type) {
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 14;
            return c;
        };
        NodeConnection a = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        a.id = 1;
        a.nodeId = 10;
        a.memberId = 14;
        NodeConnection b = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        b.id = 2;
        b.nodeId = 11;
        b.memberId = 15;
        b.values["plateT"] = 12.5;   // valor reconhecivel
        auto dlg = openDialog({a, b}, create);
        QTimer answerYes;
        answerYes.setInterval(20);
        connect(&answerYes, &QTimer::timeout, &answerYes, []() {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                if (auto *yes = box->button(QMessageBox::Yes)) {
                    yes->click();
                }
            }
        });
        answerYes.start();
        dlg->startNewConnection(NodeConnection::kEndPlate);   // substitui a do no 10 / viga 14
        answerYes.stop();
        QApplication::processEvents();
        QCOMPARE(dlg->connections().size(), 2);
        bool foundB = false;
        for (const auto &c : dlg->connections()) {
            if (c.nodeId == 11) {
                foundB = true;
                QCOMPARE(c.type, NodeConnection::kShearTab);
                QCOMPARE(c.values.value("plateT"), 12.5);
            } else {
                QCOMPARE(c.type, NodeConnection::kEndPlate);
            }
        }
        QVERIFY(foundB);
    }

    // ------------------------------------------------------------------------------------------------------- F1
    // Os minimos dos campos (100/50/4/3 mm na chapa de extremidade) substituiam, sem aviso, as dimensoes reais da viga (60x30x3x3): o valor era
    // recortado pelo QDoubleSpinBox e o recortado era gravado e calculado. Agora o valor e preservado e o dominio violado BLOQUEIA o resultado (sem numero).
    void f1_valueOutsideTheFieldDomainBlocksWithoutNumbers()
    {
        const NodeConnection c = smallBeamEndPlate();
        const auto violations = ConnectionService::domainViolations(c);
        QStringList keys;
        for (const auto &v : violations) {
            keys << v.key;
        }
        QVERIFY2(keys.contains(QStringLiteral("beamD")) && keys.contains(QStringLiteral("bfl")) && keys.contains(QStringLiteral("tfl")), qPrintable(keys.join(',')));
        QVERIFY(!keys.contains(QStringLiteral("tw")));   // 3 mm == minimo do campo: dentro do dominio

        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        QVERIFY(e.incomplete());
        QVERIFY(!e.approved());
        QVERIFY(e.maxRatio >= Structura::Design::Connections::kUnverifiableRatio);
        QVERIFY(e.statusText().contains(QStringLiteral("NÃO VERIFICÁVEL")));
        QVERIFY(!e.checks.empty());
        for (const auto &check : e.checks) {
            QVERIFY(check.status == Structura::Design::Connections::CheckStatus::Unverifiable);   // nenhuma razao, resistencia ou aprovacao parcial
        }
        QVERIFY(e.problems().join(' ').contains(QStringLiteral("fora do domínio")));
        QCOMPARE(c.values.value("beamD"), 60.0);   // o dado nunca e substituido
    }

    void f1_valuesInsideTheDomainAreNotBlocked()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        QVERIFY(ConnectionService::domainViolations(c).isEmpty());
        c.values["beamD"] = 100.0;   // exatamente o minimo
        QVERIFY(ConnectionService::domainViolations(c).isEmpty());
    }

    void f1_dialogPreservesTheModelValuesWhenAnyFieldIsEdited()
    {
        auto dlg = openDialog({smallBeamEndPlate()});
        // 1) a tela mostra 60 / 30 (nao 100 / 50), destacados como fora do dominio
        QDoubleSpinBox *sixty = nullptr, *thirty = nullptr;
        for (auto *box : dlg->findChildren<QDoubleSpinBox *>()) {
            const bool flagged = box->styleSheet().contains(QStringLiteral("c0392b"));
            if (flagged && qFuzzyCompare(box->value(), 60.0)) {
                sixty = box;
            }
            if (flagged && qFuzzyCompare(box->value(), 30.0)) {
                thirty = box;
            }
        }
        QVERIFY2(sixty, "altura 60 mm deve aparecer (destacada como fora do dominio), nao o minimo 100");
        QVERIFY2(thirty, "largura da mesa 30 mm deve aparecer, nao o minimo 50");
        QVERIFY(sixty->toolTip().contains(QStringLiteral("fora do domínio")));
        // 2) editar outro campo faz readForm() gravar TODOS os campos: os da viga nao podem mudar
        QDoubleSpinBox *other = nullptr;
        for (auto *box : dlg->findChildren<QDoubleSpinBox *>()) {
            if (box->styleSheet().isEmpty() && box->isEnabled() && box->value() + 1.0 <= box->maximum()) {
                other = box;
                break;
            }
        }
        QVERIFY(other);
        other->setValue(other->value() + 1.0);
        QApplication::processEvents();
        const NodeConnection got = dlg->connections().first();
        QCOMPARE(got.values.value("beamD"), 60.0);
        QCOMPARE(got.values.value("bfl"), 30.0);
        QCOMPARE(got.values.value("tfl"), 3.0);
        QCOMPARE(got.values.value("tw"), 3.0);
    }

    void f1_fractionalStoredValueIsNotRoundedByTheField()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        c.values["beamD"] = 303.45;   // o campo tem 1 casa decimal: sem preservar, o valor mudaria para 303,5 ou 303,4
        auto dlg = openDialog({c});
        bool found = false;
        for (auto *box : dlg->findChildren<QDoubleSpinBox *>()) {
            found = found || qFuzzyCompare(box->value(), 303.45);
        }
        QVERIFY(found);
    }

    // ------------------------------------------------------------------------------------------------------- F3
    // Geometria invalida aparecia como reprovacao: resistencia NEGATIVA (-7,11 kN), razao "1000000000.000" e "NAO atende".
    void f3_negativeResistanceIsInvalidGeometryNotAFailure()
    {
        namespace D = Structura::Design::Connections;
        D::Check negative;
        negative.name = "T: alma tracionada";
        negative.demand = 25.0;
        negative.resistance = -7.11;
        negative.unit = "kN";
        D::Check zeroCapacity;   // resistencia nula COM demanda e uma reprovacao legitima (sem capacidade), nao geometria invalida
        zeroCapacity.name = "sem capacidade";
        zeroCapacity.demand = 10.0;
        zeroCapacity.resistance = 0.0;
        D::Check minimum;   // regra de minimo: a "resistencia" guarda o limite
        minimum.name = "minimo";
        minimum.minimumRule = true;
        minimum.demand = 5.0;
        minimum.resistance = 4.0;
        D::Check fine;
        fine.name = "ok";
        fine.demand = 1.0;
        fine.resistance = 10.0;
        std::vector<D::Check> checks {negative, zeroCapacity, minimum, fine};
        QCOMPARE(D::normalizeInvalidResistances(checks), 1);
        QVERIFY(checks[0].status == D::CheckStatus::Unverifiable);
        QVERIFY(checks[0].reason.find("Geometria inválida") != std::string::npos);
        QVERIFY(checks[1].status == D::CheckStatus::Evaluated);
        QVERIFY(checks[2].status == D::CheckStatus::Evaluated);
        QVERIFY(checks[3].status == D::CheckStatus::Evaluated);
        const auto summary = D::summarize(checks);
        QVERIFY(summary.status != D::Summary::Approved);
        QVERIFY(summary.unverifiable == 1);
    }

    void f3_tStubWithTooLargeBoltsIsNotVerifiableAndShowsNoNumber()
    {
        // perfis T (tipologia 143): parafusos de 40 mm em um T de 60 mm de largura => secao liquida (b - 2 df) t NEGATIVA na alma do T
        NodeConnection c = ConnectionService::makeDefault(143, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        c.values["stW"] = 60.0;
        c.values["db"] = 40.0;
        if (!ConnectionService::domainViolations(c).isEmpty()) {
            QSKIP("o caso de teste ficou fora do dominio dos campos (outro bloqueio)");
        }
        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        namespace D = Structura::Design::Connections;
        for (const auto &check : e.checks) {
            QVERIFY2(!(check.status == D::CheckStatus::Evaluated && (check.resistance < 0.0 || check.ratio() >= D::kUnverifiableEtaFloor && check.resistance < 0.0)), check.name.c_str());
        }
        QVERIFY(!e.approved());
        QVERIFY(e.summary().unverifiable >= 1);   // a alma do T: geometria invalida (reprovada por outras verificacoes ou nao, nunca aprovada)
        QVERIFY(e.problems().join(' ').contains(QStringLiteral("Geometria inválida")));
        // (o estado guardado deste caso, reprovada + nao verificavel, e coberto por a_failureTakesPrecedence...)
        NodeConnection stored = c;
        stored.eta = e.maxRatio;
        stored.verified = true;
        auto dlg = openDialog({stored});
        QTableWidget *list = nullptr;
        for (auto *t : dlg->findChildren<QTableWidget *>()) {
            if (t->columnCount() == 7 && t->horizontalHeaderItem(0) && t->horizontalHeaderItem(0)->text() != QStringLiteral("Verificação")) {
                list = t;
            }
        }
        QVERIFY(list && list->rowCount() == 1);
        QVERIFY(!anyLabelContains(dlg.get(), QStringLiteral("razão máxima 1000000000")));   // veredito sem o marcador interno
        QVERIFY(anyLabelContains(dlg.get(), QStringLiteral("NÃO VERIFICÁVEL")));
        QVERIFY(!list->item(0, 3)->text().contains(QStringLiteral("1000000000")));
    }

    // ------------------------------------------------------------------------------------------------------- A (regressao do F3)
    // summarize() grava o sentinela 1e9 em worstRatio sempre que ha verificacao nao verificavel, mesmo com reprovacao. O estado guardado (so eta) lia
    // isso como "NAO VERIFICAVEL": veredito "NÃO atende", lista "NÃO VERIFICÁVEL", glifo sem vermelho, copia sem contar a falha. Reprovacao tem precedencia.
    static NodeConnection failedAndUnverifiableConnection()
    {
        NodeConnection c = ConnectionService::makeDefault(143, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        c.values["stW"] = 60.0;   // alma do T com secao liquida negativa (nao verificavel) e outras verificacoes reprovadas
        c.values["db"] = 40.0;
        return c;
    }

    void a_failureTakesPrecedenceOverUnverifiableInTheStoredState()
    {
        NodeConnection c = failedAndUnverifiableConnection();
        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        const auto summary = e.summary();
        QVERIFY(summary.status == Structura::Design::Connections::Summary::Failed);
        QVERIFY(summary.unverifiable >= 1);
        QVERIFY2(e.maxRatio < Structura::Design::Connections::kUnverifiableEtaFloor, "reprovacao: o aproveitamento guardado nao pode ser o sentinela de nao verificavel");
        QVERIFY(e.maxRatio > 1.0);
        c.eta = e.maxRatio;
        c.verified = true;
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Fails);   // lista, glifo 3D e copia usam este estado
        // lista do dialogo
        auto dlg = openDialog({c});
        QTableWidget *list = nullptr;
        for (auto *t : dlg->findChildren<QTableWidget *>()) {
            if (t->columnCount() == 7 && t->horizontalHeaderItem(0) && t->horizontalHeaderItem(0)->text() != QStringLiteral("Verificação")) {
                list = t;
            }
        }
        QVERIFY(list && list->rowCount() == 1);
        QVERIFY2(list->item(0, 4)->text().contains(QStringLiteral("reprova")), qPrintable(list->item(0, 4)->text()));
        QVERIFY(!list->item(0, 4)->text().contains(QStringLiteral("VERIFICÁVEL")));
        // o veredito do configurador diz a mesma coisa e informa as verificacoes nao verificaveis
        QVERIFY(anyLabelContains(dlg.get(), QStringLiteral("NÃO atende")));
        QVERIFY(anyLabelContains(dlg.get(), QStringLiteral("NÃO VERIFICÁVE")));
    }

    // ------------------------------------------------------------------------------------------------------- C (IntegrityService)
    // evaluateExact contornava F1 e F3: geometria fora do dominio podia sair "Atende" e verificacao nao verificavel virava "Não atende". Terceiro estado,
    // SEM trocar por evaluate() (que aplicaria o minimo de 45 kN e mudaria os esforcos desta verificacao).
    void c_integrityRowsBlockOutOfDomainAndKeepThreeStates()
    {
        using Structura::App::Services::IntegrityService;
        IntegrityService::Input in;
        in.memberLookup = ConnectionService::withoutModel();   // sem modelo declarado
        in.nodes = {{1, 0, 0, 0, true}, {2, 6, 0, 0, true}, {3, 6, 6, 0, true}, {4, 0, 6, 0, true}, {11, 0, 0, 4, false}, {12, 6, 0, 4, false}, {13, 6, 6, 4, false}, {14, 0, 6, 4, false}};
        for (int i = 0; i < 4; ++i) {
            in.bars.append({100 + i, i + 1, i + 11, "pilar", 5000.0, 3000.0});
            in.columnLoads.append({100 + i, 8.0e6});
        }
        in.bars.append({201, 11, 12, "viga", 600.0, 300.0});
        in.bars.append({202, 12, 13, "viga", 600.0, 300.0});
        in.bars.append({203, 13, 14, "viga", 600.0, 300.0});
        NodeConnection blocked = smallBeamEndPlate();   // dimensoes fora do dominio do formulario
        blocked.memberId = 201;
        blocked.nodeId = 11;
        NodeConnection failed = failedAndUnverifiableConnection();   // reprovada + nao verificavel
        failed.memberId = 202;
        failed.nodeId = 12;
        in.connections = {blocked, failed};
        const auto rows = IntegrityService::run(in);
        const IntegrityService::Row *rowBlocked = nullptr, *rowFailed = nullptr;
        for (const auto &row : rows) {
            if ((row.description.startsWith(QStringLiteral("Ligação da contenção 201")) && row.description.contains(QStringLiteral("força de tração exigida")))) {
                rowBlocked = &row;
            }
            if ((row.description.startsWith(QStringLiteral("Ligação da contenção 202")) && row.description.contains(QStringLiteral("força de tração exigida")))) {
                rowFailed = &row;
            }
        }
        QVERIFY2(rowBlocked && rowFailed, "linhas de ligacao da contencao (4.13.7) nao encontradas");
        // fora do dominio: NAO VERIFICAVEL, nunca "Atende", sem eta nem resistencia
        QVERIFY2(!rowBlocked->verifiable, qPrintable(QStringLiteral("ok=%1 eta=%2 note=%3").arg(rowBlocked->ok).arg(rowBlocked->eta).arg(rowBlocked->note)));
        QVERIFY(!rowBlocked->ok);
        QVERIFY(rowBlocked->eta < 0.0);
        QVERIFY(rowBlocked->resistanceKn < 0.0);
        QVERIFY2(rowBlocked->note.contains(QStringLiteral("domínio")), qPrintable(rowBlocked->note));
        // reprovada (com verificacoes nao verificaveis junto): continua REPROVADA, com razao
        QVERIFY(rowFailed->verifiable);
        QVERIFY(!rowFailed->ok);
        QVERIFY(rowFailed->eta > 1.0 && rowFailed->eta < Structura::Design::Connections::kUnverifiableEtaFloor);
        // os esforcos exatos NAO foram elevados a 45 kN: a demanda da linha e a forca exigida da contencao (75 kN no minimo), nao 45 kN reaplicados
        QVERIFY(std::abs(rowFailed->demandKn - 80.0) < 1e-9);
    }

    // ------------------------------------------------------------------------------------------------------- B (copia de ligacoes)
    // O alerta so abria com reprovadas ou sem analise: copias NAO VERIFICAVEIS (inclusive bloqueadas pelo dominio, F1) passavam sem aviso. Quatro grupos separados.
    void b_copyReportSeparatesFailedNotVerifiableAndNoForces()
    {
        using Report = Structura::App::Services::ConnectionCopyReport;
        Report report;
        // 1) bloqueada pelo dominio (F1): NAO VERIFICAVEL com a causa
        NodeConnection blocked = smallBeamEndPlate();
        blocked.nodeId = 21;
        report.add(blocked, true, ConnectionService::evaluate(blocked, someForces(), ConnectionService::withoutModel()));
        // 2) reprovada + nao verificavel: REPROVADA (precedencia)
        NodeConnection failed = failedAndUnverifiableConnection();
        failed.nodeId = 22;
        report.add(failed, true, ConnectionService::evaluate(failed, someForces(), ConnectionService::withoutModel()));
        // 3) sem esforcos (barra sem resultado)
        NodeConnection noForces = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        noForces.nodeId = 23;
        report.add(noForces, false, ConnectionService::evaluate(noForces, {}, ConnectionService::withoutModel()));
        // 4) bloqueada E sem esforcos: o bloqueio vale independente dos esforcos
        NodeConnection blockedNoForces = smallBeamEndPlate();
        blockedNoForces.nodeId = 24;
        report.add(blockedNoForces, false, ConnectionService::evaluate(blockedNoForces, {}, ConnectionService::withoutModel()));

        QCOMPARE(report.count(Report::Kind::NotVerifiable), 2);
        QCOMPARE(report.count(Report::Kind::Fails), 1);
        QCOMPARE(report.count(Report::Kind::NoForces), 1);
        QCOMPARE(report.count(Report::Kind::Passes), 0);
        QVERIFY(report.entries().at(0).cause.contains(QStringLiteral("fora do domínio")));
        // o alerta abre para QUALQUER grupo, inclusive so nao verificaveis, com a analise rodada
        Report onlyBlocked;
        onlyBlocked.add(blocked, true, ConnectionService::evaluate(blocked, someForces(), ConnectionService::withoutModel()));
        QVERIFY(onlyBlocked.needsAttention(true));
        // texto: grupos separados, cada ligacao listada, a causa presente
        const QString text = report.details(true);
        QVERIFY2(text.contains(QStringLiteral("NÃO VERIFICÁVEL")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("nó 21")) && text.contains(QStringLiteral("nó 24")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("fora do domínio")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("não atende")) && text.contains(QStringLiteral("nó 22")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("sem esforços")) && text.contains(QStringLiteral("nó 23")), qPrintable(text));
        // a reprovada nao aparece no grupo de nao verificaveis, nem a nao verificavel no de reprovadas
        const int notVerifiableAt = text.indexOf(QStringLiteral("NÃO VERIFICÁVEL"));
        const int failedAt = text.indexOf(QStringLiteral("não atende"));
        QVERIFY(notVerifiableAt >= 0 && failedAt >= 0 && notVerifiableAt != failedAt);
        // tudo aprovado e com analise: nenhum alerta
        Report clean;
        QVERIFY(!clean.needsAttention(true));
        QVERIFY(clean.needsAttention(false));   // sem analise: sempre avisa
    }

    void a_reportedRatioKeepsFailureAndCapsZeroResistance()
    {
        namespace D = Structura::Design::Connections;
        auto check = [](double demand, double resistance) {
            D::Check c;
            c.name = "v";
            c.demand = demand;
            c.resistance = resistance;
            c.unit = "kN";
            return c;
        };
        const D::Check unverifiable = D::unverifiableCheck("x", "y", "falta dado");
        // reprovada + nao verificavel: a razao calculada (2,0) prevalece sobre o sentinela
        QCOMPARE(D::reportedRatio({check(20.0, 10.0), unverifiable}), 2.0);
        // resistencia nula com demanda: reprovada, SEM numero enorme (teto), sempre abaixo do piso de "nao verificavel"
        const double zero = D::reportedRatio({check(10.0, 0.0)});
        QCOMPARE(zero, D::kFailedRatioCap);
        QVERIFY(zero < D::kUnverifiableEtaFloor);
        NodeConnection c;
        c.verified = true;
        c.eta = zero;
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Fails);
        QCOMPARE(D::reportedRatio({check(10.0, 0.0), unverifiable}), D::kFailedRatioCap);
        // so nao verificavel: sentinela; aprovada: a propria razao
        c.eta = D::reportedRatio({check(5.0, 10.0), unverifiable});
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Unverifiable);
        QCOMPARE(D::reportedRatio({check(5.0, 10.0)}), 0.5);
    }

    void a_stateSurvivesSaveAndReopen()
    {
        const QString path = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/inc6_t147_projeto.dat");
        if (!QFileInfo::exists(path)) {
            QSKIP("projeto de evidencia ausente");
        }
        NodeConnection c = failedAndUnverifiableConnection();
        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        c.eta = e.maxRatio;
        c.governing = e.governing;
        c.verified = true;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString saved = dir.filePath(QStringLiteral("a.dat"));
        Structura::App::Services::DatModelIoService service(true);
        {
            MemoryGateway gateway;
            QVector<Structura::App::ProjectData::MaterialInfo> materials;
            QVector<Structura::App::ProjectData::SectionInfo> sections;
            QVector<Structura::App::ProjectData::NodeSupport> supports;
            QVector<Structura::App::ProjectData::NodalLoad> nodal;
            QVector<Structura::App::ProjectData::MemberLoad> member;
            Structura::App::ProjectData::ProjectExtras extras;
            QUuid lastMaterial, lastSection;
            QString error;
            QStringList warnings;
            QVERIFY2(service.load(path, &gateway, materials, sections, supports, nodal, member, extras, lastMaterial, lastSection, &error, &warnings), qPrintable(error));
            extras.connections = {c};
            QVERIFY2(service.save(saved, &gateway, materials, sections, supports, nodal, member, extras, &error), qPrintable(error));
        }
        MemoryGateway gateway2;
        QVector<Structura::App::ProjectData::MaterialInfo> materials2;
        QVector<Structura::App::ProjectData::SectionInfo> sections2;
        QVector<Structura::App::ProjectData::NodeSupport> supports2;
        QVector<Structura::App::ProjectData::NodalLoad> nodal2;
        QVector<Structura::App::ProjectData::MemberLoad> member2;
        Structura::App::ProjectData::ProjectExtras extras2;
        QUuid lastMaterial2, lastSection2;
        QString error2;
        QStringList warnings2;
        QVERIFY2(service.load(saved, &gateway2, materials2, sections2, supports2, nodal2, member2, extras2, lastMaterial2, lastSection2, &error2, &warnings2), qPrintable(error2));
        QCOMPARE(extras2.connections.size(), 1);
        QVERIFY(ConnectionService::resistanceState(extras2.connections.first()) == ConnectionService::ResistanceState::Fails);
    }

    void f3_storedEtaAtOrAboveTheFloorIsNeverShownAsANumber()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        c.verified = true;
        c.eta = 1.0e9;   // exatamente o que o .dat do Incremento 6 grava (eta=1e+09 verificada=1)
        auto dlg = openDialog({c});
        for (auto *t : dlg->findChildren<QTableWidget *>()) {
            for (int r = 0; r < t->rowCount(); ++r) {
                for (int col = 0; col < t->columnCount(); ++col) {
                    if (const auto *item = t->item(r, col)) {
                        QVERIFY2(!item->text().contains(QStringLiteral("1000000000")), qPrintable(item->text()));
                    }
                }
            }
        }
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Unverifiable);
    }

    // ------------------------------------------------------------------------------------------------------- D5: divergencia com o modelo = NAO VERIFICAVEL
    // Politica 2: dimensao gravada (dentro do dominio) que difere da secao do modelo e NAO VERIFICAVEL, com a causa, ate "Usar as dimensoes do modelo". Sem formato novo.
    static ConnectionService::MemberLookup modelWithDepth(double depth)
    {
        return [depth](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            ConnectionService::BeamInfo b = ipe300();
            b.geometry["d"] = depth;
            return b;
        };
    }

    static NodeConnection endPlateOnMember14()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        return c;   // grava d = 300 (dentro do dominio [100; 2000])
    }

    static QTableWidget *connectionList(NodeConnectionsDialog *dlg)
    {
        for (auto *t : dlg->findChildren<QTableWidget *>()) {
            if (t->columnCount() == 7 && t->horizontalHeaderItem(0) && t->horizontalHeaderItem(0)->text() == QStringLiteral("Nó")) {
                return t;
            }
        }
        return nullptr;
    }

    static NodeConnectionsDialog::Callbacks stateCallbacks()
    {
        NodeConnectionsDialog::Callbacks cb;
        cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
        cb.modelMember = ConnectionService::withoutModel();
        return cb;
    }

    void c2_listShowsEveryConnectionStateOnOpenWithoutSelectingIt()
    {
        NodeConnection a = endPlateOnMember14();
        a.values["tRows"] = 1.0;
        NodeConnection b = a;
        b.id = 2;
        b.nodeId = 11;
        b.values["beamD"] = 60.0;   // geometria impossivel: NAO VERIFICAVEL
        b.values["bfl"] = 30.0;
        auto cb = stateCallbacks();
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a, b}, cb);
        dlg.show();
        QApplication::processEvents();
        auto *list = connectionList(&dlg);
        QVERIFY(list);
        QCOMPARE(list->currentRow(), 0);   // so a primeira esta selecionada
        for (int row = 0; row < 2; ++row) {
            const QString text = list->item(row, 4)->text();
            QVERIFY2(!text.contains(QStringLiteral("não calculada")) && !text.contains(QStringLiteral("não verificada")), qPrintable(text));
            QVERIFY2(text.contains(QStringLiteral("atende")) || text.contains(QStringLiteral("reprova")) || text.contains(QStringLiteral("não verificável")), qPrintable(text));
        }
        QVERIFY2(list->item(1, 4)->text().contains(QStringLiteral("não verificável")) || list->item(1, 4)->text().contains(QStringLiteral("reprova")), qPrintable(list->item(1, 4)->text()));
        QVERIFY(dlg.stateOf(2).has_value());
    }

    void c2_resistanceAndRequirementAreSeparateColumnsAndNeverMerged()
    {
        NodeConnection a = endPlateOnMember14();
        a.values["tRows"] = 1.0;
        for (const auto &kv : std::vector<std::pair<QString, double>> {{"supMember", 9.0}, {"supType", 1.0}, {"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}}) {
            a.values[kv.first] = kv.second;
        }
        auto cb = stateCallbacks();
        cb.modelMember = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId == 14) {
                return ipe300();
            }
            if (memberId != 9) {
                return std::nullopt;
            }
            auto b = ipe300();
            b.name = "HE260";
            b.geometry = {{"d", 260.0}, {"bf", 146.0}, {"tw", 7.6}, {"tf", 12.7}, {"r", 10.0}};
            b.depth = 260.0;
            b.bf = 146.0;
            b.tw = 7.6;
            b.tf = 12.7;
            return b;
        };
        cb.stateInputs = [](const NodeConnection &, const QVector<NodeConnection> &) {
            StateInputs in;
            in.youngMPa = 200000.0;
            in.requirement = [](const ConnectionMechanicalBoth &) {
                Structura::Design::JointEngine::DirectionalComparison d;
                d.overall = Structura::Design::JointEngine::ComparisonOutcome::DoesNotMeet;
                d.summary = "rigidez insuficiente";
                return std::optional<Structura::Design::JointEngine::DirectionalComparison>(d);
            };
            return in;
        };
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, cb);
        dlg.show();
        QApplication::processEvents();
        auto *list = connectionList(&dlg);
        QVERIFY(list);
        QCOMPARE(list->horizontalHeaderItem(4)->text(), QStringLiteral("Resistência"));
        QCOMPARE(list->horizontalHeaderItem(5)->text(), QStringLiteral("Requerido"));
        QVERIFY2(list->item(0, 4)->text().contains(QStringLiteral("✔ atende")) && !list->item(0, 4)->text().contains(QStringLiteral("requerido")), qPrintable(list->item(0, 4)->text() + " | " + dlg.stateOf(1)->cause));
        QVERIFY2(list->item(0, 5)->text().contains(QStringLiteral("✖ não atende ao requerido")), qPrintable(list->item(0, 5)->text()));
        const auto state = dlg.stateOf(1);
        QVERIFY(state && !state->fullyApproved());
        QVERIFY(!ConnectionStateService::overallText(*state).startsWith(QStringLiteral("✔")));
    }

    void c2_causeIsVisibleWithoutATooltip()
    {
        NodeConnection a = endPlateOnMember14();
        auto cb = stateCallbacks();
        cb.modelMember = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            auto b = ipe300();
            b.family = "U";
            return b;
        };
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, cb);
        dlg.resize(1366, 768);
        dlg.show();
        QApplication::processEvents();
        QLabel *cause = nullptr;
        for (auto *l : dlg.findChildren<QLabel *>()) {
            if (l->isVisible() && l->text().contains(QStringLiteral("Perfil incompatível com a tipologia")) && l->text().contains(QStringLiteral("⊘"))) {
                cause = l;
            }
        }
        QVERIFY2(cause, "a causa (verificacao + razao) deve estar escrita em um rotulo visivel");
        QVERIFY(cause->text().length() > 60);
        auto *list = connectionList(&dlg);
        QVERIFY2(list->item(0, 6)->text().contains(QStringLiteral("PERFIL INCOMPATÍVEL")), qPrintable(list->item(0, 6)->text()));
        QVERIFY2(list->item(0, 4)->text().contains(QStringLiteral("não verificável")), qPrintable(list->item(0, 4)->text()));
    }

    void c2_upperLimitChecksShowTheValueThenTheLimit()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        NodeConnectionsDialog dlg(QVector<NodeConnection> {c}, stateCallbacks());
        dlg.resize(1600, 900);
        dlg.show();
        QApplication::processEvents();
        bool seen = false;
        for (auto *t : dlg.findChildren<QTableWidget *>()) {
            if (t->columnCount() != 5 || !t->horizontalHeaderItem(0) || t->horizontalHeaderItem(0)->text() != QStringLiteral("Verificação")) {
                continue;
            }
            for (int r = 0; r < t->rowCount(); ++r) {
                const QString name = t->item(r, 0)->text();
                if (!name.contains(QStringLiteral("Espacamento maximo entre parafusos")) && !name.contains(QStringLiteral("Distancia maxima furo-borda"))) {
                    continue;
                }
                const double value = t->item(r, 2)->text().split(QLatin1Char(' ')).first().toDouble();
                const double limit = t->item(r, 3)->text().split(QLatin1Char(' ')).first().toDouble();
                QVERIFY2(value <= limit + 1e-9, qPrintable(QStringLiteral("%1: valor %2 > limite %3 (colunas invertidas)").arg(name).arg(value).arg(limit)));
                seen = true;
            }
        }
        QVERIFY2(seen, "a ligacao parafusada deve ter ao menos uma verificacao de limite maximo");
    }

    void c2_forcesHeaderShowsVNAndMEvenForARigidConnection()
    {
        NodeConnection a = endPlateOnMember14();
        a.values["tRows"] = 1.0;
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, stateCallbacks());
        dlg.show();
        QApplication::processEvents();
        QLabel *forces = nullptr;
        for (auto *l : dlg.findChildren<QLabel *>()) {
            if (l->text().startsWith(QStringLiteral("Esforços de cálculo"))) {
                forces = l;
            }
        }
        QVERIFY(forces);
        QVERIFY2(forces->text().contains(QStringLiteral("V = ")) && forces->text().contains(QStringLiteral("N = ")) && forces->text().contains(QStringLiteral("M = ")), qPrintable(forces->text()));
    }

    void c2_formIsReadableAtCommonResolutions()
    {
        for (const QSize size : {QSize(1600, 900), QSize(1366, 768)}) {
            NodeConnection a = endPlateOnMember14();
            a.values["tRows"] = 1.0;
            a.values["plateT"] = 5000.0;   // fora do dominio
            NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, stateCallbacks());
            dlg.resize(size);
            dlg.show();
            QApplication::processEvents();
            QScrollArea *scroll = nullptr;
            for (auto *s : dlg.findChildren<QScrollArea *>()) {
                if (s->widget() && s->widget()->findChildren<QDoubleSpinBox *>().size() > 3) {
                    scroll = s;
                }
            }
            QVERIFY2(dlg.minimumSizeHint().width() <= size.width() && dlg.minimumSizeHint().height() <= size.height(), "a largura/altura minima do dialogo deve caber na tela");
            QVERIFY2(!scroll->horizontalScrollBar()->isVisible(), qPrintable(QStringLiteral("rolagem horizontal no formulario em %1x%2").arg(size.width()).arg(size.height())));
            const int viewportWidth = scroll->viewport()->width();
            for (auto *box : scroll->widget()->findChildren<QDoubleSpinBox *>()) {
                const QPoint right = box->mapTo(scroll->widget(), QPoint(box->width(), 0));
                QVERIFY2(right.x() <= viewportWidth + 1, qPrintable(QStringLiteral("campo cortado em %1x%2: borda %3 > viewport %4 (conteudo %5, dialogo %6)").arg(size.width()).arg(size.height()).arg(right.x()).arg(viewportWidth).arg(scroll->widget()->width()).arg(dlg.width())));
                QVERIFY2(box->width() >= 80, "campo estreito demais para mostrar o valor");
            }
            bool flagged = false;
            for (auto *l : scroll->widget()->findChildren<QLabel *>()) {
                flagged = flagged || (l->text().contains(QStringLiteral("fora do domínio")) && l->text().startsWith(QStringLiteral("⚠")));
            }
            QVERIFY2(flagged, "campo fora do dominio deve ser sinalizado no rotulo, com a causa");
            QVERIFY2(dlg.height() <= size.height(), "o dialogo deve caber na tela");
        }
    }

    // P1 (conferencia das telas): os NOMES dos campos sumiam (so os valores apareciam) porque os rotulos eram encolhidos a largura zero. Escalas do Windows 150 % e 200 %
    // sao emuladas pelo tamanho da fonte e pela tela logica (fisica / escala).
    void p1_formFieldNamesAreVisibleAtCommonResolutionsAndScales()
    {
        const QFont base = QApplication::font();
        for (const double scale : {1.0, 1.5, 2.0}) {
            for (const QSize physical : {QSize(1600, 900), QSize(1366, 768)}) {
                QFont scaled = base;
                scaled.setPointSizeF(base.pointSizeF() * scale);
                QApplication::setFont(scaled);
                NodeConnection a = endPlateOnMember14();
                a.values["tRows"] = 1.0;
                NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, stateCallbacks());
                dlg.resize(1280, 860);   // tamanho de trabalho do usuario; o formulario e que precisa ser legivel
                dlg.show();
                QApplication::processEvents();
                QScrollArea *scroll = nullptr;
                for (auto *s : dlg.findChildren<QScrollArea *>()) {
                    if (s->widget() && s->widget()->findChildren<QDoubleSpinBox *>().size() > 3) {
                        scroll = s;
                    }
                }
                QVERIFY(scroll);
                auto *form = qobject_cast<QFormLayout *>(scroll->widget()->layout());
                QVERIFY(form);
                int checked = 0;
                for (auto *box : scroll->widget()->findChildren<QDoubleSpinBox *>()) {
                    QWidget *label = form->labelForField(box);
                    QVERIFY2(label, "todo campo numerico tem rotulo");
                    auto *text = qobject_cast<QLabel *>(label);
                    QVERIFY(text && !text->text().trimmed().isEmpty());
                    QVERIFY2(label->isVisible() && label->width() >= 60 && label->height() > 0,
                             qPrintable(QStringLiteral("rotulo \"%1\" invisivel/estreito (%2 px) com escala %3 em %4x%5").arg(text->text()).arg(label->width()).arg(scale).arg(physical.width()).arg(physical.height())));
                    ++checked;
                }
                QVERIFY(checked > 3);
                QVERIFY2(!scroll->horizontalScrollBar()->isVisible(), "sem rolagem horizontal no formulario");
                QApplication::setFont(base);
            }
        }
    }

    // P2: a roda do mouse alterava campos numericos e listas enquanto se rolava a pagina. So o campo COM FOCO responde; sem foco a roda rola o formulario.
    void p2_wheelChangesOnlyTheFocusedField()
    {
        NodeConnection a = endPlateOnMember14();
        a.values["tRows"] = 1.0;
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, stateCallbacks());
        dlg.show();
        QApplication::processEvents();
        QDoubleSpinBox *box = nullptr;
        QComboBox *combo = nullptr;
        QScrollArea *scroll = nullptr;
        for (auto *s : dlg.findChildren<QScrollArea *>()) {
            if (s->widget() && s->widget()->findChildren<QDoubleSpinBox *>().size() > 3) {
                scroll = s;
            }
        }
        QVERIFY(scroll);
        for (auto *b : scroll->widget()->findChildren<QDoubleSpinBox *>()) {
            if (b->isEnabled() && b->minimum() < b->maximum() && b->value() > b->minimum() && b->value() < b->maximum()) {
                box = b;
                break;
            }
        }
        for (auto *c : scroll->widget()->findChildren<QComboBox *>()) {
            if (c->count() > 1 && c->isEnabled()) {
                combo = c;
                break;
            }
        }
        QVERIFY(box && combo);
        auto wheel = [](QWidget *w) {
            QWheelEvent ev(QPointF(5, 5), w->mapToGlobal(QPointF(5, 5)), QPoint(0, 0), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            ev.setAccepted(true);
            QApplication::sendEvent(w, &ev);
            return ev.isAccepted();
        };
        box->clearFocus();
        combo->clearFocus();
        dlg.setFocus();
        const double before = box->value();
        const int beforeIndex = combo->currentIndex();
        QVERIFY2(!wheel(box), "sem foco: a roda nao e consumida pelo campo (vai rolar o formulario)");
        QCOMPARE(box->value(), before);
        QVERIFY2(!wheel(combo), "sem foco: a roda nao e consumida pela lista");
        QCOMPARE(combo->currentIndex(), beforeIndex);
        box->setFocus();
        QApplication::processEvents();
        if (box->hasFocus()) {   // com foco o campo responde normalmente
            wheel(box);
            QVERIFY(box->value() != before);
        }
    }

    static NodeConnection endPlateWithLinkedSupport()
    {
        NodeConnection a = endPlateOnMember14();
        a.values["tRows"] = 1.0;
        for (const auto &kv : std::vector<std::pair<QString, double>> {{"supMember", 9.0}, {"supType", 1.0}, {"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}}) {
            a.values[kv.first] = kv.second;
        }
        return a;
    }

    static ConnectionService::MemberLookup lookupWithColumn9()
    {
        return [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId == 14) {
                return ipe300();
            }
            if (memberId != 9) {
                return std::nullopt;
            }
            auto b = ipe300();
            b.name = "HE260";
            b.geometry = {{"d", 260.0}, {"bf", 146.0}, {"tw", 7.6}, {"tf", 12.7}, {"r", 10.0}};
            b.depth = 260.0;
            b.bf = 146.0;
            b.tw = 7.6;
            b.tf = 12.7;
            return b;
        };
    }

    static QLabel *verdictLabel(NodeConnectionsDialog *dlg)
    {
        for (auto *l : dlg->findChildren<QLabel *>()) {
            if (l->text().contains(QStringLiteral("razão máxima"))) {
                return l;
            }
        }
        return nullptr;
    }

    // P3 (CO1): a linha final dizia "Atende (razao maxima ...)" em verde mesmo com o requerido nao atendido ou nao calculado.
    void p3_verdictLineNeverLooksLikeApprovalWithoutTheRequirement()
    {
        auto cb = stateCallbacks();
        cb.modelMember = lookupWithColumn9();
        {   // requerido NAO atendido
            cb.stateInputs = [](const NodeConnection &, const QVector<NodeConnection> &) {
                StateInputs in;
                in.youngMPa = 200000.0;
                in.requirement = [](const ConnectionMechanicalBoth &) {
                    Structura::Design::JointEngine::DirectionalComparison d;
                    d.overall = Structura::Design::JointEngine::ComparisonOutcome::DoesNotMeet;
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(d);
                };
                return in;
            };
            NodeConnectionsDialog dlg(QVector<NodeConnection> {endPlateWithLinkedSupport()}, cb);
            dlg.show();
            QApplication::processEvents();
            auto *label = verdictLabel(&dlg);
            QVERIFY(label);
            QVERIFY2(label->text().contains(QStringLiteral("Resistência")) && label->text().contains(QStringLiteral("não atende ao comportamento requerido")), qPrintable(label->text()));
            QVERIFY2(!label->styleSheet().contains(QStringLiteral("#1e8449")), "nunca verde sem o requerido");
            QVERIFY2(!label->text().startsWith(QStringLiteral("Atende")), qPrintable(label->text()));
        }
        {   // requerido NAO calculado
            cb.stateInputs = nullptr;
            NodeConnectionsDialog dlg(QVector<NodeConnection> {endPlateWithLinkedSupport()}, cb);
            dlg.show();
            QApplication::processEvents();
            auto *label = verdictLabel(&dlg);
            QVERIFY(label);
            QVERIFY2(label->text().contains(QStringLiteral("requerido não calculado")) && label->text().contains(QStringLiteral("Resistência")), qPrintable(label->text()));
            QVERIFY2(!label->styleSheet().contains(QStringLiteral("#1e8449")), "nunca verde sem o requerido");
        }
        {   // requerido atendido: aqui sim verde
            cb.stateInputs = [](const NodeConnection &, const QVector<NodeConnection> &) {
                StateInputs in;
                in.youngMPa = 200000.0;
                in.requirement = [](const ConnectionMechanicalBoth &) {
                    Structura::Design::JointEngine::DirectionalComparison d;
                    d.overall = Structura::Design::JointEngine::ComparisonOutcome::Meets;
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(d);
                };
                return in;
            };
            NodeConnectionsDialog dlg(QVector<NodeConnection> {endPlateWithLinkedSupport()}, cb);
            dlg.show();
            QApplication::processEvents();
            auto *label = verdictLabel(&dlg);
            QVERIFY(label);
            QVERIFY2(label->styleSheet().contains(QStringLiteral("#1e8449")) && label->text().contains(QStringLiteral("requerido: atende")), qPrintable(label->text()));
        }
    }

    /// P4: nenhum texto cortado: cada cabecalho cabe na coluna e cada celula cabe (quebrando linha) na largura da coluna e na altura da linha.
    static QString unreadableCell(QTableWidget *t)
    {
        const QFontMetrics fm(t->font());
        for (int col = 0; col < t->columnCount(); ++col) {
            const QString header = t->horizontalHeaderItem(col) ? t->horizontalHeaderItem(col)->text() : QString();
            if (t->horizontalHeader()->sectionSizeHint(col) > t->columnWidth(col) + 1) {
                return QStringLiteral("cabecalho \"%1\" cortado (coluna %2 px, texto %3 px)").arg(header).arg(t->columnWidth(col)).arg(fm.horizontalAdvance(header));
            }
        }
        for (int row = 0; row < t->rowCount(); ++row) {
            for (int col = 0; col < t->columnCount(); ++col) {
                const auto *item = t->item(row, col);
                if (!item || item->text().isEmpty()) {
                    continue;
                }
                const int usable = std::max(10, t->columnWidth(col) - 8);
                const QRect needed = fm.boundingRect(QRect(0, 0, usable, 100000), Qt::TextWordWrap, item->text());
                int longestWord = 0;
                for (const QString &word : item->text().simplified().split(QLatin1Char(' '))) {
                    longestWord = std::max(longestWord, fm.horizontalAdvance(word));
                }
                if (longestWord > usable + 2) {
                    return QStringLiteral("linha %1, coluna %2: palavra \"%3\" nao cabe (%4 > %5 px)").arg(row).arg(col).arg(item->text().left(40)).arg(longestWord).arg(usable);
                }
                if (needed.height() > t->rowHeight(row) + 2) {
                    return QStringLiteral("linha %1, coluna %2: texto \"%3\" cortado na altura (%4 > %5 px)").arg(row).arg(col).arg(item->text().left(40)).arg(needed.height()).arg(t->rowHeight(row));
                }
            }
        }
        return {};
    }

    void p4_dialogTablesNeverCutText()
    {
        NodeConnection a = endPlateWithLinkedSupport();
        NodeConnection b = a;
        b.id = 2;
        b.nodeId = 11;
        b.values["tRows"] = 2.0;   // nao verificavel: causa longa
        auto cb = stateCallbacks();
        cb.modelMember = lookupWithColumn9();
        cb.stateInputs = [](const NodeConnection &, const QVector<NodeConnection> &) {
            StateInputs in;
            in.youngMPa = 200000.0;
            in.requirement = [](const ConnectionMechanicalBoth &) {
                Structura::Design::JointEngine::DirectionalComparison d;
                d.overall = Structura::Design::JointEngine::ComparisonOutcome::DoesNotMeet;
                return std::optional<Structura::Design::JointEngine::DirectionalComparison>(d);
            };
            return in;
        };
        for (const QSize size : {QSize(1366, 768), QSize(1600, 900)}) {
            NodeConnectionsDialog dlg(QVector<NodeConnection> {a, b}, cb);
            dlg.resize(size);
            dlg.show();
            QTest::qWait(80);   // o layout final das colunas e o reajuste das linhas rodam em eventos adiados
            int tables = 0;
            for (auto *table : dlg.findChildren<QTableWidget *>()) {
                if (table->rowCount() == 0) {
                    continue;
                }
                ++tables;
                const QString problem = unreadableCell(table);
                QVERIFY2(problem.isEmpty(), qPrintable(QStringLiteral("%1x%2: %3").arg(size.width()).arg(size.height()).arg(problem)));
            }
            QVERIFY(tables >= 2);   // lista e tabela de verificacoes
        }
    }

    void c2_editingOneConnectionMarksTheOtherOfTheSameNodeOutdated()
    {
        NodeConnection a = endPlateOnMember14();
        a.values["tRows"] = 1.0;
        NodeConnection b = a;
        b.id = 2;
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a, b}, stateCallbacks());
        dlg.show();
        QApplication::processEvents();
        auto *list = connectionList(&dlg);
        QVERIFY(!list->item(1, 4)->text().contains(QStringLiteral("desatualizada")));
        QDoubleSpinBox *edit = nullptr;
        for (auto *box : dlg.findChildren<QDoubleSpinBox *>()) {
            if (box->isEnabled() && box->isVisible() && box->minimum() < box->maximum() && box->value() + 1.0 <= box->maximum()) {
                edit = box;
                break;
            }
        }
        QVERIFY(edit);
        edit->setValue(edit->value() + 1.0);
        QApplication::processEvents();
        QVERIFY2(list->item(1, 4)->text().contains(QStringLiteral("desatualizada")), qPrintable(list->item(1, 4)->text()));
        QVERIFY(!list->item(0, 4)->text().contains(QStringLiteral("desatualizada")));
    }

    void d5_divergentInDomainConnectionIsNotVerifiable()
    {
        const NodeConnection c = endPlateOnMember14();
        QVERIFY(ConnectionService::domainViolations(c).isEmpty());   // dentro do dominio: o bloqueio do F1 nao pega
        const auto e = ConnectionService::evaluate(c, someForces(), modelWithDepth(310.0));
        QVERIFY2(e.incomplete() && e.problems().join(QLatin1Char(' ')).contains(QStringLiteral("diferem do modelo")), qPrintable(e.problems().join(QLatin1Char(' '))));
        QVERIFY(e.maxRatio >= Structura::Design::Connections::kUnverifiableEtaFloor);
        QVERIFY(e.summary().executed == 0);   // nenhum numero
        // sem divergencia (ou sem contexto do modelo) nada e bloqueado por este motivo
        const auto same = ConnectionService::evaluate(c, someForces(), modelWithDepth(300.0));
        QVERIFY(!same.problems().join(QLatin1Char(' ')).contains(QStringLiteral("diferem do modelo")));
    }

    void d5_useModelDimensionsAppliesOnlyWhatDiverges()
    {
        NodeConnection c = endPlateOnMember14();
        const double bfBefore = c.values.value("bfl");
        QCOMPARE(ConnectionService::applyModelDimensions(c, modelWithDepth(310.0)), 1);
        QCOMPARE(c.values.value("beamD"), 310.0);
        QCOMPARE(c.values.value("bfl"), bfBefore);   // so o que divergia
        QVERIFY(!c.verified);
        QVERIFY(ConnectionService::modelDivergences(c, modelWithDepth(310.0)).isEmpty());
        QCOMPARE(ConnectionService::applyModelDimensions(c, modelWithDepth(310.0)), 0);   // idempotente
        // depois de aplicar, o dominio continua valendo: um modelo de 60 mm leva a ligacao ao bloqueio do F1, nao a "atende"
        NodeConnection small = endPlateOnMember14();
        ConnectionService::applyModelDimensions(small, modelWithDepth(60.0));
        QVERIFY(!ConnectionService::domainViolations(small).isEmpty());
        QVERIFY(ConnectionService::evaluate(small, someForces(), modelWithDepth(60.0)).incomplete());
        // derivados do apoio recalculados (face da mesa: offset = d/2; espessura = tf)
        NodeConnection onSupport = endPlateOnMember14();
        onSupport.values["supMember"] = 14;
        onSupport.values["supType"] = 1.0;
        onSupport.values["supD"] = 300.0;
        onSupport.values["supOffset"] = 150.0;
        onSupport.values["supTf"] = 10.7;
        QVERIFY(ConnectionService::applyModelDimensions(onSupport, modelWithDepth(320.0)) >= 1);
        QCOMPARE(onSupport.values.value("supD"), 320.0);
        QCOMPARE(onSupport.values.value("supOffset"), 160.0);
    }

    // conferencia das telas, item 3: perfil incompativel nao e desenhado como viga I; o aviso toma o lugar do desenho
    void incompatibleProfileIsNotDrawnAsAnIBeam()
    {
        auto previewNotice = [](const ConnectionService::MemberLookup &lookup) {
            NodeConnectionsDialog::Callbacks cb;
            cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
            cb.modelMember = lookup;
            NodeConnection c = endPlateOnMember14();
            NodeConnectionsDialog dlg(QVector<NodeConnection> {c}, cb);
            dlg.show();
            QApplication::processEvents();
            auto *preview = dlg.findChild<ConnectionPreview *>();
            return preview ? preview->notice() : QStringLiteral("(sem previa)");
        };
        // viga U: o desenho (viga I) nao se aplica
        const QString onChannel = previewNotice([](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            auto b = modelWithDepth(300.0)(memberId);
            if (b) {
                b->family = "U Laminado";
            }
            return b;
        });
        QVERIFY2(!onChannel.isEmpty() && onChannel != QStringLiteral("(sem previa)"), qPrintable(onChannel));
        // viga I: segue desenhando
        QVERIFY2(previewNotice(modelWithDepth(300.0)).isEmpty(), "perfil I compativel nao tem aviso no lugar do desenho");
    }

    // conferencia das telas, item 4: ligacao NAO VERIFICAVEL nao pode ser "proposta mais leve" (a proposta nao enxerga o bloqueio); o botao fica desabilitado com a razao na dica
    void proposeLighterIsDisabledOnAnUnverifiableConnection()
    {
        auto proposeButton = [](const ConnectionService::MemberLookup &lookup, QString *tip) {
            NodeConnectionsDialog::Callbacks cb;
            cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
            cb.modelMember = lookup;
            NodeConnectionsDialog dlg(QVector<NodeConnection> {endPlateOnMember14()}, cb);
            dlg.show();
            QApplication::processEvents();
            for (auto *p : dlg.findChildren<QPushButton *>()) {
                if (p->text() == QStringLiteral("Propor mais leve que atende")) {
                    if (tip) {
                        *tip = p->toolTip();
                    }
                    return p->isEnabled() ? 1 : 0;
                }
            }
            return -1;
        };
        QString tip;
        QCOMPARE(proposeButton(modelWithDepth(310.0), &tip), 0);   // diverge do modelo: NAO VERIFICAVEL
        QVERIFY2(tip.contains(QStringLiteral("NÃO VERIFICÁVEL")), qPrintable(tip));
        QCOMPARE(proposeButton(modelWithDepth(300.0), nullptr), 1);   // coincide com o modelo: habilitado
    }

    // C4 (equivalencia): "Copiar memorial" do dialogo e o memorial da ficha sao o MESMO texto (ConnectionService::memorialText).
    void c4_memorialCopyIsTheSharedServiceText()
    {
        NodeConnection a = endPlateWithLinkedSupport();
        auto cb = stateCallbacks();
        cb.modelMember = lookupWithColumn9();
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, cb);
        dlg.show();
        QApplication::processEvents();
        QPushButton *copy = nullptr;
        for (auto *p : dlg.findChildren<QPushButton *>()) {
            if (p->text() == QStringLiteral("Copiar memorial")) {
                copy = p;
            }
        }
        QVERIFY(copy);
        QApplication::clipboard()->clear();
        copy->click();
        const QString copied = QApplication::clipboard()->text();
        QVERIFY(copied.contains(QStringLiteral("SITUAÇÃO GERAL")));
        NodeConnection edited = dlg.connections().first();
        const auto eval = ConnectionService::evaluate(edited, someForces(), lookupWithColumn9());
        QCOMPARE(copied, ConnectionService::memorialText(edited, std::optional<ConnectionService::Forces>(someForces()), eval));
    }

    // Item 3 da conferencia: Resistencia e Requerido ficam visiveis SEM rolar para o lado (vem primeiro; Nó, Viga e Tipo depois).
    void i3_stateColumnsAreVisibleWithoutHorizontalScroll()
    {
        NodeConnection a = endPlateWithLinkedSupport();
        auto cb = stateCallbacks();
        cb.modelMember = lookupWithColumn9();
        for (const QSize size : {QSize(1366, 768), QSize(1600, 900)}) {
            NodeConnectionsDialog dlg(QVector<NodeConnection> {a}, cb);
            dlg.resize(size);
            dlg.show();
            QTest::qWait(80);
            auto *list = connectionList(&dlg);
            QVERIFY(list);
            for (const int logical : {4, 5}) {
                const int x = list->columnViewportPosition(logical);
                QVERIFY2(x >= 0 && x + list->columnWidth(logical) <= list->viewport()->width() + 1,
                         qPrintable(QStringLiteral("coluna \"%1\" so aparece rolando (x=%2, largura %3, area %4) em %5x%6").arg(list->horizontalHeaderItem(logical)->text()).arg(x).arg(list->columnWidth(logical)).arg(list->viewport()->width()).arg(size.width()).arg(size.height())));
            }
            QVERIFY2(list->horizontalHeader()->visualIndex(4) < list->horizontalHeader()->visualIndex(0), "estados antes de Nó");
        }
    }

    // Item 7 da conferencia (inc6_t143): o formulario sobrepunha a linha de botoes e a coluna Razao ficava cortada. Bloqueada (perfil U + causas longas), em 1366x768.
    void i7_blockedDialogDoesNotOverlapButtonsNorCutColumns()
    {
        NodeConnection c = ConnectionService::makeDefault(143, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        auto cb = stateCallbacks();
        cb.modelMember = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            auto b = ipe300();
            b.family = "U";
            return b;
        };
        NodeConnectionsDialog dlg(QVector<NodeConnection> {c}, cb);
        dlg.resize(1366, 768);
        dlg.show();
        QTest::qWait(120);
        QVERIFY2(dlg.minimumSizeHint().height() <= 768 && dlg.minimumSizeHint().width() <= 1366, qPrintable(QStringLiteral("minimo %1x%2").arg(dlg.minimumSizeHint().width()).arg(dlg.minimumSizeHint().height())));
        QScrollArea *form = nullptr;
        for (auto *s : dlg.findChildren<QScrollArea *>()) {
            if (s->isVisible() && s->widget() && s->widget()->findChildren<QDoubleSpinBox *>().size() > 0) {
                form = s;
            }
        }
        QVERIFY(form);
        const QRect formRect(form->mapTo(&dlg, QPoint(0, 0)), form->size());
        for (auto *button : dlg.findChildren<QPushButton *>()) {
            if (!button->isVisible() || form->isAncestorOf(button)) {
                continue;
            }
            const QRect buttonRect(button->mapTo(&dlg, QPoint(0, 0)), button->size());
            QVERIFY2(!formRect.intersects(buttonRect), qPrintable(QStringLiteral("o formulario sobrepoe o botao \"%1\"").arg(button->text())));
        }
        for (auto *table : dlg.findChildren<QTableWidget *>()) {
            if (table->rowCount() > 0 && table->isVisible()) {
                const QString problem = unreadableCell(table);
                QVERIFY2(problem.isEmpty(), qPrintable(problem));
                for (int col = 0; col < table->columnCount(); ++col) {
                    if (table->horizontalHeaderItem(col) && table->horizontalHeaderItem(col)->text() == QStringLiteral("Razão")) {
                        QVERIFY2(table->horizontalHeader()->sectionSizeHint(col) <= table->columnWidth(col) + 1, "coluna Razao cortada");
                        QVERIFY(table->columnWidth(col) >= 60);
                    }
                }
            }
        }
    }

    static std::unique_ptr<NodeConnectionsDialog> blockedT143Dialog(const QSize &size)
    {
        NodeConnection c = ConnectionService::makeDefault(143, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        auto cb = stateCallbacks();
        cb.modelMember = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            auto b = ipe300();
            b.family = "U";
            return b;
        };
        auto dlg = std::make_unique<NodeConnectionsDialog>(QVector<NodeConnection> {c}, cb);
        dlg->resize(size);
        dlg->show();
        QTest::qWait(150);
        return dlg;
    }

    // A1: coluna Razao cortada ("R") e "NAO VERIFICAVEL —" truncado: a tabela de verificacoes cabe na largura sem rolagem horizontal, com a coluna Razao inteira.
    void a1_verificationTableFitsWithoutHorizontalScrollAndShowsTheWholeRatio()
    {
        for (const QSize size : {QSize(1366, 768), QSize(1600, 900)}) {
            auto dlg = blockedT143Dialog(size);
            QTableWidget *table = nullptr;
            for (auto *t : dlg->findChildren<QTableWidget *>()) {
                if (t->columnCount() == 5 && t->horizontalHeaderItem(0) && t->horizontalHeaderItem(0)->text() == QStringLiteral("Verificação")) {
                    table = t;
                }
            }
            QVERIFY(table && table->rowCount() > 0);
            QVERIFY2(!table->horizontalScrollBar()->isVisible(), qPrintable(QStringLiteral("rolagem horizontal na tabela em %1x%2").arg(size.width()).arg(size.height())));
            const int ratio = 4;
            QVERIFY2(table->horizontalHeaderItem(ratio)->text().startsWith(QStringLiteral("Razão")), "cabecalho da coluna Razao inteiro");
            QVERIFY2(table->columnWidth(ratio) >= table->horizontalHeader()->sectionSizeHint(ratio), "coluna Razao mais estreita que o cabecalho");
            QVERIFY2(table->columnViewportPosition(ratio) >= 0 && table->columnViewportPosition(ratio) + table->columnWidth(ratio) <= table->viewport()->width() + 1, "coluna Razao fora da area visivel");
            QVERIFY2(unreadableCell(table).isEmpty(), qPrintable(unreadableCell(table)));
        }
    }

    // A2: o quadro de causas mostrava 2 de 3 causas (a terceira cortada, sem rolagem).
    void a2_causeBoxShowsAllCauses()
    {
        for (const QSize size : {QSize(1366, 768), QSize(1600, 900)}) {
            auto dlg = blockedT143Dialog(size);
            const NodeConnection c = dlg->connections().first();
            auto cb = stateCallbacks();
            cb.modelMember = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
                if (memberId != 14) {
                    return std::nullopt;
                }
                auto b = ipe300();
                b.family = "U";
                return b;
            };
            const auto e = ConnectionService::evaluate(c, someForces(), cb.modelMember);
            int expected = 0;
            for (const auto &check : e.checks) {
                expected += check.status == Structura::Design::Connections::CheckStatus::Unverifiable ? 1 : 0;
            }
            QVERIFY2(expected >= 1, "cenario deve ter causas");
            QLabel *cause = nullptr;
            for (auto *l : dlg->findChildren<QLabel *>()) {
                if (l->isVisible() && l->text().contains(QStringLiteral("⊘"))) {
                    cause = l;
                }
            }
            QVERIFY(cause);
            QCOMPARE(static_cast<int>(cause->text().count(QStringLiteral("⊘"))), std::min(expected, 6));
            QVERIFY2(cause->height() + 1 >= cause->heightForWidth(cause->width()), qPrintable(QStringLiteral("quadro de causas cortado: %1 < %2").arg(cause->height()).arg(cause->heightForWidth(cause->width()))));
        }
    }

    // P5: o botao bloqueado tinha folha de estilo propria sem estado "desabilitado" e parecia habilitado; a razao ficava so na dica.
    void p5_blockedProposeButtonLooksDisabledAndExplainsWhy()
    {
        NodeConnectionsDialog::Callbacks cb;
        cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
        cb.modelMember = modelWithDepth(310.0);   // diverge do modelo: bloqueada
        NodeConnectionsDialog dlg(QVector<NodeConnection> {endPlateOnMember14()}, cb);
        dlg.show();
        QApplication::processEvents();
        QPushButton *button = nullptr;
        for (auto *p : dlg.findChildren<QPushButton *>()) {
            if (p->text() == QStringLiteral("Propor mais leve que atende")) {
                button = p;
            }
        }
        QVERIFY(button);
        QVERIFY(!button->isEnabled());
        QVERIFY2(button->styleSheet().contains(QStringLiteral(":disabled")), "a folha de estilo precisa definir a aparencia desabilitada (cinza)");
        QLabel *why = nullptr;
        for (auto *l : dlg.findChildren<QLabel *>()) {
            if (l->isVisible() && l->text().startsWith(QStringLiteral("Proposta indisponível"))) {
                why = l;
            }
        }
        QVERIFY2(why, "a razao deve estar escrita ao lado dos botoes, nao so na dica");
        QVERIFY(why->text().contains(QStringLiteral("NÃO VERIFICÁVEL")));
    }

    // conferencia das telas, item 5: fy/fu da viga que vem do modelo seguem a regra das dimensoes (travado e "do modelo" se igual; sinalizado e NAO VERIFICAVEL se diferente)
    void beamSteelFromTheModelFollowsTheDimensionRule()
    {
        auto lookupWithSteel = [](double fy, double fu) {
            return [fy, fu](int memberId) -> std::optional<ConnectionService::BeamInfo> {
                if (memberId != 14) {
                    return std::nullopt;
                }
                ConnectionService::BeamInfo b = ipe300();
                b.fy = fy;
                b.fu = fu;
                return b;
            };
        };
        auto labelFor = [](QDialog *dlg, const QString &prefix) -> QLabel * {
            for (auto *l : dlg->findChildren<QLabel *>()) {
                if (l->text().startsWith(prefix)) {
                    return l;
                }
            }
            return nullptr;
        };
        auto open = [&](const ConnectionService::MemberLookup &lookup, const NodeConnection &c, std::unique_ptr<NodeConnectionsDialog> &dlg) {
            NodeConnectionsDialog::Callbacks cb;
            cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
            cb.modelMember = lookup;
            dlg = std::make_unique<NodeConnectionsDialog>(QVector<NodeConnection> {c}, cb);
            dlg->show();
            QApplication::processEvents();
        };
        NodeConnection c = endPlateOnMember14();
        const QString key = c.values.contains("beamFy") ? QStringLiteral("beamFy") : QStringLiteral("webFy");
        QVERIFY(c.values.contains(key));
        c.values[key] = 345.0;
        QString fuKey = key;
        fuKey.replace(QStringLiteral("Fy"), QStringLiteral("Fu"));
        c.values[fuKey] = 450.0;
        std::unique_ptr<NodeConnectionsDialog> dlg;
        open(lookupWithSteel(345.0, 450.0), c, dlg);   // igual ao modelo: travado e rotulado
        auto *same = labelFor(dlg.get(), QStringLiteral("fy da viga"));
        QVERIFY(same);
        QVERIFY2(same->text().contains(QStringLiteral("do modelo")), qPrintable(same->text()));
        QVERIFY(same->buddy() && !same->buddy()->isEnabled());
        QVERIFY2(!ConnectionService::modelDivergences(c, lookupWithSteel(345.0, 450.0)).size(), "igual ao modelo: sem divergencia");
        open(lookupWithSteel(250.0, 400.0), c, dlg);   // difere: editavel, sinalizado com o valor do modelo, e a ligacao e NAO VERIFICAVEL
        auto *diff = labelFor(dlg.get(), QStringLiteral("fy da viga"));
        QVERIFY(diff);
        QVERIFY2(diff->text().contains(QStringLiteral("modelo: 250")) && diff->text().contains(QStringLiteral("MPa")), qPrintable(diff->text()));
        QVERIFY(diff->buddy() && diff->buddy()->isEnabled());
        const auto divergences = ConnectionService::modelDivergences(c, lookupWithSteel(250.0, 400.0));
        QCOMPARE(divergences.size(), 2);   // fy e fu
        QVERIFY2(divergences.first().message().contains(QStringLiteral("MPa")), qPrintable(divergences.first().message()));
        QVERIFY(ConnectionService::evaluate(c, someForces(), lookupWithSteel(250.0, 400.0)).incomplete());
        QCOMPARE(ConnectionService::applyModelDimensions(c, lookupWithSteel(250.0, 400.0)), 2);
        QCOMPARE(c.values.value(key), 250.0);
    }

    void steelOriginIsShownNextToTheModelValue()
    {
        auto lookup = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            ConnectionService::BeamInfo b = ipe300();
            b.fy = 250.0;
            b.fu = 400.0;
            b.steelOrigin = QStringLiteral("padrão do projeto: MR250");
            return b;
        };
        NodeConnection c = endPlateOnMember14();
        const QString key = c.values.contains("beamFy") ? QStringLiteral("beamFy") : QStringLiteral("webFy");
        c.values[key] = 250.0;
        const auto dim = ConnectionService::modelDimension(c, key, lookup);
        QVERIFY(dim.has_value());
        QCOMPARE(dim->origin, QStringLiteral("padrão do projeto: MR250"));
        NodeConnectionsDialog::Callbacks cb;
        cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
        cb.modelMember = lookup;
        NodeConnectionsDialog dlg(QVector<NodeConnection> {c}, cb);
        dlg.show();
        QApplication::processEvents();
        QLabel *found = nullptr;
        for (auto *l : dlg.findChildren<QLabel *>()) {
            if (l->text().startsWith(QStringLiteral("fy da viga"))) {
                found = l;
            }
        }
        QVERIFY(found);
        QVERIFY2(found->text().contains(QStringLiteral("do modelo")) && found->text().contains(QStringLiteral("padrão do projeto: MR250")), qPrintable(found->text()));
    }

    void d5_dialogUsesModelDimensionsPerConnectionAndInBatch()
    {
        NodeConnectionsDialog::Callbacks cb;
        cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
        cb.modelMember = modelWithDepth(310.0);
        NodeConnection a = endPlateOnMember14();
        NodeConnection b = endPlateOnMember14();
        b.id = 2;
        b.nodeId = 11;
        NodeConnectionsDialog dlg(QVector<NodeConnection> {a, b}, cb);
        dlg.resize(1400, 900);
        dlg.show();
        QApplication::processEvents();
        auto button = [&](const QString &text) -> QPushButton * {
            for (auto *p : dlg.findChildren<QPushButton *>()) {
                if (p->text() == text) {
                    return p;
                }
            }
            return nullptr;
        };
        QPushButton *one = button(QStringLiteral("Usar as dimensões do modelo"));
        QPushButton *all = button(QStringLiteral("Usar as dimensões do modelo (todas)"));
        QVERIFY(one && all);
        QVERIFY(one->isVisible() && all->isVisible());
        // a ligacao selecionada (primeira) fica NAO VERIFICAVEL pela divergencia
        QVERIFY(anyLabelContains(&dlg, QStringLiteral("NÃO VERIFICÁVEL")));
        one->click();
        QApplication::processEvents();
        QCOMPARE(dlg.connections().at(0).values.value("beamD"), 310.0);
        QCOMPARE(dlg.connections().at(1).values.value("beamD"), 300.0);   // so a atual
        QVERIFY(all->isVisible());   // a segunda ainda diverge
        // em lote: a segunda tambem (o QMessageBox informativo e fechado por um timer)
        QTimer closer;
        closer.setInterval(20);
        connect(&closer, &QTimer::timeout, &closer, []() {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                box->accept();
            }
        });
        closer.start();
        all->click();
        closer.stop();
        QApplication::processEvents();
        QCOMPARE(dlg.connections().at(1).values.value("beamD"), 310.0);
        QVERIFY(!all->isVisible());   // nada mais diverge
    }

    void d5_copyIntegrityAndSavedStateFollowTheSameRule()
    {
        const auto lookup = modelWithDepth(310.0);
        NodeConnection c = endPlateOnMember14();
        // copia: NAO VERIFICAVEL com a causa
        Structura::App::Services::ConnectionCopyReport report;
        report.add(c, true, ConnectionService::evaluate(c, someForces(), lookup));
        QCOMPARE(report.count(Structura::App::Services::ConnectionCopyReport::Kind::NotVerifiable), 1);
        QVERIFY(report.entries().first().cause.contains(QStringLiteral("diferem do modelo")));
        QVERIFY(report.needsAttention(true));
        // integridade: terceiro estado com a causa
        using Structura::App::Services::IntegrityService;
        IntegrityService::Input in;
        in.memberLookup = ConnectionService::withoutModel();   // sem modelo declarado
        in.nodes = {{1, 0, 0, 0, true}, {2, 6, 0, 0, true}, {3, 6, 6, 0, true}, {4, 0, 6, 0, true}, {11, 0, 0, 4, false}, {12, 6, 0, 4, false}, {13, 6, 6, 4, false}, {14, 0, 6, 4, false}};
        for (int i = 0; i < 4; ++i) {
            in.bars.append({100 + i, i + 1, i + 11, "pilar", 5000.0, 3000.0});
            in.columnLoads.append({100 + i, 8.0e6});
        }
        in.bars.append({14, 11, 12, "viga", 600.0, 300.0});
        c.memberId = 14;
        c.nodeId = 11;
        in.connections = {c};
        in.memberLookup = lookup;
        const auto rows = IntegrityService::run(in);
        const IntegrityService::Row *link = nullptr;
        for (const auto &row : rows) {
            if (row.description.startsWith(QStringLiteral("Ligação da contenção 14")) && row.description.contains(QStringLiteral("força de tração exigida"))) {
                link = &row;
            }
        }
        QVERIFY2(link, "linha da ligacao nao encontrada");
        QVERIFY(!link->verifiable);
        QVERIFY2(link->note.contains(QStringLiteral("diferem do modelo")), qPrintable(link->note));
        // estado guardado: a lista (eta >= 1e8) mostra NAO VERIFICAVEL
        const auto e = ConnectionService::evaluate(c, someForces(), lookup);
        c.eta = e.maxRatio;
        c.verified = true;
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Unverifiable);
        // e 3D: o glifo usa contextViolations (nao vazio) => cor neutra; o solido so some por familia (profileViolations vazio)
        QVERIFY(!ConnectionService::contextViolations(c, lookup).isEmpty());
        QVERIFY(ConnectionService::profileViolations(c, lookup).isEmpty());
    }

    // ------------------------------------------------------------------------------------------------------- pendencias do F1: campos do modelo e aviso
    static std::unique_ptr<NodeConnectionsDialog> openDialogWithModel(const NodeConnection &c, double modelDepth)
    {
        NodeConnectionsDialog::Callbacks cb;
        cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
        cb.modelMember = [modelDepth](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            ConnectionService::BeamInfo b = ipe300();
            b.geometry["d"] = modelDepth;
            return b;
        };
        auto dlg = std::make_unique<NodeConnectionsDialog>(QVector<NodeConnection> {c}, cb);
        dlg->resize(1400, 900);
        dlg->show();
        QApplication::processEvents();
        return dlg;
    }

    static QLabel *labelStartingWith(QWidget *w, const QString &text)
    {
        for (auto *l : w->findChildren<QLabel *>()) {
            if (l->text().startsWith(text)) {
                return l;
            }
        }
        return nullptr;
    }

    void p_fieldsEqualToTheModelAreLockedAndLabeledFromModel()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;   // beamD = 300 (ipe300); o modelo tem 300 => igual
        auto dlg = openDialogWithModel(c, 300.0);
        QDoubleSpinBox *locked = nullptr;
        for (auto *box : dlg->findChildren<QDoubleSpinBox *>()) {
            if (!box->isEnabled() && box->toolTip().contains(QStringLiteral("travado")) && qFuzzyCompare(box->value(), 300.0)) {
                locked = box;
            }
        }
        QVERIFY2(locked, "a altura da viga igual a do modelo deve ficar travada");
        QVERIFY(anyLabelContains(dlg.get(), QStringLiteral("Altura da viga — do modelo")));
        QVERIFY(!anyLabelContains(dlg.get(), QStringLiteral("diferem da seção atual")) || !labelStartingWith(dlg.get(), QStringLiteral("<b>Dimensões gravadas"))->isVisible());
        // o valor travado continua gravado quando outro campo e editado
        QDoubleSpinBox *other = nullptr;
        for (auto *box : dlg->findChildren<QDoubleSpinBox *>()) {
            if (box->isEnabled() && box->styleSheet().isEmpty() && box->value() + 1.0 <= box->maximum()) {
                other = box;
                break;
            }
        }
        QVERIFY(other);
        other->setValue(other->value() + 1.0);
        QApplication::processEvents();
        QCOMPARE(dlg->connections().first().values.value("beamD"), 300.0);
    }

    void p_divergentFieldStaysEditableAndTheNoticeTracksEdits()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;   // grava 300; o modelo agora tem 310
        auto dlg = openDialogWithModel(c, 310.0);
        QLabel *notice = labelStartingWith(dlg.get(), QStringLiteral("<b>Dimensões gravadas"));
        QVERIFY(notice);
        QVERIFY(notice->isVisible());
        QDoubleSpinBox *depth = nullptr;
        for (auto *box : dlg->findChildren<QDoubleSpinBox *>()) {
            if (box->isEnabled() && box->toolTip().contains(QStringLiteral("Difere da seção")) && qFuzzyCompare(box->value(), 300.0)) {
                depth = box;
            }
        }
        QVERIFY2(depth, "o campo divergente deve continuar editavel e sinalizado");
        QVERIFY(anyLabelContains(dlg.get(), QStringLiteral("Altura da viga — modelo: 310 mm")));
        QCOMPARE(dlg->connections().first().values.value("beamD"), 300.0);   // nada corrigido em silencio
        // o aviso acompanha a edicao: ao igualar ao modelo ele some SEM trocar de ligacao
        depth->setValue(310.0);
        QApplication::processEvents();
        QVERIFY(!notice->isVisible());
        // e volta ao divergir de novo
        depth->setValue(305.0);
        QApplication::processEvents();
        QVERIFY(notice->isVisible());
    }

    // sinalizacao (sem correcao) de dimensoes gravadas que divergem da secao do modelo
    void f1_modelDivergencesAreReportedNotFixed()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 5;
        c.memberId = 14;
        c.values["beamD"] = 100.0;
        c.values["bfl"] = 50.0;
        c.values["tfl"] = 4.0;
        c.values["tw"] = 3.0;
        auto lookup = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            ConnectionService::BeamInfo b;
            b.fy = 250.0;   // aco e espessuras EXPLICITOS (antes presumidos pelo programa: 250/400 e 6/10)
            b.fu = 400.0;
            b.tw = 6.0;
            b.tf = 10.0;
            b.geometry = {{"d", 60.0}, {"bf", 30.0}, {"tf", 3.0}, {"tw", 3.0}};
            return b;
        };
        const auto divergences = ConnectionService::modelDivergences(c, lookup);
        QCOMPARE(divergences.size(), 3);   // d, bf, tf; a alma coincide
        QCOMPARE(divergences.first().stored, 100.0);
        QCOMPARE(divergences.first().model, 60.0);
        QCOMPARE(c.values.value("beamD"), 100.0);   // so sinaliza
        // coincide: nada a sinalizar; barra inexistente: nada e comparado
        c.values["beamD"] = 60.0;
        c.values["bfl"] = 30.0;
        c.values["tfl"] = 3.0;
        QVERIFY(ConnectionService::modelDivergences(c, lookup).isEmpty());
        c.memberId = 99;
        QVERIFY(ConnectionService::modelDivergences(c, lookup).isEmpty());
    }

    // evidencia real: inc6_t147_projeto.dat grava beamD=100 bfl=50 tfl=4 para a barra 14, cuja secao no proprio arquivo e d=60 bf=30 tf=3
    void f1_savedAuditProjectIsFlagged()
    {
        const QString path = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/inc6_t147_projeto.dat");
        if (!QFileInfo::exists(path)) {
            QSKIP("projeto de evidencia ausente");
        }
        MemoryGateway gateway;
        QVector<Structura::App::ProjectData::MaterialInfo> materials;
        QVector<Structura::App::ProjectData::SectionInfo> sections;
        QVector<Structura::App::ProjectData::NodeSupport> supports;
        QVector<Structura::App::ProjectData::NodalLoad> nodal;
        QVector<Structura::App::ProjectData::MemberLoad> member;
        Structura::App::ProjectData::ProjectExtras extras;
        QUuid lastMaterial, lastSection;
        QString error;
        QStringList warnings;
        Structura::App::Services::DatModelIoService service(true);
        QVERIFY2(service.load(path, &gateway, materials, sections, supports, nodal, member, extras, lastMaterial, lastSection, &error, &warnings), qPrintable(error));
        QVERIFY(!extras.connections.isEmpty());
        auto lookup = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            for (const auto &bar : gateway.bars()) {
                if (bar.externalId != memberId) {
                    continue;
                }
                for (const auto &section : sections) {
                    if (section.uuid == bar.sectionId) {
                        ConnectionService::BeamInfo info;
                        info.fy = 250.0;   // aco e espessuras EXPLICITOS (antes presumidos pelo programa: 250/400 e 6/10)
                        info.fu = 400.0;
                        info.tw = 6.0;
                        info.tf = 10.0;
                        info.geometry = section.geometry;
                        return info;
                    }
                }
            }
            return std::nullopt;
        };
        const auto divergences = ConnectionService::modelDivergences(extras.connections.first(), lookup);
        QStringList keys;
        for (const auto &d : divergences) {
            keys << d.key;
        }
        QVERIFY2(keys.contains(QStringLiteral("beamD")), qPrintable(keys.join(',')));
        QVERIFY2(keys.contains(QStringLiteral("bfl")), qPrintable(keys.join(',')));
        QVERIFY2(keys.contains(QStringLiteral("tfl")), qPrintable(keys.join(',')));
    }
};

QTEST_MAIN(TestConnectionUiDefects)
#include "TestConnectionUiDefects.moc"
