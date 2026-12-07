#pragma once

// Ligacoes soldadas entre perfis tubulares CIRCULARES pela ABNT NBR 16239:2013, secao 6.2: Tabela 2 (modos de falha A e D: T/Y, X, K/N com afastamento e com sobreposicao),
// fatores kg e kp, e o dominio de 6.2.1. Conferido na pagina renderizada (PDF p. 36, impressa p. 26) e na p. 35 (impressa 25). Unidades: N, mm, MPa, graus.
// A NBR PREVALECE sobre a EN (regra do dono): coeficientes da NBR = os da EN 2005 x 1,10 e divisao por gamma_a1 = 1,10 (NBR 8800:2024, Tabela 3, combinacoes normais e
// especiais; 1,00 nas excepcionais); o puncionamento usa 0,66 fy0 (0,60 fy0 apos gamma_a1) contra fy0/raiz(3) = 0,577 fy0 da EN.
// O dominio e SO o de 6.2.1 (0,2 <= di/d0 <= 1,0; 10 <= d0/t0 <= 50, 40 para X; 10 <= di/ti <= 50): a NBR nao exige ti <= t0, g >= t1+t2 nem theta >= 30 graus, e esta
// funcao tambem nao. Fora do dominio: LIMITE DO METODO. Nao cobre: Tabelas 3 a 5 (montantes I/H/retangulares, momentos, casos especiais), 6.3 a 6.5, secao 7, rigidez.
// Liberacao PELA RESISTENCIA, por tipo, pelo criterio do dono (adendo, rodada T): >= 3 casos CBFEM 7.1 dentro de 6.2.1, cada um dentro de 20 % (NBR x gamma_a1 contra CBFEM
// com gamma 1,0) e nenhum contra a seguranca acima de 20 %. T/Y atendeu (4 casos, todos dentro de 20 %, pior +15,3 %); X (pior +30,0 %) e K com afastamento (pior +20,7 %)
// NAO atenderam e seguem desligados. Rigidez, Sj,ini e classe NAO sao liberadas.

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
    double gammaA1 {1.10};
};

struct Result {
    bool valid {false};
    std::string limit;                  ///< "LIMITE DO METODO: ..." fora de 6.2.1
    double beta {0.0}, gamma {0.0}, kp {1.0}, kg {1.0};
    double modeA1 {0.0}, modeA2 {0.0};  ///< N1,Rd e N2,Rd do modo A (N), ja divididos por gamma_a1
    double modeD1 {0.0}, modeD2 {0.0};  ///< 0 = nao se aplica (di > d0 - 2 t0)
    double n1Rd {0.0}, n2Rd {0.0};      ///< menor entre A e D de cada barra (N); n2Rd so em K/N
    std::vector<std::string> lines;
};

/// Pontos de controle por tipo (TubularJoints.cpp usa a NBR 16239 no T/Y circular quando releasedTY). T/Y atendeu o criterio, mas ligar a flag altera as linhas de tubular T/Y
/// (tipos 5 e 186) do golden numerics.txt; fica DESLIGADA ate o dono aprovar essa mudanca de golden.
inline bool releasedTY = false;
inline bool releasedX = false;
inline bool releasedK = false;

[[nodiscard]] Result chsJoint(const Input &in);

/// NBR 16239 sem a divisao por gamma_a1, para comparar com resultados com gamma = 1,0 (CBFEM, CIDECT): n * gammaA1.
[[nodiscard]] inline double nominal(double nRd, double gammaA1 = 1.10) { return nRd * gammaA1; }

} // namespace Structura::Design::TubularNbr16239
