#pragma once

// BASES DE PILAR (tipologias 4, 172 e 173): rigidez inicial Sj,ini, SO no dominio "sem tracao nos chumbadores" (decisao do dono, criterio A).
//
// Metodo: EN 1993-1-8:2005, 6.3.4 (Tabela 6.12, os dois lados comprimidos) com a rigidez k13 do concreto comprimido (Tabela 6.11) e c = 1,25 tp (nota 1):
// Sj,ini = E z^2 / (2/k13), z = d - tf. E um metodo SIMPLIFICADO e COMPLEMENTAR; a resistencia das bases segue a NBR 8800:2024. Desvio medido contra o MEF
// (docs/validacao_mecway): rigidez calculada 22 % a 25 % MENOR neste dominio. Com tracao nos chumbadores (alavanca, k15 e k16) o desvio medido foi +57 % e o
// resultado NAO E DADO: indeterminado. A ancoragem no concreto continua nao verificada. Sem curva M-teta e sem Mj,Rd (a Tabela 6.7 nao esta validada).
//
// Nada e presumido: Ec vem do fck pela NBR 6118:2023, 8.2.8 (Ecs = alphaI alphaE 5600 raiz(fck)) com o agregado DECLARADO pelo usuario (ou Ec informado
// diretamente); comprimento, inercia e area do pilar vem do modelo; o contraventamento vem da declaracao do projeto. Sem qualquer um deles o resultado e
// indeterminado, com a causa. Correspondencia com o mCalcLIG: o mCalcLIG nao calcula rigidez de base (so resistencia), logo nao ha formulacao de rigidez
// para comparar; o Ec dele (1560 raiz(fck/100) x 100 kgf/cm2) fica a ~2 % do Ecs da NBR 6118.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionService.h"
#include "design/JointComponents.h"

#include <optional>
#include <string>
#include <vector>

namespace Structura::App::Services {

/// Pilar do modelo (da barra da ligacao): comprimento eixo a eixo, inercia do eixo forte, area e fy. 0 = nao disponivel.
struct BaseColumnData {
    double lengthMm {0.0};
    double inertiaMm4 {0.0};
    double areaMm2 {0.0};
    double fyMPa {0.0};
    /// Inercia do pilar no plano de flexao da base: a da secao em torno do eixo de Mx (Iz do modelo). So vale se esse for o eixo forte (Iz >= Iy): a geometria da
    /// rigidez (z = d - tf) e a da flexao em torno do eixo forte. false = orientacao do pilar nao determinada pelo modelo.
    bool strongAxisInPlane {false};
};

struct BaseStiffnessResult {
    bool applicable {false};          ///< a ligacao e uma base de pilar
    bool available {false};           ///< Sj,ini calculada (dominio confirmado, dados completos)
    double sjIniKnm {0.0};            ///< kN.m/rad
    double concreteModulusMPa {0.0};
    std::string reason;               ///< quando indisponivel: a causa ("⁇ ...")
    std::vector<std::string> lines;   ///< memoria do calculo (Ec, geometria, k13, z, Sj,ini)
    std::string classification;       ///< texto da classificacao 5.2.2.5(2), ou o que falta; vazio se a rigidez nao esta disponivel
    Structura::Design::JointComponents::ColumnBaseClass classKind {Structura::Design::JointComponents::ColumnBaseClass::Undetermined};
    double requiredKnm {0.0};         ///< limite de Sj,ini da classificacao (kN.m/rad); 0 se nao ha
    /// Declaracao fixa do metodo e dos desvios medidos (ficha e memorial).
    [[nodiscard]] static std::string declaration();
};

class BaseStiffnessService
{
public:
    /// Pilar a partir do modelo (SI: area em m2, inercias em m4; o eixo forte e a maior das duas). 0 em qualquer dado ausente.
    [[nodiscard]] static BaseColumnData columnFromModel(double lengthMm, double areaM2, double izM4, double iyM4, double fyMPa);
    /// Tolerancia do plano de flexao: a classificacao so vale com |My| <= 5 % de |Mx| em TODAS as combinacoes (flexao praticamente uniaxial no eixo forte).
    static constexpr double kMinorMomentTolerance = 0.05;
    [[nodiscard]] static bool isBase(const Structura::App::ProjectData::NodeConnection &connection);
    /// `forces`: as combinacoes de que depende a guarda do dominio (TODAS precisam estar sem tracao nos chumbadores). `column` e `bracing` (1 contraventada,
    /// 2 nao contraventada, 0 nao declarada) so alimentam a classificacao; sem eles fica so o Sj,ini. `steelModulusMPa`: E do aco.
    [[nodiscard]] static BaseStiffnessResult evaluate(const Structura::App::ProjectData::NodeConnection &connection, const std::optional<ConnectionService::Forces> &forces,
                                                      const BaseColumnData &column, int bracing, double steelModulusMPa);
};

} // namespace Structura::App::Services
