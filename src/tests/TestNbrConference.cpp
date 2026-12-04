// Correcoes da conferencia NBR 8800:2024 (docs/architecture/joint_engine/CONFERENCIA_NBR8800_FASE8.md), um grupo de testes por item.
#include <QtTest/QtTest>

#include "app/services/ConnectionService.h"
#include "design/EndPlateConnection.h"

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
};

QTEST_MAIN(TestNbrConference)
#include "TestNbrConference.moc"
