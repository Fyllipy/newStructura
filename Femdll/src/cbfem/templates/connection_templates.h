#pragma once

#include "cbfem/joint_model.h"
#include "tstub_template.h"

/// Primeiro lote de modelos parametrizados alem do T-stub (Adendo 8, 2.3): emenda de viga em cisalhamento, chapa de extremidade (linha
/// tracionada), cantoneira dupla e gusset. Cada funcao devolve um JointModel generico; falta de dado vira Issue (FALTA INFORMAR), nunca valor inferido.
/// Base de pilar: so a configuracao de uma alma sobre a placa (T-stub equivalente); pilar H completo ainda nao (nao ha solda alma-mesa).
namespace cbfem::templates {

/// Aco, criterio e malha, comuns aos modelos novos.
struct CommonParameters {
    Real fy, fu, E, nu;
    std::optional<DesignMode> mode;
    Real strainLimit, gammaPlate, gammaConnector, gammaWeld, betaWeld;
    Real elementSize;   ///< ausente = 10 mm (premissa declarada)
};

/// Parafusos entre duas chapas (cisalhamento), A3.1.
struct ShearBoltParameters {
    Real diameter, holeDiameter, effectiveArea, shearArea, shearFactor, shearStiffness, ultimate, yield, ultimateElongation;
};

/// Emenda por sobreposicao: duas chapas de mesma espessura, uma coluna de parafusos na sobreposicao, carga de tracao na chapa B.
struct SpliceParameters {
    Real plateLength, plateWidth, thickness, overlap;   ///< comprimento (na direcao da carga) de CADA chapa, largura, espessura
    Real boltCount, boltEdge, boltPitch;                ///< parafusos em linha na largura; distancia da borda e passo
    ShearBoltParameters bolt;
    CommonParameters common;
    Real force;   ///< N, tracao total
};

/// Cantoneira dupla na alma da viga, por simetria UMA cantoneira: a perna presa a viga e a chapa A (apoiada na borda do lado do pilar, a outra
/// perna e considerada engastada: LIMITE DO METODO declarado) e a alma da viga e a chapa B. A forca do caso e a METADE do cortante (uma cantoneira).
struct DoubleAngleParameters {
    Real legWidth, legLength, thickness, webThickness;   ///< perna (largura, comprimento ao longo dos parafusos), espessuras
    Real boltCount, boltEdge, boltPitch, boltGauge;      ///< parafusos em linha ao longo do comprimento; bitola (u) a partir da borda apoiada
    ShearBoltParameters bolt;
    CommonParameters common;
    Real shear;   ///< N, cortante total da viga (as duas cantoneiras)
};

/// Chapa de extremidade, UMA linha de parafusos tracionados: T-stub equivalente (EN 1993-1-8, 6.2.6.5), com os parametros da chapa.
struct EndPlateParameters {
    Real plateThickness, plateWidth, gauge, beamWebThickness, effectiveLength, weldThroat, webHeight;
    TStubParameters row;   ///< aco, parafusos, solda, criterio e esforco; a geometria acima prevalece sobre a de `row`
};

/// Gusset (diagonal): chapa soldada pela borda V0 a chapa base (mesa do pilar), carga no plano do gusset a um angulo da linha da solda.
struct GussetParameters {
    Real baseWidth, baseHeight, baseThickness;
    Real gussetOffset, gussetWidth, gussetHeight, gussetThickness;   ///< posicao do gusset em u, largura (= trecho de solda), altura, espessura
    Real weldLine, weldThroat, weldStrength;                         ///< v da linha na base
    Real angleDegrees;                                               ///< 0 = paralela a solda (cisalhamento); 90 = perpendicular (tracao)
    CommonParameters common;
    Real force;
};

/// Base de pilar (Adendo 10, 2.1): uma alma soldada na placa de base, dois chumbadores, apoio so-compressao (Winkler) com a rigidez do
/// concreto informada. So o ACO e verificado; o concreto e verificado a parte.
struct BasePlateParameters {
    TStubParameters stub;          ///< geometria, aco, chumbador (diametro, As, fub, c1, c2), solda e criterio; grip e esforco vem abaixo
    Real anchorEffectiveLength;    ///< Lb do chumbador (EN 1993-1-8, Tab. 6.2)
    Real concreteModulus;          ///< Ec, MPa
    Real concreteDepth;            ///< profundidade equivalente do apoio elastico, mm; ausente = 1,275 raiz(beff leff) (EN 1993-1-8, Tab. 6.11, k13)
    Real axialForce;               ///< N: positivo = arrancamento, negativo = compressao
    bool rigidSupport {false};     ///< opcao: plano rigido (penalidade do aco), como antes do Adendo 13
    /// Adendo 15, P2: sem anchorEffectiveLength, Lb = 8 d + meia porca + placa + arruela + graute.
    Real anchorNutHeight, anchorWasher, groutThickness;
    /// Adendo 15, P3 (opcao): apoio de Winkler (alinhado ao IDEA, decisao do dono, 12/12/2026, id P3).
    bool winklerSupport {false};
    Real concretePoisson;          ///< ausente = 0,2
};

JointModel buildBasePlate(const BasePlateParameters &p, std::vector<Issue> &issues);

/// Pilar I/H sobre placa de base com 4 chumbadores fora das mesas (NBR 8800:2024, 6.7, base tipo 1). Modelo completo.
struct ColumnBaseParameters {
    BasePlateParameters base;      ///< stub: espessura da placa, furo, aco, chumbador, solda, criterio; axialForce: N (+ tracao)
    Real columnDepth, columnFlangeWidth, columnFlangeThickness, columnWebThickness;
    Real plateLength;              ///< lx, na direcao da altura do perfil
    Real plateWidth;               ///< ly
    Real anchorEdge;               ///< a1: centro do chumbador a borda, nas duas direcoes
    Real anchorSpacing;            ///< a2: entre os chumbadores na direcao ly
    Real stubHeight;               ///< altura do trecho de pilar modelado
    Real moment;                   ///< M no plano da alma, N mm; positivo traciona o lado u = 0; ausente = 0
};

JointModel buildColumnBase(const ColumnBaseParameters &p, std::vector<Issue> &issues);
JointModel buildSplice(const SpliceParameters &p, std::vector<Issue> &issues);
JointModel buildDoubleAngle(const DoubleAngleParameters &p, std::vector<Issue> &issues);
JointModel buildEndPlate(const EndPlateParameters &p, std::vector<Issue> &issues);
JointModel buildGusset(const GussetParameters &p, std::vector<Issue> &issues);

} // namespace cbfem::templates
