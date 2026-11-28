// Decisoes 2 e 3 do proprietario (validacao relacional e resistencias zero das ligacoes).
//   Decisao 3: resistencia zero por GEOMETRIA IMPOSSIVEL e NAO VERIFICAVEL; zero fisico legitimo continua reprovacao.
//   Decisao 2: furo que nao cabe na peca e NAO VERIFICAVEL (com a causa); furo que cabe mas viola minimo normativo e reprovacao.
#include "design/ConnectionHelpers.h"
#include "design/Connections.h"
#include "design/TubularJoints.h"

#include <QtTest>

#include <algorithm>
#include <cmath>

namespace D = Structura::Design::Connections;

namespace {

const D::Check *find(const std::vector<D::Check> &checks, const std::string &prefix)
{
    for (const auto &c : checks) {
        if (c.name.rfind(prefix, 0) == 0) {
            return &c;
        }
    }
    return nullptr;
}

D::BoltedInput boltedGroup()
{
    D::BoltedInput in;
    in.grade = D::boltGrades()[2];   // ASTM A325
    in.db = 20.0;
    in.nx = 2;
    in.ny = 1;
    in.sx = 70.0;
    in.plateThickness = 9.5;
    in.plateFu = 400.0;
    in.endDistance = 35.0;
    in.shearX = 60.0e3;
    return in;
}

} // namespace

class TestConnectionRelationalChecks : public QObject
{
    Q_OBJECT
private slots:
    // ------------------------------------------------------------------------------------------------------------ decisao 3: zeros
    void bearingWithNoClearDistanceIsNotVerifiable()
    {
        D::BoltedInput in = boltedGroup();
        in.endDistance = 10.0;   // dh = 22 => lf = 10 - 11 = -1 <= 0: o furo rompe a borda
        auto checks = D::checkBolted(in);
        D::normalizeInvalidResistances(checks);
        const auto *bearing = find(checks, "Pressao de contato / rasgamento");
        QVERIFY(bearing);
        QVERIFY2(bearing->status == D::CheckStatus::Unverifiable, "distancia livre <= 0 e geometria impossivel, nao reprovacao");
        QVERIFY(bearing->reason.find("Geometria inválida") != std::string::npos);
        QVERIFY(D::summarize(checks).status != D::Summary::Approved);
        // distancia valida (lf > 0): continua calculada
        in.endDistance = 35.0;
        auto ok = D::checkBolted(in);
        D::normalizeInvalidResistances(ok);
        QVERIFY(find(ok, "Pressao de contato / rasgamento")->status == D::CheckStatus::Evaluated);
    }

    void blockShearWithNoNetLengthIsNotVerifiable()
    {
        using Structura::Design::Connections::detail::blockShearRd;
        // comprimento liquido de cisalhamento: 30 - 2 x 24 < 0
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 30.0, 2.0, 0.0, 0.0, 24.0, 1.35).rd < 0.0);
        // comprimento liquido de tracao: 20 - 1 x 24 < 0 (com furos na tracao)
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 200.0, 2.0, 20.0, 1.0, 24.0, 1.35).rd < 0.0);
        // validos: sem furos na tracao e comprimento 0 e legitimo; geometria normal
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 200.0, 2.0, 0.0, 0.0, 24.0, 1.35).rd > 0.0);
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 150.0, 2.5, 40.0, 0.5, 24.0, 1.35).rd > 0.0);
        // e o resultado vira NAO VERIFICAVEL em uma verificacao real
        D::Check c;
        c.name = "rasgamento";
        c.demand = 10.0;
        c.resistance = blockShearRd(10.0, 250.0, 400.0, 30.0, 2.0, 0.0, 0.0, 24.0, 1.35).rd / 1000.0;
        c.unit = "kN";
        std::vector<D::Check> checks {c};
        QCOMPARE(D::normalizeInvalidResistances(checks), 1);
    }

    void zeroedGripFactorIsNotVerifiable()
    {
        D::BoltedInput in = boltedGroup();
        in.db = 20.0;
        in.grip = 5.0 * in.db + 150.0;   // pega - 5 db = 150 mm: 1 - 0,01 x 150 / 1,5 = 0
        QVERIFY(D::boltShearResistance(in) < 0.0);
        in.grip = 5.0 * in.db + 149.0;   // ainda reduzido, mas positivo
        QVERIFY(D::boltShearResistance(in) > 0.0);
        in.grip = 5.0 * in.db + 150.0;
        in.pretensioned = true;          // protendido: a pega longa nao reduz (6.3.7)
        QVERIFY(D::boltShearResistance(in) > 0.0);
        in.pretensioned = false;
        auto checks = D::checkBolted(in);
        D::normalizeInvalidResistances(checks);
        QVERIFY(find(checks, "Cisalhamento do parafuso")->status == D::CheckStatus::Unverifiable);
    }

    void frictionAtOrAboveTheFullPretensionStaysAFailure()
    {
        D::SlipInput in;
        in.grade = D::boltGrades()[2];   // A325 (Tabela 19: FTb = 142 kN para M20)
        in.db = 20.0;
        in.bolts = 4;
        in.shear = 40.0e3;
        in.tension = 4.0 * 1.13 * 142.0e3 * 1.2;   // Ft,Sd por parafuso >= 1,13 FTb => resistencia ao deslizamento zero
        in.oversized = true;
        auto checks = D::checkSlip(in);
        QCOMPARE(D::normalizeInvalidResistances(checks), 0);   // zero fisico: nao converte
        const auto *slip = find(checks, "Deslizamento");
        QVERIFY(slip);
        QVERIFY(slip->status == D::CheckStatus::Evaluated);
        QVERIFY(!slip->ok());
    }

    void tubularChordOverloadedStaysAFailure()
    {
        D::TubularJointInput in;
        in.kind = D::TubularJointInput::TY;
        in.theta1 = 90.0;
        in.chordAxial = -1.0e9;   // compressao muito acima de Npl,0: Qf = 0
        in.n1 = 10.0e3;
        auto checks = D::checkTubularJoint(in);
        const D::Check *face = find(checks, "Plastificacao da face do banzo");
        QVERIFY(face);
        QVERIFY(face->status == D::CheckStatus::Evaluated);
        QVERIFY(std::abs(face->resistance) < 1e-9);
        QCOMPARE(D::normalizeInvalidResistances(checks), 0);   // continua reprovacao
        QVERIFY(find(checks, "Plastificacao da face do banzo")->status == D::CheckStatus::Evaluated);
        QVERIFY(!find(checks, "Plastificacao da face do banzo")->ok());
    }
};

QTEST_MAIN(TestConnectionRelationalChecks)
#include "TestConnectionRelationalChecks.moc"
