#pragma once

#include <Eigen/Dense>

#include <array>
#include <string>
#include <vector>

/// Malha de chapa retangular [0, largura] x [0, altura] com furos circulares: grade estruturada com um bloco quadrado em
/// volta de cada furo, substituido por um anel mapeado. Furo cortado por uma borda so com o centro sobre ela (simetria).
/// O que nao for coberto devolve erro (LIMITE DO METODO), nunca malha aproximada.
namespace cbfem {

struct PlateHole {
    Eigen::Vector2d center {0.0, 0.0};
    double radius {0.0};
    double halfBlock {0.0};   ///< semilado do bloco quadrado (maior que o raio)
};

struct PlateMeshSettings {
    double elementSize {10.0};     ///< tamanho alvo fora dos blocos
    int holeDivisions {2};         ///< divisoes por semilado do bloco
    int radialDivisions {2};       ///< camadas do anel
    std::vector<double> linesY;    ///< valores de y que tem de ser linha de nos (apoio de solda ou de contato)
    std::vector<std::array<double, 4>> cutouts;   ///< (u0, v0, u1, v1): celulas dentro deles nao geram elemento
    std::vector<double> linesX;    ///< idem em x (pontas de um trecho de solda mais curto que a linha)
};

struct PlateMesh {
    std::vector<Eigen::Vector2d> nodes;
    std::vector<std::array<int, 4>> quads;        ///< sentido anti-horario
    std::vector<std::vector<int>> holeRings;      ///< nos do bordo de cada furo, na ordem dos furos
    std::string error;                            ///< vazio = malha valida
};

PlateMesh meshPlate(double width, double height, const std::vector<PlateHole> &holes, const PlateMeshSettings &settings);

} // namespace cbfem
