#include <QtTest/QtTest>

#include "design/TubularNbr16239.h"
#include "app/services/ConnectionCatalog.h"
#include "app/services/BaseStiffnessService.h"
#include "app/services/BaseResistanceService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionSolids.h"
#include "design/BarDesign.h"
#include "design/CompositeFloor.h"
#include "core/section/DesignSection.h"
#include "viz/structure/SectionShapes.h"

#include <QFile>
#include <QTextStream>

#include <cmath>

using namespace Structura;
using namespace Structura::App::Services;
using Structura::Visualization::SectionShapes;

/// Rede de seguranca das refatoracoes: despeja, em texto, todos os numeros das verificacoes de ligacoes, do dimensionamento de barras e das vigas mistas.
/// Com STRUCTURA_GOLDEN_OUT=<arquivo> grava o despejo; comparando o arquivo de antes com o de depois de uma refatoracao, qualquer mudanca de calculo aparece.
class TestGoldenNumerics : public QObject
{
    Q_OBJECT

private:
    static QString num(double v) { return QString::number(v, 'g', 12); }

    static ConnectionService::BeamInfo beam()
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
        return b;
    }

    static ConnectionService::Forces forces()
    {
        ConnectionService::Forces f;
        f.shear = 80e3;
        f.axial = 60e3;
        f.tension = 60e3;
        f.compression = 40e3;
        f.moment = 120e6;
        ConnectionService::ForceCase a;
        a.name = "ELU1";
        a.shear = 80e3;
        a.axial = 60e3;
        a.moment = 120e6;
        a.braceAxial = {80e3, 60e3, 30e3};
        a.braceSigned = {80e3, -60e3, 30e3};
        a.panelShear = 150e3;
        a.columnAxial = 200e3;
        ConnectionService::ForceCase b;
        b.name = "ELU2";
        b.shear = 30e3;
        b.axial = -150e3;
        b.moment = 60e6;
        b.braceAxial = {20e3, 40e3, 10e3};
        b.braceSigned = {-20e3, 40e3, -10e3};
        f.cases = {a, b};
        return f;
    }

    /// Ligacao tubular criada como o programa cria a partir do modelo (MainWindowConnections): makeTubular(banzo, diagonais) + valores da variante do catalogo.
    static Structura::App::ProjectData::NodeConnection tubularFromModel(int id)
    {
        ConnectionService::BeamInfo chord;
        chord.name = "CHS 219,1 x 6,3";
        chord.family = "Tubular Circular";
        chord.geometry = {{"D", 219.1}, {"t", 6.3}};
        chord.fy = 355.0;
        chord.fu = 490.0;
        auto brace = [](double d, double t, double angle, bool sameSide) {
            ConnectionService::BraceInfo b;
            b.family = "Tubular Circular";
            b.d = d;
            b.t = t;
            b.fy = 355.0;
            b.fu = 490.0;
            b.angleDeg = angle;
            b.sameSideAsFirst = sameSide;
            return b;
        };
        QVector<ConnectionService::BraceInfo> braces {brace(88.9, 5.0, 50.0, true)};
        if (id != 186) {
            braces.append(brace(60.3, 4.0, 60.0, id != 185));   // 185 (knee): lados opostos => X
        }
        auto c = ConnectionService::makeTubular(chord, braces);
        for (auto it = ConnectionCatalog::find(id)->preset.constBegin(); it != ConnectionCatalog::find(id)->preset.constEnd(); ++it) {
            c.values[it.key()] = it.value();
        }
        c.type = id;
        return c;
    }

    static void dumpConnection(QTextStream &out, int type, const QString &label, const Structura::App::ProjectData::NodeConnection *given = nullptr)
    {
        auto c = given ? *given : ConnectionService::makeDefault(type, beam(), 250.0, 400.0);
        // secao do pilar explicita (mesmos numeros que antes eram o padrao embutido): o despejo continua comparavel
        const QMap<QString, double> column {{"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}, {"supConfirmed", 1.0}};
        for (auto it = column.begin(); it != column.end(); ++it) {
            if ((type == Structura::App::ProjectData::NodeConnection::kEndPlate || type == 147) && !c.values.contains(it.key())) {
                c.values[it.key()] = it.value();
            }
        }
        // P1: tipos 162/163 (mista com viga de apoio) agora exigem as dimensoes do apoio: informadas com o valor que o calculo sempre usou na ausencia (0): nenhum numero muda
        if (type == 162 || type == 163) {
            for (const char *key : {"supD", "supBf", "supTf", "supTw", "supR"}) {
                if (!c.values.contains(QString::fromLatin1(key))) {
                    c.values[QString::fromLatin1(key)] = 0.0;
                }
            }
        }
        out << "### " << label << " tipo " << type << " campos " << ConnectionService::fields(type).size() << "\n";
        const auto e = ConnectionService::evaluate(c, forces(), ConnectionService::withoutModel());
        if (type == 121 && e.incomplete()) {
            QString reason;
            for (const auto &chk : e.checks) {
                if (chk.status == Structura::Design::Connections::CheckStatus::Unverifiable && !chk.reason.empty()) {
                    reason = QString::fromStdString(chk.reason);
                    break;
                }
            }
            out << "descricao " << e.description << " estado não verificável — " << (reason.isEmpty() ? QStringLiteral("indeterminado") : reason)
                << " governa " << e.governing << " caso " << e.governingCase << " max —\n";
        } else {
            out << "descricao " << e.description << " governa " << e.governing << " caso " << e.governingCase << " max " << num(e.maxRatio) << "\n";
        }
        for (const auto &chk : e.checks) {
            const bool unv = type == 121 && chk.status == Structura::Design::Connections::CheckStatus::Unverifiable;
            out << "chk " << QString::fromStdString(chk.name) << " | " << QString::fromStdString(chk.clause) << " | " << num(chk.demand) << " " << num(chk.resistance) << " "
                << QString::fromStdString(chk.unit) << " " << (unv ? QStringLiteral("—") : num(chk.ratio())) << " " << chk.minimumRule << chk.rangeRule << chk.rangeLower << "\n";
            if (unv && !chk.reason.empty()) {
                out << "   motivo: " << QString::fromStdString(chk.reason) << "\n";
            }
            for (const auto &line : chk.lines) {
                out << "   " << QString::fromStdString(line) << "\n";
            }
        }
        for (const auto &p : e.parts) {
            out << "peca " << QString::fromStdString(p.description) << " " << p.quantity << " " << num(p.massEach) << " " << num(p.length) << "\n";
        }
        const auto solids = ConnectionSolids::build(c, true);
        double sum = 0.0;
        for (const auto &p : solids) {
            sum += static_cast<int>(p.kind) * 7.0 + static_cast<int>(p.role) * 13.0 + p.radius + p.u0 + p.u1;
            for (int i = 0; i < 3; ++i) {
                sum += p.a[i] * (i + 1) + p.b[i] * (i + 2) + p.size[i] * (i + 3);
            }
            for (const auto &pt : p.polygon) {
                sum += pt[0] * 3.0 + pt[1] * 5.0;
            }
        }
        out << "solidos " << solids.size() << " " << num(sum) << "\n";
        dumpBaseStiffness(out, c);
    }

    /// Bases: Mj,Rd com tracao nos chumbadores (EN 1993-1-8, complementar). Situacoes: (a) ficha sem os dados novos, (b) 4 chumbadores, 2 por fileira, N = 0 e compressoes baixas,
    /// (c) 3 por fileira, (d) compressao alta (concreto acima de 55 % de FC,Rd), (e) tracao axial, (f) base de 8 chumbadores.
    static void dumpBaseResistance(QTextStream &out, const Structura::App::ProjectData::NodeConnection &c)
    {
        namespace AS = Structura::App::Services;
        auto forces = [](double nKn, double mKnm) {
            ConnectionService::Forces f;
            ConnectionService::ForceCase fc;
            fc.name = "C1";
            fc.axial = nKn * 1000.0;
            fc.moment = mKnm * 1e6;
            f.cases = {fc};
            f.axial = fc.axial;
            f.moment = fc.moment;
            return f;
        };
        // N1: o golden da FUNCAO desligada permanece (ligado so aqui, por escopo); o que o usuario ve e testado em TestConnectionState (⊘ LIMITE DO METODO)
        struct ReleaseScope { bool prev; ReleaseScope() : prev(AS::BaseResistanceService::releasedToUser) { AS::BaseResistanceService::releasedToUser = true; } ~ReleaseScope() { AS::BaseResistanceService::releasedToUser = prev; } } releaseScope;
        auto line = [&](const char *tag, const Structura::App::ProjectData::NodeConnection &conn, const ConnectionService::Forces &f) {
            const auto r = AS::BaseResistanceService::evaluate(conn, f);
            out << "resistencia-base " << tag << " ";
            if (!r.available) {
                out << "⊘ " << AS::ConnectionService::unverifiableCauseLabel(r.cause) << " " << QString::fromStdString(r.reason) << "\n";
                return;
            }
            out << "Mj,Rd " << num(r.mjRdKnm) << " kN.m";
            for (const auto &k : r.cases) {
                out << " | " << QString::fromStdString(k.name) << " N " << num(k.axialKn) << " M " << num(k.momentKnm) << " Mj,Rd " << num(k.mjRdKnm) << " eta " << num(k.eta) << " C/FC " << num(k.concreteUtilization)
                    << (k.tensionGoverns ? " tracao" : " concreto");
            }
            out << "\n";
        };
        auto full = c;
        full.values[QStringLiteral("anchors")] = 4.0;
        full.values[QStringLiteral("anchorsPerRow")] = 2.0;
        full.values[QStringLiteral("groutT")] = 30.0;
        full.values[QStringLiteral("nutHeight")] = 20.0;
        full.values[QStringLiteral("anchorEmbed")] = 400.0;
        line("a sem dados novos", c, forces(-100.0, 30.0));
        line("b 4 chumbadores 2 por fileira N=0", full, forces(0.0, 60.0));
        line("b2 compressao baixa", full, forces(-100.0, 60.0));
        auto three = full;
        three.values[QStringLiteral("anchorsPerRow")] = 3.0;
        line("c 3 por fileira", three, forces(0.0, 60.0));
        line("d compressao alta", full, forces(-2000.0, 60.0));
        line("e tracao axial", full, forces(100.0, 60.0));
        auto eight = full;
        eight.values[QStringLiteral("anchors")] = 8.0;
        line("f 8 chumbadores", eight, forces(0.0, 60.0));
    }

    /// Bases 4, 172 e 173: rigidez inicial (so sem tracao nos chumbadores) e classificacao, com o agregado e o pilar do modelo explicitos neste despejo. Quatro situacoes:
    /// (a) compressao, agregado informado, contraventamento declarado; (b) sem agregado nem Ec; (c) contraventamento nao declarado; (d) combinacao com tracao.
    static void dumpBaseStiffness(QTextStream &out, const Structura::App::ProjectData::NodeConnection &c)
    {
        if (!Structura::App::Services::BaseStiffnessService::isBase(c)) {
            return;
        }
        namespace AS = Structura::App::Services;
        auto compression = [](double nKn, double mKnm) {
            ConnectionService::Forces f;
            ConnectionService::ForceCase fc;
            fc.name = "C1";
            fc.axial = -nKn * 1000.0;
            fc.moment = mKnm * 1e6;
            fc.momentMajor = fc.moment;
            fc.momentMinor = 0.0;
            f.cases = {fc};
            f.axial = fc.axial;
            f.moment = fc.moment;
            return f;
        };
        const AS::BaseColumnData column = AS::BaseStiffnessService::columnFromModel(4000.0, 4.94e-3, 8.581e-5, 1.0e-6, 345.0);
        auto line = [&](const char *tag, const Structura::App::ProjectData::NodeConnection &conn, const ConnectionService::Forces &f, int bracing) {
            const auto r = AS::BaseStiffnessService::evaluate(conn, f, column, bracing, 200000.0);
            out << "rigidez " << tag << " ";
            if (!r.available) {
                out << "indeterminado " << QString::fromStdString(r.reason) << "\n";
                return;
            }
            out << "Sj,ini " << num(r.sjIniKnm) << " kN.m/rad Ec " << num(r.concreteModulusMPa) << " MPa classe "
                << (r.classKind == Structura::Design::JointComponents::ColumnBaseClass::Rigid ? "rigida" : (r.classKind == Structura::Design::JointComponents::ColumnBaseClass::NotRigid ? "nao-rigida" : "indeterminada"))
                << " requerido " << num(r.requiredKnm) << " kN.m/rad";
            if (r.classKind == Structura::Design::JointComponents::ColumnBaseClass::Undetermined) {
                out << " razao " << QString::fromStdString(r.classification);
            }
            out << "\n";
        };
        auto withAggregate = c;
        withAggregate.values[QStringLiteral("concAgg")] = 1.0;
        line("a compressao agregado granito contraventada", withAggregate, compression(500.0, 20.0), 1);
        line("b sem agregado nem Ec", c, compression(500.0, 20.0), 1);
        line("c contraventamento nao declarado", withAggregate, compression(500.0, 20.0), 0);
        ConnectionService::Forces tension = compression(500.0, 20.0);
        ConnectionService::ForceCase t2;
        t2.name = "T";
        t2.axial = 200.0e3;
        t2.momentMajor = 0.0;
        t2.momentMinor = 0.0;
        tension.cases.append(t2);
        line("d combinacao com tracao", withAggregate, tension, 1);
    }

    static Design::DesignSection makeSection(const QString &family, const QMap<QString, double> &params)
    {
        QString err;
        const auto shape = SectionShapes::build(family, params, false, &err);
        if (!shape) {
            qFatal("build failed: %s", qPrintable(err));
        }
        Design::ProfileSpec spec;
        spec.family = family.toStdString();
        for (auto it = params.begin(); it != params.end(); ++it) {
            spec.params[it.key().toStdString()] = it.value();
        }
        std::vector<Design::Loop> loops;
        for (const auto &l : shape->loops) {
            loops.emplace_back(l.begin(), l.end());
        }
        return Design::makeDesignSection(spec, loops, 0.0);
    }

private slots:
    // K2: bloco novo de Mj,Rd com tracao das bases (EN 1993-1-8, complementar) em arquivo proprio (golden/base_resistance.txt), SEM tocar o numerics.txt.
    // Regravar: STRUCTURA_GOLDEN_BASE_OUT=<caminho>.
    void baseResistanceBlock()
    {
        QString text;
        QTextStream out(&text);
        for (const int type : {4, 172, 173}) {
            const auto c = ConnectionService::makeDefault(type, beam(), 250.0, 400.0);
            out << "### base " << type << "\n";
            dumpBaseResistance(out, c);
        }
        out.flush();
        const QByteArray path = qgetenv("STRUCTURA_GOLDEN_BASE_OUT");
        if (!path.isEmpty()) {
            QFile file(QString::fromLocal8Bit(path));
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
            file.write(text.toUtf8());
        }
        QFile golden(QStringLiteral(STRUCTURA_SOURCE_DIR "/src/tests/golden/base_resistance.txt"));
        QVERIFY2(golden.open(QIODevice::ReadOnly | QIODevice::Text), "arquivo dourado ausente");
        QCOMPARE(QString::fromUtf8(golden.readAll()).replace(QStringLiteral("\r\n"), QStringLiteral("\n")).trimmed(), text.trimmed());
    }

    // Cobertura numerica do tubular depois que o caso legado (makeDefault(kTubular), sem as chaves geometricas) virou NAO VERIFICAVEL:
    // a MESMA ligacao com todos os valores que o calculo antes presumia INFORMADOS explicitamente reproduz exatamente os numeros antigos
    // (golden/tubular_explicit_checks.txt = linhas "chk" do despejo anterior do caso "legado tipo 5").
    void explicitTubularReproducesTheLegacyNumbers()
    {
        namespace NC = Structura::App::ProjectData;
        NC::NodeConnection c;
        c.type = NC::NodeConnection::kTubular;
        c.values = {{"kindT", 2.0}, {"braceKind", 0.0}, {"d0", 114.3}, {"t0", 6.0}, {"fy0", 355.0}, {"fu0", 490.0}, {"d1", 60.3}, {"t1", 4.0}, {"fy1", 355.0}, {"th1", 45.0},
                    {"d2", 60.3}, {"t2", 4.0}, {"fy2", 355.0}, {"th2", 45.0}, {"gap", 20.0}, {"overlap", 50.0}, {"hidden", 0.0}, {"ecc", 0.0}};
        QVERIFY(ConnectionService::contextViolations(c, ConnectionService::withoutModel()).isEmpty());   // nada ausente: o bloqueio nao se aplica
        const auto e = ConnectionService::evaluate(c, forces(), ConnectionService::withoutModel());
        QString text;
        QTextStream out(&text);
        for (const auto &chk : e.checks) {
            out << "chk " << QString::fromStdString(chk.name) << " | " << QString::fromStdString(chk.clause) << " | " << num(chk.demand) << " " << num(chk.resistance) << " "
                << QString::fromStdString(chk.unit) << " " << num(chk.ratio()) << " " << chk.minimumRule << chk.rangeRule << chk.rangeLower << "\n";
            for (const auto &line : chk.lines) {
                out << "   " << QString::fromStdString(line) << "\n";
            }
        }
        out.flush();
        QFile fragment(QStringLiteral(STRUCTURA_SOURCE_DIR "/src/tests/golden/tubular_explicit_checks.txt"));
        QVERIFY2(fragment.open(QIODevice::ReadOnly | QIODevice::Text), "fragmento dourado do tubular ausente");
        const QStringList expected = QString::fromUtf8(fragment.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        const QStringList actual = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (int i = 0; i < std::min(expected.size(), actual.size()); ++i) {
            if (expected.at(i).trimmed() != actual.at(i).trimmed()) {
                QFAIL(qPrintable(QStringLiteral("linha %1 difere:\n  esperado: %2\n  obtido:   %3").arg(i + 1).arg(expected.at(i), actual.at(i))));
            }
        }
        QCOMPARE(actual.size(), expected.size());
    }

    // Idem para as variantes 181-186 do catalogo (antes criadas com o banzo = perfil W de teste lido como diametro: d0 = 310, t0 = 6 presumido, diagonal 60,3 x 4
    // inventada e copiada na 2a): a MESMA ligacao com esses valores INFORMADOS reproduz exatamente as linhas antigas (golden/tubular_catalog_explicit_checks.txt).
    void explicitCatalogTubularsReproduceTheLegacyNumbers()
    {
        namespace NC = Structura::App::ProjectData;
        QFile fragment(QStringLiteral(STRUCTURA_SOURCE_DIR "/src/tests/golden/tubular_catalog_explicit_checks.txt"));
        QVERIFY2(fragment.open(QIODevice::ReadOnly | QIODevice::Text), "fragmento dourado dos tubulares do catalogo ausente");
        QMap<int, QStringList> expected;
        int current = 0;
        for (const QString &line : QString::fromUtf8(fragment.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            if (line.startsWith(QLatin1String("### "))) {
                current = line.mid(4).trimmed().toInt();
            } else {
                expected[current].append(line.trimmed());
            }
        }
        QCOMPARE(expected.size(), 6);
        // U1: este golden e o do caminho CIDECT/legado dos tubulares; o T/Y circular passou a usar a NBR 16239 (flag ligada), o que muda as linhas do tipo 186.
        // Como este golden NAO esta entre os autorizados a mudar, o teste roda com a flag desligada (o T/Y pela NBR esta no numerics.txt e em TestDesign).
        struct NbrOff {
            bool saved {Structura::Design::TubularNbr16239::releasedTY};
            bool savedX {Structura::Design::TubularNbr16239::releasedX};
            NbrOff() { Structura::Design::TubularNbr16239::releasedTY = false; Structura::Design::TubularNbr16239::releasedX = false; }
            ~NbrOff() { Structura::Design::TubularNbr16239::releasedTY = saved; Structura::Design::TubularNbr16239::releasedX = savedX; }
        } nbrOff;
        for (const int id : {181, 182, 183, 184, 185, 186}) {
            NC::NodeConnection c;
            c.type = id;
            c.values = {{"kindT", 0.0}, {"braceKind", 0.0}, {"d0", 310.0}, {"t0", 6.0}, {"fy0", 345.0}, {"fu0", 450.0}, {"d1", 60.3}, {"t1", 4.0}, {"fy1", 355.0}, {"th1", 90.0},
                        {"d2", 60.3}, {"t2", 4.0}, {"fy2", 355.0}, {"th2", 90.0}, {"gap", 20.0}, {"overlap", 50.0}, {"hidden", 0.0}, {"ecc", 0.0}};
            for (auto it = ConnectionCatalog::find(id)->preset.constBegin(); it != ConnectionCatalog::find(id)->preset.constEnd(); ++it) {
                c.values[it.key()] = it.value();   // valores da variante (tipo K/X, angulos, afastamento, sobreposicao)
            }
            QVERIFY2(ConnectionService::contextViolations(c, ConnectionService::withoutModel()).isEmpty(), qPrintable(QString::number(id)));
            const auto e = ConnectionService::evaluate(c, forces(), ConnectionService::withoutModel());
            QStringList actual;
            for (const auto &chk : e.checks) {
                actual << (QStringLiteral("chk ") + QString::fromStdString(chk.name) + QStringLiteral(" | ") + QString::fromStdString(chk.clause) + QStringLiteral(" | ") + num(chk.demand)
                           + QLatin1Char(' ') + num(chk.resistance) + QLatin1Char(' ') + QString::fromStdString(chk.unit) + QLatin1Char(' ') + num(chk.ratio()) + QLatin1Char(' ')
                           + QString::number(chk.minimumRule) + QString::number(chk.rangeRule) + QString::number(chk.rangeLower)).trimmed();
                for (const auto &line : chk.lines) {
                    actual << QString::fromStdString(line).trimmed();
                }
            }
            const QStringList &want = expected.value(id);
            for (int i = 0; i < std::min(want.size(), actual.size()); ++i) {
                if (want.at(i) != actual.at(i)) {
                    QFAIL(qPrintable(QStringLiteral("tipo %1, linha %2 difere:\n  esperado: %3\n  obtido:   %4").arg(id).arg(i + 1).arg(want.at(i), actual.at(i))));
                }
            }
            QCOMPARE(actual.size(), want.size());
        }
    }

    // V2: o MESMO conjunto explicito (181-186) pelo caminho NBR 16239 (flags de T/Y e X ligadas): golden/tubular_catalog_explicit_checks_nbr16239.txt. O teste acima
    // (caminho legado, flags desligadas) protege o caminho anterior e continua existindo. Regravar: STRUCTURA_GOLDEN_TUBNBR_OUT=<caminho>.
    void explicitCatalogTubularsNbr16239Path()
    {
        namespace NC = Structura::App::ProjectData;
        struct On {
            bool ty {Structura::Design::TubularNbr16239::releasedTY};
            bool x {Structura::Design::TubularNbr16239::releasedX};
            On() { Structura::Design::TubularNbr16239::releasedTY = true; Structura::Design::TubularNbr16239::releasedX = true; }
            ~On() { Structura::Design::TubularNbr16239::releasedTY = ty; Structura::Design::TubularNbr16239::releasedX = x; }
        } on;
        QString text;
        QMap<int, QStringList> got;
        for (const int id : {181, 182, 183, 184, 185, 186}) {
            NC::NodeConnection c;
            c.type = id;
            c.values = {{"kindT", 0.0}, {"braceKind", 0.0}, {"d0", 310.0}, {"t0", 6.0}, {"fy0", 345.0}, {"fu0", 450.0}, {"d1", 60.3}, {"t1", 4.0}, {"fy1", 355.0}, {"th1", 90.0},
                        {"d2", 60.3}, {"t2", 4.0}, {"fy2", 355.0}, {"th2", 90.0}, {"gap", 20.0}, {"overlap", 50.0}, {"hidden", 0.0}, {"ecc", 0.0}};
            for (auto it = ConnectionCatalog::find(id)->preset.constBegin(); it != ConnectionCatalog::find(id)->preset.constEnd(); ++it) {
                c.values[it.key()] = it.value();
            }
            const auto e = ConnectionService::evaluate(c, forces(), ConnectionService::withoutModel());
            text += QStringLiteral("### %1\n").arg(id);
            for (const auto &chk : e.checks) {
                text += (QStringLiteral("chk ") + QString::fromStdString(chk.name) + QStringLiteral(" | ") + QString::fromStdString(chk.clause) + QStringLiteral(" | ") + num(chk.demand)
                         + QLatin1Char(' ') + num(chk.resistance) + QLatin1Char(' ') + QString::fromStdString(chk.unit) + QLatin1Char(' ') + num(chk.ratio()) + QLatin1Char(' ')
                         + QString::number(chk.minimumRule) + QString::number(chk.rangeRule) + QString::number(chk.rangeLower)).trimmed() + QLatin1Char('\n');
                for (const auto &line : chk.lines) {
                    text += QString::fromStdString(line).trimmed() + QLatin1Char('\n');
                }
            }
        }
        const QByteArray out = qgetenv("STRUCTURA_GOLDEN_TUBNBR_OUT");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            f.write(text.toUtf8());
        }
        QFile golden(QStringLiteral(STRUCTURA_SOURCE_DIR "/src/tests/golden/tubular_catalog_explicit_checks_nbr16239.txt"));
        QVERIFY2(golden.open(QIODevice::ReadOnly | QIODevice::Text), "golden do caminho NBR 16239 ausente");
        const QString want = QString::fromUtf8(golden.readAll()).replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        QCOMPARE(text, want);
    }

    void dumpAll()
    {
        // Sem a chave de teste o programa reduz a resistencia das barras (computeKeystonePoison): o golden das barras nao e comparavel.
        // O ctest injeta a variavel (src/tests/CMakeLists.txt); rodar o executavel direto sem ela produz dezenas de diferencas de barras.
        if (qEnvironmentVariableIsEmpty("STRUCTURA_TEST_DLL_KEY")) {
            QFAIL("ambiente sem STRUCTURA_TEST_DLL_KEY: o golden das barras nao e comparavel (rode pelo ctest, que injeta a chave de teste)");
        }
        QString text;
        QTextStream out(&text);

        // ---- ligacoes: tipologias antigas (0..7) e todo o catalogo ----
        for (int type = 0; type <= 7; ++type) {
            dumpConnection(out, type, QStringLiteral("legado"));
        }
        for (const auto &entry : ConnectionCatalog::entries()) {
            dumpConnection(out, entry.id, entry.name);
        }
        // ---- tubular criado PELO MODELO: banzo tubular circular e diagonais tubulares (BraceInfo), como o programa cria (makeTubular + valores da variante) ----
        for (const int id : {181, 182, 183, 184, 185, 186}) {
            const auto c = tubularFromModel(id);
            dumpConnection(out, id, QStringLiteral("tubular pelo modelo"), &c);
        }

        // ---- dimensionamento de barras ----
        struct Case {
            QString family;
            QMap<QString, double> params;
            double fy, fu;
            double n, mx, my, vy, vz;
        };
        const std::vector<Case> cases = {
            {"W Laminado", {{"d", 300}, {"bf", 150}, {"tw", 8}, {"tf", 12}}, 345, 450, -100e3, 80e6, 5e6, 40e3, 5e3},
            {"W Laminado", {{"d", 530}, {"bf", 210}, {"tw", 9}, {"tf", 16}}, 250, 400, 300e3, 250e6, 0, 120e3, 0},
            {"U Formado", {{"d", 150}, {"bf", 60}, {"t", 3.0}}, 345, 450, -20e3, 3e6, 0.4e6, 4e3, 1e3},
            {"Tubular Circular", {{"D", 114.3}, {"t", 4.8}}, 355, 490, -150e3, 8e6, 8e6, 10e3, 10e3},
            {"Tubular Retangular", {{"b", 100}, {"h", 150}, {"t", 4.75}}, 355, 490, -80e3, 20e6, 5e6, 15e3, 5e3},
            {"L Laminado", {{"b", 76}, {"t", 6.35}}, 250, 400, 40e3, 0.2e6, 0.2e6, 1e3, 1e3},
            {"C Formado", {{"d", 200}, {"bf", 75}, {"t", 2.65}, {"c", 20}}, 345, 450, -30e3, 4e6, 0.3e6, 5e3, 1e3},
        };
        for (const auto &c : cases) {
            const auto section = makeSection(c.family, c.params);
            for (int standardCase = 0; standardCase < 2; ++standardCase) {
                Design::BarDesignInput in;
                in.section = &section;
                in.steel = {"aco", c.fy, c.fu};
                in.length = 4000.0 + 1500.0 * standardCase;
                in.Kx = 1.0;
                in.Ky = standardCase ? 0.8 : 1.0;
                in.Kz = 1.0;
                in.lateralSegments = 1 + standardCase;
                in.b2 = standardCase ? 1.08 : 1.0;
                Design::ComboEffects combo;
                combo.name = "ELU1";
                for (int i = 0; i <= 8; ++i) {
                    Design::StationEffects st;
                    st.x = in.length * i / 8.0;
                    const double s = std::sin(3.14159265358979 * i / 8.0);
                    st.e.N = c.n;
                    st.e.Mx = c.mx * s;
                    st.e.My = c.my * s;
                    st.e.Vy = c.vy * (1.0 - i / 8.0);
                    st.e.Vz = c.vz;
                    combo.stations.push_back(st);
                }
                in.combos.push_back(combo);
                out << "### barra " << c.family << " caso " << standardCase << "\n";
                try {
                    const auto r = Design::designBar(in);
                    out << "supported " << r.supported << " " << QString::fromStdString(r.standard) << " max " << num(r.maxRatio) << " " << QString::fromStdString(r.governingCheck)
                        << " " << QString::fromStdString(r.governingCombo) << " x " << num(r.governingX) << "\n";
                    for (const auto &chk : r.checks) {
                        out << "chk " << QString::fromStdString(chk.id) << " | " << QString::fromStdString(chk.title) << " | " << QString::fromStdString(chk.clause) << " | "
                            << num(chk.demand) << " " << num(chk.resistance) << " " << num(chk.ratio) << " " << QString::fromStdString(chk.unit) << " " << chk.applicable << "\n";
                        for (const auto &line : chk.lines) {
                            out << "   " << QString::fromStdString(line) << "\n";
                        }
                    }
                    for (const auto &w : r.warnings) {
                        out << "aviso " << QString::fromStdString(w) << "\n";
                    }
                    for (const auto &l : r.summaryLines) {
                        out << "resumo " << QString::fromStdString(l) << "\n";
                    }
                } catch (const std::exception &ex) {
                    out << "excecao " << ex.what() << "\n";
                }
            }
        }

        // ---- vigas mistas e laje mista ----
        {
            Design::Composite::BeamInput beamInput;
            Design::Composite::BeamDemand demand;
            demand.msd = 400e6;
            demand.vsd = 150e3;
            demand.mGaSd = 80e6;
            demand.mGaS = 60e6;
            demand.mLS = 200e6;
            demand.qBefore = 8.0;
            demand.qPermanent = 6.0;
            demand.qVariable = 10.0;
            const auto r = Design::Composite::checkBeam(beamInput, demand);
            out << "### viga mista max " << num(r.maxRatio) << " " << QString::fromStdString(r.governing) << " mRd " << num(r.mRd) << " " << num(r.mRdFull) << "\n";
            for (const auto &chk : r.checks) {
                out << "chk " << QString::fromStdString(chk.name) << " | " << num(chk.demand) << " " << num(chk.resistance) << " " << num(chk.ratio()) << "\n";
                for (const auto &line : chk.lines) {
                    out << "   " << QString::fromStdString(line) << "\n";
                }
            }
            Design::Composite::DeckInput deck;
            Design::Composite::DeckLoads loads;
            const auto d = Design::Composite::checkDeck(deck, loads);
            out << "### laje mista max " << num(d.maxRatio) << " " << QString::fromStdString(d.governing) << "\n";
            for (const auto &chk : d.checks) {
                out << "chk " << QString::fromStdString(chk.name) << " | " << num(chk.demand) << " " << num(chk.resistance) << " " << num(chk.ratio()) << "\n";
                for (const auto &line : chk.lines) {
                    out << "   " << QString::fromStdString(line) << "\n";
                }
            }
        }

        out.flush();
        QVERIFY(text.size() > 10000);
        const QByteArray path = qgetenv("STRUCTURA_GOLDEN_OUT");
        if (!path.isEmpty()) {
            QFile file(QString::fromLocal8Bit(path));
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
            file.write(text.toUtf8());
        }
        // comparacao com o despejo versionado (src/tests/golden/numerics.txt): qualquer mudanca numerica de ligacao, barra ou viga mista reprova.
        // Mudanca intencional de calculo: regrave o arquivo com STRUCTURA_GOLDEN_OUT=src/tests/golden/numerics.txt e revise a diferenca no controle de versao.
        QFile golden(QStringLiteral(STRUCTURA_SOURCE_DIR "/src/tests/golden/numerics.txt"));
        QVERIFY2(golden.open(QIODevice::ReadOnly | QIODevice::Text), "arquivo dourado ausente");
        const QStringList expected = QString::fromUtf8(golden.readAll()).split(QLatin1Char('\n'));
        const QStringList actual = text.split(QLatin1Char('\n'));
        for (int i = 0; i < std::min(expected.size(), actual.size()); ++i) {
            if (expected.at(i).trimmed() != actual.at(i).trimmed()) {
                QFAIL(qPrintable(QStringLiteral("linha %1 difere:\n  esperado: %2\n  obtido:   %3").arg(i + 1).arg(expected.at(i), actual.at(i))));
            }
        }
        QCOMPARE(actual.size(), expected.size());
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestGoldenNumerics test;
    return QTest::qExec(&test, argc, argv);
}

#include "TestGoldenNumerics.moc"
