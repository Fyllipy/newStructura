#pragma once

#include <string>
#include <vector>

namespace Structura::Design::Connections {

/// Chapa de reforco da alma: as dimensoes que o programa lista, (d - 2 tf) x bf, nao atendem NBR 8800:2024, 5.7.7.2 — nao podem ir para fabricacao.
inline constexpr const char *kIndicativeDoublerNote = "DIMENSÕES INDICATIVAS — NÃO FABRICAR; definir pelo projetista (5.7.7.2)";

/// Parafuso (ABNT NBR 8800:2024, Tabela A.3). Unidades: MPa e mm.
struct BoltGrade {
    std::string name;
    double fyb {0.0};
    double fub {0.0};
    bool highStrength {false};   ///< plano de corte pode ficar fora da rosca (0,56) quando a ligacao o garantir
};

const std::vector<BoltGrade> &boltGrades();

/// Diametro do furo-padrao (Tabela 14) para o diametro do parafuso (mm).
double standardHoleDiameter(double boltDiameter);
/// Distancia minima do centro do furo-padrao a borda (Tabela 16), mm.
double minimumEdgeDistance(double boltDiameter);

/// Razao atribuida a uma verificacao NAO VERIFICAVEL e a uma avaliacao sem nenhuma verificacao executada: nunca e aprovacao.
constexpr double kUnverifiableRatio = 1.0e9;
/// Resistencia de calculo INDEFINIDA por geometria impossivel (distancia livre <= 0, comprimento liquido <= 0, fator de pega zerado): as funcoes de resistencia a
/// devolvem em vez de 0, e `normalizeInvalidResistances` a converte em NAO VERIFICAVEL com a causa. Zero fisico legitimo (atrito com Ft,Sd >= 1,13 FTb; Qf = 0 do
/// banzo tubular sobrecarregado) NAO usa este valor e continua sendo reprovacao.
constexpr double kInvalidResistance = -1.0;

/// Estado de uma verificacao. Uma verificacao obrigatoria nunca desaparece da relacao: ou foi avaliada, ou e declarada nao verificavel
/// (dados insuficientes/invalidos), ou e declarada nao aplicavel COM justificativa. `Information` so registra um dado usado (ex.: secao do pilar).
enum class CheckStatus {
    Evaluated,       ///< calculada: APROVADO (razao <= 1) ou REPROVADO (razao > 1)
    Unverifiable,    ///< NAO VERIFICAVEL - DADOS INSUFICIENTES: impede a aprovacao global
    NotApplicable,   ///< NAO APLICAVEL - COM JUSTIFICATIVA (campo `reason`): nao impede a aprovacao
    Information,     ///< registro informativo (nao e verificacao)
    Complementary    ///< metodo complementar (ex.: T-stub EN): tem demanda/resistencia para exibicao, mas NUNCA entra em Summary/maxRatio/aprovacao
};

/// ORIGEM explicita de uma verificacao: identifica o seu papel sem depender do texto do nome (consumidores que filtram verificacoes usam isto).
enum class CheckOrigin {
    Design,                    ///< verificacao tradicional de dimensionamento (padrao)
    ColumnFlangeLeverNbr,      ///< A2, Camada A: efeito de alavanca na mesa do pilar, NBR 8800:2024, 6.3.5.4 (participa da aprovacao)
    ColumnFlangeLeverEn,       ///< A2, Camada B: T-stub EN 1993-1-8 (complementar, informativa)
    DivergenceWarning,         ///< A2: advertencia de divergencia entre as camadas A e B (informativa)
    ColumnSectionInfo,         ///< registro informativo da secao do pilar utilizada
    Information                ///< demais registros informativos
};

struct Check {
    std::string name;
    std::string clause;
    double demand {0.0};      ///< solicitacao de calculo
    double resistance {0.0};  ///< resistencia de calculo
    std::string unit;         ///< "kN", "mm", ...
    bool minimumRule {false}; ///< true: regra de valor minimo (requisito: valor >= minimo); false: razao demanda/resistencia
    bool rangeRule {false};   ///< faixa de validade/disposicao: razao 0 enquanto atendida, > 1 se violada (demand = valor, resistance = limite)
    bool rangeLower {false};  ///< rangeRule com limite inferior (valor >= limite); senao limite superior (valor <= limite)
    bool upperLimit {false};  ///< minimumRule que na verdade e um LIMITE SUPERIOR (demand = limite, resistance = valor adotado): so a EXIBICAO troca as colunas (VE3); a conta nao muda
    std::vector<std::string> lines;   ///< memoria: formulas e valores substituidos
    CheckStatus status {CheckStatus::Evaluated};
    std::string reason;               ///< Unverifiable: o que falta ou esta invalido; NotApplicable: justificativa
    std::string unverifiableKind;     ///< Unverifiable: categoria quando NAO e dado ausente (ex.: "LIMITE DO MÉTODO"); vazio = dados insuficientes
    CheckOrigin origin {CheckOrigin::Design};   ///< papel da verificacao (nao muda o calculo nem a aprovacao)
    double ratio() const
    {
        if (status == CheckStatus::Unverifiable) {
            return kUnverifiableRatio;
        }
        if (status == CheckStatus::NotApplicable || status == CheckStatus::Information || status == CheckStatus::Complementary) {
            return 0.0;
        }
        if (rangeRule) {
            if (rangeLower) {
                return demand + 1e-9 >= resistance ? 0.0 : (demand > 0.0 ? resistance / demand : 1e9);
            }
            return demand <= resistance + 1e-9 ? 0.0 : (resistance > 0.0 ? demand / resistance : 1e9);
        }
        if (minimumRule) {
            return demand > 0.0 ? resistance / demand : 0.0;   // resistance guarda o minimo exigido, demand o valor adotado
        }
        return resistance > 0.0 ? demand / resistance : (demand > 0.0 ? 1e9 : 0.0);
    }
    bool ok() const { return status != CheckStatus::Unverifiable && ratio() <= 1.0 + 1e-9; }
    /// Rotulo exibido ao usuario: APROVADO, REPROVADO, NAO VERIFICAVEL - DADOS INSUFICIENTES, NAO APLICAVEL - COM JUSTIFICATIVA ou INFORMACAO.
    [[nodiscard]] std::string statusLabel() const;
};

/// Verificacao que NAO pode ser realizada (dados obrigatorios ausentes ou invalidos): registra a ocorrencia e a razao e impede a aprovacao global.
Check unverifiableCheck(const std::string &name, const std::string &clause, const std::string &reason, const std::vector<std::string> &details = {});
/// Verificacao de DETALHAMENTO que significa impossibilidade fisica (peca maior que o espaco onde deve estar: tala x alma entre mesas, chapa x viga, pino x furo...):
/// se `fit` nao e atendida, vira NAO VERIFICAVEL ("a peca nao cabe", com a conta); atendida, e devolvida inalterada. Regras de boa pratica que a peca cumpre
/// fisicamente (0,5 d, 0,2 d, mesa x chapa) NAO passam por aqui e continuam reprovacao.
Check physicalFit(Check fit, const std::string &cause = {});
/// Decisao 2 (validacao relacional): o furo/parafuso NAO CABE na peca (sobrepoe o vizinho ou rompe a borda). Devolve a verificacao NAO VERIFICAVEL com a causa;
/// o chamador so a usa quando a geometria e impossivel. Furo que cabe mas viola o minimo da norma continua reprovacao (nao passa por aqui).
Check holeDoesNotFitCheck(const Check &check, const std::string &cause);
/// Verificacao nao aplicavel, SEMPRE com justificativa. Nao pode ser usada para esconder dados invalidos.
Check notApplicableCheck(const std::string &name, const std::string &clause, const std::string &justification);
/// Registro informativo de um dado utilizado (por exemplo, a secao efetiva do pilar).
Check informationCheck(const std::string &name, const std::string &clause, const std::vector<std::string> &lines);

/// Resultado global de um conjunto de verificacoes.
struct Summary {
    enum Status {
        Approved,     ///< >= 1 verificacao executada, nenhuma reprovada e nenhuma nao verificavel
        Failed,       ///< pelo menos uma verificacao reprovada
        Incomplete    ///< nao ha verificacao executada (lista vazia) ou ha verificacao nao verificavel: NUNCA e aprovacao
    };
    Status status {Incomplete};
    int executed {0};          ///< verificacoes calculadas (aprovadas + reprovadas)
    int failed {0};
    int unverifiable {0};
    int notApplicable {0};
    double worstRatio {kUnverifiableRatio};
    std::vector<std::string> problems;   ///< razoes das verificacoes nao verificaveis (e "nenhuma verificacao executada")
    [[nodiscard]] std::string label() const;   ///< APROVADA, REPROVADA ou NAO VERIFICAVEL - DADOS INSUFICIENTES
};
Summary summarize(const std::vector<Check> &checks);

/// Marca de "nao verificavel" em aproveitamentos guardados (eta): >= este valor nunca e um numero de engenharia (os desenhos ja usam 1e8).
constexpr double kUnverifiableEtaFloor = 1.0e8;
/// Teto do aproveitamento guardado de uma ligacao REPROVADA: razoes ilimitadas (resistencia nula com demanda = 1e9) sao limitadas a este valor, SEMPRE abaixo de
/// kUnverifiableEtaFloor. Assim o `eta` guardado (unico dado de resistencia no .dat) distingue "reprovada" (<= teto) de "nao verificavel" (>= piso) sem mudar o formato.
constexpr double kFailedRatioCap = 1.0e6;
/// Aproveitamento a guardar/exibir para um conjunto de verificacoes: REPROVACAO TEM PRECEDENCIA (como em summarize: status Failed). Com alguma verificacao reprovada
/// devolve a maior razao calculada, limitada a kFailedRatioCap; sem reprovacao devolve summarize().worstRatio (1e9 se ha nao verificavel ou nada executado).
double reportedRatio(const std::vector<Check> &checks);
/// Uma verificacao calculada com resistencia de calculo NEGATIVA ou nao finita (ex.: area liquida negativa por geometria invalida) nao e reprovacao: e geometria invalida.
/// Converte essas verificacoes em NAO VERIFICAVEL com a causa (mantendo a memoria) e devolve quantas converteu. Regras de minimo/faixa nao entram (la a "resistencia" guarda o limite).
int normalizeInvalidResistances(std::vector<Check> &checks);

struct BoltedInput {
    BoltGrade grade;
    double db {20.0};               ///< mm
    bool threadInShearPlane {true}; ///< plano de corte passa pela rosca (0,45) ou nao (0,56, so alta resistencia)
    int shearPlanes {1};
    int nx {2};                     ///< parafusos ao longo de x do grupo
    int ny {1};
    double sx {70.0};               ///< espacamento em x (mm)
    double sy {70.0};
    double plateThickness {10.0};   ///< menor espessura da parte ligada que governa a pressao de contato (mm)
    double plateFu {400.0};         ///< MPa
    double detailThickness {0.0};   ///< 6.3.10: espessura da parte ligada menos espessa, para o espacamento maximo (mm); 0 = plateThickness
    double edgeThickness {0.0};     ///< 6.3.12: espessura da parte ligada cuja borda se mede (mm); 0 = plateThickness
    double endDistance {35.0};      ///< distancia do centro do furo extremo a borda, na direcao da forca (mm)
    double edgeDistance {35.0};     ///< distancia a borda transversal (mm)
    bool deformationLimit {true};   ///< deformacao no furo em servico e limitacao de projeto (1,2 / 2,4)
    double grip {0.0};              ///< comprimento de pega (mm); 0 = nao informado. Acima de 5 db reduz Fv,Rd (6.3.7)
    bool pretensioned {false};      ///< parafuso de alta resistencia com protensao inicial: a pega longa nao reduz (6.3.7)
    double connectionLength {0.0};  ///< emenda de barra tracionada por contato: comprimento na direcao da forca (mm); > 950 majora Fv,Sd e Fc,Sd em 1,20 (6.3.8)
    // esforcos de calculo (N, N.mm)
    double shearX {0.0};
    double shearY {0.0};
    double momentZ {0.0};           ///< momento no plano do grupo, em torno do centroide
    double tension {0.0};           ///< tracao total, dividida igualmente (efeito alavanca nao considerado)
    double gammaA2 {1.35};
};

std::vector<Check> checkBolted(const BoltedInput &input);
/// Resistencias de calculo de um parafuso por plano de corte (6.3.3.2) e a pressao de contato/rasgamento no furo (6.3.3.3), N.
double boltShearResistance(const BoltedInput &input);
double boltBearingResistance(const BoltedInput &input);

/// Efeito de alavanca (NBR 8800:2024, 6.3.5): espessura da placa tracionada por parafusos (placa rigida, 6.3.5.3, e flexivel, 6.3.5.4).
struct PryingInput {
    double db {20.0};
    double tensionForce {0.0};      ///< Ft,0,Sd: tracao de calculo por parafuso, sem alavanca (N)
    double boltResistance {0.0};    ///< Ft,Rd: resistencia de calculo do parafuso a tracao (N)
    double a {35.0};                ///< distancia do eixo do parafuso a borda livre da placa (mm); limitada a 1,25 b
    double b {35.0};                ///< distancia do eixo do parafuso a face da alma/aba que traciona a placa (mm)
    double p {70.0};                ///< largura tributaria do parafuso (mm)
    double holeWidth {22.0};        ///< df: dimensao do furo na direcao da largura tributaria (mm)
    double thickness {10.0};        ///< t da placa (mm)
    double fu {400.0};              ///< MPa
    double gammaA1 {1.10};
};

std::vector<Check> checkPrying(const PryingInput &input);

/// Ligacao por atrito com parafusos de alta resistencia (NBR 8800:2024, 6.3.4). Furos-padrao: deslizamento e estado-limite de
/// servico (6.3.4.4); furos alargados/alongados: estado-limite ultimo (6.3.4.3).
struct SlipInput {
    BoltGrade grade;
    double db {20.0};
    int bolts {1};                  ///< parafusos na ligacao
    int planes {1};                 ///< planos de deslizamento por parafuso
    double shear {0.0};             ///< cortante total de calculo (N), dividido igualmente
    double tension {0.0};           ///< tracao total de calculo que reduz a protensao (N)
    int surfaceClass {0};           ///< 0 = classe A (0,30), 1 = classe B (0,50), 2 = galvanizada (0,20)
    bool fillers {false};           ///< duas ou mais chapas de enchimento (Ce = 0,85)
    bool oversized {false};         ///< furos alargados/alongados: verificacao no ELU
};

/// Forca de protensao minima F_Tb (kN, Tabela 19) de parafusos ASTM F3125 A325/A490; 0 quando a norma nao a fornece.
double minimumPretension(const BoltGrade &grade, double boltDiameter);

std::vector<Check> checkSlip(const SlipInput &input);

/// Peca ligada pelo filete, verificada no metal-base com a sua espessura e o seu aco (NBR 8800:2024, 6.2.5.1 e Tabela 9 -> 6.5).
/// `sides` = faces da peca que recebem filete cujo comprimento entra em `WeldInput::length`: 2 quando a peca recebe filete nas DUAS faces (os dois cisalham a
/// mesma secao t x L, que se divide); 1 quando os filetes ficam em linhas distintas de uma face so (a secao nao se divide).
struct WeldPiece {
    std::string name;
    double thickness {0.0};
    double fy {250.0};
    double fu {400.0};
    int sides {1};
};

struct WeldInput {
    double leg {6.0};               ///< perna do filete (mm)
    double length {200.0};          ///< comprimento efetivo total dos filetes (mm)
    double fw {485.0};              ///< resistencia do metal da solda (MPa), Tabela A.4
    double angleDeg {0.0};          ///< angulo entre a resultante e o eixo do grupo (0 = paralela)
    bool useAngleFactor {true};     ///< 6.2.5.2-a (1 + 0,5 sen^1,5 theta)
    double lengthTransverse {0.0};  ///< parte de `length` transversal a forca; > 0 e < length: grupo com filetes longitudinais e transversais (6.2.5.2-c)
    double plateThickness {10.0};   ///< espessura da parte ligada mais fina (mm); define a perna minima (Tabela 11)
    double plateFy {250.0};
    double plateFu {400.0};
    double force {0.0};             ///< resultante de calculo (N)
    std::vector<WeldPiece> pieces;   ///< pecas ligadas; vazio = uma peca so (plateThickness/plateFy/plateFu, t x length). Com pecas, plateThickness so define as pernas minima e maxima (parte mais fina)
    double gammaW2 {1.35};
    double gammaA1 {1.10};
    double gammaA2 {1.35};
};

std::vector<Check> checkFilletWeld(const WeldInput &input);

/// Grupo de filetes carregado concentricamente com elementos longitudinais e transversais (6.2.5.2-c):
/// o maior entre Fwl + Fwt e 0,85 Fwl + 1,5 Fwt (resistencias da Tabela 9 de cada parcela, N).
double weldCombinedResistance(double longitudinal, double transverse);

/// Grupo de filetes no plano sob carga excentrica, pelo metodo do centro instantaneo de rotacao (6.2.5.2-b).
struct WeldSegment {
    double x1 {0.0}, y1 {0.0}, x2 {0.0}, y2 {0.0};   ///< extremos do filete no plano (mm)
};
struct IcrInput {
    std::vector<WeldSegment> segments;
    double leg {6.0};               ///< perna do filete (mm); a garganta efetiva e 0,707 a
    double fw {485.0};              ///< MPa
    double loadX {0.0}, loadY {0.0};///< ponto de aplicacao da carga no plano (mm)
    double loadAngleDeg {0.0};      ///< direcao da carga em relacao ao eixo x (graus)
    double gammaW2 {1.35};
};
struct IcrResult {
    bool converged {false};
    double forceRd {0.0};           ///< carga resistente de calculo (N)
    double icrX {0.0}, icrY {0.0};  ///< centro instantaneo de rotacao (mm)
};
IcrResult weldGroupIcr(const IcrInput &input);

} // namespace Structura::Design::Connections
