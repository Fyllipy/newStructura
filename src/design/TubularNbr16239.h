#pragma once

// Ligacoes soldadas entre perfis tubulares CIRCULARES pela ABNT NBR 16239:2013, secao 6.2: Tabela 2 (modos de falha A e D: T/Y, X, K/N com afastamento e com sobreposicao),
// fatores kg e kp, e o dominio de 6.2.1. Conferido na pagina renderizada (PDF p. 36, impressa p. 26) e na p. 35 (impressa 25). Unidades: N, mm, MPa, graus.
// A NBR PREVALECE sobre a EN (regra do dono): coeficientes da NBR = os da EN 2005 x 1,10 e divisao por gamma_a1 = 1,10 (NBR 8800:2024, Tabela 3, combinacoes normais e
// especiais; 1,00 nas excepcionais); o puncionamento usa 0,66 fy0 (0,60 fy0 apos gamma_a1) contra fy0/raiz(3) = 0,577 fy0 da EN.
// Dominio = 6.2.1 (0,2 <= di/d0 <= 1,0; 10 <= d0/t0 <= 50, 40 para X; 10 <= di/ti <= 50) MAIS os requisitos gerais de 6.1.2, que a propria norma poe como condicao de
// validade da secao 6: a) theta >= 30 graus (banzo-diagonal e entre diagonais adjacentes); c) g >= t1 + t2 (afastamento); d) q/p >= 0,25 (sobreposicao); h) t >= 2,5 mm;
// g) para aco com fy > 350 MPa a resistencia e dividida por gamma_n = 1,1. A NBR NAO exige ti <= t0 nem e/d0 <= 0,25 (a prEN e o CIDECT exigem). Fora do dominio: LIMITE DO METODO.
// (Correcao da rodada U: a 6.1.2 nao havia sido aplicada nas rodadas anteriores.) Nao cobre: Tabelas 3 a 5 (montantes I/H/retangulares, momentos, casos especiais), 6.3 a 6.5, secao 7, rigidez.
// Liberacao PELA RESISTENCIA, por tipo, pelo criterio do dono (adendo, rodada T): >= 3 casos CBFEM 7.1 dentro de 6.2.1, cada um dentro de 20 % (NBR x gamma_a1 contra CBFEM
// com gamma 1,0) e nenhum contra a seguranca acima de 20 %. Com a 6.1.2 aplicada: T/Y atendeu (4 casos, todos dentro de 20 %, pior +4,9 %) e esta LIGADO; X atendeu pelos
// numeros (15 casos, pior +18,2 %) mas segue desligado por decisao do dono; K com afastamento NAO atendeu (3 casos no dominio, um com -25,0 %). Rigidez, Sj,ini e classe NAO
// sao liberadas.

#include <string>
#include <vector>

namespace Structura::Design::TubularNbr16239 {

struct Input {
    enum Kind { TY = 0, X = 1, K = 2 };
    int kind {K};
    double d0 {0.0}, t0 {0.0}, fy0 {0.0};
    double d1 {0.0}, t1 {0.0}, theta1 {90.0};
    double d2 {0.0}, t2 {0.0}, theta2 {90.0};   ///< so K/N
    double gap {0.0};                            ///< g (mm), K/N com afastamento
    double overlap {0.0};                        ///< q (mm), K/N com sobreposicao (medido na face do banzo, 3.1 da NBR); > 0 seleciona kg com sobreposicao
    double sigma0pSd {0.0};                      ///< tensao no banzo (MPa), COMPRESSAO NEGATIVA (np = sigma0p,Sd / fy0)
    double fy1 {0.0}, fy2 {0.0};                 ///< aco das diagonais (MPa); 0 = nao informado (6.1.2 g) olha banzo e diagonais informadas)
    double gammaA1 {1.10};
    double gammaN {1.10};                        ///< 6.1.2 g): aplicado quando algum perfil da ligacao tem fy > 350 MPa
};

struct Result {
    bool valid {false};
    std::string limit;                  ///< "LIMITE DO METODO: ..." fora de 6.2.1
    double beta {0.0}, gamma {0.0}, kp {1.0}, kg {1.0};
    double gammaNApplied {1.0};         ///< 1,0 ou gamma_n (6.1.2 g)); ja incluido nos resultados abaixo
    double modeA1 {0.0}, modeA2 {0.0};  ///< N1,Rd e N2,Rd do modo A (N), ja divididos por gamma_a1 (e por gamma_n, 6.1.2 g, se fy > 350 MPa)
    double modeD1 {0.0}, modeD2 {0.0};  ///< 0 = nao se aplica (di > d0 - 2 t0)
    double n1Rd {0.0}, n2Rd {0.0};      ///< menor entre A e D de cada barra (N); n2Rd so em K/N
    std::vector<std::string> lines;
};

/// Flags de liberacao da RESISTENCIA por tipo (criterio do dono: >= 3 casos CBFEM no dominio da NBR, cada um <= 20 %, nenhum contra a seguranca > 20 %).
/// T/Y: LIGADA (aprovada pelo dono; TubularJoints.cpp usa a NBR 16239 no T/Y circular). X e K gap: DESLIGADAS (criterio nao atendido). Rigidez nunca.
inline bool releasedTY = true;
inline bool releasedX = false;
inline bool releasedK = false;

[[nodiscard]] Result chsJoint(const Input &in);

/// NBR 16239 sem a divisao por gamma_a1, para comparar com resultados com gamma = 1,0 (CBFEM, CIDECT): n * gammaA1.
[[nodiscard]] inline double nominal(double nRd, double gammaA1 = 1.10) { return nRd * gammaA1; }

} // namespace Structura::Design::TubularNbr16239
