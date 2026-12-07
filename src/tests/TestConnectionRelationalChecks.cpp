// Decisoes 2 e 3 do proprietario (validacao relacional e resistencias zero das ligacoes).
//   Decisao 3: resistencia zero por GEOMETRIA IMPOSSIVEL e NAO VERIFICAVEL; zero fisico legitimo continua reprovacao.
//   Decisao 2: furo que nao cabe na peca e NAO VERIFICAVEL (com a causa); furo que cabe mas viola minimo normativo e reprovacao.
#include "design/ConnectionHelpers.h"
#include "design/Connections.h"
#include "design/FlexEndPlate.h"
#include "design/PinConnection.h"
#include "design/ColdFormedConnections.h"
#include "design/MomentConnection.h"
#include "design/TrussConnections.h"
#include "design/CoverSplice.h"
#include "design/ShearConnections.h"
#include "design/TubularJoints.h"
#include "design/WebShearConnection.h"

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

std::vector<D::Check> normalized(std::vector<D::Check> checks)
{
    D::normalizeInvalidResistances(checks);
    return checks;
}

bool isOk(const std::vector<D::Check> &checks, const std::string &prefix)
{
    const auto *c = find(checks, prefix);
    return c && c->status == D::CheckStatus::Evaluated && c->ok();
}

bool isUnverifiable(const std::vector<D::Check> &checks, const std::string &prefix)
{
    const auto *c = find(checks, prefix);
    return c && c->status == D::CheckStatus::Unverifiable;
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

    // ------------------------------------------------------------------------------------------------------------ resposta 2: "a peca nao cabe" (detalhamento)
    // Verificacao de detalhamento que significa IMPOSSIBILIDADE FISICA (peca maior que o espaco onde deve estar) = NAO VERIFICAVEL;
    // regra de boa pratica que a peca cumpre fisicamente (0,5 d, 0,2 d) continua reprovacao.
    void webShearPlateThatDoesNotFitBetweenFlangesIsNotVerifiable()
    {
        D::WebShearInput in;
        in.grade = D::boltGrades()[2];
        in.beamDepth = 300.0;
        in.beamTf = 12.0;
        in.beamFillet = 10.0;   // alma reta = 300 - 24 - 20 = 256 mm
        in.rows = 4;
        in.pitch = 60.0;        // H = 3 x 60 + 70 = 250 mm: cabe
        auto fits = D::checkWebShear(in);
        QVERIFY(isOk(fits, "Altura da tala x alma"));
        in.rows = 5;            // H = 310 mm > 256 mm: nao cabe
        auto checks = D::checkWebShear(in);
        const auto *c = find(checks, "Altura da tala x alma");
        QVERIFY(c);
        QVERIFY2(c->status == D::CheckStatus::Unverifiable, "tala maior que a alma reta: impossibilidade fisica");
        QVERIFY(c->reason.find("não cabe") != std::string::npos);
        QVERIFY(D::summarize(checks).status != D::Summary::Approved);
    }

    void webShearGoodPracticeMinimumsStayFailures()
    {
        D::WebShearInput in;
        in.grade = D::boltGrades()[2];
        in.beamDepth = 300.0;
        in.beamTf = 12.0;
        in.beamFillet = 10.0;
        in.rows = 2;
        in.pitch = 60.0;        // H = 60 + 70 = 130 mm < 0,5 d = 150 mm: a tala cabe, mas e curta
        auto checks = D::checkWebShear(in);
        const auto *low = find(checks, "Altura minima da tala");
        QVERIFY(low);
        QVERIFY(low->status == D::CheckStatus::Evaluated && !low->ok());
    }

    void webShearRemainingWebShorterThanThePlateIsNotVerifiable()
    {
        D::WebShearInput in;
        in.grade = D::boltGrades()[2];
        in.support = D::WebShearInput::BeamWeb;
        in.supBf = 150.0;
        in.supTw = 8.0;
        in.copeClearance = 15.0;
        in.beamDepth = 300.0;
        in.beamTf = 12.0;
        in.beamFillet = 10.0;   // alma reta 256; recorte em ambas as mesas: 27 mm de cada lado => alma remanescente = 246 mm
        in.rows = 4;
        in.pitch = 60.0;        // H = 250 mm > 246 mm
        auto checks = D::checkWebShear(in);
        const auto *c = find(checks, "Altura da alma remanescente");
        QVERIFY(c);
        QVERIFY2(c->status == D::CheckStatus::Unverifiable, "a tala nao cabe na alma remanescente apos o recorte");
        in.rows = 3;            // H = 190 mm
        auto fits = D::checkWebShear(in);
        QVERIFY(isOk(fits, "Altura da alma remanescente"));
        // o recorte profundo (0,2 d) e regra de boa pratica: continua reprovacao
        const auto *cope = find(fits, "Recorte nas mesas");
        QVERIFY(cope && cope->status == D::CheckStatus::Evaluated);
    }

    void columnWebTooNarrowForTheBeamFlangeIsNotVerifiable()
    {
        D::WebShearInput in;
        in.grade = D::boltGrades()[2];
        in.support = D::WebShearInput::ColumnWeb;
        in.supD = 200.0;
        in.supTf = 15.0;
        in.supFillet = 10.0;    // largura livre = 200 - 30 - 20 = 150 mm
        in.beamBf = 200.0;      // mesa da viga + folgas = 230 mm: nao cabe
        auto checks = D::checkWebShear(in);
        const auto *c = find(checks, "Alma do pilar: largura livre");
        QVERIFY(c);
        QVERIFY(c->status == D::CheckStatus::Unverifiable);
        in.beamBf = 100.0;      // 130 mm <= 150 mm
        QVERIFY(isOk(D::checkWebShear(in), "Alma do pilar: largura livre"));
    }

    void shearTabAndAngleLongerThanTheBeamAreNotVerifiable()
    {
        D::ShearTabInput tab;
        tab.grade = D::boltGrades()[2];
        tab.rows = 4;
        tab.pitch = 70.0;       // H = 210 + 70 = 280 mm
        tab.beamDepth = 400.0;
        QVERIFY(isOk(D::checkShearTab(tab), "Altura da chapa x altura da viga"));
        tab.beamDepth = 200.0;
        QVERIFY2(isUnverifiable(D::checkShearTab(tab), "Altura da chapa x altura da viga"), "chapa mais alta que a viga");
        D::DoubleAngleInput angle;
        angle.grade = D::boltGrades()[2];
        angle.rows = 5;
        angle.pitch = 70.0;
        angle.beamDepth = 600.0;
        QVERIFY(isOk(D::checkDoubleAngle(angle), "Comprimento da cantoneira x altura da viga"));
        angle.beamDepth = 200.0;
        QVERIFY(isUnverifiable(D::checkDoubleAngle(angle), "Comprimento da cantoneira x altura da viga"));
    }

    void flexEndPlateTallerThanTheStraightWebAndPinLargerThanTheHoleAreNotVerifiable()
    {
        D::FlexEndPlateInput plate;
        plate.grade = D::boltGrades()[2];
        plate.beamDepth = 300.0;
        plate.beamTf = 12.0;
        plate.beamFillet = 10.0;   // alma reta = 256 mm
        plate.rows = 3;            // hp = 140 + 70 = 210 mm
        QVERIFY(isOk(D::checkFlexEndPlate(plate), "Altura da chapa <= trecho reto"));
        plate.rows = 5;            // hp = 350 mm
        QVERIFY(isUnverifiable(D::checkFlexEndPlate(plate), "Altura da chapa <= trecho reto"));

        D::PinPlateInput pin;
        pin.tension = 100.0e3;
        QVERIFY(isOk(D::checkPinPlate(pin), "Furo maior ou igual ao pino"));
        pin.holeDiameter = 39.0;   // o pino de 40 mm nao entra no furo
        QVERIFY2(isUnverifiable(D::checkPinPlate(pin), "Furo maior ou igual ao pino"), "pino maior que o furo");
    }

    // ------------------------------------------------------------------------------------------------------------ decisao 2 em emenda de tubo (CoverSplice.cpp) e formado a frio
    // furo/parafuso que nao cabe (sobrepoe o vizinho ou rompe a borda) = NAO VERIFICAVEL; cabe mas viola o minimo = reprovacao.
    void tubeFlangeHolesThatDoNotFitAreNotVerifiable()
    {
        // M20: dh = 22 mm, dh/2 = 11 mm; borda minima 26 mm (6.3.11)
        D::TubeFlangeInput in;
        in.grade = D::boltGrades()[2];
        in.plateDiameter = 260.0;
        in.boltCircle = 190.0;   // borda = 35 mm: ok
        QVERIFY(isOk(D::checkTubeFlange(in), "Distancia do furo a borda da chapa"));
        in.boltCircle = 245.0;   // borda = 7,5 mm <= 11: o furo rompe a borda
        QVERIFY2(isUnverifiable(D::checkTubeFlange(in), "Distancia do furo a borda da chapa"), "furo rompe a borda da chapa");
        in.boltCircle = 230.0;   // borda = 15 mm: cabe (> 11) mas < 26 mm: reprovacao
        {
            const auto checks = D::checkTubeFlange(in);
            const auto *c = find(checks, "Distancia do furo a borda da chapa");
            QVERIFY(c && c->status == D::CheckStatus::Evaluated && !c->ok());
        }
        in.boltCircle = 190.0;
        in.bolts = 40;           // passo no circulo = pi 190 / 40 = 14,9 mm <= dh = 22: furos sobrepostos
        QVERIFY2(isUnverifiable(D::checkTubeFlange(in), "Espacamento entre parafusos no circulo"), "furos sobrepostos no circulo");
        in.bolts = 20;           // 29,8 mm: cabe (> 22) mas < 3 db = 60 mm: reprovacao
        {
            const auto checks = D::checkTubeFlange(in);
            const auto *c = find(checks, "Espacamento entre parafusos no circulo");
            QVERIFY(c && c->status == D::CheckStatus::Evaluated && !c->ok());
        }
        in.bolts = 6;
        QVERIFY(isOk(D::checkTubeFlange(in), "Espacamento entre parafusos no circulo"));
    }

    void coldFormedHolesAndScrewsThatDoNotFitAreNotVerifiable()
    {
        D::ColdFormedInput in;
        in.mode = D::ColdFormedInput::Bolts;
        in.d = 12.0;
        in.n = 2;
        in.pitch = 60.0;
        in.end1 = in.end2 = 40.0;
        in.edge = 40.0;
        QVERIFY(isOk(D::checkColdFormed(in), "Distancia livre entre furos"));
        QVERIFY(isOk(D::checkColdFormed(in), "Distancia do furo a borda"));
        D::ColdFormedInput overlap = in;
        overlap.pitch = 10.0;     // s <= dh: furos sobrepostos
        QVERIFY2(isUnverifiable(D::checkColdFormed(overlap), "Distancia livre entre furos"), "furos sobrepostos");
        D::ColdFormedInput close = in;
        close.pitch = 20.0;       // cabe (s > dh) mas a distancia livre < 2 d: reprovacao
        {
            const auto checks = D::checkColdFormed(close);
            const auto *c = find(checks, "Distancia livre entre furos");
            QVERIFY(c && c->status == D::CheckStatus::Evaluated && !c->ok());
        }
        D::ColdFormedInput edge = in;
        edge.end1 = 5.0;          // e <= dh/2: o furo rompe a borda
        QVERIFY2(isUnverifiable(D::checkColdFormed(edge), "Distancia do furo a borda"), "furo rompe a borda");
        D::ColdFormedInput nearEdge = in;
        nearEdge.end1 = 12.0;     // cabe (> dh/2) mas borda do furo < d: reprovacao
        {
            const auto checks = D::checkColdFormed(nearEdge);
            const auto *c = find(checks, "Distancia do furo a borda");
            QVERIFY(c && c->status == D::CheckStatus::Evaluated && !c->ok());
        }
        // parafusos autoatarraxantes: s <= d (hastes se sobrepoem) e e <= d/2 (a haste rompe a borda)
        D::ColdFormedInput screws;
        screws.mode = D::ColdFormedInput::Screws;
        screws.d = 5.0;
        screws.n = 2;
        screws.pitch = 20.0;
        screws.end1 = screws.end2 = 20.0;
        screws.edge = 20.0;
        QVERIFY(isOk(D::checkColdFormed(screws), "Distancia entre centros"));
        QVERIFY(isOk(D::checkColdFormed(screws), "Distancia do centro a borda"));
        screws.pitch = 4.0;
        QVERIFY2(isUnverifiable(D::checkColdFormed(screws), "Distancia entre centros"), "parafusos sobrepostos");
        screws.pitch = 10.0;      // cabe (> d) mas < 3 d: reprovacao
        {
            const auto checks = D::checkColdFormed(screws);
            const auto *c = find(checks, "Distancia entre centros");
            QVERIFY(c && c->status == D::CheckStatus::Evaluated && !c->ok());
        }
        screws.pitch = 20.0;
        screws.end1 = 2.0;        // e <= d/2 = 2,5
        QVERIFY2(isUnverifiable(D::checkColdFormed(screws), "Distancia do centro a borda"), "parafuso rompe a borda");
    }

    // ------------------------------------------------------------------------------------------------------------ C: secao liquida exatamente zero
    // an <= 0 (nao so < 0) e geometria impossivel: NAO VERIFICAVEL, mesmo com demanda zero (antes: resistencia 0 com demanda 0 passava).
    void netSectionExactlyZeroIsNotVerifiable()
    {
        // M20: dh = 22, furo de calculo = 24 mm; 3 furos => 72 mm
        D::ShearTabInput tab;
        tab.grade = D::boltGrades()[2];
        tab.rows = 3;
        tab.pitch = 18.0;
        tab.edgeV = 18.0;   // H = 2 x 18 + 2 x 18 = 72 mm: Anv = t (H - 3 x 24) = 0
        QVERIFY2(isUnverifiable(normalized(D::checkShearTab(tab)), "Chapa - ruptura ao cisalhamento"), "chapa de cisalhamento, Anv = 0");
        tab.pitch = 70.0;
        tab.edgeV = 35.0;
        QVERIFY(isOk(D::checkShearTab(tab), "Chapa - ruptura ao cisalhamento"));

        D::DoubleAngleInput angle;
        angle.grade = D::boltGrades()[2];
        angle.rows = 3;
        angle.pitch = 18.0;
        angle.edgeV = 18.0;
        QVERIFY2(isUnverifiable(normalized(D::checkDoubleAngle(angle)), "Cantoneira - ruptura ao cisalhamento"), "cantoneira dupla, Anv = 0");
        angle.pitch = 70.0;
        angle.edgeV = 35.0;
        QVERIFY(isOk(D::checkDoubleAngle(angle), "Cantoneira - ruptura ao cisalhamento"));

        D::FlexEndPlateInput plate;
        plate.grade = D::boltGrades()[2];
        plate.rows = 3;
        plate.pitch = 11.0;
        plate.edgeV = 11.0;   // hp = 66 mm = 3 x dh (22 mm)
        QVERIFY2(isUnverifiable(normalized(D::checkFlexEndPlate(plate)), "Chapa: ruptura por cisalhamento"), "chapa flexivel, Anv = 0");
        plate.pitch = 70.0;
        plate.edgeV = 35.0;
        QVERIFY(isOk(D::checkFlexEndPlate(plate), "Chapa: ruptura por cisalhamento"));
    }

    // secao liquida <= 0 nos demais pontos: T-stub, cobrejuntas, no de trelica (gousset e emenda de viga) e formado a frio
    void netSectionZeroInTStubCoverSpliceTrussAndColdFormed()
    {
        // M20: dh = 22, furo de calculo = 24 mm
        D::MomentConnectionInput stub;
        stub.flangeMode = D::MomentConnectionInput::TStub;
        stub.grade = D::boltGrades()[2];
        stub.moment = 100.0e6;
        stub.stubWidth = 48.0;   // An = (b - 2 x 24) t = 0
        QVERIFY2(isUnverifiable(normalized(D::checkMomentConnection(stub)), "T: alma tracionada"), "T-stub: alma, An = 0");
        stub.stubWidth = 150.0;
        stub.beamBf = 48.0;      // mesa da viga: (bf - 2 x 24) tf = 0
        QVERIFY2(isUnverifiable(normalized(D::checkMomentConnection(stub)), "Mesa da viga: ruptura da seção líquida nos furos do T"), "T-stub: mesa da viga, An = 0");
        stub.beamBf = 150.0;
        QVERIFY(isOk(normalized(D::checkMomentConnection(stub)), "T: alma tracionada"));

        D::CoverSpliceInput cover;
        cover.grade = D::boltGrades()[2];
        cover.axial = 100.0e3;
        cover.lines = 1;
        cover.width = 24.0;      // Ag = 24 t, An = Ag - 1 x 24 t = 0
        QVERIFY2(isUnverifiable(normalized(D::checkCoverSplice(cover)), "Barra: tracao"), "cobrejuntas: barra, An = 0");
        cover.width = 100.0;
        cover.coverWidth = 24.0; // cobrejuntas: An = 0
        QVERIFY2(isUnverifiable(normalized(D::checkCoverSplice(cover)), "Cobrejuntas: tracao"), "cobrejuntas: tala, An = 0");
        cover.coverWidth = 100.0;
        QVERIFY(isOk(normalized(D::checkCoverSplice(cover)), "Cobrejuntas: tracao"));

        // no de trelica: diagonal (checkGusset) e emenda de viga (checkSplice: talas de mesa, mesa e talas de alma)
        D::GussetInput gusset;
        gusset.grade = D::boltGrades()[2];
        gusset.tension = 100.0e3;
        gusset.bars = 1;
        gusset.lines = 1;
        gusset.barArea = 24.0 * gusset.barLegThickness;   // An = Ag - 1 x 24 x t = 0
        QVERIFY2(isUnverifiable(normalized(D::checkGusset(gusset)), "Diagonal: tracao"), "no de trelica: diagonal, An = 0");

        D::SpliceInput splice;
        splice.grade = D::boltGrades()[2];
        splice.moment = 100.0e6;
        splice.flangeLines = 2;
        splice.outerPlateWidth = 48.0;     // talas de mesa: Ag = 48 t, An = Ag - 2 x 24 t = 0
        QVERIFY2(isUnverifiable(normalized(D::checkSplice(splice)), "Talas de mesa: tracao"), "emenda: talas de mesa, An = 0");
        splice.outerPlateWidth = 150.0;
        splice.flangeWidth = 48.0;         // mesa da viga: An = 0
        QVERIFY2(isUnverifiable(normalized(D::checkSplice(splice)), "Mesa da viga: tracao na secao liquida"), "emenda: mesa, An = 0");
        splice.flangeWidth = 150.0;
        splice.webRows = 3;
        splice.webPitch = 8.0;             // talas de alma: h = 2 x 8 + 2 x edgeV; Anv = 0 quando h = 3 x 24
        splice.webEdgeV = 28.0;            // h = 16 + 56 = 72 = 3 x 24
        QVERIFY2(isUnverifiable(normalized(D::checkSplice(splice)), "Talas de alma: cisalhamento"), "emenda: talas de alma, Anv = 0");

        // formado a frio: rasgamento (10.4), Anv = 2 (lv - (n - 0,5) dh) t1 = 0
        D::ColdFormedInput cold;
        cold.mode = D::ColdFormedInput::Bolts;
        cold.d = 12.5;                    // furo-padrao d + 1,5 = 14 mm (exato em ponto flutuante)
        cold.n = 2;
        cold.lines = 2;
        cold.pitch = 10.0;
        cold.end1 = 11.0;                  // lv = 11 + 10 = 21 = (n - 0,5) dh = 1,5 x 14: comprimento liquido de cisalhamento = 0
        cold.force = 10.0e3;
        QVERIFY2(isUnverifiable(normalized(D::checkColdFormed(cold)), "Colapso por rasgamento do perfil"), "formado a frio: rasgamento, Anv = 0");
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
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 30.0, 2.0, 0.0, 0.0, 24.0, 1.35, 1.0).rd < 0.0);
        // comprimento liquido de tracao: 20 - 1 x 24 < 0 (com furos na tracao)
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 200.0, 2.0, 20.0, 1.0, 24.0, 1.35, 1.0).rd < 0.0);
        // validos: sem furos na tracao e comprimento 0 e legitimo; geometria normal
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 200.0, 2.0, 0.0, 0.0, 24.0, 1.35, 1.0).rd > 0.0);
        QVERIFY(blockShearRd(10.0, 250.0, 400.0, 150.0, 2.5, 40.0, 0.5, 24.0, 1.35, 1.0).rd > 0.0);
        // e o resultado vira NAO VERIFICAVEL em uma verificacao real
        D::Check c;
        c.name = "rasgamento";
        c.demand = 10.0;
        c.resistance = blockShearRd(10.0, 250.0, 400.0, 30.0, 2.0, 0.0, 0.0, 24.0, 1.35, 1.0).rd / 1000.0;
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
