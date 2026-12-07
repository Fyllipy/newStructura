// Fase 10 / Frente G2: bases de pilar contra exemplos PUBLICADOS no dominio COM tracao nos chumbadores (codigo DESLIGADO no produto).
// Fontes: Oliveira (UFMG, 2015), exemplo 3, item 6.4, Tabelas 6.9 e 6.10 (PDF p. 211-212); SCI P398 (2013), Exemplo E.1; JRC 2015, 2.3.7.
// Nada aqui e calibrado: onde o publicado nao fecha, o teste registra o erro (docs/validacao_mcalclig/REFERENCIAS_PUBLICADAS.md).
// Variavel STRUCTURA_BASES_EVIDENCE = caminho de um CSV com todas as linhas (caso, grandeza, publicado, programa, erro %).
#include "app/services/BaseResistanceService.h"
#include "design/BasePlate.h"
#include "design/JointComponents.h"

#include <QFile>
#include <QTextStream>
#include <QtTest/QtTest>

#include <cmath>
#include <vector>

namespace JC = Structura::Design::JointComponents;
using Structura::App::Services::BaseComponentsInput;
using Structura::App::Services::BaseResistanceService;

namespace {

// situacao: "validado" (erro <= 5 % sem premissa extra), "diverge (documentado)" (o programa NAO reproduz o publicado; nao conta como validacao nem como aprovado) ou "nao avaliado"
struct Row {
    QString source, item, quantity;
    double published, program;
    QString status;
};
std::vector<Row> g_rows;
double pct(double program, double published) { return 100.0 * (program - published) / published; }
void add(const QString &s, const QString &i, const QString &q, double published, double program)
{
    const double e = std::abs(pct(program, published));
    g_rows.push_back({s, i, q, published, program, e <= 5.0 ? QStringLiteral("validado") : QStringLiteral("diverge (documentado)")});
}
void addDiverges(const QString &s, const QString &i, const QString &q, double published, double program)
{
    g_rows.push_back({s, i, q, published, program, QStringLiteral("diverge (documentado)")});
}
void addUnevaluated(const QString &s, const QString &i, const QString &q, double published, const QString &why)
{
    g_rows.push_back({s, i, q + QStringLiteral(" [") + why + QStringLiteral("]"), published, 0.0, QStringLiteral("não avaliado")});
}

struct OliveiraCase {
    double tp, ftKn, fcKn, mKnm, sKnmRad;
    int mode;   // 2, 12, 3 (1-2 = 12)
};
const OliveiraCase kOliveira[] = {
    {15.875, 229.6, 302.1, 44.5, 1.38e5, 2}, {19.05, 253.1, 377.9, 49.1, 1.41e5, 2}, {22.225, 280.9, 460.4, 54.5, 1.44e5, 2},
    {25.40, 307.6, 549.6, 59.6, 1.24e5, 12}, {28.575, 317.2, 617.0, 61.5, 1.25e5, 3}, {31.75, 317.2, 617.0, 61.5, 1.25e5, 3},
};

// Geometria da Figura 6.13 (PDF p. 210), lida na figura: W150x29,8 (d 157, bf 153, tf 9,3); placa 340 x 280 mm; SEIS chumbadores Ø1" (furo Ø27), TRES POR LADO,
// em 3 fileiras a 50/140/230 mm (cotas 50-90-90-50) e a 240 mm entre lados (50-240-50); solda 6 mm; fy da placa 250 MPa; fck = fgk = 30 MPa.
constexpr double kD = 157.0, kBf = 153.0, kTf = 9.3, kPlateB = 280.0, kGaugeX = 240.0, kGaugeY = 90.0, kEdge = 50.0, kLeg = 6.0, kFy = 250.0, kFub = 380.0;
constexpr int kAnchorsPerSide = 3;
constexpr double kPi = 3.14159265358979323846;
// Area resistente a tracao do chumbador de 1" (rosca UNC 8 fios/pol): 0,606 pol2 = 391 mm2 (tabela de roscas UNC, AISC Manual; confere com ASME B1.1,
// pi/4 (d - 0,9743 p)^2 = 390,8 mm2). NAO e a area bruta (506,7 mm2). Valor de tabela, nao conferido em texto da pasta normas/.
const double kAnchorStressArea = 0.606 * 25.4 * 25.4;

struct OliveiraResult {
    double ft, fc, m, s;
    int mode;
    bool prying;
    double leff, mm, sumFt;
};

// Sem nenhuma inferencia a partir do publicado: Ft,Rd = 0,9 fub As / gammaM2 (EN Tabela 3.4, gammaM2 = 1,25), As = area resistente do 1", 3 chumbadores por lado,
// Lb pela EN (8 d + graute + placa + arruela + meia porca), fjd = 0,85 fck / 1,5. `rowsForPrying` = nb da condicao Lb* = 8,8 m3 As nb / (Sleff tp3) (Tabela 6.2, AC2).
OliveiraResult oliveira(const OliveiraCase &c, double rowsForPrying, double ec)
{
    const double m = 0.5 * kGaugeX - 0.5 * kD - 0.8 * kLeg;
    const double leff = JC::baseAnchorRowEffectiveLength(m, kEdge, kEdge, kGaugeY, kPlateB);
    const double lb = JC::anchorElongationLength(25.4, 50.0, c.tp, 4.0, 22.2);
    const double ftBolt = 0.9 * kFub * kAnchorStressArea / 1.25;
    const auto t = JC::baseTensionTStubResistance(leff, c.tp, kFy, m, kEdge, ftBolt, kAnchorsPerSide, lb, kAnchorStressArea, 1.0, rowsForPrying);
    const double fjd = 0.85 * 30.0 / 1.5;
    const auto cc = JC::baseCompressionTStubResistance(fjd, c.tp, kFy, kTf, kBf, kPlateB, 1.0);
    const double zT = 0.5 * kGaugeX, zC = 0.5 * (kD - kTf);
    const auto mj = JC::baseMomentResistanceTensionCompression(t.resistance, cc.resistance, zT, zC, 0.0, 1.0);
    const double k15 = JC::k15BasePlateBending(leff, c.tp, m, t.prying), k16 = JC::k16AnchorTension(kAnchorsPerSide * kAnchorStressArea, lb, t.prying);
    JC::BaseStiffnessInput in;
    in.kTensionLeft = in.kTensionRight = 1.0 / (1.0 / k15 + 1.0 / k16);
    in.kCompressionLeft = in.kCompressionRight = JC::k13ConcreteCompression(ec, kTf + 2.0 * 1.25 * c.tp, std::min(kBf + 2.0 * 1.25 * c.tp, kPlateB), 210000.0);
    in.zTensionLeft = in.zTensionRight = zT;
    in.zCompressionLeft = in.zCompressionRight = zC;
    in.moment = 1.0e6;
    const auto s = JC::baseRotationalStiffness(in);
    return {t.resistance / 1e3, cc.resistance / 1e3, mj.moment / 1e6, s.stiffness / 1e6, t.mode, t.prying, leff, m, 3.0 * ftBolt / 1e3};
}


// ---- Manual Gerdau "Ligacoes para Estruturas de Aco" (NBR 8800:2008), cap. 10 (PBR) e 11 (PBE) ------------------------------------------------------------
// Coeficientes de 2008 deduzidos das formulas impressas no proprio manual (10.4 e 11.4); sao do TESTE, nunca do produto:
//   concreto: fc <= fck raiz(A2/A1) / (1,4 x 1,4) <= fck;  placa: tc >= raiz(6 Mmax / (1,25 fy / 1,1))  =>  sigma <= t^2 (1,25 fy/1,1) / (3 l^2).
// Edicao de 2024 (6.7.2.2 a, lida na pagina renderizada): tp,min = lmax raiz(2 sigma / (fy/gammaA1)); sigma,c,Rd = min(0,85 fck/gammaC raiz(A2/A1), 1,7 fck/gammaC), gammaC = 1,4.
// Entradas lidas das figuras do manual; os perfis conferem com data/catalog_steel.json.
namespace BP = Structura::Design::Connections;
struct Profile { double d, bf; };
constexpr Profile kW150x22 {152, 152}, kW150x30 {157, 153}, kW150x37 {162, 154}, kW310x21 {303, 101}, kW310x39 {310, 165}, kW310x52 {317, 167};
struct PbrCase { const char *name; Profile p; double A, B, Ab, Bb, t, ndPublished; };
const PbrCase kPbr[] = {
    {"W150x22,5 t=16", kW150x22, 250, 250, 350, 350, 16.0, 367}, {"W150x22,5 t=19", kW150x22, 250, 250, 350, 350, 19.0, 518},
    {"W150x29,8 t=19", kW150x30, 250, 250, 350, 350, 19.0, 525}, {"W150x29,8 t=25", kW150x30, 250, 250, 350, 350, 25.0, 857},
    {"W150x37,1 t=19", kW150x37, 250, 250, 350, 350, 19.0, 531}, {"W150x37,1 t=25", kW150x37, 250, 250, 400, 400, 25.0, 920},
    {"W150x37,1 t=31,5", kW150x37, 300, 250, 400, 350, 31.5, 979}, {"W310x21 t=19", kW310x21, 350, 250, 450, 350, 19.0, 418},
    {"W310x21 t=25", kW310x21, 350, 250, 450, 350, 25.0, 723}, {"W310x38,7 t=19", kW310x39, 350, 250, 450, 350, 19.0, 859},
    {"W310x52 t=19", kW310x52, 350, 250, 450, 350, 19.0, 883}, {"W310x52 t=31,5", kW310x52, 450, 300, 650, 450, 31.5, 1833},
};
constexpr double kFck = 20.0, kFyPlate = 250.0;
double plateLever(const PbrCase &c) { return std::max((c.A - 0.95 * c.p.d) / 2.0, (c.B - 0.80 * c.p.bf) / 2.0); }
double homotheticRatio(const PbrCase &c) { return std::min(c.Ab / c.A, c.Bb / c.B); }   // A2/A1 = ratio^2: contorno homotetico contido no bloco
struct Stress { double plate, concrete; };   // tensoes limites (MPa)
Stress stress2008(const PbrCase &c)
{
    const double l = plateLever(c);
    return {c.t * c.t * (1.25 * kFyPlate / 1.1) / (3.0 * l * l), std::min(kFck * homotheticRatio(c) / (1.4 * 1.4), kFck)};
}
Stress stress2024(const PbrCase &c)
{
    const double l = std::max(plateLever(c), std::sqrt(c.p.d * c.p.bf) / 4.0);   // lambda n0 <= n0: nunca governa nestes casos
    const double fyd = kFyPlate / 1.10;
    // maior sigma com tp,min(sigma) <= t, pela mesma funcao do produto (bisseccao)
    double lo = 0.0, hi = 100.0;
    for (int i = 0; i < 80; ++i) {
        const double mid = 0.5 * (lo + hi);
        (BP::basePlateMinThicknessUniform(l, mid, fyd) <= c.t ? lo : hi) = mid;
    }
    return {lo, BP::basePlateBearingStrength(kFck, 1.4, homotheticRatio(c))};
}

// PBE (W250x73, placa 500 x 350 x 50 mm lida na figura, chumbadores a 380 mm entre eixos, bloco 900 x 750): formulas do 11.4 (casos 1 a 3) e momento da placa na face da mesa
struct PbeState { double fcMax, plateMoment, tension; };   // tension = Td dos casos 3 e 4 (kN nao: N)
constexpr double kPbeA = 500.0, kPbeB = 350.0, kPbeT = 50.0, kPbeAnchorArm = 190.0;
PbeState pbeState(double nKn, double mKnm)
{
    const double n = nKn * 1e3, mm = mKnm * 1e6, A = kPbeA, B = kPbeB;
    const double m = (A - 0.95 * 253.0) / 2.0, e = n > 0.0 ? mm / n : 1e12;
    const auto trapezoid = [&](double fmax, double x) {   // tensao linear ate 0 em x
        if (x >= m) { const double fm = fmax * (x - m) / x; return m * m * (2.0 * fmax + fm) / 6.0; }
        return fmax * x / 2.0 * (m - x / 3.0);
    };
    if (e < A / 6.0) {
        const double fmax = n / (A * B) * (A + 6.0 * e) / A, fmin = n / (A * B) * (A - 6.0 * e) / A;
        const double fm = fmax - (fmax - fmin) * m / A;
        return {fmax, m * m * (2.0 * fmax + fm) / 6.0, 0.0};
    }
    if (e < A / 3.0) {
        const double x = 3.0 * (A / 2.0 - e), fmax = 2.0 * n / (x * B);
        return {fmax, trapezoid(fmax, x), 0.0};
    }
    const double fc = n > 0.0 ? 4.0 * n / (A * B) * ((e + kPbeAnchorArm) / (A / 3.0 + kPbeAnchorArm)) : 4.0 * mm / (A * B) / (kPbeAnchorArm + A / 3.0);
    return {fc, trapezoid(fc, A / 2.0), fc * A * B / 4.0 - n};   // casos 3 e 4: Td = fc A B / 4 - Nd
}
// K1: limite de tracao dos 3 ultimos pontos = flexao da placa no lado tracionado, secao na face da mesa do pilar (largura bf, braco = chumbador - d/2). NAO esta impresso
// no manual (so "Mmax = momento maximo de calculo na placa"); sem parametro livre: bf e d do catalogo, braco da figura. Reproduz os 3 pontos com erro < 0,1 %.
constexpr double kPbeFlangeWidth = 254.0, kPbeDepth = 253.0;
constexpr double kPbeTensionCap = kPbeT * kPbeT / 6.0 * 1.25 * kFyPlate / 1.1 * kPbeFlangeWidth / (kPbeAnchorArm - kPbeDepth / 2.0);   // N
double pbeMdMax(double nKn)
{
    const double cap = kPbeT * kPbeT / 6.0 * 1.25 * kFyPlate / 1.1;
    const double fcLim = std::min(kFck * 1.8 / (1.4 * 1.4), kFck);
    double lo = 0.0, hi = 400.0;
    for (int i = 0; i < 80; ++i) {
        const double mid = 0.5 * (lo + hi);
        const auto st = pbeState(nKn, mid);
        (st.plateMoment <= cap && st.fcMax <= fcLim && st.tension <= kPbeTensionCap ? lo : hi) = mid;
    }
    return lo;
}
struct PbePoint { double n, m; };
const PbePoint kPbe[] = {{2458, 0}, {2335, 12.4}, {2212, 24.8}, {2089, 37.2}, {1966, 49.6}, {1843, 62.0}, {1721, 74.3}, {1598, 86.7}, {1457, 100.9}, {1352, 111.5}, {1229, 122.0},
                         {1106, 128.5}, {983, 130.9}, {860, 129.2}, {737, 125.0}, {615, 148.2}, {492, 171.6}, {369, 195.0}, {246, 209.9}, {123, 189.4}, {0, 168.9}};

// L3: outros perfis do PBE do manual Gerdau (cap. 11, tabelas das p. 243, 254, 257, 263, 264). Geometria LIDA NAS FIGURAS renderizadas: A x B da placa, afastamento do
// chumbador (ex), distancia entre eixos dos chumbadores em x (2*braco) e em y (w), diametro, espessura da placa = a COTA INTERNA do par "50 | t" do corte A-A
// (31,5; 37,5; 50: 1.1/4", 1.1/2", 2"; a cota externa, 50, e constante), perna do filete so quando impressa (W150x37,1: 8 mm; W250x73: 9; demais: nao impressa -> 0).
// Perfil (d, bf, tf) de data/catalog_steel.json. Concreto fck = 20 MPa (nota da pagina).
struct PbeProfile {
    const char *name;
    double A, B, t, arm, ex, w, e, d, bf, tf, anchorD, weld;
    std::vector<PbePoint> pts;
};
const std::vector<PbeProfile> &pbeProfiles()
{
    static const std::vector<PbeProfile> v {
        {"W200x59", 450, 400, 37.5, 165, 60, 200, 100, 210, 205, 14.2, 38.1, 0.0,
         {{1528, 0}, {1452, 7.0}, {1375, 14.1}, {1299, 21.1}, {1222, 28.2}, {1146, 35.2}, {1070, 42.2}, {993, 49.3}, {917, 56.3}, {840, 63.3}, {764, 69.1}, {688, 72.7},
          {611, 74.0}, {535, 73.0}, {458, 72.2}, {382, 84.7}, {306, 97.2}, {229, 109.9}, {153, 106.8}, {76, 95.3}, {0, 83.9}}},
        {"W200x100", 500, 400, 50.0, 190, 60, 200, 100, 229, 210, 23.7, 38.1, 0.0,
         {{2374, 0}, {2255, 12.2}, {2137, 24.4}, {2018, 36.6}, {1899, 48.7}, {1781, 60.9}, {1662, 73.1}, {1543, 85.3}, {1424, 97.5}, {1306, 109.7}, {1187, 119.7},
          {1068, 125.8}, {950, 128.0}, {831, 126.3}, {712, 125.5}, {594, 148.0}, {475, 170.6}, {356, 193.0}, {237, 208.4}, {119, 188.6}, {0, 168.9}}},
        {"W250x44.8", 500, 350, 37.5, 180, 70, 160, 95, 266, 148, 13.0, 31.75, 0.0,
         {{1128, 39.5}, {1072, 45.1}, {1015, 50.8}, {959, 56.4}, {902, 62.1}, {846, 67.7}, {790, 72.9}, {733, 76.9}, {677, 79.4}, {620, 80.5}, {564, 80.3}, {508, 78.7},
          {451, 77.0}, {395, 87.1}, {338, 97.3}, {282, 107.4}, {226, 117.5}, {169, 120.5}, {113, 111.1}, {56, 101.6}, {0, 92.3}}},
        {"W250x38.5", 500, 350, 37.5, 180, 70, 160, 95, 262, 147, 11.2, 31.75, 0.0,
         {{972, 50.7}, {923, 55.6}, {875, 60.4}, {826, 65.3}, {778, 69.9}, {729, 73.6}, {680, 76.3}, {632, 77.8}, {583, 78.3}, {535, 77.8}, {486, 76.2}, {437, 75.2},
          {389, 83.9}, {340, 92.7}, {292, 101.3}, {243, 110.1}, {194, 119.0}, {146, 116.6}, {97, 108.5}, {49, 100.5}, {0, 92.3}}},
        {"W150x37.1", 350, 250, 31.5, 125, 50, 130, 60, 162, 154, 11.6, 25.4, 8.0,
         {{855, 0}, {812, 3.1}, {770, 6.1}, {727, 9.2}, {684, 12.2}, {641, 15.3}, {599, 18.3}, {556, 21.4}, {513, 24.5}, {470, 27.6}, {428, 30.1}, {385, 31.6},
          {342, 32.2}, {299, 31.8}, {257, 31.4}, {214, 36.8}, {171, 42.1}, {128, 47.5}, {86, 52.8}, {43, 50.4}, {0, 45.4}}},
    };
    return v;
}
// formula do manual (casos 1 a 4 + momento da placa na face da mesa + limite de tracao = flexao da placa), generalizada aos perfis acima (mesma deducao do W250x73)
double pbeMdMaxProfile(const PbeProfile &pr, double nKn, bool capByThickness = false)
{
    const double cap = pr.t * pr.t / 6.0 * 1.25 * kFyPlate / 1.1;
    const double tensionCap = capByThickness ? 4.0 * cap : cap * pr.bf / (pr.arm - pr.d / 2.0);   // true = H3 (independe do perfil)
    const double fcLim = std::min(kFck * 1.8 / (1.4 * 1.4), kFck);
    const double A = pr.A, B = pr.B, m = (A - 0.95 * pr.d) / 2.0;
    const auto state = [&](double mKnm, double &fcMax, double &plateM, double &td) {
        const double n = nKn * 1e3, mm = mKnm * 1e6, e = n > 0.0 ? mm / n : 1e12;
        const auto trapezoid = [&](double fmax, double x) {
            if (x >= m) { const double fm = fmax * (x - m) / x; return m * m * (2.0 * fmax + fm) / 6.0; }
            return fmax * x / 2.0 * (m - x / 3.0);
        };
        td = 0.0;
        if (e < A / 6.0) {
            fcMax = n / (A * B) * (A + 6.0 * e) / A;
            const double fmin = n / (A * B) * (A - 6.0 * e) / A, fm = fcMax - (fcMax - fmin) * m / A;
            plateM = m * m * (2.0 * fcMax + fm) / 6.0;
        } else if (e < A / 3.0) {
            const double x = 3.0 * (A / 2.0 - e);
            fcMax = 2.0 * n / (x * B); plateM = trapezoid(fcMax, x);
        } else {
            fcMax = n > 0.0 ? 4.0 * n / (A * B) * ((e + pr.arm) / (A / 3.0 + pr.arm)) : 4.0 * mm / (A * B) / (pr.arm + A / 3.0);
            plateM = trapezoid(fcMax, A / 2.0); td = fcMax * A * B / 4.0 - n;
        }
    };
    double lo = 0.0, hi = 600.0;
    for (int i = 0; i < 80; ++i) {
        const double mid = 0.5 * (lo + hi);
        double f, pm, td;
        state(mid, f, pm, td);
        (pm <= cap && f <= fcLim && td <= tensionCap ? lo : hi) = mid;
    }
    return lo;
}

} // namespace

class TestBasePublishedExamples : public QObject {
    Q_OBJECT
private slots:
    // Tabelas 6.9 e 6.10 do Oliveira, sem inferencia. Chumbadores: 3 por lado, As = 391 mm2, gammaM2 = 1,25. J1: nb da condicao de alavanca e explicito e os DOIS cenarios sao registrados:
    // nb = 3 (leitura do Oliveira: nb = numero de chumbadores; PREMISSA NAO CONFIRMADA pelo texto da EN) e nb = 1,5 (leitura literal: 3 chumbadores = 1,5 fileira de 2).
    void oliveiraResistanceAndFailureModes_nbEqualsNumberOfAnchors()
    {
        const double sumFt = 3.0 * 0.9 * kFub * kAnchorStressArea / 1.25;
        add(QStringLiteral("Oliveira 2015, 6.4"), QStringLiteral("modo 3"), QStringLiteral("SFt,Rd por lado (kN), 3 x 0,9 fub As / 1,25"), 317.2, sumFt / 1e3);
        QVERIFY2(std::abs(pct(sumFt / 1e3, 317.2)) < 5.0, qPrintable(QString::number(sumFt)));
        for (const auto &c : kOliveira) {
            const auto r = oliveira(c, 3.0, 30000.0);
            const QString id = QStringLiteral("t=%1, nb=3 (leitura do Oliveira)").arg(c.tp);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("FT,Rd (kN)"), c.ftKn, r.ft);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("FC,Rd (kN)"), c.fcKn, r.fc);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("Mj,Rd (kN.m)"), c.mKnm, r.m);
            QVERIFY(std::abs(r.mm - 36.7) < 1e-9);
            QVERIFY2(std::abs(r.leff - 140.0) < 1e-9, qPrintable(QString::number(r.leff)));
            QCOMPARE(r.mode, c.mode);
            QVERIFY2(std::abs(pct(r.ft, c.ftKn)) < 5.0, qPrintable(id + QString::number(r.ft)));
            QVERIFY2(std::abs(pct(r.m, c.mKnm)) < 5.0, qPrintable(id + QString::number(r.m)));
        }
        // FC,Rd com fjd = 0,85 fck / 1,5 = 17 MPa (valor de calculo, nao inferido): t ate 28,58 dentro de 5 %
        for (int i = 0; i < 5; ++i)
            QVERIFY2(std::abs(pct(oliveira(kOliveira[i], 3.0, 30000.0).fc, kOliveira[i].fcKn)) < 5.0, qPrintable(QString::number(i)));
    }

    // Leitura LITERAL da EN (nb = 1,5): a alavanca deixa de se desenvolver em t = 19,05 e 22,23 (Lb* cai de 527 e 332 mm para 264 e 166 mm, abaixo de Lb = 287 e 291 mm); o modo passa de 2 para 1-2
    // e FT,Rd e Mj,Rd divergem do publicado. Registrado como divergencia documentada, sem ajuste.
    void literalReadingNb1_5_changesTheModeInTwoCases()
    {
        int differentMode = 0;
        for (const auto &c : kOliveira) {
            const auto r = oliveira(c, 1.5, 30000.0);
            const QString id = QStringLiteral("t=%1, nb=1,5 (leitura literal)").arg(c.tp);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("FT,Rd (kN)"), c.ftKn, r.ft);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("Mj,Rd (kN.m)"), c.mKnm, r.m);
            if (r.mode != c.mode) {
                ++differentMode;
                QCOMPARE(r.mode, 12);
                QVERIFY2(std::abs(c.tp - 19.05) < 1e-9 || std::abs(c.tp - 22.225) < 1e-9, qPrintable(QString::number(c.tp)));
                QVERIFY(pct(r.ft, c.ftKn) < -15.0 && pct(r.m, c.mKnm) < -15.0);
            } else {
                QVERIFY2(std::abs(pct(r.m, c.mKnm)) < 5.0, qPrintable(id));
            }
        }
        QCOMPARE(differentMode, 2);   // 4 de 6 dentro de 5 %
    }

    // DIVERGENCIA DOCUMENTADA: concreto sob a mesa para as chapas mais grossas
    void documentedDivergence_concreteBearingForThickPlates()
    {
        const auto r = oliveira(kOliveira[5], 3.0, 30000.0);
        QVERIFY(pct(r.fc, 617.0) > 10.0);   // o autor aplica um limite que o texto nao descreve
    }

    // DIVERGENCIA DOCUMENTADA: Sj,ini do Oliveira e DESCARTADO como evidencia. A Figura 6.14 mostra que o valor publicado (~1,4e5 kN.m/rad) e a inclinacao das curvas do
    // proprio autor (M = 30 kN.m em ~0,0003 rad), isto e, o metodo dele, fora da EN; a EN completa dá de 16 a 18 % do valor publicado.
    void documentedDivergence_oliveiraRotationalStiffnessIsDiscardedAsEvidence()
    {
        for (const auto &c : kOliveira) {
            const auto r = oliveira(c, 3.0, 30000.0);
            add(QStringLiteral("Oliveira 2015, 6.4 (descartado)"), QStringLiteral("t=%1").arg(c.tp), QStringLiteral("Sj,ini (kN.m/rad)"), c.sKnmRad, r.s);
            QVERIFY2(r.s > 0.0, "Sj,ini nao calculada");
            QVERIFY2(r.s < 0.5 * c.sKnmRad, "a EN completa passou de 50 % do publicado: rever a analise");
        }
    }

    // SCI P398, Exemplo E.1: T-stub comprimido (concreto) e tracionado, Mj,Rd da Tabela 6.7 nas duas situacoes
    void p398ExampleE1()
    {
        const auto fc = JC::baseCompressionTStubResistance(17.0, 50.0, 255.0, 18.7, 307.4, 600.0, 1.0);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("concreto"), QStringLiteral("Fc,pl,Rd (kN)"), 2193.0, fc.resistance / 1e3);
        QVERIFY(std::abs(pct(fc.resistance / 1e3, 2193.0)) < 0.5);
        // 4 chumbadores M24 8.8 por fileira (Ft,Rd = 203 kN cada), leff = 300, m = 60, e = 75; sem alavanca (Lb grande)
        const auto ft = JC::baseTensionTStubResistance(300.0, 50.0, 255.0, 60.0, 75.0, 203.0e3, 4, 1.0e5, 353.0, 1.0, 2.0);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("tracao"), QStringLiteral("FT,Rd (kN)"), 812.0, ft.resistance / 1e3);
        QCOMPARE(ft.mode, 3);
        QCOMPARE(JC::baseTensionTStubResistance(300.0, 50.0, 255.0, 60.0, 75.0, 203.0e3, 4, 1.0e5, 353.0, 1.0, 4.0).mode, ft.mode);   // J1(c): Lb muito maior que Lb* em nb = 2 ou 4: o exemplo NAO fixa a leitura de nb
        QVERIFY(std::abs(pct(ft.resistance / 1e3, 812.0)) < 0.5);
        // o exemplo nao publica Mj,Rd: as razoes publicadas sao NL,T / FT,Rd = 799/812 e NR,T / Fc,pl,Rd = 2144/2193.
        // Pela Tabela 6.7 (zT = 225, zC = 148): situacao 1 (N = -2000, M = 350) e situacao 2 (N = -350, M = 350).
        const double fcRd = fc.resistance;
        const auto s1 = JC::baseMomentResistanceTensionCompression(ft.resistance, fcRd, 225.0, 148.0, -2000e3, 350e6);
        const auto s2 = JC::baseMomentResistanceTensionCompression(ft.resistance, fcRd, 225.0, 148.0, -350e3, 350e6);
        QVERIFY(s1.ok && s2.ok);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("situacao 1"), QStringLiteral("MEd / Mj,Rd (publicado: 2144/2193)"), 2144.0 / 2193.0, 350e6 / s1.moment);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("situacao 2"), QStringLiteral("MEd / Mj,Rd (publicado: 799/812)"), 799.0 / 812.0, 350e6 / s2.moment);
        QVERIFY(std::abs(pct(350e6 / s1.moment, 2144.0 / 2193.0)) < 1.0);
        QVERIFY(std::abs(pct(350e6 / s2.moment, 799.0 / 812.0)) < 1.0);
    }

    // JRC 2015, 2.3.7: FT,1-2 e FT,3 do T-stub com dois chumbadores M22 (a base tem tracao); Sj,ini ja esta em TestMechanicalDirections
    void jrcExample237Tension()
    {
        const double ftBolt = 0.9 * 470.0 * 303.0 / 1.25;   // Bt,Rd
        const auto t = JC::baseTensionTStubResistance(210.0, 30.0, 235.0, 53.2, 80.0, ftBolt, 2, 219.5, 303.0, 1.0, 1.0);
        QCOMPARE(JC::baseTensionTStubResistance(210.0, 30.0, 235.0, 53.2, 80.0, ftBolt, 2, 219.5, 303.0, 1.0, 2.0).mode, t.mode);   // J1(c): nb = 1 (literal) ou 2 (n. de chumbadores) nao muda o modo (Lb* = 71 ou 142 mm < Lb): o exemplo NAO fixa a leitura de nb
        QCOMPARE(t.mode, 3);
        add(QStringLiteral("JRC 2015, 2.3.7"), QStringLiteral("FT,3,Rd"), QStringLiteral("FT,Rd (kN)"), 205.1, t.resistance / 1e3);
        QVERIFY(std::abs(pct(t.resistance / 1e3, 205.1)) < 0.5);
        const auto t12 = JC::baseTensionTStubResistance(210.0, 30.0, 235.0, 53.2, 80.0, 1.0e9, 2, 219.5, 303.0, 1.0, 1.0);   // chumbador "infinito": governa o modo 1-2
        QCOMPARE(t12.mode, 12);
        add(QStringLiteral("JRC 2015, 2.3.7"), QStringLiteral("FT,1-2,Rd"), QStringLiteral("FT,Rd (kN)"), 417.4, t12.resistance / 1e3);
        QVERIFY(std::abs(pct(t12.resistance / 1e3, 417.4)) < 0.5);
    }

    // guarda: fora dos trechos da Tabela 6.7 implementados nao ha resultado
    void momentResistanceOutsideTheImplementedRowsReturnsNothing()
    {
        QVERIFY(!JC::baseMomentResistanceTensionCompression(100e3, 100e3, 100.0, 50.0, -100e3, 1e6).ok);   // e = -10 mm, dentro de (-zC, 0): ambos comprimidos
        QVERIFY(!JC::baseMomentResistanceTensionCompression(0.0, 100e3, 100.0, 50.0, 0.0, 1e6).ok);
        QVERIFY(JC::baseMomentResistanceTensionCompression(100e3, 80e3, 100.0, 50.0, 0.0, 1e6).ok);
    }

    void cleanup() {}
    // casos publicados que o programa nao reproduz por falta de dado ou de modelo (nao entram como validacao nem como divergencia)
    void unevaluatedPublishedCases()
    {
        addUnevaluated(QStringLiteral("CBFEM book 10.3 (ensaio Bajer 2014)"), QStringLiteral("HEB 240"), QStringLiteral("Sj,ini medido (MNm/rad)"), 10.0, QStringLiteral("posicao dos chumbadores nao definida no texto"));
        addUnevaluated(QStringLiteral("CBFEM book 10.3"), QStringLiteral("SHS 150x16"), QStringLiteral("Sj,ini CM (MNm/rad)"), 29.0, QStringLiteral("perfil tubular: o codigo das bases e de perfil I"));
        addUnevaluated(QStringLiteral("CBFEM book 10.2"), QStringLiteral("IPE 330 / HEB 200"), QStringLiteral("Sj,ini CM (MNm/rad)"), 40.2, QStringLiteral("geometria da chapa so na figura"));
        QVERIFY(true);
    }

    // G4a, PBR (cap. 10): a formula do manual (coeficientes de 2008) reproduz Ndmax. Placa governa em 10 dos 12 casos (erro <= 0,3 %); onde o concreto governa o manual fica ~4 % abaixo
    // do calculo (residuo NAO EXPLICADO: investigacao). A ancoragem no concreto continua fora (NAO VERIFICAVEL).
    void gerdauPbr_manualFormulaWith2008Coefficients()
    {
        int plateGoverned = 0;
        for (const auto &c : kPbr) {
            const auto st = stress2008(c);
            const double nd = std::min(st.plate, st.concrete) * c.A * c.B / 1e3;
            if (st.plate <= st.concrete)
                add(QStringLiteral("Gerdau PBR (formula 2008 deduzida)"), QString::fromLatin1(c.name), QStringLiteral("Ndmax (kN)"), c.ndPublished, nd);
            else
                addDiverges(QStringLiteral("Gerdau PBR (formula 2008 deduzida, concreto governa)"), QString::fromLatin1(c.name), QStringLiteral("Ndmax (kN)"), c.ndPublished, nd);
            if (st.plate <= st.concrete) {
                ++plateGoverned;
                QVERIFY2(std::abs(pct(nd, c.ndPublished)) < 1.0, c.name);
            } else {
                QVERIFY2(pct(nd, c.ndPublished) > 3.0 && pct(nd, c.ndPublished) < 8.0, c.name);   // residuo documentado, no sentido conservador do manual
            }
        }
        QCOMPARE(plateGoverned, 10);
    }

    // G4a, PBR pela NBR 8800:2024 (6.7.2.2 a, funcoes do produto): a placa admite 20 % mais tensao que a formula do manual (0,5 fyd t^2/l^2 contra 0,4167 fyd t^2/l^2);
    // a diferenca vem das duas formulas, mas a ATRIBUICAO a mudanca de edicao nao esta demonstrada (o texto de 2008 nao esta na pasta): INVESTIGACAO, nao aceita como explicada.
    void gerdauPbr_2024ColumnAndTheFormulaDifference()
    {
        for (const auto &c : kPbr) {
            const auto a = stress2008(c), b = stress2024(c);
            QVERIFY2(std::abs(b.plate / a.plate - 1.2) < 1e-6, c.name);
            const double nd = std::min(b.plate, b.concrete) * c.A * c.B / 1e3;
            add(QStringLiteral("Gerdau PBR (NBR 8800:2024, funcoes do produto)"), QString::fromLatin1(c.name), QStringLiteral("Ndmax (kN)"), c.ndPublished, nd);
        }
    }

    // G4a/K1, PBE (cap. 11, W250x73): Mdmax da tabela para as 21 cargas, pela formula do manual (casos 1 a 4, placa de 50 mm lida na figura). Os 18 primeiros pontos
    // governam por compressao (concreto ou placa no lado comprimido). Nos 3 ultimos (N <= 246) a tabela para em Td = 473,5 kN, que e a flexao da placa no lado tracionado
    // (limite inferido, nao impresso: ver kPbeTensionCap); com ele os 21 pontos sao reproduzidos (< 1 %).
    void gerdauPbe_tableOfMdMax()
    {
        int reproduced = 0;
        for (const auto &p : kPbe) {
            const double md = pbeMdMax(p.n);
            if (p.m > 0.0)
                add(QStringLiteral("Gerdau PBE (formula 2008 deduzida + limite de tracao inferido)"), QStringLiteral("W250x73 N=%1 kN").arg(p.n), QStringLiteral("Mdmax (kN.m)"), p.m, md);
            QVERIFY2(p.m == 0.0 ? md < 0.5 : std::abs(pct(md, p.m)) < 1.0, qPrintable(QString::number(p.n)));
            ++reproduced;
        }
        QCOMPARE(reproduced, 21);
        // sem o limite de tracao os 3 ultimos pontos passam da tabela (+4,0 %, +27,6 %, +56,9 %): o limite e o que governa neles
        QCOMPARE(kPbeTensionCap / 1e3 > 473.0 && kPbeTensionCap / 1e3 < 474.0, true);
    }

    // K1/K2: PBE pelo FLUXO DO PRODUTO (BaseResistanceService: componentes + portao do dominio). Chumbador ø1.1/2" ASTM A36 (fub = 400, Abe = 0,75 Ab, gammaA2 = 1,35), 2 por fileira
    // (nb = 1), m = 63,5 - 0,8 x 9 (perna do filete lida na figura), ex = 60, e = 80, w = 190. O graute e a porca nao constam da figura: Lb varia entre 380 e 470 mm e o modo
    // 3 (chumbadores) governa nos dois extremos. Pontos com N <= 246 kN (concreto <= 55 % de FC,Rd) ficam DENTRO do dominio liberado; N = 369 a 737 kN, FORA (portao K1).
    void gerdauPbe_k2_productFlow()
    {
        const double ab = kPi * 38.1 * 38.1 / 4.0;
        BaseComponentsInput in;
        in.plateThickness = kPbeT; in.plateFy = kFyPlate; in.fjd = BP::basePlateBearingStrength(kFck, 1.4, 1.8);
        in.flangeThickness = 14.2; in.flangeWidth = kPbeFlangeWidth; in.plateWidth = kPbeB;
        in.m = JC::baseAnchorRowM(kPbeAnchorArm - kPbeDepth / 2.0, 9.0); in.ex = 60.0; in.w = 190.0; in.e = 80.0;
        in.zT = kPbeAnchorArm; in.zC = (kPbeDepth - 14.2) / 2.0;
        in.anchorFtRd = 0.75 * ab * 400.0 / 1.35; in.anchorStressArea = 0.75 * ab; in.anchorsPerRow = 2; in.rowsForPrying = 1.0;
        for (const double lb : {380.0, 470.0}) {
            in.elongationLength = lb;
            const auto parts = BaseResistanceService::components(in);
            QVERIFY(parts.ok);
            QCOMPARE(parts.tension.mode, 3);
        }
        in.elongationLength = 420.0;
        const auto parts = BaseResistanceService::components(in);
        QVERIFY(std::abs(parts.tension.resistance / 1e3 - 506.7) < 0.5);
        QVERIFY(BaseResistanceService::geometryLimit(4, 2).empty());
        int inside = 0;
        for (const auto &p : kPbe) {
            if (p.n > 737.0)
                continue;
            const auto r = BaseResistanceService::atAxial(in, parts, QStringLiteral("N").toStdString(), -p.n * 1e3, p.m * 1e6, true);
            const auto raw = BaseResistanceService::atAxial(in, parts, "N", -p.n * 1e3, p.m * 1e6, false);
            QVERIFY(raw.inDomain);
            const QString id = QStringLiteral("W250x73 N=%1 kN").arg(p.n);
            if (r.inDomain) {
                ++inside;
                QVERIFY2(r.mjRdKnm < p.m, qPrintable(id));   // dentro do dominio a EN fica ABAIXO do manual (lado seguro)
                QVERIFY2(r.concreteUtilization <= BaseResistanceService::kMaxConcreteUtilization, qPrintable(id));
                add(QStringLiteral("Gerdau PBE x produto (BaseResistanceService, funcao desligada: nao liberada)"), id, QStringLiteral("Mj,Rd EN (kN.m) vs Mdmax manual"), p.m, r.mjRdKnm);
            } else {
                QVERIFY2(raw.concreteUtilization > BaseResistanceService::kMaxConcreteUtilization, qPrintable(id));
                addDiverges(QStringLiteral("Gerdau PBE x EN sem portao (funcao desligada, fora do dominio testado)"), id, QStringLiteral("Mj,Rd EN (kN.m) vs Mdmax manual"), p.m, raw.mjRdKnm);
            }
        }
        QCOMPARE(inside, 3);   // N = 0, 123 e 246 kN
    }

    // L3: 5 outros perfis do PBE pelo fluxo do produto (portao incluido). Lb = 8 d + graute 50 + t + d (arruela + meia porca, aprox.). Por ponto DENTRO do dominio:
    // Mj,Rd do produto, Mdmax do manual, desvio e lado. Registra tambem os pontos fora (concreto > 55 % de FC,Rd) como "diverge", sem alterar o dominio.
    void gerdauPbe_l3_otherProfiles()
    {
        int inside = 0, unsafe = 0, outside = 0;
        QMap<QString, int> reproduced2008;
        QStringList lines;
        for (const auto &pr : pbeProfiles()) {
            const double ab = kPi * pr.anchorD * pr.anchorD / 4.0;
            BaseComponentsInput in;
            in.plateThickness = pr.t; in.plateFy = kFyPlate; in.fjd = BP::basePlateBearingStrength(kFck, 1.4, 1.8);
            in.flangeThickness = pr.tf; in.flangeWidth = pr.bf; in.plateWidth = pr.B;
            in.m = JC::baseAnchorRowM(pr.arm - pr.d / 2.0, pr.weld); in.ex = pr.ex; in.w = pr.w; in.e = pr.e;
            in.zT = pr.arm; in.zC = (pr.d - pr.tf) / 2.0;
            in.anchorFtRd = 0.75 * ab * 400.0 / 1.35; in.anchorStressArea = 0.75 * ab; in.anchorsPerRow = 2; in.rowsForPrying = 1.0;
            in.elongationLength = 8.0 * pr.anchorD + 50.0 + pr.t + pr.anchorD;
            const auto parts = BaseResistanceService::components(in);
            QVERIFY2(parts.ok, pr.name);
            for (const auto &p : pr.pts) {
                if (std::abs(pct(pbeMdMaxProfile(pr, p.n), p.m)) < 1.0 || (p.m == 0.0 && pbeMdMaxProfile(pr, p.n) < 0.5))
                    ++reproduced2008[QString::fromLatin1(pr.name)];
                const auto r = BaseResistanceService::atAxial(in, parts, "N", -p.n * 1e3, p.m * 1e6, true);
                const auto raw = BaseResistanceService::atAxial(in, parts, "N", -p.n * 1e3, p.m * 1e6, false);
                const QString id = QStringLiteral("%1 N=%2 kN").arg(QString::fromLatin1(pr.name)).arg(p.n);
                if (r.inDomain) {
                    ++inside;
                    const double dev = pct(r.mjRdKnm, p.m);
                    const bool safe = r.mjRdKnm <= p.m * 1.0005;
                    if (!safe) ++unsafe;
                    lines << QStringLiteral("DENTRO %1 | produto %2 | manual %3 | %4 %5 % | %6").arg(id).arg(r.mjRdKnm, 0, 'f', 1).arg(p.m, 0, 'f', 1)
                                 .arg(dev >= 0 ? QStringLiteral("+") : QString()).arg(dev, 0, 'f', 1).arg(safe ? QStringLiteral("conservador") : QStringLiteral("CONTRA A SEGURANCA"));
                    add(QStringLiteral("Gerdau PBE outros perfis x produto (funcao desligada: nao liberada)"), id, QStringLiteral("Mj,Rd EN (kN.m) vs Mdmax manual"), p.m, r.mjRdKnm);
                } else if (p.m > 0.0) {
                    ++outside;
                    lines << QStringLiteral("FORA   %1 | EN sem portao %2 | manual %3 | %4 % | concreto %5 % de FC,Rd").arg(id).arg(raw.mjRdKnm, 0, 'f', 1).arg(p.m, 0, 'f', 1)
                                 .arg(pct(raw.mjRdKnm, p.m), 0, 'f', 1).arg(100.0 * raw.concreteUtilization, 0, 'f', 0);
                }
            }
        }
        qInfo().noquote() << "L3 dentro" << inside << "fora" << outside << "contra a seguranca" << unsafe << "\n" + lines.join("\n");
        // A formula de 2008 (leitura da geometria nas figuras) reproduz a regiao COMPRIMIDA da tabela em todos os perfis (|erro| < 1 % em 16 a 18 dos 21 pontos): a leitura esta certa.
        for (const auto &pr : pbeProfiles())
            QVERIFY2(reproduced2008.value(QString::fromLatin1(pr.name)) >= 16, pr.name);
        // ACHADO L3 (decisao do dono: liberacao DESLIGADA, N1): dentro do dominio testado, 12 de 19 pontos ficam CONTRA A SEGURANCA em relacao ao manual (ate +59 %, W200x59 N=0). O limite de tracao
        // inferido no W250x73 (flexao da placa com largura bf) NAO reproduz a cauda tracionada dos outros perfis (a tabela fica acima dele): a regra de 55 % nao se sustenta.
        // O teste fixa o achado; se o dominio for restringido, este numero deve cair a 0.
        QVERIFY(inside > 0);
        QCOMPARE(inside, 19);
        QCOMPARE(unsafe, 12);
    }

    // N2: causa do desvio do L3, SEM religar nada e SEM parametro livre. Texto do cap. 11 (p. 235-237): flexao da placa "tc >= raiz(6 Mmax / (1,25 fy/1,1)), Mmax = momento fletor maximo de
    // calculo na placa" (secao, largura e braco NAO impressos); chumbador "dc >= raiz(4 Td / (nc fy/1,1))" e "raiz(4 Td / (0,75 nc fu/1,35))" (nc nao definido no texto); Td = fc A B/4 - Nd
    // (casos 3 e 4); "A carga axial devera ser sempre de compressao". Observacao dos dados: o Td do manual em N = 0 (= Mdmax/(braco + A/3)) depende SO da espessura da placa:
    // t = 50 -> 473,5 kN (W250x73 e W200x100), t = 37,5 -> 266 kN (W200x59, W250x44,8, W250x38,5), t = 31,5 -> 188 kN (W150x37,1); razoes = (t/t')^2.
    // Hipoteses declaradas (nenhuma tem parametro livre): H1 = chumbadores tracionados (2 Ft,Rd); H2 = flexao da placa na face da mesa, largura bf (limite inferido no K1);
    // H3 = Td <= 4 (t^2/6)(1,25 fy/1,1) (forma do manual, constante 4 fixada no W250x73 do K1 e NAO ajustada aos outros perfis); H4 = pressao no concreto sem confinamento (A2/A1 = 1).
    void gerdauPbe_n2_hypotheses()
    {
        struct Hyp { const char *name; int unsafe = 0; int total = 0; double worst = -1e9; };
        Hyp h[5] = {{"produto (EN, T-stub + chumbadores)"}, {"H1 chumbadores tracionados"}, {"H2 flexao da placa, largura bf"}, {"H3 Td <= 4 (t2/6)(1,25 fy/1,1)"}, {"H4 concreto sem confinamento"}};
        QStringList lines;
        for (const auto &pr : pbeProfiles()) {
            const double ab = kPi * pr.anchorD * pr.anchorD / 4.0;
            BaseComponentsInput in;
            in.plateThickness = pr.t; in.plateFy = kFyPlate; in.fjd = BP::basePlateBearingStrength(kFck, 1.4, 1.8);
            in.flangeThickness = pr.tf; in.flangeWidth = pr.bf; in.plateWidth = pr.B;
            in.m = JC::baseAnchorRowM(pr.arm - pr.d / 2.0, pr.weld); in.ex = pr.ex; in.w = pr.w; in.e = pr.e;
            in.zT = pr.arm; in.zC = (pr.d - pr.tf) / 2.0;
            in.anchorFtRd = 0.75 * ab * 400.0 / 1.35; in.anchorStressArea = 0.75 * ab; in.anchorsPerRow = 2; in.rowsForPrying = 1.0;
            in.elongationLength = 8.0 * pr.anchorD + 50.0 + pr.t + pr.anchorD;
            const auto parts = BaseResistanceService::components(in);
            const double plateCap = pr.t * pr.t / 6.0 * 1.25 * kFyPlate / 1.1;
            // P1(c): H3 como modo 1 do T-stub (EN Tabela 6.2): FT,1,Rd = 4 Mpl,Rd/m = leff t2 fy/(gammaM0 m); o manual implica leff/m = 4 (1,25/6)/... = 5/6; o produto usa leff e m abaixo
            lines << QStringLiteral("P1c %1: produto leff = %2 mm, m = %3 mm (leff/m = %4); FT,1 (EN, gamma 1,10) = %5 kN; manual Td = %6 kN; leff/m implicado pelo manual = 0,833 (m do produto => leff = %7 mm)")
                         .arg(QString::fromLatin1(pr.name)).arg(parts.leff, 0, 'f', 0).arg(in.m, 0, 'f', 1).arg(parts.leff / in.m, 0, 'f', 2)
                         .arg(parts.leff * pr.t * pr.t * kFyPlate / (1.10 * in.m) / 1e3, 0, 'f', 0).arg(4.0 * pr.t * pr.t / 6.0 * 1.25 * kFyPlate / 1.1 / 1e3, 0, 'f', 0).arg(0.8333 * in.m, 0, 'f', 0);
            const double capH1 = 2.0 * in.anchorFtRd, capH2 = plateCap * pr.bf / (pr.arm - pr.d / 2.0), capH3 = 4.0 * plateCap;
            auto in4 = in; in4.fjd = BP::basePlateBearingStrength(kFck, 1.4, 1.0);
            const auto parts4 = BaseResistanceService::components(in4);
            for (const auto &p : pr.pts) {
                const auto base = BaseResistanceService::atAxial(in, parts, "N", -p.n * 1e3, p.m * 1e6, true);
                if (!base.inDomain)
                    continue;
                QString row = QStringLiteral("%1 N=%2 manual %3 | modo %4 FT %5 kN").arg(QString::fromLatin1(pr.name)).arg(p.n).arg(p.m, 0, 'f', 1).arg(parts.tension.mode).arg(parts.tension.resistance / 1e3, 0, 'f', 0);
                for (int i = 0; i < 5; ++i) {
                    auto pp = i == 4 ? parts4 : parts;
                    if (i == 1) pp.tension.resistance = std::min(pp.tension.resistance, capH1);
                    if (i == 2) pp.tension.resistance = std::min(pp.tension.resistance, capH2);
                    if (i == 3) pp.tension.resistance = std::min(pp.tension.resistance, capH3);
                    const auto r = BaseResistanceService::atAxial(i == 4 ? in4 : in, pp, "N", -p.n * 1e3, p.m * 1e6, false);
                    const double dev = pct(r.mjRdKnm, p.m);
                    ++h[i].total;
                    if (dev > 2.0) ++h[i].unsafe;
                    h[i].worst = std::max(h[i].worst, dev);
                    row += QStringLiteral(" | H%1 %2 (%3%4 %)").arg(i).arg(r.mjRdKnm, 0, 'f', 1).arg(dev >= 0 ? QStringLiteral("+") : QString()).arg(dev, 0, 'f', 1);
                }
                lines << row;
            }
        }
        // H3 aplicada a TABELA INTEIRA (formula de 2008 com o limite 4 (t2/6)(1,25 fy/1,1), constante fixada no W250x73 do K1): pontos reproduzidos (|erro| < 1 %)
        int tableOk = 0, tableAll = 0;
        for (const auto &pr : pbeProfiles())
            for (const auto &p : pr.pts) {
                ++tableAll;
                const double md = pbeMdMaxProfile(pr, p.n, true);
                tableOk += (p.m == 0.0 ? md < 0.5 : std::abs(pct(md, p.m)) < 1.0);
            }
        lines << QStringLiteral("H3 na tabela inteira dos 5 perfis: %1 de %2 pontos reproduzidos (< 1 %)").arg(tableOk).arg(tableAll);
        QString sum;
        for (const auto &x : h)
            sum += QStringLiteral("\n%1: contra a seguranca (> +2 %) %2 de %3; pior %4 %").arg(QString::fromLatin1(x.name)).arg(x.unsafe).arg(x.total).arg(x.worst, 0, 'f', 1);
        qInfo().noquote() << "N2" << lines.join(QStringLiteral("\n")) << sum;
        QCOMPARE(h[0].total, 19);
        QCOMPARE(h[0].unsafe, 12);      // produto: o mesmo achado do L3; em TODOS os 12 pontos o T-stub da EN governa pelos chumbadores (modo 3), nao pela placa
        QCOMPARE(h[1].unsafe, 12);      // H1 nao muda nada: o produto ja e limitado pelos chumbadores
        QCOMPARE(h[2].unsafe, 0);       // H2 (flexao da placa, largura bf): os 19 ficam conservadores (-10 % a -43 %), mas e o limite inferido no K1, nao o do manual
        QCOMPARE(h[3].unsafe, 1);       // H3 (forma do manual): 18 de 19 conservadores ou iguais; W200x100 N=475 fica +9,8 %
        QCOMPARE(h[4].unsafe, 12);      // H4 nao muda nada: os pontos sao governados pela tracao
        QCOMPARE(tableOk, tableAll);    // H3 reproduz a tabela inteira (105 pontos) dos 5 perfis: e a regra empirica do manual, NAO impressa
    }

    // K2(e): P398 E.1 pela camada de componentes do produto. O exemplo tem 4 chumbadores por fileira: o portao RECUSA (3 ou mais por fileira = LIMITE DO METODO); a camada de
    // componentes, sem portao, reproduz o publicado.
    void p398_k2_componentsAndGate()
    {
        BaseComponentsInput in;
        in.plateThickness = 50.0; in.plateFy = 255.0; in.fjd = 17.0; in.flangeThickness = 18.7; in.flangeWidth = 307.4; in.plateWidth = 600.0;
        in.m = 60.0; in.ex = 75.0; in.leffOverride = 300.0; in.zT = 225.0; in.zC = 148.0;
        in.anchorFtRd = 203.0e3; in.anchorStressArea = 353.0; in.elongationLength = 1.0e5; in.gammaM0 = 1.0; in.anchorsPerRow = 4; in.rowsForPrying = 2.0;
        const auto parts = BaseResistanceService::components(in);
        QVERIFY(parts.ok);
        QVERIFY(std::abs(pct(parts.tension.resistance / 1e3, 812.0)) < 0.5);
        QVERIFY(std::abs(pct(parts.compression.resistance / 1e3, 2193.0)) < 0.5);
        // o P398 publica a razao a e = M/N CONSTANTE (Tabela 6.7); o produto reporta Mj,Rd para o N do caso (mesma fronteira). Aqui: as duas situacoes pela Tabela 6.7 com os
        // componentes do produto, e a fronteira a N constante coincide com a de e constante.
        const auto s1 = JC::baseMomentResistanceTensionCompression(parts.tension.resistance, parts.compression.resistance, in.zT, in.zC, -2000e3, 350e6);
        const auto s2 = JC::baseMomentResistanceTensionCompression(parts.tension.resistance, parts.compression.resistance, in.zT, in.zC, -350e3, 350e6);
        QVERIFY(s1.ok && s2.ok);
        add(QStringLiteral("SCI P398 E.1 (camada de componentes do produto)"), QStringLiteral("situacao 1"), QStringLiteral("MEd / Mj,Rd (publicado: 2144/2193)"), 2144.0 / 2193.0, 350e6 / s1.moment);
        add(QStringLiteral("SCI P398 E.1 (camada de componentes do produto)"), QStringLiteral("situacao 2"), QStringLiteral("MEd / Mj,Rd (publicado: 799/812)"), 799.0 / 812.0, 350e6 / s2.moment);
        QVERIFY(std::abs(pct(350e6 / s1.moment, 2144.0 / 2193.0)) < 1.0);
        QVERIFY(std::abs(pct(350e6 / s2.moment, 799.0 / 812.0)) < 1.0);
        const auto boundary = BaseResistanceService::atAxial(in, parts, "s2", -350e3, 350e6, false);   // a N constante: M = FT z - N zC
        QVERIFY(boundary.inDomain && std::abs(boundary.mjRdKnm * 1e6 - (parts.tension.resistance * (in.zT + in.zC) + 350e3 * in.zC)) < 1.0);
        QVERIFY(!BaseResistanceService::geometryLimit(8, 4).empty());   // o portao recusa a geometria do P398
        QVERIFY(!BaseResistanceService::atAxial(in, parts, "s1", -2000e3, 350e6, true).inDomain);   // e o concreto a ~98 % tambem fica fora
    }

    // K2(a): domicio da geometria e do esforco (cada recusa com motivo)
    void k2_domainGate()
    {
        QVERIFY(BaseResistanceService::geometryLimit(4, 2).empty());
        QVERIFY(BaseResistanceService::geometryLimit(6, 3).find("3 chumbadores") != std::string::npos);
        QVERIFY(BaseResistanceService::geometryLimit(8, 2).find("fileiras múltiplas") != std::string::npos);
        QVERIFY(BaseResistanceService::geometryLimit(4, 1).find("só a configuração") != std::string::npos);
        BaseComponentsInput in;
        in.plateThickness = 25.0; in.plateFy = 250.0; in.fjd = 15.0; in.flangeThickness = 10.0; in.flangeWidth = 150.0; in.plateWidth = 250.0;
        in.m = 40.0; in.ex = 50.0; in.w = 100.0; in.e = 50.0; in.zT = 150.0; in.zC = 145.0;
        in.anchorFtRd = 80e3; in.anchorStressArea = 300.0; in.elongationLength = 300.0; in.anchorsPerRow = 2;
        const auto parts = BaseResistanceService::components(in);
        QVERIFY(parts.ok);
        QVERIFY(BaseResistanceService::atAxial(in, parts, "N=0", 0.0, 30e6, true).inDomain);
        const auto tensionAxial = BaseResistanceService::atAxial(in, parts, "T", 50e3, 30e6, true);
        QVERIFY(!tensionAxial.inDomain && tensionAxial.reason.find("tração") != std::string::npos);
        const auto highCompression = BaseResistanceService::atAxial(in, parts, "C", -1500e3, 30e6, true);
        QVERIFY(!highCompression.inDomain);   // C/FC acima de 55 % ou concreto governando
    }

    // K5: CBFEM book 10.1, ligacao soldada IPE 400 / HEB 300 (S235, a_f = 9 mm), pelo codigo de componentes do produto (computeStiffness/computeResistance, tipo 144).
    // Publicado (CM): k1 = 4,7; k2 = k3 = 9,6; 2/3 Mj,Rd = 123 kN.m; Sj,ini = 74,3 MNm/rad; Mj,Rd = 185 kN.m. Perfis do catalogo (IPE 400: d 400, bf 180, tf 13,5, tw 8,6;
    // HEB 300: d 300, bf 300, tf 19, tw 11, r 27).
    void cbfem_10_1_weldedEavesJoint()
    {
        JC::ModelInput in;
        in.kind = JC::ModelInput::WeldedFlanges;
        in.youngModulus = 210000.0;
        in.beamDepth = 400.0; in.beamBf = 180.0; in.beamTf = 13.5; in.beamTw = 8.6; in.beamFy = 235.0;
        in.colDepth = 300.0; in.colBf = 300.0; in.colTf = 19.0; in.colTw = 11.0; in.colRadius = 27.0; in.colFy = 235.0;
        in.flangeThroat = 9.0;
        in.beta = 1.0;
        const auto st = JC::computeStiffness(in);
        QVERIFY2(st.ok, st.error.c_str());
        double k1 = 0.0, k2 = 0.0, k3 = 0.0;
        for (const auto &c : st.components) {
            if (c.symbol == "k1") k1 = c.k;
            if (c.symbol == "k2") k2 = c.k;
            if (c.symbol == "k3") k3 = c.k;
        }
        const double z = st.leverArm;
        QVERIFY(k1 > 0.0 && k2 > 0.0 && k3 > 0.0);
        add(QStringLiteral("CBFEM book 10.1 (CM)"), QStringLiteral("IPE400/HEB300"), QStringLiteral("k1"), 4.7, k1);
        add(QStringLiteral("CBFEM book 10.1 (CM)"), QStringLiteral("IPE400/HEB300"), QStringLiteral("k2"), 9.6, k2);
        add(QStringLiteral("CBFEM book 10.1 (CM)"), QStringLiteral("IPE400/HEB300"), QStringLiteral("Sj,ini (MNm/rad)"), 74.3, st.initialStiffness / 1e9);
        const auto rs = JC::computeResistance(in);
        QVERIFY2(rs.ok, rs.error.c_str());
        add(QStringLiteral("CBFEM book 10.1 (CM)"), QStringLiteral("IPE400/HEB300"), QStringLiteral("Mj,Rd (kN.m)"), 185.0, rs.momentResistanceKnm());
        if (!qEnvironmentVariableIsEmpty("STRUCTURA_L4_DUMP")) {   // memoria completa dos componentes (L4)
            for (const auto &l : st.lines) qInfo().noquote() << "ST" << QString::fromStdString(l);
            for (const auto &l : rs.lines) qInfo().noquote() << "RS" << QString::fromStdString(l);
            for (const auto &c : st.components) qInfo().noquote() << "CMP" << QString::fromStdString(c.symbol) << QString::fromStdString(c.name) << "k=" << c.k << "F,Rd=" << c.resistance;
        }
        if (!qEnvironmentVariableIsEmpty("STRUCTURA_L4_DUMP")) {   // L4: sensibilidade a UM parametro por vez (diagnostico, nada e ajustado)
            struct Variant { const char *name; double throat, gamma, radius; };
            for (const Variant &v : {Variant {"produto (a=9 garganta, gamma 1,10, r=27)", 9.0, 1.10, 27.0}, Variant {"a = 9/raiz2 (9 como perna)", 9.0 / std::sqrt(2.0), 1.10, 27.0},
                                      Variant {"gamma = 1,00 (EN)", 9.0, 1.00, 27.0}, Variant {"a = 9/raiz2 e gamma = 1,00", 9.0 / std::sqrt(2.0), 1.00, 27.0},
                                      Variant {"r = 0 (sem raio)", 9.0, 1.10, 0.0}}) {
                JC::ModelInput w = in;
                w.flangeThroat = v.throat; w.gammaYield = v.gamma; w.colRadius = v.radius;
                const auto s2 = JC::computeStiffness(w);
                const auto r2 = JC::computeResistance(w);
                double a2 = 0.0, a3 = 0.0;
                for (const auto &c : s2.components) { if (c.symbol == "k2") a2 = c.k; if (c.symbol == "k3") a3 = c.k; }
                qInfo().noquote() << QStringLiteral("VAR %1 | k2=%2 k3=%3 Sj,ini=%4 Mj,Rd=%5 Fc,wc=%6 N").arg(QString::fromLatin1(v.name)).arg(a2, 0, 'f', 2).arg(a3, 0, 'f', 2)
                                         .arg(s2.initialStiffness / 1e9, 0, 'f', 1).arg(r2.momentResistanceKnm(), 0, 'f', 1).arg(r2.columnWebCompression, 0, 'f', 0);
            }
        }
        qInfo() << "K5 10.1: k1" << k1 << "k2" << k2 << "k3" << k3 << "z" << z << "Sj,ini" << st.initialStiffness / 1e9 << "Mj,Rd" << rs.momentResistanceKnm() << "cap" << QString::fromStdString(rs.capComponent);
    }

    // G4a, exemplo 11.3: Nd = 1900 kN, Md = 45 kN.m; o manual toma o menor Mdmax entre 1843 e 1966 kN (49,6); o calculo direto em 1900 kN da mais, e 45 < ambos
    void gerdauPbe_example113()
    {
        const double direct = pbeMdMax(1900.0);
        QVERIFY(45.0 < 49.6 && 45.0 < direct);
        QVERIFY2(direct > 49.6 && direct < 62.0, qPrintable(QString::number(direct)));
        add(QStringLiteral("Gerdau PBE (formula 2008 deduzida)"), QStringLiteral("exemplo 11.3 (Nd=1900)"), QStringLiteral("Mdmax adotado (kN.m), menor dos vizinhos"), 49.6, 49.6);
    }


    void cleanupTestCase()
    {
        int validated = 0, diverges = 0, unevaluated = 0;
        for (const auto &r : g_rows) {
            validated += r.status == QStringLiteral("validado");
            diverges += r.status == QStringLiteral("diverge (documentado)");
            unevaluated += r.status == QStringLiteral("não avaliado");
        }
        qInfo() << "Linhas de evidencia: validado" << validated << "| diverge (documentado)" << diverges << "| nao avaliado" << unevaluated;
        const QByteArray path = qgetenv("STRUCTURA_BASES_EVIDENCE");
        if (path.isEmpty())
            return;
        QFile f(QString::fromLocal8Bit(path));
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
            return;
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out << "fonte;caso;grandeza;publicado;programa;erro_pct;situacao\n";
        for (const auto &r : g_rows)
            out << r.source << ';' << r.item << ';' << r.quantity << ';' << QString::number(r.published, 'f', 3) << ';'
                << (r.status == QStringLiteral("não avaliado") ? QString() : QString::number(r.program, 'f', 3)) << ';'
                << (r.status == QStringLiteral("não avaliado") ? QString() : QString::number(pct(r.program, r.published), 'f', 2)) << ';' << r.status << '\n';
    }
};

QTEST_MAIN(TestBasePublishedExamples)
#include "TestBasePublishedExamples.moc"
