#pragma once

// Ligacoes soldadas entre barras CHS pela EN 1993-1-8:2005, 7.4 (AC2): Tabela 7.1 (validade) e Tabela 7.2 (resistencia axial: T/Y, X, K/N com afastamento,
// puncionamento). Conferido na pagina renderizada (PDF p. 110-111, impressa 108-109). Unidades: N, mm, MPa.
// MODELO DESLIGADO DO USUARIO (decisao do dono, rodada P): nenhuma tipologia o chama; releasedToUser = false e o ponto de controle da familia. Os resultados vao para
// src/tests/golden/modelos_desligados.txt. Nao cobre: K/N com sobreposicao (Tabela 7.2/7.4 nao conferida), RHS (Tabelas 7.8 a 7.14), momentos (Tabela 7.5), nem a
// NBR 16239 (nao lida por inteiro). Rigidez: nao ha formula validada.

#include <string>
#include <vector>

namespace Structura::Design::TubularEn {

struct ChsJointInput {
    enum Kind { TY = 0, X = 1, KGap = 2 };
    int kind {KGap};
    double d0 {0.0}, t0 {0.0}, fy0 {0.0};
    double d1 {0.0}, t1 {0.0}, theta1 {90.0};   ///< graus
    double d2 {0.0}, t2 {0.0}, theta2 {90.0};   ///< so K
    double gap {0.0};                            ///< g (mm), so K
    double sigmaP {0.0};                         ///< sigma_p,Ed no banzo (MPa), COMPRESSAO POSITIVA (7.4: np = sigma_p,Ed / fy0)
    double gammaM5 {1.0};
    bool bypassRange {false};                    ///< SO COMPARACAO ENTRE METODOS: calcula fora da Tabela 7.1 e registra o motivo em `limit` (nunca usar no produto)
};

struct ChsJointResult {
    bool valid {false};                 ///< dentro da Tabela 7.1
    std::string limit;                  ///< "LIMITE DO METODO: ..." quando fora
    double beta1 {0.0}, gamma {0.0}, kp {1.0}, kg {1.0};
    double chordFace1 {0.0}, chordFace2 {0.0};   ///< N1,Rd e N2,Rd (N), falha da face do banzo
    double punching1 {0.0}, punching2 {0.0};     ///< 0 = nao se aplica (d_i > d0 - 2 t0)
    double n1Rd {0.0}, n2Rd {0.0};               ///< menor dos dois criterios (7.4.1(2))
    std::vector<std::string> lines;
};

/// Ponto de controle da familia: false = nada chega ao usuario (e nenhuma tipologia chama esta funcao).
inline bool releasedToUser = false;

[[nodiscard]] ChsJointResult chsJoint(const ChsJointInput &in);

/// prEN 1993-1-8:2020, cap. 9 (Failure Mode Method) como o CBFEM book 7.1.1 o transcreve (eq. 7.1.1 a 7.1.5 e Tabela 7.1.2). DESLIGADO do usuario (releasedToUser).
/// Cf (fator de material), Qf (fator de tensao no banzo) e gammaM5 NAO sao definidos no livro; os defaults 1,0 sao os unicos valores consistentes com os 33 resultados
/// impressos (banzo sem carga, S355) e valem so para esse dominio. Nao ha N2,Rd de K impresso: so N1,Rd (diagonais iguais).
struct Fmm2020Input {
    int kind {ChsJointInput::KGap};
    double d0 {0.0}, t0 {0.0}, fy0 {0.0};
    double d1 {0.0}, t1 {0.0}, theta1 {90.0}, fy1 {0.0};
    double d2 {0.0}, t2 {0.0}, theta2 {90.0}, fy2 {0.0};
    double gap {0.0};
    double eccentricity {0.0};
    double cf {1.0}, qf {1.0}, gammaM5 {1.0};
    bool bypassRange {false};   ///< so comparacao entre metodos
};
struct Fmm2020Result {
    bool valid {false};
    std::string limit;
    double plastification {0.0}, punching {0.0}, chordShear {0.0};
    double nRd {0.0};
};
[[nodiscard]] Fmm2020Result chsFmm2020(const Fmm2020Input &in);

} // namespace Structura::Design::TubularEn
