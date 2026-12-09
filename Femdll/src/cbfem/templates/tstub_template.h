#pragma once

#include "cbfem/joint_model.h"

/// Gerador do T-stub em tracao (D13). E o UNICO lugar que conhece a tipologia: devolve um JointModel generico.
/// Modelo de um quarto: mesa e meia alma, com simetria em x (meio do comprimento) e em y (plano da alma), apoiado so em
/// compressao no plano de contato entre as duas mesas.
namespace cbfem::templates {

/// Regra de malha PROVISORIA (decisao do dono, 09/12/2026): elementos de ate 4 mm na mesa DESTE T-stub.
constexpr double kTStubMaximumFlangeElement = 4.0;
extern const char *const kTStubMeshBias;

struct TStubParameters {
    // geometria (todos obrigatorios)
    Real flangeThickness, webThickness, flangeWidth, length, boltSpacing, weldThroat;
    Real webHeight, holeDiameter;
    // aco
    Real fy, fu, E, nu;
    // parafusos
    Real boltDiameter, boltEffectiveArea, boltUltimate, boltGripLength, boltC1, boltC2;
    Real headCouplingDiameter;   ///< opcional
    // solda
    Real weldStrength;
    // criterio
    std::optional<DesignMode> mode;
    Real strainLimit, gammaPlate, gammaConnector, gammaWeld, betaWeld;
    // esforco: tracao total no T-stub
    Real tension;
    // malha (ausente = a da regra provisoria)
    Real elementSize;
};

/// Devolve o modelo; `issues` recebe o que falta nos parametros (o modelo ainda passa por validateJointModel).
JointModel buildTStub(const TStubParameters &parameters, std::vector<Issue> &issues);

} // namespace cbfem::templates
