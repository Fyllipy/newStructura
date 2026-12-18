#pragma once

#include "plate_mesh.h"

#include <Eigen/Dense>

#include <array>
#include <vector>

/// Malhador nao estruturado quad-dominante (M2/M3) para chapas de geometria livre:
/// poligonos com arestas inclinadas, chanfros, contornos curvos discretizados, recortes poligonais
/// e furos fora de grade. Produz malha conforme 100 % Q4 (anti-horario, Jacobiano positivo).
namespace cbfem {

struct UnstructuredHole {
    Eigen::Vector2d center {0.0, 0.0};
    double radius {0.0};
};

struct UnstructuredMeshSettings {
    double elementSize {10.0};
    int holeDivisions {2};   ///< divisoes por quadrante do furo (total = max(8, 4 * holeDivisions))
};

/// Gera malha Q4 conforme sobre um poligono simples `outer`, subtraindo `cutouts` (poligonos internos)
/// e `holes` (furos circulares exatos).
PlateMesh meshUnstructuredPlate(const std::vector<Eigen::Vector2d> &outer,
                                const std::vector<std::vector<Eigen::Vector2d>> &cutouts,
                                const std::vector<UnstructuredHole> &holes,
                                const UnstructuredMeshSettings &settings);

} // namespace cbfem
