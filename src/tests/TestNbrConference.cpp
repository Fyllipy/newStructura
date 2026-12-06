// Correcoes da conferencia NBR 8800:2024 (docs/architecture/joint_engine/CONFERENCIA_NBR8800_FASE8.md), um grupo de testes por item.
#include <QtTest/QtTest>

#include "app/services/ConnectionService.h"
#include "design/EndPlateConnection.h"
#include "design/Connections.h"
#include "design/WebShearConnection.h"
#include "design/ShearConnections.h"
#include "design/StiffenerDesign.h"
#include "ui/ConnectionForces.h"

#include <algorithm>
#include <cmath>

namespace C = Structura::Design::Connections;

namespace {

const C::Check *find(const std::vector<C::Check> &checks, const std::string &part)
{
    for (const auto &c : checks) {
        if (c.name.find(part) != std::string::npos) {
            return &c;
        }
    }
    return nullptr;
}

/// Chapa de extremidade em pilar I, com enrijecedores; N, mm, MPa.
C::EndPlateInput endPlate()
{
    C::EndPlateInput in;
    in.grade = C::boltGrades().at(1);
    in.db = 20.0;
    in.beamDepth = 310.0;
    in.flangeWidth = 150.0;
    in.flangeThickness = 9.7;
    in.webThickness = 5.8;
    in.beam = {345.0, 450.0};
    in.plate = {250.0, 400.0};
    in.column = {345.0, 450.0};
    in.colDepth = 260.0;
    in.colFlangeWidth = 150.0;
    in.colFlangeThickness = 12.0;
    in.colWebThickness = 8.0;
    in.colRadius = 10.0;
    in.moment = 60.0e6;
    in.shear = 80.0e3;
    return in;
}

using Structura::App::Services::ConnectionService;
using NC = Structura::App::ProjectData::NodeConnection;

/// Combinacao com os esforcos de referencia multiplicados por k (N, N.mm).
ConnectionService::ForceCase loadCase(const char *name, double k)
{
    ConnectionService::ForceCase fc;
    fc.name = name;
    fc.shear = 40e3 * k;
    fc.axial = 40e3 * k;
    fc.moment = 15e6 * k;
    fc.braceSigned = {40e3 * k, -40e3 * k, 20e3 * k, -20e3 * k};
    fc.braceAxial = {40e3 * k, 40e3 * k, 20e3 * k, 20e3 * k};
    return fc;
}

ConnectionService::Forces forcesOf(const QVector<ConnectionService::ForceCase> &cases)
{
    ConnectionService::Forces f;
    for (const auto &fc : cases) {
        f.shear = std::max(f.shear, fc.shear);
        f.axial = std::max(f.axial, fc.axial);
        f.tension = std::max(f.tension, fc.axial);
        f.moment = std::max(f.moment, fc.moment);
    }
    f.cases = cases;
    return f;
}

NC flanged(int type)
{
    ConnectionService::BeamInfo b;
    b.name = "W 310 x 38,7";
    b.family = "W Laminado";
    b.depth = 310.0;
    b.bf = 165.0;
    b.tf = 9.7;
    b.tw = 5.8;
    b.geometry = {{"d", 310.0}, {"bf", 165.0}, {"tw", 5.8}, {"tf", 9.7}, {"r", 10.0}};
    b.area = 4900.0;
    b.fy = 345.0;
    b.fu = 450.0;
    NC c = ConnectionService::makeDefault(type, b, 250.0, 400.0);
    c.type = type;
    return c;
}

void giveColumn(NC &c)
{
    const QMap<QString, double> column {{"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}, {"supConfirmed", 1.0}};
    for (auto it = column.begin(); it != column.end(); ++it) {
        c.values[it.key()] = it.value();
    }
}

ConnectionService::Evaluation evaluate(const NC &c)
{
    ConnectionService::Forces f;
    f.shear = 80e3;
    f.axial = 60e3;
    f.tension = 60e3;
    f.moment = 120e6;
    return ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
}

QStringList names(const ConnectionService::Evaluation &e, const char *prefix)
{
    QStringList out;
    for (const auto &c : e.checks) {
        const QString name = QString::fromStdString(c.name);
        if (name.startsWith(QString::fromUtf8(prefix))) {
            out << name;
        }
    }
    return out;
}

} // namespace

class TestNbrConference : public QObject
{
    Q_OBJECT
private slots:
    // I2 — 5.7.9.5-a: a largura de cada enrijecedor somada a METADE da espessura da alma >= um terco da largura da mesa que traz a forca
    void i2_stiffenerWidthUsesOneStiffenerPlusHalfTheWeb()
    {
        C::EndPlateInput in = endPlate();
        in.continuityPlates = true;
        in.stiffenerThickness = 9.5;
        in.stiffenerWidth = 40.0;   // 40 + 4 = 44 < 150/3 = 50: reprova (a formula antiga, 2 x 40 + 8 = 88, aprovava)
        const auto narrow = C::checkEndPlate(in);
        const C::Check *w = find(narrow, "Largura dos enrijecedores");
        QVERIFY(w);
        QVERIFY2(w->ratio() > 1.0, qPrintable(QString::number(w->ratio())));
        QVERIFY(QString::fromStdString(w->lines.front()).startsWith(QStringLiteral("bs + tw/2 = 44.0 mm")));
        in.stiffenerWidth = 46.0;   // limite exato
        const auto limit = C::checkEndPlate(in);
        const C::Check *ok = find(limit, "Largura dos enrijecedores");
        QVERIFY(ok);
        QVERIFY(ok->ratio() <= 1.0 + 1e-9);
    }

    // I1 — a viga flangeada fora do no (147) e soldada ao pilar: 5.7 vale para o pilar; sem os dados dele nada e presumido
    void i1_flangedBeamChecksTheColumn()
    {
        NC c = flanged(147);
        for (const char *key : {"supD", "supBf", "supTf", "supTw", "supFy", "supFu"}) {
            QVERIFY2(!c.values.contains(QString::fromLatin1(key)), key);   // sem valor presumido
        }
        QCOMPARE(c.values.value(QStringLiteral("supEnd"), -1.0), 1.0);   // extremidade ate o projetista escolher
        QStringList fields;
        for (const auto &f : ConnectionService::fields(147)) {
            fields << f.key;
        }
        for (const char *key : {"supD", "supBf", "supTf", "supTw", "supR", "supFy", "supFu", "supEnd", "supLb", "bothSides", "supConfirmed"}) {
            QVERIFY2(fields.contains(QString::fromLatin1(key)), key);
        }
        QVERIFY(!fields.contains(QStringLiteral("cont")));
        const auto bare = evaluate(c);
        QCOMPARE(names(bare, "Apoio: efeitos locais").size(), 1);
        for (const auto &chk : bare.checks) {
            if (QString::fromStdString(chk.name).startsWith(QStringLiteral("Apoio: efeitos locais"))) {
                QVERIFY(chk.status == C::CheckStatus::Unverifiable);
                QVERIFY(!chk.reason.empty());
            }
        }
        QCOMPARE(bare.summary().unverifiable, 1);   // nunca aprovada sem o pilar
        QCOMPARE(names(bare, "Parafusos tracionados").size(), 1);   // a junta continua verificada
        giveColumn(c);
        const auto full = evaluate(c);
        QCOMPARE(names(full, "Apoio: efeitos locais").size(), 0);
        QVERIFY2(!names(full, "Apoio: flexão local da mesa").isEmpty() || !names(full, "Apoio: flexao local da mesa").isEmpty(), qPrintable(names(full, "Apoio").join(';')));
        QVERIFY(!names(full, "Painel de alma").isEmpty());
        QCOMPARE(full.summary().unverifiable, 0);
        // a junta nao depende do pilar
        for (const auto &a : bare.checks) {
            if (a.status == C::CheckStatus::Unverifiable) {
                continue;
            }
            bool same = false;
            for (const auto &b : full.checks) {
                same = same || (a.name == b.name && std::abs(a.demand - b.demand) < 1e-9 && std::abs(a.resistance - b.resistance) < 1e-9);
            }
            QVERIFY2(same, a.name.c_str());
        }
        // pilar fino reprova
        c.values["supTf"] = 5.0;
        c.values["supTw"] = 3.0;
        QVERIFY(evaluate(c).maxRatio > 1.0);
        // sem esforco que reprove a junta, a falta do pilar deixa a ligacao NAO VERIFICAVEL, nunca aprovada
        ConnectionService::Forces light;
        light.shear = 5e3;
        light.moment = 1e6;
        const auto small = ConnectionService::evaluate(flanged(147), light, ConnectionService::withoutModel());
        QVERIFY(small.incomplete());
        // a emenda viga-viga (135) continua sem pilar
        const auto splice = evaluate(flanged(135));
        QCOMPARE(names(splice, "Apoio").size(), 0);
        QCOMPARE(names(splice, "Painel de alma").size(), 0);
    }

    // I3 — forca localizada perto da extremidade do pilar: a chapa de extremidade le `supEnd`; ausente = extremidade, com aviso
    void i3_endPlateReadsThePositionOnTheColumn()
    {
        NC c = flanged(NC::kEndPlate);
        giveColumn(c);
        auto flangeBending = [](const ConnectionService::Evaluation &e) {
            for (const auto &chk : e.checks) {
                if (chk.name == "Apoio: flexão local da mesa") {
                    return chk;
                }
            }
            return C::Check {};
        };
        auto text = [](const ConnectionService::Evaluation &e) {
            QString out;
            for (const auto &chk : e.checks) {
                for (const auto &line : chk.lines) {
                    out += QString::fromStdString(line) + QLatin1Char(' ');
                }
            }
            return out;
        };
        c.values["supEnd"] = 0.0;
        const auto middle = evaluate(c);
        c.values["supEnd"] = 1.0;
        const auto end = evaluate(c);
        c.values.remove(QStringLiteral("supEnd"));
        const auto absent = evaluate(c);
        const double full = flangeBending(middle).resistance;
        QVERIFY(full > 0.0);
        QVERIFY(std::abs(flangeBending(end).resistance - 0.5 * full) < 1e-6);      // 5.7.2.3
        QVERIFY(std::abs(flangeBending(absent).resistance - 0.5 * full) < 1e-6);   // lado conservador
        QVERIFY2(text(absent).contains(QStringLiteral("não informada: considerada na extremidade")), qPrintable(text(absent)));
        QVERIFY(!text(end).contains(QStringLiteral("não informada: considerada na extremidade")));
        QVERIFY(!text(middle).contains(QStringLiteral("não informada: considerada na extremidade")));
    }

    // Escolha da combinacao: uma verificacao NAO VERIFICAVEL (aqui, a alavanca na mesa do pilar sem os dados) nao pode fazer o programa ficar
    // so com a PRIMEIRA combinacao e esconder a reprovacao da seguinte
    void cases_anUnverifiableCheckDoesNotHideTheWorseCombination()
    {
        NC c = flanged(NC::kEndPlate);
        giveColumn(c);
        c.values["supEnd"] = 0.0;
        ConnectionService::Forces f;
        f.shear = 80e3;
        f.moment = 120e6;
        ConnectionService::ForceCase a;
        a.name = "A";
        a.shear = 80e3;
        a.moment = 20e6;   // tudo atende
        ConnectionService::ForceCase b;
        b.name = "B";
        b.shear = 80e3;
        b.moment = 120e6;   // flexao local da mesa: 399,6 kN > 229,1 kN
        for (const auto &cases : {QVector<ConnectionService::ForceCase> {a, b}, QVector<ConnectionService::ForceCase> {b, a}}) {
            f.cases = cases;
            const auto e = ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
            QVERIFY2(e.summary().unverifiable > 0, "o caso de teste precisa ter uma verificacao nao verificavel");
            const C::Check *bending = find(e.checks, "Apoio: flexão local da mesa");
            QVERIFY(bending);
            QVERIFY2(bending->ratio() > 1.0, qPrintable(QStringLiteral("%1 primeiro: demanda %2").arg(QString::fromStdString(cases.first().name.toStdString())).arg(bending->demand)));
            QVERIFY(e.summary().failed > 0);
        }
    }

    // I1 — consistencia: no mesmo pilar e com os mesmos esforcos, o pilar do 147 e o do tipo 7 sao verificados do mesmo jeito (combinacao a
    // combinacao, com o cortante do painel e o N do pilar do equilibrio do no). So o comprimento de atuacao difere: o tipo 7 espalha a forca
    // pela chapa de extremidade (tf + 2 s + 2 tp); no 147 a mesa e soldada direto na face do pilar.
    void i1_columnOfTheFlangedBeamMatchesTheEndPlate()
    {
        NC seven = flanged(NC::kEndPlate), outside = flanged(147);
        giveColumn(seven);
        giveColumn(outside);
        seven.values["supEnd"] = 0.0;
        outside.values["supEnd"] = 0.0;
        // duas combinacoes; a envoltoria (M de B com N de A) nao existe em nenhuma delas
        ConnectionService::Forces f;
        f.shear = 80e3;
        f.axial = 200e3;
        f.tension = 200e3;
        f.moment = 120e6;
        ConnectionService::ForceCase a;
        a.name = "A";
        a.shear = 80e3;
        a.axial = 200e3;
        a.moment = 40e6;
        a.panelShear = 60e3;
        a.columnAxial = 100e3;
        ConnectionService::ForceCase b;
        b.name = "B";
        b.shear = 30e3;
        b.axial = 0.0;
        b.moment = 120e6;
        b.panelShear = 180e3;
        b.columnAxial = 300e3;
        f.cases = {a, b};
        const auto e7 = ConnectionService::evaluate(seven, f, ConnectionService::withoutModel());
        const auto e147 = ConnectionService::evaluate(outside, f, ConnectionService::withoutModel());
        const char *column[] = {"Apoio: flexão local da mesa", "Apoio: escoamento local da alma", "Apoio: enrugamento da alma", "Painel de alma do pilar"};
        for (const char *name : column) {
            const C::Check *x = find(e7.checks, name);
            const C::Check *y = find(e147.checks, name);
            QVERIFY2(x && y, name);
            QVERIFY2(std::abs(x->demand - y->demand) < 1e-6, qPrintable(QStringLiteral("%1: demanda %2 x %3").arg(QString::fromUtf8(name)).arg(x->demand).arg(y->demand)));
        }
        QCOMPARE(find(e147.checks, "Painel de alma do pilar")->demand, 180.0);   // do equilibrio do no, combinacao B
        for (const char *name : {"Apoio: flexão local da mesa", "Painel de alma do pilar"}) {
            QVERIFY2(std::abs(find(e7.checks, name)->resistance - find(e147.checks, name)->resistance) < 1e-6, name);
        }
        // conta manual (5.7.3, ponto intermediario): F_Rd = 1,10 (5 k + n) fy tw / 1,10
        const double k = 12.7 + 10.0, tf = 9.7, tw = 7.6, fy = 250.0;
        const auto yield = [&](double n) { return 1.10 * (5.0 * k + n) * fy * tw / 1.10 / 1000.0; };
        const double n7 = tf + 2.0 * seven.values.value(QStringLiteral("weldF")) + 2.0 * seven.values.value(QStringLiteral("plateT"));
        const double n147 = tf + (outside.values.value(QStringLiteral("supWeldKind"), 0.0) < 0.5 ? 0.0 : 2.0 * outside.values.value(QStringLiteral("supWeldLegF"), 8.0));
        QVERIFY2(std::abs(find(e7.checks, "Apoio: escoamento local da alma")->resistance - yield(n7)) < 1e-6, qPrintable(QString::number(yield(n7))));
        QVERIFY2(std::abs(find(e147.checks, "Apoio: escoamento local da alma")->resistance - yield(n147)) < 1e-6, qPrintable(QString::number(yield(n147))));
    }

    // I1 — o equilibrio do no (painel de alma) tambem e calculado para a viga flangeada fora do no
    void i1_panelShearOfTheNodeIsAttachedToTheFlangedBeam()
    {
        using Structura::App::Services::DesignService;
        DesignRunData run;
        auto bar = [](int id, std::array<double, 3> x, std::array<double, 3> y, std::array<double, 3> z, double fx, double mz) {
            DesignService::MemberEffects m;
            m.memberId = id;
            DesignService::EndRecord r;
            r.combo = "A";
            r.x = x;
            r.y = y;
            r.z = z;
            r.f[0] = fx;
            r.f[5] = mz;
            r.f[6] = fx;
            r.f[11] = mz;
            m.ends.push_back(r);
            return m;
        };
        run.effects = {bar(1, {1, 0, 0}, {0, 0, 1}, {0, -1, 0}, 10e3, 90e6), bar(2, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, -150e3, 20e6)};
        for (const int type : {static_cast<int>(NC::kEndPlate), 147}) {
            NC c = flanged(type);
            c.memberId = 1;
            c.atEnd = false;
            c.values["supMember"] = 2.0;
            c.values["nmCount"] = 2.0;
            c.values["nm0"] = 1.0;
            c.values["ne0"] = 0.0;
            c.values["nm1"] = 2.0;
            c.values["ne1"] = 1.0;
            ConnectionService::Forces forces;
            ConnectionService::ForceCase a;
            a.name = "A";
            forces.cases = {a};
            Structura::UI::attachPanelData(forces, run, c);
            QVERIFY2(forces.cases.first().panelShear > 0.0, qPrintable(QStringLiteral("tipo %1").arg(type)));
        }
    }

    // I1 — limite declarado: o 147 nao oferece enrijecedor nem reforco de alma; com o pilar reprovado, a lista (ficha e memorial) diz isso
    void i1_failingColumnSaysThereIsNoStiffeningInThisConnection()
    {
        const char *title = "Pilar reprovado: sem reforço nesta ligação";
        NC c = flanged(147);
        giveColumn(c);   // W 260 leve: mesa e alma reprovam com M = 120 kN.m
        const auto weak = evaluate(c);
        const C::Check *warning = find(weak.checks, title);
        QVERIFY(warning);
        QCOMPARE(warning->status, C::CheckStatus::Information);
        QString text;
        for (const auto &line : warning->lines) {
            text += QString::fromStdString(line) + QLatin1Char(' ');
        }
        QVERIFY2(text.contains(QStringLiteral("não oferece enrijecedores")) && text.contains(QStringLiteral("reforço de alma")), qPrintable(text));
        c.values["supTf"] = 31.5;
        c.values["supTw"] = 19.0;
        c.values["supBf"] = 300.0;
        c.values["supD"] = 350.0;
        c.values["supFy"] = 345.0;
        c.values["supFu"] = 450.0;
        const auto strong = evaluate(c);
        QVERIFY(find(strong.checks, "Apoio: flexão local da mesa")->ok());
        QVERIFY(find(strong.checks, "Painel de alma do pilar")->ok());
        QVERIFY(!find(strong.checks, title));
    }

    // I6 — a propria chapa de extremidade ao cortante: escoamento e ruptura (6.5.5) nas duas secoes junto as colunas de parafusos e rasgamento
    // (6.5.6) das duas colunas de parafusos de cortante. Conta manual com a chapa 160 x 530 x 19, d20 (furo + 2 = 24 mm), fy 250, fu 400.
    void i6_endPlateItselfIsCheckedForShear()
    {
        C::EndPlateInput in = endPlate();
        in.plate = {250.0, 400.0};
        in.plateWidth = 160.0;
        in.plateThickness = 19.0;
        in.tensionRows = 2;
        in.shearRows = 1;
        in.pitch = 70.0;
        in.gauge = 90.0;
        in.firstRow = 40.0;
        in.edgeVertical = 35.0;
        QCOMPARE(C::endPlateHeight(in), 530.0);
        const auto checks = C::checkEndPlate(in);
        const C::Check *y = find(checks, "Chapa de extremidade - escoamento ao cisalhamento");
        const C::Check *r = find(checks, "Chapa de extremidade - ruptura ao cisalhamento");
        const C::Check *b = find(checks, "Chapa de extremidade - rasgamento");
        QVERIFY(y && r && b);
        QVERIFY(std::abs(y->resistance - 0.6 * (2 * 530 * 19) * 250 / 1.10 / 1000.0) < 1e-6);            // 2746,4 kN
        QVERIFY(std::abs(r->resistance - 0.6 * (2 * (530 - 3 * 24) * 19) * 400 / 1.35 / 1000.0) < 1e-6);  // 3094,0 kN
        // por coluna: min(0,6 fu Anv + fu Ant ; 0,6 fy Agv + fu Ant) / 1,35 = min(207,2 ; 203,4); Agv = 665, Anv = 437, Ant = 437 mm2
        QVERIFY(std::abs(b->resistance - 2.0 * (0.6 * 250 * 665 + 400 * 437) / 1.35 / 1000.0) < 1e-6);    // 406,7 kN
        for (const C::Check *c : {y, r, b}) {
            QVERIFY(std::abs(c->demand - 80.0) < 1e-9);
        }
        in.plateThickness = 4.0;
        in.shear = 120e3;
        const auto thin = C::checkEndPlate(in);
        QVERIFY(find(thin, "Chapa de extremidade - rasgamento")->ratio() > 1.0);
    }

    // I4 / I5 — alavanca na chapa de extremidade com os parametros da Figura 15: b ate a FACE da mesa (sem descontar a perna da solda) e
    // p = min(e_ext ; 1,75 b) + min(0,5 e_int ; 1,75 b), com e_ext = borda lateral e e_int = gabarito
    void i4_i5_leverUsesFaceDistanceAndLimitedTributaryWidth()
    {
        C::EndPlateInput in = endPlate();
        in.plate = {250.0, 400.0};
        in.plateWidth = 200.0;
        in.gauge = 150.0;
        in.firstRow = 35.0;
        in.tensionRows = 1;
        in.weldFlangeLeg = 8.0;
        in.edgeVertical = 35.0;
        in.moment = 20.0e6;   // parafusos com folga, para a verificacao da espessura aparecer
        const auto checks = C::checkEndPlate(in);
        const C::Check *lever = find(checks, "Efeito de alavanca - espessura da placa (flexivel) - chapa de extremidade");
        QVERIFY(lever);
        QString text;
        for (const auto &line : lever->lines) {
            text += QString::fromStdString(line) + QLatin1Char(' ');
        }
        QVERIFY2(text.contains(QStringLiteral("b - 0,5 db = 25.0 mm")), qPrintable(text));            // b = 35, nao 35 - 0,8 x 8 = 28,6
        QVERIFY2(text.contains(QStringLiteral("delta = 1 - df/p = 0.745")), qPrintable(text));        // p = 25 + 61,25 = 86,25, nao 100
        // quando os tetos nao governam: p = e_ext + 0,5 g = bp/2
        in.plateWidth = 160.0;
        in.gauge = 90.0;
        in.firstRow = 40.0;
        const auto wide = C::checkEndPlate(in);
        const C::Check *free = find(wide, "Efeito de alavanca - espessura da placa (flexivel) - chapa de extremidade");
        QString other;
        for (const auto &line : free->lines) {
            other += QString::fromStdString(line) + QLatin1Char(' ');
        }
        QVERIFY2(other.contains(QStringLiteral("delta = 1 - df/p = 0.725")), qPrintable(other));      // p = 35 + 45 = 80
    }

    // IM-14 — soldas dos enrijecedores (5.7.9.1 a 5.7.9.3): as pernas nao tem valor presumido; sem elas, NAO VERIFICAVEL por dados ausentes
    void im14_stiffenerWeldsNeedTheirLegsAndCarryTheExcessForce()
    {
        QStringList fields, flangedFields;
        for (const auto &f : ConnectionService::fields(NC::kEndPlate)) {
            fields << f.key;
        }
        for (const auto &f : ConnectionService::fields(147)) {
            flangedFields << f.key;
        }
        QVERIFY(fields.contains(QStringLiteral("contWeldF")) && fields.contains(QStringLiteral("contWeldW")));
        QVERIFY(!flangedFields.contains(QStringLiteral("contWeldF")));
        NC c = flanged(NC::kEndPlate);
        QVERIFY(!c.values.contains(QStringLiteral("contWeldF")) && !c.values.contains(QStringLiteral("contWeldW")));
        giveColumn(c);
        c.values["supEnd"] = 0.0;
        c.values["cont"] = 1.0;
        c.values["contT"] = 9.5;
        c.values["contW"] = 70.0;
        const char *flangeWeld = "Solda dos enrijecedores - mesa do pilar";
        const char *webWeld = "Solda dos enrijecedores - alma do pilar";
        const auto old = evaluate(c);   // arquivo antigo com enrijecedores
        for (const char *name : {flangeWeld, webWeld}) {
            const C::Check *chk = find(old.checks, name);
            QVERIFY2(chk, name);
            QCOMPARE(chk->status, C::CheckStatus::Unverifiable);
            QCOMPARE(ConnectionService::unverifiableCategoryForCheck(*chk), QStringLiteral("DADOS AUSENTES"));
        }
        c.values["contWeldF"] = 8.0;
        c.values["contWeldW"] = 6.0;
        const auto given = evaluate(c);
        QVERIFY(!find(given.checks, flangeWeld) && !find(given.checks, webWeld));
        const C::Check *f = find(given.checks, "Metal da solda (filete) - enrijecedor à mesa do pilar");
        const C::Check *w = find(given.checks, "Metal da solda (filete) - enrijecedor à alma do pilar");
        const C::Check *s = find(given.checks, "Enrijecedores horizontais do pilar");
        QVERIFY(f && w && s);
        QVERIFY(s->demand > 0.0);
        QVERIFY(std::abs(f->demand - s->demand) < 1e-6);   // a diferenca solicitante - resistente
        QVERIFY(std::abs(w->demand - s->demand) < 1e-6);
        // mesa: 4 filetes de (bs - r) = 60 mm; alma: 4 filetes de h/2, h = d - 2 (tf + r) = 214,6 mm
        const double perMm = 0.6 * 485.0 * 0.707 / 1.35 / 1000.0;
        QVERIFY2(std::abs(f->resistance - perMm * 8.0 * 4.0 * 60.0) < 1e-6, qPrintable(QString::number(f->resistance)));
        QVERIFY2(std::abs(w->resistance - perMm * 6.0 * 4.0 * (214.6 / 2.0)) < 1e-6, qPrintable(QString::number(w->resistance)));
    }

    // Extra (a) — 5.7.9.5-a: largura do enrijecedor mais METADE da alma >= um terco da mesa carregada
    void extraA_stiffenerWidthAddsHalfOfTheWeb()
    {
        Structura::Design::Stiffeners::StiffenerInput in;
        in.b = 60.0;
        in.t = 12.5;
        in.tw = 12.0;
        in.bf = 204.0;   // bf/3 = 68: b + tw = 72 passava; b + tw/2 = 66 nao atende
        in.tf = 12.0;
        in.force = 100e3;
        const auto r = Structura::Design::Stiffeners::checkStiffener(in);
        for (const auto &c : r.checks) {
            if (c.id == "stiffener_width") {
                QVERIFY2(std::abs(c.demand - 66.0) < 1e-9, qPrintable(QString::number(c.demand)));
                QVERIFY(c.ratio > 1.0);
                return;
            }
        }
        QFAIL("sem a verificacao de largura");
    }

    // Extra (b) — mesma regra do I3 nas tipologias de momento: supEnd e lido; ausente vale extremidade, com aviso
    void extraB_momentConnectionReadsThePositionOnTheColumn()
    {
        QStringList fields;
        for (const auto &f : ConnectionService::fields(145)) {
            fields << f.key;
        }
        QVERIFY2(fields.contains(QStringLiteral("supEnd")), qPrintable(fields.join(QLatin1Char(' '))));   // o usuario tem como informar
        NC c = flanged(145);
        giveColumn(c);
        auto flangeBending = [](const ConnectionService::Evaluation &e) {
            const C::Check *chk = find(e.checks, "flexão local da mesa");
            return chk ? chk->resistance : -1.0;
        };
        auto warned = [](const ConnectionService::Evaluation &e) {
            for (const auto &chk : e.checks) {
                for (const auto &line : chk.lines) {
                    if (QString::fromStdString(line).contains(QStringLiteral("não informada: considerada na extremidade"))) {
                        return true;
                    }
                }
            }
            return false;
        };
        c.values["supEnd"] = 0.0;
        const auto middle = evaluate(c);
        c.values["supEnd"] = 1.0;
        const auto end = evaluate(c);
        c.values.remove(QStringLiteral("supEnd"));
        const auto absent = evaluate(c);
        const double full = flangeBending(middle);
        QVERIFY2(full > 0.0, qPrintable(QString::number(full)));
        QVERIFY(std::abs(flangeBending(end) - 0.5 * full) < 1e-6);
        QVERIFY(std::abs(flangeBending(absent) - 0.5 * full) < 1e-6);
        QVERIFY(warned(absent));
        QVERIFY(!warned(end) && !warned(middle));
    }

    // Escolha da combinacao nos demais servicos: a 1a tem uma verificacao NAO VERIFICAVEL (que nao depende da carga) e a 2a reprova (mais).
    // O resultado tem de ser o da 2a, em qualquer ordem.
    void cases_otherFamiliesDoNotHideTheFailingCombination_data()
    {
        QTest::addColumn<int>("type");
        QTest::addColumn<QString>("key");
        QTest::addColumn<double>("value");
        QTest::addColumn<double>("secondFactor");
        QTest::newRow("trelica 121 (padrao: banzo em modo direto)") << 121 << QString() << 0.0 << 40.0;
        QTest::newRow("momento 145 (tala nao cabe na alma)") << 145 << QStringLiteral("rows") << -3.0 << 40.0;
        QTest::newRow("mista 161 (pilar de apoio nao informado)") << 161 << QStringLiteral("cmStudD") << -1.0 << 400.0;
        QTest::newRow("flange tubular 134 (furo nao cabe)") << 134 << QStringLiteral("plateD") << -2.0 << 40.0;
    }

    void cases_otherFamiliesDoNotHideTheFailingCombination()
    {
        QFETCH(int, type);
        QFETCH(QString, key);
        QFETCH(double, value);
        QFETCH(double, secondFactor);
        NC c = flanged(type);
        if (value == -1.0) {
            c.values[key] = c.values.value(key) + 1.0;
        } else if (value == -3.0) {
            c.values[key] = c.values.value(key) + 2.0;
        } else if (value == -2.0) {
            c.values[key] = c.values.value(QStringLiteral("bc"), 190.0) + 4.0;
        } else if (!key.isEmpty()) {
            c.values[key] = value;
        }
        auto run = [&c](const QVector<ConnectionService::ForceCase> &cases) {
            return ConnectionService::evaluate(c, forcesOf(cases), ConnectionService::withoutModel());
        };
        const auto a = loadCase("A", 0.05), b = loadCase("B", secondFactor);
        const auto first = run({a}), second = run({b});
        QVERIFY2(first.summary().unverifiable > 0, "a 1a combinacao precisa ter uma verificacao nao verificavel");
        QVERIFY2(second.summary().failed > first.summary().failed, "a 2a combinacao precisa reprovar mais que a 1a");
        for (const auto &cases : {QVector<ConnectionService::ForceCase> {a, b}, QVector<ConnectionService::ForceCase> {b, a}}) {
            const auto both = run(cases);
            QVERIFY2(both.summary().failed == second.summary().failed,
                     qPrintable(QStringLiteral("reprovadas %1, na combinacao B %2 (1a da lista: %3)").arg(both.summary().failed).arg(second.summary().failed).arg(cases.first().name)));
            QVERIFY2(both.governingCase != QStringLiteral("A"), "o resultado nao pode ser atribuido a combinacao A");   // pode vir vazio (applyGates)
        }
    }

    // Laco de proposta (emenda): com uma verificacao nao verificavel na entrada, a proposta para {A, B} tem de atender B como a proposta so para B.
    // Regressao SEM fase vermelha: defeito não reproduzido neste serviço. Conferido revertendo so o laco de proposta ao criterio antigo (D::worstRatio): o teste
    // continuou passando, porque a nao verificavel que a proposta resolve some na 1a volta e o laco antigo acabava escolhendo a combinacao certa.
    void cases_proposalStillDesignsForTheFailingCombination()
    {
        NC c = flanged(NC::kSplice);
        c.values["wEdgeV"] = 0.0;   // geometria fora do dominio: nao verificavel em qualquer combinacao ate a proposta corrigir
        const auto a = loadCase("A", 0.05), b = loadCase("B", 1.0);
        auto run = [](const NC &n, const QVector<ConnectionService::ForceCase> &cases) {
            return ConnectionService::evaluate(n, forcesOf(cases), ConnectionService::withoutModel()).summary();
        };
        QVERIFY(run(c, {a}).unverifiable > 0);
        NC light = c, alone = c, both = c;
        ConnectionService::propose(light, forcesOf({a}));
        ConnectionService::propose(alone, forcesOf({b}));
        ConnectionService::propose(both, forcesOf({a, b}));
        QVERIFY2(run(light, {b}).failed > 0, "a proposta feita so para A precisa reprovar em B");
        const auto solo = run(alone, {b});
        QVERIFY2(solo.failed == 0 && solo.executed > 5, "a proposta so para B precisa atender de fato");
        QCOMPARE(run(both, {b}).failed, 0);
        QCOMPARE(run(both, {a}).failed, 0);
    }

    // I7 — cantoneira dupla: distancias minima (6.3.11, Tab. 16) e maxima (6.3.12) a borda em cada parte ligada e distancia livre entre furos (6.3.9)
    void i7_doubleAngleChecksEdgeDistancesOfEveryConnectedPart()
    {
        C::DoubleAngleInput in;
        in.grade = C::boltGrades().at(1);
        in.db = 20.0;
        in.rows = 3;
        in.pitch = 70.0;
        in.edgeV = 35.0;
        in.gaugeWeb = 50.0;
        in.gaugeSupport = 50.0;
        in.webEndDistance = 35.0;
        in.supportEdgeDistance = 35.0;
        in.angle = {250.0, 400.0};
        in.web = {345.0, 450.0};
        in.support = {345.0, 450.0};
        in.angleThickness = 9.5;
        in.webThickness = 6.0;
        in.shear = 100e3;
        const char *parts[] = {" - cantoneira, aba da alma", " - cantoneira, aba do apoio", " - alma da viga"};
        const auto good = C::checkDoubleAngle(in);
        for (const char *part : parts) {
            for (const char *base : {"Distancia minima furo-borda", "Distancia maxima furo-borda"}) {
                const C::Check *chk = find(good, std::string(base) + part);
                QVERIFY2(chk, qPrintable(QString::fromLatin1(base) + QString::fromLatin1(part)));
                QVERIFY(chk->ok());
            }
        }
        const C::Check *clear = find(good, "Distancia livre entre bordas dos furos");
        QVERIFY(clear);
        QCOMPARE(clear->resistance, 20.0);   // exigido: db
        auto ratio = [](const std::vector<C::Check> &checks, const char *name) { return find(checks, name)->ratio(); };
        in.webEndDistance = 20.0;   // < 26 mm (d20)
        auto bad = C::checkDoubleAngle(in);
        QVERIFY(ratio(bad, "Distancia minima furo-borda - cantoneira, aba da alma") > 1.0);
        QVERIFY(ratio(bad, "Distancia minima furo-borda - alma da viga") > 1.0);
        QVERIFY(ratio(bad, "Distancia minima furo-borda - cantoneira, aba do apoio") <= 1.0);
        in.webEndDistance = 80.0;   // > min(12 x 6 ; 150) = 72 na alma; <= min(12 x 9,5 ; 150) = 114 na cantoneira
        bad = C::checkDoubleAngle(in);
        QVERIFY(ratio(bad, "Distancia maxima furo-borda - alma da viga") > 1.0);
        QVERIFY(ratio(bad, "Distancia maxima furo-borda - cantoneira, aba da alma") <= 1.0);
        in.webEndDistance = 35.0;
        in.supportEdgeDistance = 22.0;
        bad = C::checkDoubleAngle(in);
        QVERIFY(ratio(bad, "Distancia minima furo-borda - cantoneira, aba do apoio") > 1.0);
        QVERIFY(ratio(bad, "Distancia minima furo-borda - alma da viga") <= 1.0);
    }

    // I9 — tala soldada a alma: cobrimento minimo da superposicao (6.2.6.2.5: >= 5 t da parte menos espessa e >= 25 mm) e comprimento minimo do
    // filete (6.2.6.2.3: >= 4 pernas e >= 40 mm)
    void i9_weldedSplicePlateChecksLapAndFilletLength()
    {
        C::WebShearInput in;
        in.webWelded = true;
        in.grade = C::boltGrades().at(1);
        in.plate = {250.0, 400.0};
        in.web = {345.0, 450.0};
        in.support_ = {345.0, 450.0};
        in.plateThickness = 9.5;
        in.webThickness = 6.0;
        in.weldLegWeb = 6.0;
        in.beamDepth = 310.0;
        in.beamTf = 9.7;
        in.shear = 50e3;
        const char *lap = "Tala soldada - cobrimento minimo na alma";
        const char *length = "Comprimento minimo do filete - tala - alma da viga";
        in.plateLength = 20.0;
        auto checks = C::checkWebShear(in);
        QVERIFY(find(checks, lap) && find(checks, length));
        QCOMPARE(find(checks, lap)->resistance, 30.0);      // max(5 x 6 ; 25)
        QCOMPARE(find(checks, length)->resistance, 40.0);   // max(4 x 6 ; 40)
        QVERIFY(find(checks, lap)->ratio() > 1.0);
        QVERIFY(find(checks, length)->ratio() > 1.0);
        in.plateLength = 35.0;
        checks = C::checkWebShear(in);
        QVERIFY(find(checks, lap)->ok());
        QVERIFY(!find(checks, length)->ok());
        in.webThickness = 4.0;
        in.weldLegWeb = 12.0;
        in.plateLength = 100.0;
        checks = C::checkWebShear(in);
        QCOMPARE(find(checks, lap)->resistance, 25.0);      // 5 x 4 = 20 -> 25
        QCOMPARE(find(checks, length)->resistance, 48.0);   // 4 x 12
        QVERIFY(find(checks, lap)->ok() && find(checks, length)->ok());
        in.webWelded = false;
        checks = C::checkWebShear(in);
        QVERIFY(!find(checks, lap) && !find(checks, length));
    }

    // I11 — 6.3.10: o espacamento maximo vale em QUALQUER direcao (o maior passo) com a parte ligada MENOS espessa; 6.3.12: a borda, com a parte considerada
    void i11_maximumSpacingUsesTheLargestPitchAndTheThinnestPart()
    {
        C::BoltedInput b;
        b.grade = C::boltGrades().at(1);
        b.nx = 2;
        b.sx = 200.0;   // gabarito: nao era verificado
        b.ny = 3;
        b.sy = 70.0;
        b.plateThickness = 8.0;   // min(24 x 8 ; 300) = 192
        const auto checks = C::checkBolted(b);
        const C::Check *mx = find(checks, "Espacamento maximo entre parafusos");
        QVERIFY(mx);
        QCOMPARE(mx->resistance, 200.0);   // na regra de limite superior, resistance e o adotado
        QCOMPARE(mx->demand, 192.0);
        QVERIFY(!mx->ok());
        // tala dupla: a espessura e a da parte menos espessa (tala 9,5 x alma 5,8), nao 2 x t
        C::WebShearInput w;
        w.plates = 2;
        w.grade = C::boltGrades().at(1);
        w.plate = {250.0, 400.0};
        w.web = {345.0, 450.0};
        w.support_ = {345.0, 450.0};
        w.plateThickness = 9.5;
        w.webThickness = 5.8;
        w.rows = 3;
        w.pitch = 70.0;
        w.shear = 80e3;
        const auto web = C::checkWebShear(w);
        const C::Check *spacing = find(web, "Espacamento maximo entre parafusos");
        const C::Check *edge = find(web, "Distancia maxima furo-borda");
        QVERIFY(spacing && edge);
        QVERIFY(std::abs(spacing->demand - 24.0 * 5.8) < 1e-9);   // 139,2
        QVERIFY(std::abs(edge->demand - 12.0 * 9.5) < 1e-9);      // 6.3.12: 12 t da tala considerada (nao da soma das duas, 228)
    }

    // T1 — 6.3.9: 2,7 db e o MINIMO da norma e 3 db o PREFERIVEL (o texto estava invertido); o limite adotado pelo programa nao muda
    void t1_minimumSpacingTextSaysWhichValueIsTheNormMinimum()
    {
        C::BoltedInput b;
        b.grade = C::boltGrades().at(1);
        b.ny = 3;
        const auto checks = C::checkBolted(b);
        const C::Check *mn = find(checks, "Espacamento minimo entre furos");
        QVERIFY(mn);
        const QString line = QString::fromStdString(mn->lines.front());
        QVERIFY2(!line.contains(QStringLiteral("recomendado 2,7")), qPrintable(line));
        QVERIFY2(line.contains(QStringLiteral("norma: minimo 2,7 db = 54.0 mm, de preferencia 3 db")), qPrintable(line));
        QVERIFY(std::abs(std::max(mn->demand, mn->resistance) - 70.0) < 1e-9);   // limite continua 3 db = 60 contra p = 70
        QVERIFY(std::abs(std::min(mn->demand, mn->resistance) - 60.0) < 1e-9);
    }

    // I8 — 6.5.1 e 6.5.5: alma da viga na linha de furos, na altura da propria peca de ligacao (premissa conservadora)
    void i8_beamWebAtTheBoltLineIsCheckedForShear()
    {
        const char *yield = "Alma da viga - escoamento ao cisalhamento na linha de furos";
        const char *rupture = "Alma da viga - ruptura ao cisalhamento na linha de furos";
        for (const int type : {int(NC::kShearTab), int(NC::kDoubleAngle), 152, 102, 103, 104, 111, 113, 114}) {
            NC c = flanged(type);
            const auto e = ConnectionService::evaluateUngated(c, forcesOf({loadCase("A", 1.0)}));
            const C::Check *y = find(e.checks, yield);
            const C::Check *r = find(e.checks, rupture);
            QVERIFY2(y && r, qPrintable(QString::number(type)));
            const bool talas = type >= 100 && type != 152;
            const double db = c.values.value("db", 20.0), tw = c.values.value("webT", 5.8);
            const double rows = c.values.value(talas ? "wRows" : "rows", 3.0), pitch = c.values.value(talas ? "wPitch" : "pitch", 70.0),
                         edge = c.values.value(talas ? "wEdgeV" : "edgeV", 35.0);
            const double height = (rows - 1.0) * pitch + 2.0 * edge;
            const double fy = c.values.value("webFy", c.values.value("beamFy", 345.0)), fu = c.values.value("webFu", c.values.value("beamFu", 450.0));
            const double net = height - rows * (C::standardHoleDiameter(db) + 2.0);
            QVERIFY2(std::abs(y->resistance - 0.6 * tw * height * fy / 1.10 / 1000.0) < 1e-6,
                     qPrintable(QStringLiteral("%1: %2 (h %3, tw %4, fy %5)").arg(type).arg(y->resistance).arg(height).arg(tw).arg(fy)));
            QVERIFY2(std::abs(r->resistance - 0.6 * tw * net * fu / 1.35 / 1000.0) < 1e-6, qPrintable(QStringLiteral("%1: %2").arg(type).arg(r->resistance)));
            QVERIFY2(find(e.checks, "Premissa da alma na linha de furos"), qPrintable(QString::number(type)));
        }
        // quem reaproveita as mesmas funcoes fica como estava: ligacoes de momento, mistas, emendas e talas soldadas
        for (const int type : {101, 143, 145, 146, 162, 163, 164, 165, 148, int(NC::kSplice)}) {
            NC c = flanged(type);
            giveColumn(c);
            const auto e = ConnectionService::evaluateUngated(c, forcesOf({loadCase("A", 1.0)}));
            QVERIFY2(!find(e.checks, "na linha de furos") && !find(e.checks, "Premissa da alma na linha de furos"), qPrintable(QString::number(type)));
        }
    }
};

QTEST_MAIN(TestNbrConference)
#include "TestNbrConference.moc"
