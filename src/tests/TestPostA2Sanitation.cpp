// Saneamento pos-A2: origem explicita das verificacoes, advertencia de divergencia, identidade visual do estado Complementary (dialogo e relatorio),
// aviso de varias fileiras com a acao explicita "Usar 1 fileira", valor estimado de dw e mensagem de pilar nao informado na ferramenta momento-rotacao.
#include "app/services/ConnectionService.h"
#include "app/services/JointComponentService.h"
#include "app/services/ReportService.h"
#include "design/ColumnFlangeLever.h"
#include "design/Connections.h"
#include "design/EndPlateConnection.h"
#include "design/TStub.h"
#include "report/DocxWriter.h"
#include "report/ReportHtml.h"
#include "ui/ConnectionChecksTable.h"
#include "ui/ConnectionSheet.h"

#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QtTest>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
namespace D = Structura::Design::Connections;
namespace TS = Structura::Design::TStub;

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

NodeConnection connection(int rows, double columnFu = 400.0, int type = NodeConnection::kEndPlate)
{
    NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 28;
    c.memberId = 13;
    c.values["supD"] = 200.0;
    c.values["supBf"] = 200.0;
    c.values["supTf"] = 15.0;
    c.values["supTw"] = 9.0;
    c.values["supR"] = 18.0;
    c.values["supFy"] = 345.0;
    c.values["supFu"] = columnFu;
    c.values["supConfirmed"] = 1.0;
    if (type == NodeConnection::kEndPlate) {
        c.values["tRows"] = rows;
        c.values["plateT"] = 25.0;
        c.values["db"] = 24.0;
    }
    return c;
}

ConnectionService::Forces forces(double momentKnm, double shearKn)
{
    ConnectionService::Forces f;
    f.moment = momentKnm * 1.0e6;
    f.shear = shearKn * 1.0e3;
    return f;
}

const D::Check *find(const std::vector<D::Check> &checks, D::CheckOrigin origin)
{
    for (const auto &c : checks) {
        if (c.origin == origin) {
            return &c;
        }
    }
    return nullptr;
}

Structura::UI::ConnectionChecksTable *verificationTable(QWidget *sheet)
{
    return sheet ? sheet->findChild<Structura::UI::ConnectionChecksTable *>() : nullptr;
}

Structura::UI::ConnectionSheet *openSheet(const NodeConnection &c, double momentKnm, double shearKn)
{
    Structura::UI::ConnectionSheet::Callbacks cb;
    cb.forces = [=](const NodeConnection &) { return std::optional<ConnectionService::Forces>(forces(momentKnm, shearKn)); };
    cb.modelMember = ConnectionService::withoutModel();   // sem modelo declarado
    cb.stateInputs = [=](const NodeConnection &) {
        StateInputs in;
        in.context.lookup = ConnectionService::withoutModel();
        return in;
    };
    auto *sheet = new Structura::UI::ConnectionSheet(cb);
    sheet->resize(1400, 900);
    sheet->showConnection(c);
    sheet->show();
    QApplication::processEvents();
    return sheet;
}

QPushButton *buttonNamed(QWidget *w, const QString &text)
{
    for (auto *b : w->findChildren<QPushButton *>()) {
        if (b->text() == text) {
            return b;
        }
    }
    return nullptr;
}

} // namespace

class TestPostA2Sanitation : public QObject
{
    Q_OBJECT
private slots:
    // ---------------------------------------------------------------- I3: origem explicita
    void originsAreAssignedStructurally()
    {
        const auto two = ConnectionService::evaluate(connection(2), forces(30.0, 40.0), ConnectionService::withoutModel());
        int layerA = 0, layerB = 0, warnings = 0, section = 0, design = 0;
        for (const auto &c : two.checks) {
            switch (c.origin) {
            case D::CheckOrigin::ColumnFlangeLeverNbr: ++layerA; QVERIFY(c.status == D::CheckStatus::Unverifiable); break;
            case D::CheckOrigin::ColumnFlangeLeverEn: ++layerB; QVERIFY(c.status == D::CheckStatus::Complementary); break;
            case D::CheckOrigin::DivergenceWarning: ++warnings; break;
            case D::CheckOrigin::ColumnSectionInfo: ++section; QVERIFY(c.status == D::CheckStatus::Information); break;
            case D::CheckOrigin::Design: ++design; break;
            case D::CheckOrigin::Information: break;
            }
        }
        QCOMPARE(layerA, 1);
        QCOMPARE(layerB, 1);
        QCOMPARE(warnings, 0);
        QCOMPARE(section, 1);
        QVERIFY(design > 10);
        // 1 fileira: a camada A e AVALIADA (participa da aprovacao) e ainda e Camada A
        const auto one = ConnectionService::evaluate(connection(1), forces(20.0, 20.0), ConnectionService::withoutModel());
        const D::Check *a = find(one.checks, D::CheckOrigin::ColumnFlangeLeverNbr);
        QVERIFY(a);
        QVERIFY(a->status == D::CheckStatus::Evaluated);
        QVERIFY(D::isColumnFlangeLeverCheck(*a));
        QVERIFY(find(one.checks, D::CheckOrigin::ColumnFlangeLeverEn));
        // a divergencia aparece com fu do pilar alto e tem origem propria
        const auto div = ConnectionService::evaluate(connection(1, 700.0), forces(20.0, 20.0), ConnectionService::withoutModel());
        QVERIFY(find(div.checks, D::CheckOrigin::DivergenceWarning));
    }

    void nameCoincidenceNeverHidesALegitimateCheck()
    {
        // a identificacao NAO depende do texto: uma verificacao de projeto com o mesmo nome de uma do A2 nao e excluida...
        D::Check legit;
        legit.name = D::kLeverNbrName;
        legit.origin = D::CheckOrigin::Design;
        QVERIFY(!D::isColumnFlangeLeverCheck(legit));
        D::Check legit2;
        legit2.name = D::kLeverEnName;
        QVERIFY(!D::isColumnFlangeLeverCheck(legit2));
        D::Check legit3;
        legit3.name = D::kLeverWarnName;
        QVERIFY(!D::isColumnFlangeLeverCheck(legit3));
        // ... e uma verificacao do A2 com nome qualquer e identificada pela origem
        D::Check a2;
        a2.name = "qualquer";
        for (const auto o : {D::CheckOrigin::ColumnFlangeLeverNbr, D::CheckOrigin::ColumnFlangeLeverEn, D::CheckOrigin::DivergenceWarning}) {
            a2.origin = o;
            QVERIFY(D::isColumnFlangeLeverCheck(a2));
        }
        // as demais origens nunca sao A2
        for (const auto o : {D::CheckOrigin::Design, D::CheckOrigin::ColumnSectionInfo, D::CheckOrigin::Information}) {
            a2.origin = o;
            QVERIFY(!D::isColumnFlangeLeverCheck(a2));
        }
    }

    void preA2PlateLeverCheckStaysInTheSweepAndSummaryIsUnchanged()
    {
        const auto e = ConnectionService::evaluate(connection(1), forces(20.0, 20.0), ConnectionService::withoutModel());
        const D::Check *plate = nullptr;
        for (const auto &c : e.checks) {
            if (c.name.find("Efeito de alavanca - espessura da placa") == 0) {
                plate = &c;
            }
        }
        QVERIFY(plate);
        QVERIFY(plate->origin == D::CheckOrigin::Design);   // anterior ao A2: continua incluida na varredura
        QVERIFY(!D::isColumnFlangeLeverCheck(*plate));
        // a origem nao altera Summary/maxRatio: recalculo independente ignorando a origem
        double worst = 0.0;
        int failed = 0;
        for (const auto &c : e.checks) {
            if (c.status == D::CheckStatus::Evaluated) {
                worst = std::max(worst, c.ratio());
                failed += c.ratio() > 1.0 + 1e-9 ? 1 : 0;
            }
        }
        QCOMPARE(e.maxRatio, worst);
        QCOMPARE(e.summary().failed, failed);
        // Complementary (qualquer origem) nunca altera o resumo
        auto withoutA2B = e.checks;
        withoutA2B.erase(std::remove_if(withoutA2B.begin(), withoutA2B.end(), [](const D::Check &c) { return c.status == D::CheckStatus::Complementary; }), withoutA2B.end());
        QVERIFY(D::summarize(withoutA2B).status == e.summary().status);
        QCOMPARE(D::summarize(withoutA2B).worstRatio, e.summary().worstRatio);
    }

    void spliceDropsColumnChecksByOrigin()
    {
        NodeConnection splice = ConnectionService::makeDefault(135, ipe300(), 250.0, 400.0);
        splice.id = 1;
        const auto e = ConnectionService::evaluate(splice, forces(20.0, 30.0), ConnectionService::withoutModel());
        QVERIFY(!e.checks.empty());
        for (const auto &c : e.checks) {
            QVERIFY2(!D::isColumnFlangeLeverCheck(c) && c.origin != D::CheckOrigin::ColumnSectionInfo, c.name.c_str());
        }
    }

    // ---------------------------------------------------------------- I1: advertencia de divergencia
    void divergenceWarningIsInformativeText()
    {
        const auto e = ConnectionService::evaluate(connection(1, 700.0), forces(20.0, 20.0), ConnectionService::withoutModel());
        const D::Check *w = find(e.checks, D::CheckOrigin::DivergenceWarning);
        QVERIFY(w);
        QCOMPARE(w->demand, 0.0);
        QCOMPARE(w->resistance, 0.0);
        const QString msg = QString::fromStdString(w->reason);
        QVERIFY2(msg.startsWith(QStringLiteral("Divergência entre metodologias: Camada A (NBR) = ")), qPrintable(msg));
        QVERIFY(msg.contains(QStringLiteral("Camada B (EN) = ")));
        QVERIFY(msg.contains(QStringLiteral("% superior à da Camada B. Resultado informativo, sem influência na aprovação global.")));
        QVERIFY(e.approved());   // a advertencia nao altera a aprovacao global
    }

    // ---------------------------------------------------------------- I5: dw estimado
    void estimatedHeadWidthIsIdentifiedNeverPresentedAsNormative()
    {
        for (const double db : {12.0, 16.0, 20.0, 22.0, 24.0, 27.0, 30.0, 36.0}) {
            QVERIFY2(TS::boltHeadWidth(db).tabulated, qPrintable(QString::number(db)));
        }
        for (const double db : {14.0, 18.0, 33.0}) {
            const auto w = TS::boltHeadWidth(db);
            QVERIFY(!w.tabulated);
            QVERIFY(std::abs(w.acrossPoints - 1.5 * db * 1.1547005) < 1e-9);
            QCOMPARE(TS::boltHeadAcrossPoints(db), w.acrossPoints);   // compatibilidade: mesmo numero, sem alterar o calculo
        }
        auto linesOf = [](const NodeConnection &c) {
            const auto e = ConnectionService::evaluate(c, forces(20.0, 20.0), ConnectionService::withoutModel());
            const D::Check *b = find(e.checks, D::CheckOrigin::ColumnFlangeLeverEn);
            std::string all;
            if (b) {
                for (const auto &l : b->lines) {
                    all += l + "\n";
                }
            }
            return QString::fromStdString(all);
        };
        NodeConnection m14 = connection(1);
        m14.values["db"] = 14.0;
        QVERIFY(linesOf(m14).contains(QStringLiteral("VALOR ESTIMADO")));
        QVERIFY(linesOf(m14).contains(QStringLiteral("não é dado normativo")));
        QVERIFY(!linesOf(connection(1)).contains(QStringLiteral("VALOR ESTIMADO")));   // M24 tabelado
    }

    // ---------------------------------------------------------------- item 6: pilar nao informado
    void momentRotationExplainsTheMissingColumn()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.nodeId = 4;
        c.memberId = 5;
        const auto r = JointComponentService::evaluate(c, 200000.0);
        QVERIFY(!r.supported);
        QCOMPARE(QString::fromStdString(r.message),
                 QStringLiteral("Rigidez não calculável: informe ou confirme a seção do pilar e suas propriedades geométricas e mecânicas."));
    }

    // ---------------------------------------------------------------- I4 + item 8: ficha da ligacao
    void dialogGivesComplementaryItsOwnVisualIdentity()
    {
        std::unique_ptr<Structura::UI::ConnectionSheet> sheet(openSheet(connection(1, 700.0), 20.0, 20.0));
        auto *table = verificationTable(sheet.get());
        QVERIFY(table);
        const QColor indigo(QStringLiteral("#5b4bb7")), gray(QStringLiteral("#6b7785"));
        int complementary = 0, information = 0;
        for (int r = 0; r < table->topLevelItemCount(); ++r) {
            const auto *item = table->topLevelItem(r);
            const QString text = item->text(Structura::UI::ConnectionChecksTable::kState);
            if (text.contains(QStringLiteral("MÉTODO COMPLEMENTAR"))) {
                ++complementary;
                QVERIFY(text.contains(QStringLiteral("NÃO PARTICIPA DA APROVAÇÃO GLOBAL")));
                QCOMPARE(item->foreground(Structura::UI::ConnectionChecksTable::kState).color(), indigo);
                QVERIFY(item->font(Structura::UI::ConnectionChecksTable::kState).italic());
            } else if (text.contains(QStringLiteral("INFORMAÇÃO"))) {
                ++information;
                QCOMPARE(item->foreground(Structura::UI::ConnectionChecksTable::kState).color(), gray);   // INFORMACAO continua cinza: a cor do complementar e propria
            }
        }
        QVERIFY(complementary >= 2);   // camada B + advertencia
        QVERIFY(information >= 1);
        // a advertencia mostra a MENSAGEM (no detalhe expansivel), sem demanda/resistencia/indice
        bool foundWarning = false;
        for (int r = 0; r < table->topLevelItemCount(); ++r) {
            const auto *item = table->topLevelItem(r);
            const QString detail = table->detailAt(r);
            if (item->text(Structura::UI::ConnectionChecksTable::kName).startsWith(QStringLiteral("Divergência entre metodologias"))
                && detail.startsWith(QStringLiteral("Divergência entre metodologias: Camada A (NBR) = "))) {
                foundWarning = true;
                QCOMPARE(item->text(Structura::UI::ConnectionChecksTable::kDemand), QStringLiteral("—"));
                QCOMPARE(item->text(Structura::UI::ConnectionChecksTable::kResistance), QStringLiteral("—"));
                QVERIFY(!item->text(Structura::UI::ConnectionChecksTable::kState).contains(QStringLiteral("η")));
            }
        }
        QVERIFY(foundWarning);
    }

    void oneRowGuidanceAndExplicitAction()
    {
        std::unique_ptr<Structura::UI::ConnectionSheet> sheet(openSheet(connection(2), 30.0, 40.0));
        sheet->beginEdit();
        QApplication::processEvents();
        QVERIFY(sheet->oneRowAvailable());
        QVERIFY(sheet->oneRowNotice().contains(QStringLiteral("6.3.5.4")));
        QVERIFY(sheet->oneRowNotice().contains(QStringLiteral("NÃO VERIFICÁVEL")));
        auto *button = buttonNamed(sheet.get(), QStringLiteral("Usar 1 fileira tracionada"));
        QVERIFY(button);
        // o padrao de 2 fileiras NAO foi alterado sozinho: nada mudou ate o clique
        QCOMPARE(sheet->draft().values.value(QStringLiteral("tRows")), 2.0);
        auto *table = verificationTable(sheet.get());
        QVERIFY(table);
        auto stateOfLayerA = [&](bool &unverifiable) {
            for (int r = 0; r < table->topLevelItemCount(); ++r) {
                const auto *item = table->topLevelItem(r);
                if (item->text(Structura::UI::ConnectionChecksTable::kName).startsWith(QStringLiteral("Efeito de alavanca - mesa do pilar"))) {
                    unverifiable = item->text(Structura::UI::ConnectionChecksTable::kState).contains(QStringLiteral("NÃO VERIFICÁVEL"));
                    return true;
                }
            }
            return false;
        };
        bool nv = false;
        QVERIFY(stateOfLayerA(nv));
        QVERIFY(nv);
        const int rowsBefore = table->topLevelItemCount();
        QTest::mouseClick(button, Qt::LeftButton);
        QApplication::processEvents();
        // acao explicita: dado, verificacoes e aviso atualizados de forma consistente e visivel
        QCOMPARE(sheet->draft().values.value(QStringLiteral("tRows")), 1.0);
        QVERIFY(stateOfLayerA(nv));
        QVERIFY(!nv);   // a camada A agora e avaliada
        QVERIFY(table->topLevelItemCount() != 0 && rowsBefore != 0);
        QVERIFY(!sheet->oneRowAvailable());
    }

    void oneRowConnectionHasNoGuidanceButton()
    {
        std::unique_ptr<Structura::UI::ConnectionSheet> sheet(openSheet(connection(1), 20.0, 20.0));
        sheet->beginEdit();
        QApplication::processEvents();
        QVERIFY(!sheet->oneRowAvailable());
        QVERIFY(!buttonNamed(sheet.get(), QStringLiteral("Usar 1 fileira tracionada")));
        std::unique_ptr<Structura::UI::ConnectionSheet> splice([&] {
            NodeConnection s = ConnectionService::makeDefault(135, ipe300(), 250.0, 400.0);
            s.id = 1;
            return openSheet(s, 20.0, 30.0);
        }());
        splice->beginEdit();
        QApplication::processEvents();
        QVERIFY(!splice->oneRowAvailable());
        QVERIFY(!buttonNamed(splice.get(), QStringLiteral("Usar 1 fileira tracionada")));   // a emenda viga-viga nao tem pilar
    }

    // BL-1 (auditoria): o texto de escopo do capitulo "Ligacoes" sai das verificacoes EXECUTADAS; nunca nega o que foi verificado
    void bl1_reportScopeTextComesFromTheExecutedChecks()
    {
        auto htmlOf = [](const QVector<NodeConnection> &list) {
            ReportService::Input in;
            in.projectName = QStringLiteral("Escopo");
            for (const auto &c : list) {
                ReportService::Input::ConnectionEntry entry;
                entry.connection = c;
                entry.forces = forces(20.0, 20.0);
                entry.hasForces = true;
                entry.evaluation = ConnectionService::evaluate(c, entry.forces, ConnectionService::withoutModel());
                in.connections.push_back(entry);
            }
            ReportService::Options opt;
            Structura::Report::ReportDocument doc;
            ReportService::appendDesignChapters(doc, in, opt, [](const QString &) {});
            return Structura::Report::toHtml(doc).html;
        };
        const NodeConnection endPlate = connection(1, 700.0);
        const auto e = ConnectionService::evaluate(endPlate, forces(20.0, 20.0), ConnectionService::withoutModel());
        bool hasPrying = false, hasSupport = false;
        for (const auto &check : e.checks) {
            hasPrying = hasPrying || QString::fromStdString(check.name).contains(QStringLiteral("alavanca"), Qt::CaseInsensitive);
            hasSupport = hasSupport || QString::fromStdString(check.name).startsWith(QStringLiteral("Apoio:"));
        }
        QVERIFY2(hasPrying && hasSupport, "o caso de teste tem alavanca e verificacao do apoio");
        const QString html = htmlOf({endPlate});
        QVERIFY2(!html.contains(QStringLiteral("não verificados, exceto")), "a frase falsa saiu");
        const int at = html.indexOf(QStringLiteral("Verificações executadas"));
        QVERIFY2(at >= 0, "o capitulo declara o que foi executado");
        const QString scope = html.mid(at, 900);
        QVERIFY2(scope.contains(QStringLiteral("efeito de alavanca")), qPrintable(scope));
        QVERIFY2(scope.contains(QStringLiteral("apoio")), qPrintable(scope));
        // sem chapa de extremidade nem apoio verificado, o texto nao afirma alavanca
        NodeConnection tab = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        tab.id = 2;
        tab.nodeId = 5;
        tab.memberId = 6;
        const QString only = htmlOf({tab});
        const int at2 = only.indexOf(QStringLiteral("Verificações executadas"));
        QVERIFY(at2 >= 0);
        QVERIFY2(!only.mid(at2, only.indexOf(QStringLiteral("</p>"), at2) - at2).contains(QStringLiteral("alavanca")), "sem alavanca executada, nao a declara");
        QVERIFY2(only.contains(QStringLiteral("capacidade de rotação")), "o que fica fora do escopo e declarado");
    }

    // IM-1/IM-2: "nao verificavel" nunca usa a cor de reprovacao; o requerido aparece separado da resistencia
    void im12_unverifiableIsNotPaintedAsFailureAndRequirementIsReported()
    {
        ReportService::Input in;
        in.projectName = QStringLiteral("Cores");
        ReportService::Input::ConnectionEntry entry;
        entry.connection = connection(2, 700.0);   // 2 fileiras tracionadas: mesa do pilar = limite do metodo (nao verificavel)
        entry.forces = forces(1.0, 1.0);
        entry.hasForces = true;
        entry.evaluation = ConnectionService::evaluate(entry.connection, entry.forces, ConnectionService::withoutModel());
        entry.requirementText = QStringLiteral("✖ não atende ao requerido");
        entry.requirementCause = QStringLiteral("Si abaixo do limite de rígida");
        const auto summary = entry.evaluation.summary();
        QVERIFY2(summary.unverifiable > 0 && summary.failed == 0, "caso: nao verificavel sem reprovacao");
        in.connections.push_back(entry);
        ReportService::Options opt;
        Structura::Report::ReportDocument doc;
        ReportService::appendDesignChapters(doc, in, opt, [](const QString &) {});
        const QString html = Structura::Report::toHtml(doc).html;
        const int at = html.indexOf(QStringLiteral("Resumo das ligações"));
        QVERIFY(at >= 0);
        const QString chapter = html.mid(at);
        QVERIFY2(!chapter.contains(QStringLiteral("#fbe1de")) && !chapter.contains(QStringLiteral("#f8dad6")), "sem cor de reprovacao quando nada reprova");
        QVERIFY2(chapter.contains(QStringLiteral("#efe6f6")), "cor propria de nao verificavel (roxo)");
        QVERIFY(chapter.contains(QStringLiteral("Requerido")));
        QVERIFY2(chapter.contains(QStringLiteral("não atende ao requerido")) && chapter.contains(QStringLiteral("Si abaixo do limite de rígida")), "requerido e causa por ligacao");
        QVERIFY2(!chapter.contains(QStringLiteral("não avaliado neste relatório")), "o requerido avaliado nao e declarado como nao avaliado");
    }

    // U2: no relatorio de projeto, tipologia sem modelo mecanico validado nao mostra o "Requerido" (rigidez/classe) nem a sua causa: coluna "—" e a linha do modelo mecanico
    void u2_reportOfUnvalidatedTypologyHasNoRequirementOrStiffness()
    {
        ReportService::Input in;
        in.projectName = QStringLiteral("Sem modelo");
        ReportService::Input::ConnectionEntry entry;
        entry.connection = connection(1, 400.0, NodeConnection::kShearTab);
        entry.forces = forces(1.0, 1.0);
        entry.hasForces = true;
        entry.evaluation = ConnectionService::evaluate(entry.connection, entry.forces, ConnectionService::withoutModel());
        entry.requirementText = QStringLiteral("✖ NAO-DEVE-APARECER-REQUERIDO");
        entry.requirementCause = QStringLiteral("CAUSA-DE-RIGIDEZ-NAO-DEVE-APARECER");
        in.connections.push_back(entry);
        ReportService::Options opt;
        Structura::Report::ReportDocument doc;
        ReportService::appendDesignChapters(doc, in, opt, [](const QString &) {});
        const QString html = Structura::Report::toHtml(doc).html;
        QVERIFY2(!html.contains(QStringLiteral("NAO-DEVE-APARECER")), "o requerido de tipologia sem modelo validado nao entra no relatorio");
        QVERIFY2(html.contains(QStringLiteral("não disponível para esta ligação")), "a linha do modelo mecanico aparece");
    }

    // BL-2: base que atende as verificacoes calculadas sai no relatorio como nao verificavel (ancoragem), nunca como "atende"
    void bl2_reportShowsTheBaseAnchorageAsUnverifiable()
    {
        ReportService::Input in;
        in.projectName = QStringLiteral("Base");
        ReportService::Input::ConnectionEntry entry;
        ConnectionService::BeamInfo column = ConnectionService::BeamInfo();
        column.depth = 300.0;
        column.bf = 150.0;
        column.tw = 7.1;
        column.tf = 10.7;
        column.fy = 345.0;
        column.fu = 450.0;
        entry.connection = ConnectionService::makeDefault(4, column, 250.0, 400.0);
        entry.connection.id = 1;
        entry.forces = ConnectionService::Forces();
        entry.forces.shear = 20.0e3;
        entry.forces.axial = -200.0e3;
        entry.forces.compression = 200.0e3;
        entry.forces.moment = 20.0e6;
        entry.hasForces = true;
        QVERIFY(ConnectionService::propose(entry.connection, entry.forces));
        entry.evaluation = ConnectionService::evaluate(entry.connection, entry.forces, ConnectionService::withoutModel());
        QCOMPARE(entry.evaluation.summary().failed, 0);
        in.connections.push_back(entry);
        ReportService::Options opt;
        Structura::Report::ReportDocument doc;
        ReportService::appendDesignChapters(doc, in, opt, [](const QString &) {});
        const QString html = Structura::Report::toHtml(doc).html;
        const int at = html.indexOf(QStringLiteral("Resumo das ligações"));
        QVERIFY(at >= 0);
        const QString chapter = html.mid(at);
        QVERIFY(chapter.contains(QStringLiteral("Ancoragem dos chumbadores no concreto")));
        QVERIFY2(chapter.contains(QStringLiteral("#efe6f6")), "cor propria de nao verificavel");
        QVERIFY2(chapter.contains(QStringLiteral("NÃO VERIFICÁVEL")), "rotulo de nao verificavel");
        QVERIFY(!entry.evaluation.approved());
    }

    // ---------------------------------------------------------------- I4: relatorio
    void reportCarriesTheComplementaryIdentity()
    {
        ReportService::Input in;
        in.projectName = QStringLiteral("Saneamento");
        ReportService::Input::ConnectionEntry entry;
        entry.connection = connection(1, 700.0);
        entry.forces = forces(20.0, 20.0);
        entry.hasForces = true;
        entry.evaluation = ConnectionService::evaluate(entry.connection, entry.forces, ConnectionService::withoutModel());
        in.connections.push_back(entry);
        ReportService::Options opt;
        Structura::Report::ReportDocument doc;
        ReportService::appendDesignChapters(doc, in, opt, [](const QString &) {});
        const QString html = Structura::Report::toHtml(doc).html;
        QVERIFY(html.contains(QStringLiteral("◇ MÉTODO COMPLEMENTAR — NÃO PARTICIPA DA APROVAÇÃO GLOBAL")));
        QVERIFY(html.contains(QStringLiteral("#4b3fa0")));   // cor propria
        QVERIFY(html.contains(QStringLiteral("Divergência entre metodologias: Camada A (NBR) = ")));
        QVERIFY(!html.contains(QStringLiteral("η informativo")));
        const auto bytes = Structura::Report::writeDocx(doc);
        QVERIFY(bytes.size() > 1000);
        const QByteArray raw(reinterpret_cast<const char *>(bytes.data()), static_cast<qsizetype>(bytes.size()));
        QVERIFY(raw.contains("ECE9FA"));   // preenchimento do estado complementar no DOCX (zip sem compressao)
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestPostA2Sanitation test;
    return QTest::qExec(&test, argc, argv);
}
#include "TestPostA2Sanitation.moc"
