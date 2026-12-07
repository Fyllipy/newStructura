// C0 (Proposta C): estado da ligacao em memoria. Cinco estados distintos, precedencia, vocabulario, "so resistencia" x "indisponivel",
// resistencia e requisito separados e impressao digital das entradas (um teste por tipo de entrada).
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/BaseResistanceService.h"
#include "ui/ConnectionDialog.h"

#include <QtTest/QtTest>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
namespace JE = Structura::Design::JointEngine;

namespace {

ConnectionService::BeamInfo beamInfo(const QString &family = QStringLiteral("W Laminado"))
{
    ConnectionService::BeamInfo b;
    b.fy = 250.0;
    b.fu = 400.0;
    b.name = "IPE300";
    b.family = family;
    b.geometry = {{"d", 300.0}, {"bf", 150.0}, {"tw", 7.1}, {"tf", 10.7}};
    b.depth = 300.0;
    b.bf = 150.0;
    b.tw = 7.1;
    b.tf = 10.7;
    return b;
}

NodeConnection make(int type)
{
    NodeConnection c = ConnectionService::makeDefault(type, beamInfo(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 4;
    c.memberId = 5;
    c.values["supD"] = 260.0;
    c.values["supBf"] = 146.0;
    c.values["supTf"] = 12.7;
    c.values["supTw"] = 7.6;
    c.values["supR"] = 10.0;
    c.values["supFy"] = 250.0;
    c.values["supFu"] = 400.0;
    c.values["supConfirmed"] = 1.0;
    c.values["tRows"] = 1.0;   // 2 fileiras: efeito de alavanca da mesa do pilar ainda nao liberado (NAO VERIFICAVEL)
    return c;
}

ConnectionService::Forces smallForces()
{
    ConnectionService::Forces f;
    f.shear = 20.0e3;
    f.moment = 20.0e6;
    return f;
}

ConnectionService::Forces hugeForces()
{
    ConnectionService::Forces f;
    f.shear = 5.0e6;
    f.moment = 5.0e9;
    return f;
}

StateInputs inputsWith(const ConnectionService::MemberLookup &lookup, std::optional<ConnectionService::Forces> forces, double young = 200000.0)
{
    StateInputs in;
    in.context.lookup = lookup;
    in.forces = forces;
    in.youngMPa = young;
    return in;
}

StateContext baseContext()
{
    StateContext c;
    MemberStamp beam;
    beam.memberId = 5;
    beam.section = QStringLiteral("IPE300 d=300");
    beam.material = QStringLiteral("Aco");
    beam.youngMPa = 200000.0;
    beam.fy = 250.0;
    beam.fu = 400.0;
    beam.steelName = QStringLiteral("MR250");
    beam.lengthMm = 6000.0;
    MemberStamp col = beam;
    col.memberId = 9;
    col.section = QStringLiteral("HE260 d=260");
    col.lengthMm = 3500.0;
    c.members = {beam, col};
    c.storeyMembers = {col};
    c.structuralSystem = 1;
    c.bracingCondition = 2;
    c.defaultSteel = QStringLiteral("MR250");
    c.defaultSteelDeclared = true;
    c.analysisFingerprint = QStringLiteral("AAA");
    c.lookup = ConnectionService::withoutModel();
    return c;
}

} // namespace

class TestConnectionState : public QObject
{
    Q_OBJECT

private slots:
    // J3: o dialogo de verificacao rapida (alcancavel pelo gerenciador, botao "calculadora") tambem diz a causa, nao "DADOS INSUFICIENTES"
    void calculatorDialogVerdictNamesTheCause()
    {
        namespace D = Structura::Design::Connections;
        using Dlg = Structura::UI::ConnectionDialog;
        const auto missing = D::unverifiableCheck("Parafusos", "6.3", "Falta informar: diâmetro do parafuso (aba Geometria).");
        const auto invalid = D::unverifiableCheck("Solda", "6.2", "A espessura deve ser maior que zero.");
        const auto limit = D::unverifiableCheck("Chapa", "x", "A metodologia aprovada não cobre esta configuração.");
        const QString m = Dlg::incompleteVerdictText({missing}), i = Dlg::incompleteVerdictText({invalid}), l = Dlg::incompleteVerdictText({limit});
        QVERIFY2(m.contains(QStringLiteral("FALTA INFORMAR")) && m.contains(QStringLiteral("diâmetro do parafuso")), qPrintable(m));
        QVERIFY2(i.contains(QStringLiteral("DADO INVÁLIDO")), qPrintable(i));
        QVERIFY2(l.contains(QStringLiteral("LIMITE DO MÉTODO")), qPrintable(l));
        for (const QString &t : {m, i, l})
            QVERIFY2(!t.contains(QStringLiteral("DADOS INSUFICIENTES")), qPrintable(t));
        QVERIFY(Dlg::incompleteVerdictText({}).contains(QStringLiteral("NENHUMA VERIFICAÇÃO EXECUTADA")));
    }

    // I3: o rotulo do selo vem do CODIGO da causa, nao do texto: FALTA INFORMAR (+ item), DADO INVALIDO, LIMITE DO METODO; o que aciona o botao e o codigo
    void unverifiableLabelFollowsTheCauseCode()
    {
        using UC = ConnectionService::UnverifiableCause;
        ConnectionState st;
        st.resistance = ResistanceStatus::Unverifiable;
        st.category = QStringLiteral("DADOS AUSENTES +1");
        st.unverifiableCause = UC::MissingInput;
        st.missingItem = QStringLiteral("Espessura da chapa (aba Geometria)");
        st.dataMissing = true;
        QCOMPARE(ConnectionStateService::unverifiableLabel(st), QStringLiteral("FALTA INFORMAR: Espessura da chapa (aba Geometria) +1"));
        st.unverifiableCause = UC::InvalidInput;
        st.missingItem.clear();
        QCOMPARE(ConnectionStateService::unverifiableLabel(st), QStringLiteral("DADO INVÁLIDO +1"));
        st.unverifiableCause = UC::MethodLimit;
        st.dataMissing = false;
        st.category = QStringLiteral("LIMITE DO MÉTODO");
        QCOMPARE(ConnectionStateService::unverifiableLabel(st), QStringLiteral("LIMITE DO MÉTODO"));
        st.unverifiableCause = UC::Other;
        st.category = QStringLiteral("PERFIL INCOMPATÍVEL");
        QCOMPARE(ConnectionStateService::unverifiableLabel(st), QStringLiteral("PERFIL INCOMPATÍVEL"));
    }

    void fiveDistinctStates()
    {
        const auto lookup = ConnectionService::withoutModel();
        const auto passes = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(lookup, smallForces()));
        QVERIFY2(passes.resistance == ResistanceStatus::Passes, qPrintable(passes.category + " | " + passes.cause));
        const auto fails = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(lookup, hugeForces()));
        QCOMPARE(fails.resistance, ResistanceStatus::Fails);
        // perfil U na viga: nao verificavel, com a categoria real
        auto channel = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 5) {
                return std::nullopt;
            }
            auto b = beamInfo(QStringLiteral("U"));
            return b;
        };
        const auto unv = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(channel, smallForces()));
        QCOMPARE(unv.resistance, ResistanceStatus::Unverifiable);
        QVERIFY2(unv.category.contains(QStringLiteral("PERFIL INCOMPATÍVEL")), qPrintable(unv.category));
        QVERIFY(!unv.cause.isEmpty());
        QVERIFY(!unv.dataMissing);
        // sem esforcos: nao calculada
        const auto notRun = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(lookup, std::nullopt));
        QCOMPARE(notRun.resistance, ResistanceStatus::NotRun);
        // desatualizada: o aco do projeto mudou depois do calculo
        auto ctx = baseContext();
        auto in = inputsWith(lookup, smallForces());
        in.context = ctx;
        auto state = ConnectionStateService::compute(make(NodeConnection::kEndPlate), in);
        QCOMPARE(state.freshness, Freshness::Current);
        ctx.members[0].fy = 345.0;
        QCOMPARE(ConnectionStateService::freshness(state, make(NodeConnection::kEndPlate), ctx), Freshness::Stale);
        // as palavras sao diferentes entre si (nunca so cor)
        QStringList words;
        for (const auto &s : {passes, fails, unv, notRun}) {
            words << ConnectionStateService::resistanceText(s);
        }
        QCOMPARE(words.removeDuplicates(), 0);
        QVERIFY(ConnectionStateService::freshnessText(Freshness::Stale).contains(QStringLiteral("desatualizada")));
    }

    // X1: a versao do calculo passou a 2 (bloco de cisalhamento por todos os caminhos, Cts pela 6.5.6): o estado salvo com a versao 1 fica DESATUALIZADO (a ficha e o
    // gerenciador sinalizam que o resultado mudou por mudanca de metodo); com a versao 2 continua atual.
    void stateSavedWithTheOldMethodVersionIsStale()
    {
        NodeConnection n;
        n.id = 1; n.type = NodeConnection::kShearTab;
        StateContext ctx;
        QCOMPARE(ctx.engineVersion, QStringLiteral("2"));
        ConnectionState saved;
        saved.fingerprint = ConnectionStateService::fingerprint(n, ctx);
        QVERIFY(ConnectionStateService::freshness(saved, n, ctx) == Freshness::Current);
        StateContext old = ctx;
        old.engineVersion = QStringLiteral("1");
        saved.fingerprint = ConnectionStateService::fingerprint(n, old);
        QVERIFY(ConnectionStateService::freshness(saved, n, ctx) == Freshness::Stale);
    }

    // X2(b): grau de parafuso ausente ou desconhecido NAO cai mais em A325: a ligacao fica NAO VERIFICAVEL (FALTA INFORMAR / DADO INVALIDO) e nenhuma verificacao
    // numerica e executada; com grau valido o calculo e o de sempre. Vale para as tipologias que usam o grau (cisalhamento, cantoneira dupla, gusset, emenda, chapa de topo).
    void unknownBoltGradeIsNotAssumedA325()
    {
        for (const int type : {NodeConnection::kShearTab, NodeConnection::kDoubleAngle, NodeConnection::kGusset, NodeConnection::kSplice, NodeConnection::kEndPlate}) {
            NodeConnection c = make(type);
            const auto good = ConnectionService::evaluate(c, smallForces(), ConnectionService::withoutModel());
            QVERIFY2(!good.checks.empty() && good.checks[0].name != "Grau do parafuso", qPrintable(QStringLiteral("tipologia %1").arg(type)));
            for (const QString &bad : {QString(), QStringLiteral("ASTM A325"), QStringLiteral("grau xyz")}) {
                c.grade = bad;
                const auto e = ConnectionService::evaluate(c, smallForces(), ConnectionService::withoutModel());
                const Structura::Design::Connections::Check *grade = nullptr;
                for (const auto &chk : e.checks) {
                    QVERIFY2(chk.name == "Grau do parafuso" || chk.status != Structura::Design::Connections::CheckStatus::Evaluated || chk.name.find("Forca minima") == 0
                                 || chk.name.find("Geometria") == 0,
                             qPrintable(QStringLiteral("tipologia %1: %2 foi calculada sem grau").arg(type).arg(QString::fromStdString(chk.name))));
                    if (chk.name == "Grau do parafuso") { grade = &chk; }
                }
                if (!grade && !e.checks.empty() && e.checks.front().name.find("Geometria") == 0) { continue; }   // o dominio da geometria padrao vem antes
                QVERIFY2(grade, qPrintable(QStringLiteral("tipologia %1").arg(type)));
                QVERIFY(grade->status == Structura::Design::Connections::CheckStatus::Unverifiable);
                QVERIFY2(grade->reason.find(bad.isEmpty() ? "FALTA INFORMAR" : "DADO INVÁLIDO") != std::string::npos, grade->reason.c_str());
                QVERIFY(!e.approved());
            }
        }
    }

    // X2(a): "Premissas adotadas" (ficha e memorial): o que o usuario nao informou. Aco 250/400 MPa so aparece enquanto o valor padrao nao foi alterado; a borda da alma
    // derivada traz o valor (a - folga); o memorial repete o bloco.
    void assumedPremisesListWhatTheUserDidNotInform()
    {
        NodeConnection c = make(NodeConnection::kShearTab);
        c.values["a"] = 60.0;
        c.values["setback"] = 12.0;
        c.values["plateFy"] = 250.0; c.values["plateFu"] = 400.0;
        c.values["webFy"] = 355.0; c.values["webFu"] = 510.0;
        const QStringList list = ConnectionService::assumedPremises(c);
        const QString all = list.join(QLatin1Char('\n'));
        QVERIFY2(all.contains(QStringLiteral("Furos padrão")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("Cts = 1,0")) && all.contains(QStringLiteral("0,5")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("a − folga = 48.0 mm")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("250/400")) && all.contains(QStringLiteral("plateFy")), qPrintable(all));
        QVERIFY2(!all.contains(QStringLiteral("webFy")), "aco da alma foi informado: nao e premissa");
        c.values["plateFy"] = 355.0; c.values["plateFu"] = 490.0;
        QVERIFY(!ConnectionService::assumedPremises(c).join(QLatin1Char(' ')).contains(QStringLiteral("plateFy")));
        const auto eval = ConnectionService::evaluate(c, smallForces(), ConnectionService::withoutModel());
        const QString memorial = ConnectionService::memorialText(c, std::optional<ConnectionService::Forces>(smallForces()), eval, ConnectionService::RequirementVerdict::NotCalculated);
        QVERIFY2(memorial.contains(QStringLiteral("PREMISSAS ADOTADAS")) && memorial.contains(QStringLiteral("Furos padrão")), qPrintable(memorial.left(600)));
    }

    // X3(d): aproveitamento separado em resistencia (esforcos) e detalhamento (regras geometricas): um espacamento minimo violado NAO vira "aproveitamento da resistencia".
    void utilizationSeparatesResistanceFromDetailing()
    {
        ConnectionService::Evaluation e;
        Structura::Design::Connections::Check res, det;
        res.name = "Cisalhamento do parafuso"; res.demand = 50.0; res.resistance = 100.0;
        det.name = "Espacamento minimo entre furos"; det.minimumRule = true; det.demand = 60.0; det.resistance = 70.0;   // adotado 60 < minimo 70: razao 1,167
        e.checks = {res, det};
        const auto split = ConnectionService::splitUtilization(e);
        QCOMPARE(split.resistanceGoverning, QStringLiteral("Cisalhamento do parafuso"));
        QVERIFY(std::abs(split.resistanceEta - 0.5) < 1e-9);
        QCOMPARE(split.detailingGoverning, QStringLiteral("Espacamento minimo entre furos"));
        QVERIFY(split.detailingEta > 1.16 && split.detailingEta < 1.17);
    }

    void methodLimitIsNotCalledMissingData()
    {
        NodeConnection c = make(NodeConnection::kEndPlate);
        c.values["tRows"] = 2.0;
        const auto state = ConnectionStateService::compute(c, inputsWith(ConnectionService::withoutModel(), smallForces()));
        QCOMPARE(state.resistance, ResistanceStatus::Unverifiable);
        QVERIFY2(state.category.contains(QStringLiteral("LIMITE DO MÉTODO")), qPrintable(state.category));
        QVERIFY(!state.dataMissing);
        QVERIFY(!ConnectionStateService::unverifiableLabel(state).contains(QStringLiteral("DADOS INSUFICIENTES")));
    }

    void failedWithUnverifiableShowsBoth()
    {
        // reprovada (esforco enorme) e tambem com verificacao nao verificavel (espessura da mesa ausente no modelo/valores)
        NodeConnection c = make(NodeConnection::kEndPlate);
        c.values["supFy"] = 0.0;   // aco do apoio nao informado: parte da ligacao nao e verificavel
        const auto state = ConnectionStateService::compute(c, inputsWith(ConnectionService::withoutModel(), hugeForces()));
        if (state.resistance == ResistanceStatus::Fails) {
            QVERIFY2(state.unverifiableCount > 0, "reprovada que tambem tem nao verificaveis deve mostrar as duas coisas");
            QVERIFY(ConnectionStateService::resistanceText(state).contains(QStringLiteral("não verificáve")));
        } else {
            QVERIFY2(state.resistance == ResistanceStatus::Unverifiable, "sem reprovacao, e nao verificavel");
        }
    }

    void insufficientDataWordingOnlyForMissingData()
    {
        auto channel = [](int memberId) -> std::optional<ConnectionService::BeamInfo> { return memberId == 5 ? std::optional(beamInfo(QStringLiteral("U"))) : std::nullopt; };
        const auto profile = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(channel, smallForces()));
        QVERIFY2(!ConnectionStateService::unverifiableLabel(profile).contains(QStringLiteral("DADOS INSUFICIENTES")), qPrintable(ConnectionStateService::unverifiableLabel(profile)));
        // aco do modelo ausente: dado ausente
        auto noSteel = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 5) {
                return std::nullopt;
            }
            auto b = beamInfo();
            b.fy = 0.0;
            b.fu = 0.0;
            return b;
        };
        const auto missing = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(noSteel, smallForces()));
        if (missing.resistance == ResistanceStatus::Unverifiable && missing.dataMissing) {
            QCOMPARE(missing.unverifiableCause, ConnectionService::UnverifiableCause::MissingInput);
            QVERIFY2(ConnectionStateService::unverifiableLabel(missing).startsWith(QStringLiteral("FALTA INFORMAR")), qPrintable(ConnectionStateService::unverifiableLabel(missing)));
            QVERIFY(!ConnectionStateService::unverifiableLabel(missing).contains(QStringLiteral("DADOS INSUFICIENTES")));
        }
        // o statusText do servico de ligacoes concorda com o estado
        const auto evalProfile = ConnectionService::evaluate(make(NodeConnection::kEndPlate), smallForces(), channel);
        QVERIFY2(!evalProfile.statusText().contains(QStringLiteral("DADOS INSUFICIENTES")), qPrintable(evalProfile.statusText()));
        QVERIFY2(evalProfile.statusText().contains(QStringLiteral("PERFIL INCOMPATÍVEL")), qPrintable(evalProfile.statusText()));
    }

    void resistanceOnlyIsNotUnavailable()
    {
        const auto lookup = ConnectionService::withoutModel();
        const auto tStub = ConnectionStateService::compute(make(143), inputsWith(lookup, smallForces()));
        QCOMPARE(tStub.mechanical, MechanicalStatus::ResistanceOnly);
        const auto tab = ConnectionStateService::compute(make(NodeConnection::kShearTab), inputsWith(lookup, smallForces()));
        QCOMPARE(tab.mechanical, MechanicalStatus::Unavailable);
        QVERIFY(ConnectionStateService::mechanicalText(tStub) != ConnectionStateService::mechanicalText(tab));
        QVERIFY(ConnectionStateService::mechanicalText(tStub).contains(QStringLiteral("só resistência")));
        QVERIFY(ConnectionStateService::mechanicalText(tab).contains(QStringLiteral("indisponível")));
        auto in = inputsWith(lookup, smallForces());
        in.withMechanical = false;
        QCOMPARE(ConnectionStateService::compute(make(143), in).mechanical, MechanicalStatus::NotComputed);
        const auto noYoung = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(lookup, smallForces(), 0.0));
        QCOMPARE(noYoung.mechanical, MechanicalStatus::Unavailable);   // sem E nao ha resposta (nada e presumido)
    }

    // N1: o Mj,Rd da base com tracao NAO e liberado ao usuario (12 de 19 pontos do PBE contra a seguranca): estado em TODO o dominio = ⊘ LIMITE DO METODO, sem numero
    void baseMjRdWithTensionIsNotReleasedToUser()
    {
        const auto lookup = ConnectionService::withoutModel();
        auto base = make(4);
        base.values["colBf"] = 150.0;
        base.values["anchors"] = 4.0;
        base.values["anchorsPerRow"] = 2.0;
        base.values["groutT"] = 30.0;
        base.values["nutHeight"] = 20.0;
        base.values["anchorEmbed"] = 400.0;
        ConnectionService::Forces f;
        ConnectionService::ForceCase fc;
        fc.name = QStringLiteral("C1");
        fc.axial = 0.0;
        fc.moment = 60.0e6;
        f.cases = {fc};
        f.axial = fc.axial;
        f.moment = fc.moment;
        QVERIFY(!BaseResistanceService::releasedToUser);   // padrao desligado
        const auto off = ConnectionStateService::compute(base, inputsWith(lookup, f));
        QCOMPARE(off.baseMjRdKnm, 0.0);
        QCOMPARE(off.baseMjRdCause, ConnectionService::UnverifiableCause::MethodLimit);
        QVERIFY2(off.baseMjRdNote.contains(QStringLiteral("NÃO liberado")) && off.baseMjRdNote.contains(QStringLiteral("12 de 19")), qPrintable(off.baseMjRdNote));
        QCOMPARE(off.sjIniKnm, 0.0);
        QVERIFY(off.mechanical != MechanicalStatus::StiffnessOnly && off.mechanical != MechanicalStatus::Curve);
        // dado ausente e 3 por fileira tambem ficam ⊘ pelo mesmo ponto de controle
        auto three = base;
        three.values["anchorsPerRow"] = 3.0;
        QCOMPARE(ConnectionStateService::compute(three, inputsWith(lookup, f)).baseMjRdCause, ConnectionService::UnverifiableCause::MethodLimit);
        // a funcao continua intacta: religada SO neste escopo, o calculo anterior reaparece (K2)
        struct Scope { Scope() { BaseResistanceService::releasedToUser = true; } ~Scope() { BaseResistanceService::releasedToUser = false; } } scope;
        const auto ok = ConnectionStateService::compute(base, inputsWith(lookup, f));
        QVERIFY2(ok.baseMjRdKnm > 0.0, qPrintable(ok.baseMjRdNote));
        QCOMPARE(ok.baseMjRdCause, ConnectionService::UnverifiableCause::None);
        QCOMPARE(ok.sjIniKnm, 0.0);   // Sj,ini com tracao: desligado em qualquer caso
        QVERIFY(ok.baseMjRdNote.contains(QStringLiteral("complementar")));
        const auto limited = ConnectionStateService::compute(three, inputsWith(lookup, f));
        QCOMPARE(limited.baseMjRdCause, ConnectionService::UnverifiableCause::MethodLimit);
        QVERIFY2(limited.baseMjRdNote.contains(QStringLiteral("3 chumbadores")), qPrintable(limited.baseMjRdNote));
        auto missing = base;
        missing.values["groutT"] = 0.0;
        const auto noGrout = ConnectionStateService::compute(missing, inputsWith(lookup, f));
        QCOMPARE(noGrout.baseMjRdCause, ConnectionService::UnverifiableCause::MissingInput);
    }

    // K3(b): inclinacao da viga pelo no, funcao pura (a mesma que MainWindow::connectionModelSkew usa)
    void modelSkewFromAxesBehaves()
    {
        using Axes = std::array<std::array<double, 3>, 3>;
        const Axes straight {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};   // apoio: x, y, z locais
        // viga na direcao do eixo y do apoio: banzo reto (0 grau)
        QCOMPARE(*ConnectionService::modelSkewDegrees(1, 2, std::array<double, 3> {0, 3, 0}, straight), 0.0);
        // viga a 30 graus de y no plano xy: banzo inclinado
        const double a = 30.0 * 3.14159265358979 / 180.0;
        QVERIFY(std::abs(*ConnectionService::modelSkewDegrees(1, 2, std::array<double, 3> {std::sin(a), std::cos(a), 0}, straight) - 30.0) < 1e-9);
        // o eixo escolhido e o que mais se alinha (z): viga em z com pequeno desvio em x
        QVERIFY(std::abs(*ConnectionService::modelSkewDegrees(1, 2, std::array<double, 3> {std::sin(a), 0, std::cos(a)}, straight) - 30.0) < 1e-9);
        // barras colineares (viga ao longo de x do apoio): perpendicular a y e a z: 90 graus
        QVERIFY(std::abs(*ConnectionService::modelSkewDegrees(1, 2, std::array<double, 3> {5, 0, 0}, straight) - 90.0) < 1e-9);
        // sem apoio, apoio igual a viga, sem eixos ou eixo nulo: nada (nunca um valor presumido)
        QVERIFY(!ConnectionService::modelSkewDegrees(1, 0, std::array<double, 3> {0, 1, 0}, straight));
        QVERIFY(!ConnectionService::modelSkewDegrees(1, 1, std::array<double, 3> {0, 1, 0}, straight));
        QVERIFY(!ConnectionService::modelSkewDegrees(1, 2, std::nullopt, straight));
        QVERIFY(!ConnectionService::modelSkewDegrees(1, 2, std::array<double, 3> {0, 1, 0}, std::nullopt));
        QVERIFY(!ConnectionService::modelSkewDegrees(1, 2, std::array<double, 3> {0, 0, 0}, straight));
    }

    void resistanceAndRequirementAreNeverMerged()
    {
        const auto lookup = ConnectionService::withoutModel();
        auto in = inputsWith(lookup, smallForces());
        in.requirement = [](const ConnectionMechanicalBoth &) {
            JE::DirectionalComparison d;
            d.overall = JE::ComparisonOutcome::DoesNotMeet;
            d.summary = "nao atende ao requerido";
            return std::optional<JE::DirectionalComparison>(d);
        };
        const auto state = ConnectionStateService::compute(make(NodeConnection::kEndPlate), in);
        QCOMPARE(state.resistance, ResistanceStatus::Passes);
        QCOMPARE(state.requirement, RequirementStatus::DoesNotMeet);
        QVERIFY2(!state.fullyApproved(), "atende a resistencia mas nao ao requerido: nunca aprovada");
        const QString overall = ConnectionStateService::overallText(state);
        QVERIFY2(!overall.contains(QStringLiteral("aprovada")) && !overall.startsWith(QStringLiteral("✔")), qPrintable(overall));
        QVERIFY(overall.contains(QStringLiteral("requerido")));
    }

    void fingerprintChangesWithEachInput()
    {
        const NodeConnection c = make(NodeConnection::kEndPlate);
        const StateContext base = baseContext();
        const QString reference = ConnectionStateService::fingerprint(c, base);
        QCOMPARE(ConnectionStateService::fingerprint(c, base), reference);   // determinista
        struct Mut {
            const char *name;
            std::function<void(NodeConnection &, StateContext &)> apply;
        };
        const std::vector<Mut> mutations = {
            {"geometria da ligacao", [](NodeConnection &n, StateContext &) { n.values["plateT"] = n.values.value("plateT") + 1.0; }},
            {"aco da ligacao", [](NodeConnection &n, StateContext &) { n.values["plateFy"] = n.values.value("plateFy") + 10.0; }},
            {"tipo", [](NodeConnection &n, StateContext &) { n.type = NodeConnection::kShearTab; }},
            {"classe do parafuso", [](NodeConnection &n, StateContext &) { n.grade = n.grade + QStringLiteral("x"); }},
            {"secao da viga", [](NodeConnection &, StateContext &x) { x.members[0].section = QStringLiteral("IPE330"); }},
            {"material da viga", [](NodeConnection &, StateContext &x) { x.members[0].material = QStringLiteral("Outro"); }},
            {"modulo de elasticidade", [](NodeConnection &, StateContext &x) { x.members[0].youngMPa = 210000.0; }},
            {"fy da barra", [](NodeConnection &, StateContext &x) { x.members[0].fy = 345.0; }},
            {"fu da barra", [](NodeConnection &, StateContext &x) { x.members[0].fu = 450.0; }},
            {"aco da barra (nome)", [](NodeConnection &, StateContext &x) { x.members[0].steelName = QStringLiteral("ASTM A572 Gr.50"); }},
            {"secao do apoio", [](NodeConnection &, StateContext &x) { x.members[1].section = QStringLiteral("HE280"); }},
            {"comprimento da viga", [](NodeConnection &, StateContext &x) { x.members[0].lengthMm = 7000.0; }},
            {"comprimento do pilar", [](NodeConnection &, StateContext &x) { x.members[1].lengthMm = 4000.0; }},
            {"continuidade do apoio", [](NodeConnection &, StateContext &x) { x.members[1].continuousAtNode = true; }},
            {"inclinacao", [](NodeConnection &, StateContext &x) { x.members[0].skewDeg = 15.0; }},
            {"posicao do apoio", [](NodeConnection &n, StateContext &) { n.values["supOffset"] = 130.0; }},
            {"barra do andar (Kv/Kp)", [](NodeConnection &, StateContext &x) { x.storeyMembers[0].section = QStringLiteral("HE300"); }},
            {"nova barra do andar (Kv/Kp)", [](NodeConnection &, StateContext &x) { x.storeyMembers.push_back(x.storeyMembers[0]); x.storeyMembers.back().memberId = 77; }},
            {"outra ligacao do no", [](NodeConnection &, StateContext &x) { NodeConnection o = make(NodeConnection::kShearTab); o.id = 2; x.sameNode.push_back(o); }},
            {"sistema estrutural", [](NodeConnection &, StateContext &x) { x.structuralSystem = 2; }},
            {"contraventamento", [](NodeConnection &, StateContext &x) { x.bracingCondition = 1; }},
            {"aco padrao do projeto", [](NodeConnection &, StateContext &x) { x.defaultSteel = QStringLiteral("ASTM A36"); }},
            {"aco padrao declarado", [](NodeConnection &, StateContext &x) { x.defaultSteelDeclared = false; }},
            {"esforcos da analise", [](NodeConnection &, StateContext &x) { x.analysisFingerprint = QStringLiteral("BBB"); }},
            {"norma", [](NodeConnection &, StateContext &x) { x.standardEdition = QStringLiteral("NBR 8800:2008"); }},
            {"versao do motor", [](NodeConnection &, StateContext &x) { x.engineVersion = QStringLiteral("3"); }},
            {"divergencia com o modelo", [](NodeConnection &, StateContext &x) {
                 x.lookup = [](int memberId) -> std::optional<ConnectionService::BeamInfo> { return memberId == 5 ? std::optional(beamInfo()) : std::nullopt; };
             }},
        };
        for (const auto &m : mutations) {
            NodeConnection n = c;
            StateContext x = base;
            m.apply(n, x);
            QVERIFY2(ConnectionStateService::fingerprint(n, x) != reference, m.name);
        }
    }

    void otherConnectionsOfTheNodeInvalidateThisOne()
    {
        const NodeConnection c = make(NodeConnection::kEndPlate);
        StateContext x = baseContext();
        NodeConnection other = make(NodeConnection::kShearTab);
        other.id = 2;
        x.sameNode = {other};
        auto state = ConnectionStateService::compute(c, [&] {
            auto in = inputsWith(ConnectionService::withoutModel(), smallForces());
            in.context = x;
            return in;
        }());
        QCOMPARE(state.freshness, Freshness::Current);
        x.sameNode[0].values["tp"] = 99.0;   // a outra ligacao do no mudou: esta fica desatualizada
        QCOMPARE(ConnectionStateService::freshness(state, c, x), Freshness::Stale);
    }

    // CO1: o glifo 3D e a lista concordam em todos os estados; nunca verde sem atender aos dois eixos, nunca vermelho para nao verificavel
    void glyphAndListAgreeInEveryState()
    {
        auto make1 = [](ResistanceStatus r, RequirementStatus q, Freshness f, double eta) {
            ConnectionState s;
            s.resistance = r;
            s.requirement = q;
            s.freshness = f;
            s.eta = eta;
            s.fingerprint = QStringLiteral("x");
            return s;
        };
        const auto good = make1(ResistanceStatus::Passes, RequirementStatus::Meets, Freshness::Current, 0.5);
        QVERIFY(ConnectionStateService::glyphValue(good) > 0.0 && ConnectionStateService::glyphValue(good) <= 0.7);   // verde
        QCOMPARE(ConnectionStateService::glyphSymbol(good), QStringLiteral("✔"));
        const auto onlyResistance = make1(ResistanceStatus::Passes, RequirementStatus::DoesNotMeet, Freshness::Current, 0.5);
        QVERIFY2(ConnectionStateService::glyphValue(onlyResistance) > 0.7 && ConnectionStateService::glyphValue(onlyResistance) <= 1.0, "ambar: nunca verde");
        QVERIFY(ConnectionStateService::glyphSymbol(onlyResistance) != QStringLiteral("✔"));
        QVERIFY(ConnectionStateService::glyphValue(make1(ResistanceStatus::Passes, RequirementStatus::Indeterminate, Freshness::Current, 0.5)) < 0.0);   // marca propria
        const auto fails = make1(ResistanceStatus::Fails, RequirementStatus::Meets, Freshness::Current, 1.4);
        QVERIFY(ConnectionStateService::glyphValue(fails) > 1.0);   // vermelho so para reprovada
        QCOMPARE(ConnectionStateService::glyphSymbol(fails), QStringLiteral("✖"));
        const auto unv = make1(ResistanceStatus::Unverifiable, RequirementStatus::NotAssessed, Freshness::Current, 0.0);
        QVERIFY(ConnectionStateService::glyphValue(unv) < 0.0);   // cor propria (roxo), nunca vermelho
        QCOMPARE(ConnectionStateService::glyphSymbol(unv), QStringLiteral("⊘"));
        const auto stale = make1(ResistanceStatus::Passes, RequirementStatus::Meets, Freshness::Stale, 0.5);
        QCOMPARE(ConnectionStateService::glyphValue(stale), 0.0);   // azul = desatualizada
        QCOMPARE(ConnectionStateService::glyphSymbol(stale), QStringLiteral("⟳"));
        QVERIFY(ConnectionStateService::glyphValue(make1(ResistanceStatus::NotRun, RequirementStatus::NotAssessed, Freshness::Current, 0.0)) < 0.0);
        // lista e glifo: texto "atende" na resistencia com glifo verde so se o requerido tambem atende
        for (const auto &s : {good, onlyResistance, fails, unv, stale}) {
            const bool green = ConnectionStateService::glyphValue(s) > 0.0 && ConnectionStateService::glyphValue(s) <= 0.7;
            QCOMPARE(green, ConnectionStateService::glyphSymbol(s) == QStringLiteral("✔"));
        }
    }

    // Decisao 1 (proposta A): requerido e resposta mecanica "nao calculado" nunca deixam o 3D verde nem a ligacao "aprovada".
    void notCalculatedRequirementIsNeverGreenNorApproved()
    {
        ConnectionState s;
        s.resistance = ResistanceStatus::Passes;
        s.requirement = RequirementStatus::NotAssessed;
        s.mechanical = MechanicalStatus::NotComputed;
        s.freshness = Freshness::Current;
        s.fingerprint = QStringLiteral("x");
        s.eta = 0.4;
        QVERIFY2(ConnectionStateService::glyphValue(s) < 0.0, "requerido nao calculado: cor propria (cinza), nunca verde");
        QCOMPARE(ConnectionStateService::glyphSymbol(s), QStringLiteral("○"));
        QVERIFY(!s.fullyApproved());
        QVERIFY(!ConnectionStateService::overallText(s).startsWith(QStringLiteral("✔")));
        QVERIFY(ConnectionStateService::requirementText(s).contains(QStringLiteral("não calculado")));
        QVERIFY(ConnectionStateService::mechanicalText(s).contains(QStringLiteral("não calculad")));
    }

    // Decisao 3: legenda do 3D com cor, simbolo e palavra (nunca so cor)
    void legendHasColorSymbolAndWordForEachGlyphState()
    {
        const QString html = ConnectionStateService::legendHtml();
        struct Row {
            const char *color;
            const char *symbol;
            const char *word;
        };
        for (const Row &row : {Row {"verde", "✔", "atende"}, Row {"âmbar", "▲", "requerido"}, Row {"vermelho", "✖", "reprova"}, Row {"roxo", "⊘", "não verificável"}, Row {"cinza", "○", "não calculado"}, Row {"azul", "⟳", "desatualizada"}}) {
            QVERIFY2(html.contains(QString::fromUtf8(row.color)) && html.contains(QString::fromUtf8(row.symbol)) && html.contains(QString::fromUtf8(row.word)), row.word);
        }
        // as cores da legenda sao as do glifo (ConnectionSolids::color): verde, ambar, vermelho e azul (sem resultado)
        for (const char *hex : {"#3caa5a", "#e6b428", "#cd3232", "#8c5ab4", "#96a0b0", "#4678be"}) {
            QVERIFY2(html.contains(QString::fromLatin1(hex), Qt::CaseInsensitive), hex);
        }
    }

    // G2: o memorial dizia "RESULTADO DA LIGACAO: APROVADA" com o requerido nao atendido. Resistencia e requerido sao linhas separadas; "aprovada" so com os dois.
    void memorialSeparatesResistanceAndRequirement()
    {
        NodeConnection c = make(NodeConnection::kEndPlate);
        ConnectionService::Forces f = smallForces();
        const auto eval = ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
        QVERIFY(eval.approved());
        using RV = ConnectionService::RequirementVerdict;
        const QString doesNot = ConnectionService::memorialText(c, std::optional<ConnectionService::Forces>(f), eval, RV::DoesNotMeet);
        QVERIFY2(doesNot.contains(QStringLiteral("RESISTÊNCIA")) && doesNot.contains(QStringLiteral("COMPORTAMENTO REQUERIDO")) && doesNot.contains(QStringLiteral("NÃO atende")), qPrintable(doesNot));
        QVERIFY2(doesNot.contains(QStringLiteral("NÃO APROVADA")), qPrintable(doesNot));
        // A6: o eixo da resistencia diz "ATENDE"; "APROVADA" so aparece na SITUACAO GERAL
        QVERIFY2(doesNot.contains(QStringLiteral("RESISTÊNCIA (NBR 8800:2024): ATENDE")), qPrintable(doesNot));
        for (const QString &line : doesNot.split(QChar(10))) {
            if (line.contains(QStringLiteral("APROVADA")) && !line.startsWith(QStringLiteral("SITUAÇÃO GERAL"))) {
                QFAIL(qPrintable(QStringLiteral("APROVADA fora da situacao geral: ") + line));
            }
        }
        QVERIFY2(!doesNot.contains(QStringLiteral("RESULTADO DA LIGAÇÃO: APROVADA")) && !doesNot.contains(QStringLiteral("SITUAÇÃO GERAL: APROVADA")), "nunca aprovada sem o requerido");
        const QString notCalculated = ConnectionService::memorialText(c, std::optional<ConnectionService::Forces>(f), eval);
        QVERIFY2(notCalculated.contains(QStringLiteral("não calculado")) && notCalculated.contains(QStringLiteral("NÃO APROVADA")), qPrintable(notCalculated));
        QVERIFY(!notCalculated.contains(QStringLiteral("SITUAÇÃO GERAL: APROVADA")));
        const QString both = ConnectionService::memorialText(c, std::optional<ConnectionService::Forces>(f), eval, RV::Meets);
        QVERIFY2(both.contains(QStringLiteral("SITUAÇÃO GERAL: APROVADA")), qPrintable(both));
        // V, N e M no memorial (item 10)
        QVERIFY2(both.contains(QStringLiteral("V = ")) && both.contains(QStringLiteral("N = ")) && both.contains(QStringLiteral("M = ")), qPrintable(both));
        // resistencia reprovada: nunca aprovada, mesmo com o requerido atendido
        const auto failing = ConnectionService::evaluate(c, hugeForces(), ConnectionService::withoutModel());
        const QString failed = ConnectionService::memorialText(c, std::optional<ConnectionService::Forces>(hugeForces()), failing, RV::Meets);
        QVERIFY2(failed.contains(QStringLiteral("NÃO APROVADA")) && !failed.contains(QStringLiteral("SITUAÇÃO GERAL: APROVADA")), qPrintable(failed));
    }

    // U2: memorial de tipologia sem modelo mecanico validado: so resistencia; sem "COMPORTAMENTO REQUERIDO"; a situacao e a da RESISTENCIA (nunca "NAO APROVADA" so por faltar o requerido)
    void memorialOfUnvalidatedTypologyIsResistanceOnly()
    {
        NodeConnection c = make(NodeConnection::kShearTab);
        ConnectionService::Forces f = smallForces();
        const auto eval = ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
        QVERIFY(eval.approved());
        const QString text = ConnectionService::memorialText(c, std::optional<ConnectionService::Forces>(f), eval);
        QVERIFY2(!text.contains(QStringLiteral("COMPORTAMENTO REQUERIDO")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("Modelo mecânico (rigidez e curva M–θ): não disponível para esta ligação")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("SITUAÇÃO DA RESISTÊNCIA: APROVADA")) && !text.contains(QStringLiteral("NÃO APROVADA")), qPrintable(text));
        const auto failing = ConnectionService::evaluate(c, hugeForces(), ConnectionService::withoutModel());
        const QString failed = ConnectionService::memorialText(c, std::optional<ConnectionService::Forces>(hugeForces()), failing);
        QVERIFY2(failed.contains(QStringLiteral("SITUAÇÃO DA RESISTÊNCIA: NÃO APROVADA")), qPrintable(failed));
    }

    // Item 5: UM simbolo, UMA cor e UMA palavra por estado, iguais na lista, no gerenciador, no 3D e na legenda.
    void oneSymbolOneColorOneWordPerVisualState()
    {
        using VS = ConnectionStateService::VisualState;
        QSet<QString> symbols, colors, words;
        const QString legend = ConnectionStateService::legendHtml();
        for (const VS v : {VS::Meets, VS::Attention, VS::Fails, VS::Unverifiable, VS::NotCalculated, VS::Stale, VS::Indeterminate}) {
            symbols.insert(ConnectionStateService::visualSymbol(v));
            colors.insert(ConnectionStateService::visualColorHex(v));
            words.insert(ConnectionStateService::visualWord(v));
            QVERIFY2(legend.contains(ConnectionStateService::visualSymbol(v)) && legend.contains(ConnectionStateService::visualColorHex(v), Qt::CaseInsensitive) && legend.contains(ConnectionStateService::visualWord(v)), qPrintable(ConnectionStateService::visualWord(v)));
        }
        QCOMPARE(symbols.size(), 7);   // nenhum simbolo, cor ou palavra repetido entre estados (A3: indeterminado tem simbolo proprio)
        QCOMPARE(colors.size(), 7);
        QCOMPARE(words.size(), 7);
        auto state = [](ResistanceStatus r, RequirementStatus q, Freshness f) {
            ConnectionState s;
            s.resistance = r;
            s.requirement = q;
            s.freshness = f;
            s.eta = 0.5;
            s.fingerprint = QStringLiteral("x");
            return s;
        };
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::Passes, RequirementStatus::Meets, Freshness::Current)), VS::Meets);
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::Passes, RequirementStatus::DoesNotMeet, Freshness::Current)), VS::Attention);
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::Passes, RequirementStatus::Indeterminate, Freshness::Current)), VS::Indeterminate);
        QCOMPARE(ConnectionStateService::requirementText(state(ResistanceStatus::Passes, RequirementStatus::Indeterminate, Freshness::Current)).left(1), ConnectionStateService::visualSymbol(VS::Indeterminate));   // mesma marca na coluna Requerido
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::Passes, RequirementStatus::NotAssessed, Freshness::Current)), VS::NotCalculated);
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::NotRun, RequirementStatus::NotAssessed, Freshness::Current)), VS::NotCalculated);
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::Fails, RequirementStatus::Meets, Freshness::Current)), VS::Fails);
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::Unverifiable, RequirementStatus::NotAssessed, Freshness::Current)), VS::Unverifiable);
        QCOMPARE(ConnectionStateService::visualState(state(ResistanceStatus::Passes, RequirementStatus::Meets, Freshness::Stale)), VS::Stale);
        // o simbolo do glifo e o da lista sao o mesmo
        for (const auto &s : {state(ResistanceStatus::Passes, RequirementStatus::DoesNotMeet, Freshness::Current), state(ResistanceStatus::Unverifiable, RequirementStatus::NotAssessed, Freshness::Current)}) {
            QCOMPARE(ConnectionStateService::glyphSymbol(s), ConnectionStateService::visualSymbol(ConnectionStateService::visualState(s)));
        }
    }

    // Item 6c: a descricao dizia "2 chapas de extremidade" e a lista de pecas "1 x Chapa". A juncao flangeada (147) tem DUAS chapas e a lista tem de dizer o mesmo.
    void flangedJointPartsMatchTheDescription()
    {
        NodeConnection c = make(147);
        const auto e = ConnectionService::evaluate(c, smallForces(), ConnectionService::withoutModel());
        QVERIFY2(e.description.contains(QStringLiteral("2 chapas de extremidade")), qPrintable(e.description));
        int plates = 0, bolts = 0;
        for (const auto &p : e.parts) {
            const QString d = QString::fromStdString(p.description);
            if (d.startsWith(QStringLiteral("Chapa de extremidade"))) {
                plates += p.quantity;
            }
            if (d.contains(QStringLiteral("arafuso"))) {
                bolts += p.quantity;
            }
        }
        QCOMPARE(plates, 2);
        const double tRows = c.values.value("tRows"), sRows = c.values.value("sRows");
        QCOMPARE(bolts, 2 * (static_cast<int>(tRows + 0.5) + static_cast<int>(sRows + 0.5)));   // o mesmo numero de parafusos da descricao
        // a ligacao viga-pilar (uma chapa) continua com 1
        NodeConnection single = make(NodeConnection::kEndPlate);
        const auto s = ConnectionService::evaluate(single, smallForces(), ConnectionService::withoutModel());
        int singlePlates = 0;
        for (const auto &p : s.parts) {
            if (QString::fromStdString(p.description).startsWith(QStringLiteral("Chapa de extremidade"))) {
                singlePlates += p.quantity;
            }
        }
        QCOMPARE(singlePlates, 1);
    }

    // Retirada do dialogo antigo: "uma ligacao por (no, viga)" tambem vale para a criacao pelo gerenciador (antes so o dialogo perguntava "Substituir?").
    void oneConnectionPerNodeAndBeam()
    {
        QVector<NodeConnection> list;
        NodeConnection a = make(NodeConnection::kEndPlate);
        a.id = 3;
        a.nodeId = 4;
        a.memberId = 5;
        NodeConnection b = make(NodeConnection::kShearTab);
        b.id = 8;
        b.nodeId = 4;
        b.memberId = 6;
        list = {a, b};
        QCOMPARE(ConnectionService::duplicateOf(list, 4, 5), 3);
        QCOMPARE(ConnectionService::duplicateOf(list, 4, 6), 8);
        QCOMPARE(ConnectionService::duplicateOf(list, 4, 7), 0);
        QCOMPARE(ConnectionService::duplicateOf(list, 9, 5), 0);
        QCOMPARE(ConnectionService::duplicateOf({}, 4, 5), 0);
    }

    void stateNeverCarriesRawUnverifiableRatio()
    {
        auto channel = [](int memberId) -> std::optional<ConnectionService::BeamInfo> { return memberId == 5 ? std::optional(beamInfo(QStringLiteral("U"))) : std::nullopt; };
        const auto state = ConnectionStateService::compute(make(NodeConnection::kEndPlate), inputsWith(channel, smallForces()));
        for (const QString &text : {ConnectionStateService::resistanceText(state), ConnectionStateService::overallText(state), state.cause, state.category}) {
            QVERIFY2(!text.contains(QStringLiteral("1e9")) && !text.contains(QStringLiteral("1000000000")), qPrintable(text));
        }
        QCOMPARE(state.eta, 0.0);
    }

    // Bloco 1, item 4: ligacao nao verificavel por dados ausentes mostra "nao verificado: dados ausentes" no requerido (em vez de "⁇ indeterminado");
    // continua "⁇ indeterminado" de verdade quando os dados da ligacao estao completos mas falta modelo mecanico / rigidez / Kv/Kp.
    void b1_4_missingDataShowsRequirementNotVerifiedWhileTrueIndeterminateRemainsIndeterminate()
    {
        auto in = inputsWith(ConnectionService::withoutModel(), smallForces());
        in.requirement = [](const ConnectionMechanicalBoth &) {
            JE::DirectionalComparison d;
            d.overall = JE::ComparisonOutcome::Indeterminate;
            d.positive.required = JE::RequiredKind::Pinned;
            d.summary = "Indeterminado: a ligação definida não tem resposta M–θ calculada.";
            return std::optional<JE::DirectionalComparison>(d);
        };
        // Caso 1: chave obrigatoria ausente (como ligacao 2 de ref_perfis_W_sem_chaves_obrigatorias.dat: sem fillers, supLb, skew)
        NodeConnection missing = make(NodeConnection::kShearTab);
        missing.values.remove(QStringLiteral("fillers"));
        missing.values.remove(QStringLiteral("supLb"));
        missing.values.remove(QStringLiteral("skew"));
        const auto stMissing = ConnectionStateService::compute(missing, in);
        QCOMPARE(stMissing.resistance, ResistanceStatus::Unverifiable);
        QVERIFY(stMissing.dataMissing);
        const QString reqMissingText = ConnectionStateService::requirementText(stMissing);
        QVERIFY2(reqMissingText.contains(QStringLiteral("não verificado: dados ausentes")), qPrintable(reqMissingText));
        QVERIFY2(!reqMissingText.contains(QStringLiteral("indeterminado")), qPrintable(reqMissingText));

        // Caso 2: dados completos, mas tipologia sem modelo M-theta (tipo 0 completo) -> continua "⁇ indeterminado" de verdade
        const NodeConnection complete = make(NodeConnection::kShearTab);
        const auto stIndeterminate = ConnectionStateService::compute(complete, in);
        QCOMPARE(stIndeterminate.resistance, ResistanceStatus::Passes);
        QVERIFY(!stIndeterminate.dataMissing);
        QCOMPARE(stIndeterminate.requirement, RequirementStatus::Indeterminate);
        QCOMPARE(ConnectionStateService::requirementText(stIndeterminate), QStringLiteral("⁇ indeterminado"));
    }
};

QTEST_APPLESS_MAIN(TestConnectionState)
#include "TestConnectionState.moc"
