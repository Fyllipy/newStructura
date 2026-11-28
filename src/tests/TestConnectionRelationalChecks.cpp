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
    // ------------------------------------------------------------------------------------------------------------ decisao 2: validacao relacional
    // Furo que NAO CABE na peca (rompe a borda / sobrepoe o vizinho) = NAO VERIFICAVEL; furo que cabe mas viola o minimo da norma (6.3.9 / 6.3.11, Tab. 16) = REPROVACAO.
    void holeBreakingTheEdgeIsNotVerifiableWhileATooShortEdgeIsAFailure()
    {
        // dh = 22 mm (M20); a borda deve ter, no minimo, 26 mm (Tab. 16)
        for (const char *which : {"end", "edge"}) {
            D::BoltedInput in = boltedGroup();
            // 1) furo sobre a borda: distancia do centro a borda <= dh/2 = 11 mm  => nao cabe
            (which == std::string("end") ? in.endDistance : in.edgeDistance) = 0.0;   // ex.: gabarito igual a largura da peca
            auto breaking = D::checkBolted(in);
            const auto *c1 = find(breaking, "Distancia minima furo-borda");
            QVERIFY(c1);
            QVERIFY2(c1->status == D::CheckStatus::Unverifiable, which);
            QVERIFY(c1->reason.find("não cabe") != std::string::npos);
            QVERIFY(D::summarize(breaking).status != D::Summary::Approved);
            // 2) furo que cabe (15 mm > 11 mm) mas menor que o minimo normativo (26 mm): REPROVACAO, com razao
            D::BoltedInput near = boltedGroup();
            (which == std::string("end") ? near.endDistance : near.edgeDistance) = 15.0;
            auto fits = D::checkBolted(near);
            const auto *c2 = find(fits, "Distancia minima furo-borda");
            QVERIFY(c2);
            QVERIFY2(c2->status == D::CheckStatus::Evaluated && !c2->ok(), which);
            QVERIFY(c2->ratio() > 1.0 && c2->ratio() < 1.0e8);
        }
    }

    void holesThatOverlapAreNotVerifiableWhileTooCloseHolesAreAFailure()
    {
        D::BoltedInput in = boltedGroup();
        in.sx = 20.0;   // dh = 22: p - dh = -2 <= 0 => os furos se sobrepoem
        auto overlap = D::checkBolted(in);
        QVERIFY(find(overlap, "Distancia livre entre bordas dos furos")->status == D::CheckStatus::Unverifiable);
        QVERIFY(find(overlap, "Espacamento minimo entre furos")->status == D::CheckStatus::Unverifiable);
        in.sx = 40.0;   // p - dh = 18 > 0 (cabe) mas < db = 20 e p < 3 db = 60: violacao do minimo => reprovacao
        auto close = D::checkBolted(in);
        const auto *clear = find(close, "Distancia livre entre bordas dos furos");
        const auto *minimum = find(close, "Espacamento minimo entre furos");
        QVERIFY(clear->status == D::CheckStatus::Evaluated && !clear->ok());
        QVERIFY(minimum->status == D::CheckStatus::Evaluated && !minimum->ok());
        in.sx = 70.0;   // normal
        auto ok = D::checkBolted(in);
        QVERIFY(find(ok, "Distancia livre entre bordas dos furos")->ok());
        QVERIFY(find(ok, "Espacamento minimo entre furos")->ok());
    }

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
