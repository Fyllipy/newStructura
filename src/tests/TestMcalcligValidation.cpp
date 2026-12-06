// Ferramenta de validacao contra o mCalcLIG (fora do produto) e seu teste de comportamento. O gerador monta os casos a partir do proprio Structura (so casos validos nele);
// o comparador le o CSV preenchido pelo usuario. Sem resultados do mCalcLIG o relatorio diz "nenhum caso validado". Variaveis de ambiente:
//   STRUCTURA_MCALCLIG_GENERATE=<pasta>  escreve CASOS_A_RODAR.csv e VERIFICACOES_A_PREENCHER.csv
//   STRUCTURA_MCALCLIG_COMPARE=<pasta>   le os dois CSV preenchidos e escreve RELATORIO.md e RESULTADOS.csv
#include "McalcligValidation.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace MV = McalcligValidation;

class TestMcalcligValidation : public QObject
{
    Q_OBJECT

private slots:
    // Comportamento: casos validos (re-lidos do CSV reproduzem a mesma razao), tres por tipologia/familia, e as regras do comparador.
    void generatorAndComparatorBehaviour()
    {
        QStringList skipped;
        const auto cases = MV::generate(&skipped);
        QVERIFY2(cases.size() >= 60, qPrintable(QString::number(cases.size())));
        QSet<int> types;
        for (const auto &c : cases) {
            types.insert(c.type);
            bool valid = false;
            MV::calibrationEta(c, 1.0, &valid);
            QVERIFY2(valid, qPrintable(c.id));
        }
        for (const int t : {4, 172, 173, 7, 147, 135, 0, 1, 152, 3}) {
            QVERIFY2(types.contains(t), qPrintable(QString::number(t)));
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MV::writeCases(dir.path(), cases);
        // o caso relido do CSV reproduz exatamente o resultado do Structura
        const auto rows = MV::readCsv(QDir(dir.path()).filePath(QStringLiteral("CASOS_A_RODAR.csv")));
        QCOMPARE(rows.size(), cases.size());
        for (int i = 0; i < rows.size(); ++i) {
            const auto back = MV::caseFromRow(rows.at(i));
            QCOMPARE(back.id, cases.at(i).id);
            QVERIFY(std::abs(MV::calibrationEta(back, 1.0) - MV::calibrationEta(cases.at(i), 1.0)) < 1e-9);
        }
        // sem resultados do mCalcLIG: nenhum caso validado
        auto none = MV::compare(dir.path());
        QVERIFY(!none.isEmpty());
        for (const auto &c : none) {
            QCOMPARE(c.classification, QStringLiteral("não validado"));
        }
        QVERIFY(MV::report(none).contains(QStringLiteral("Nenhum caso validado contra o mCalcLIG")));

        // preenche tres linhas: igual, +10 % (Structura mais favoravel: inseguro), -10 % (conservador)
        auto checkRows = MV::readCsv(QDir(dir.path()).filePath(QStringLiteral("VERIFICACOES_A_PREENCHER.csv")));
        QVERIFY(checkRows.size() > 5);
        int picked = 0;
        for (auto &r : checkRows) {
            const double resistance = r[5].toDouble();
            if (resistance <= 0.0 || picked >= 3) {
                continue;
            }
            const double factors[] = {1.0, 1.0 / 1.10, 1.0 / 0.90};   // mCalcLIG = Structura x fator (resistencia)
            r[8] = MV::num(resistance * factors[picked]);
            ++picked;
        }
        MV::writeCsv(QDir(dir.path()).filePath(QStringLiteral("VERIFICACOES_A_PREENCHER.csv")), MV::checkHeader(), checkRows);
        const auto filled = MV::compare(dir.path());
        int agree = 0, investigate = 0, unsafe = 0, conservative = 0, notValidated = 0;
        for (const auto &c : filled) {
            if (c.classification == QStringLiteral("não validado")) {
                ++notValidated;
            } else if (c.classification == QStringLiteral("confere")) {
                ++agree;
            } else {
                ++investigate;
                unsafe += c.direction == QStringLiteral("inseguro");
                conservative += c.direction == QStringLiteral("conservador");
            }
        }
        QCOMPARE(agree, 1);
        QCOMPARE(investigate, 2);
        QCOMPARE(unsafe, 1);          // mCalcLIG 10 % abaixo: Structura aceita mais (inseguro)
        QCOMPARE(conservative, 1);    // mCalcLIG 10 % acima: Structura e conservador
        QCOMPARE(notValidated, filled.size() - 3);   // as demais nunca contam como validadas
        const QString text = MV::report(filled);
        QVERIFY(!text.contains(QStringLiteral("Nenhum caso validado")));
        QVERIFY(text.contains(QStringLiteral("investigar")));
    }

    void generateFilesWhenAsked()
    {
        const QByteArray dir = qgetenv("STRUCTURA_MCALCLIG_GENERATE");
        if (dir.isEmpty()) {
            QSKIP("Defina STRUCTURA_MCALCLIG_GENERATE=<pasta> para gerar os CSV de casos.");
        }
        QDir().mkpath(QString::fromLocal8Bit(dir));
        QStringList skipped;
        const auto cases = MV::generate(&skipped);
        MV::writeCases(QString::fromLocal8Bit(dir), cases);
        QFile log(QDir(QString::fromLocal8Bit(dir)).filePath(QStringLiteral("gerador_resumo.txt")));
        if (log.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QTextStream s(&log);
            s << cases.size() << " casos gerados\n";
            for (const auto &c : cases) {
                s << c.id << " alvo " << c.targetEta << " obtido " << c.eta << " governa " << c.governing << "\n";
            }
            for (const QString &k : skipped) {
                s << "NAO GERADO: " << k << "\n";
            }
        }
    }

    void compareFilesWhenAsked()
    {
        const QByteArray dir = qgetenv("STRUCTURA_MCALCLIG_COMPARE");
        if (dir.isEmpty()) {
            QSKIP("Defina STRUCTURA_MCALCLIG_COMPARE=<pasta> para comparar com o mCalcLIG.");
        }
        MV::writeResults(QString::fromLocal8Bit(dir), MV::compare(QString::fromLocal8Bit(dir)));
    }
};

QTEST_MAIN(TestMcalcligValidation)
#include "TestMcalcligValidation.moc"
