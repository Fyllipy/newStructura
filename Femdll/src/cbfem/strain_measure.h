#pragma once

#include "elements.h"

#include <functional>
#include <vector>

/// Medidas de deformacao plastica equivalente para o criterio de capacidade, sobre um conjunto de cascas.
/// Nenhuma delas e criterio decidido: a medida (a) e a provisoria (D6); as outras sao estudo para o dono.
namespace cbfem {

class StrainField {
public:
    /// `region`: identifica a chapa; a media nao local nunca mistura chapas diferentes. O elemento tem de continuar vivo.
    void add(const ShellElement *shell, const std::array<fem::Vec3, 4> &coordinates, int region);
    /// Raio da media nao local e pontos excluidos dela (vizinhanca de singularidades). Chamar depois de todos os add.
    void prepare(double radius, const std::function<bool(const fem::Vec3 &)> &excluded = {});

    double pointPeak() const;        ///< (a) maximo entre pontos de Gauss e camadas
    double nonlocalPeak() const;     ///< (b) maximo da media ponderada por area, na mesma camada, dentro do raio
    double elementAveragePeak() const;   ///< (c) maximo, entre elementos, da media na area e na espessura

private:
    struct Sample {
        fem::Vec3 position;
        double area;
        int shell;
        int point;
        int region;
        bool excluded {false};
        std::vector<int> neighbours;
    };
    double value(const Sample &sample, int layer) const;

    std::vector<const ShellElement *> m_shells;
    std::vector<Sample> m_samples;
};

} // namespace cbfem
