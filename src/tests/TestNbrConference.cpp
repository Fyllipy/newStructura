// Correcoes da conferencia NBR 8800:2024 (docs/architecture/joint_engine/CONFERENCIA_NBR8800_FASE8.md), um grupo de testes por item.
#include <QtTest/QtTest>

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
};

QTEST_MAIN(TestNbrConference)
#include "TestNbrConference.moc"
