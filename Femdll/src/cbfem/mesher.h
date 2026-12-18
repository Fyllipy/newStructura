#pragma once

#include "joint_model.h"

#include <array>

/// Malha de um JointModel. Outro gerador implementa a mesma interface (ARQUITETURA.md, secao 3).
namespace cbfem {

struct MeshResult {
    std::vector<fem::Vec3> nodes;
    std::vector<std::array<int, 4>> quads;
    std::vector<int> quadPlate;                        ///< indice em JointModel::plates
    std::vector<std::vector<int>> plateNodes;          ///< nos de cada chapa
    std::vector<std::vector<Eigen::Vector2d>> local;   ///< (u, v) dos nos de cada chapa, na mesma ordem
    std::vector<std::vector<std::pair<int, int>>> weldPairs;   ///< por solda: (no da base, no da chapa soldada)
    std::vector<std::vector<double>> weldLengths;      ///< comprimento tributario de cada par
    std::vector<bool> weldUsesRbe3;                    ///< verdadeiro se o lado da base usa interpolacao RBE3 (L3/L4)
    std::vector<fem::Vec3> weldAxis;                   ///< eixo longitudinal unitario global de cada cordao
    std::vector<Issue> issues;                         ///< nao vazio = malha nao utilizavel
};

struct IMesher {
    virtual ~IMesher() = default;
    virtual MeshResult mesh(const JointModel &model) const = 0;
};

/// Chapas retangulares com furos (meshPlate) e chapas soldadas de topo pela borda V0 sobre uma linha de nos da base.
/// O que nao for coberto e LIMITE DO METODO, nunca malha aproximada.
class ParametricMesher : public IMesher {
public:
    MeshResult mesh(const JointModel &model) const override;
};

} // namespace cbfem
