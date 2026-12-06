#pragma once

// *** N1 (decisao do dono): LIBERACAO DESLIGADA (releasedToUser = false): ao usuario chega so ⊘ LIMITE DO METODO; 12 de 19 pontos do PBE (5 perfis) ficam contra a seguranca. O texto abaixo descreve o calculo, nao o que o usuario ve. ***
// BASES DE PILAR (tipologias 4, 172 e 173): Mj,Rd e resistencia dos componentes NO DOMINIO COM TRACAO nos chumbadores, pelo metodo dos componentes da
// EN 1993-1-8:2005 (6.2.6.11 e 6.2.6.12, 6.2.8 e Tabela 6.7). METODO COMPLEMENTAR a NBR 8800:2024, que nao traz o metodo dos componentes: as verificacoes da NBR
// da base (checkBasePlate) NAO mudam. Decisao do dono: liberar so o Mj,Rd e a resistencia dos componentes; Sj,ini e curva M-teta com tracao seguem desligados.
//
// DOMINIO LIBERADO (restrito pelo portao K1, so a regiao com evidencia; o resto e ⊘ com motivo, nunca um numero):
//   - 4 chumbadores, 2 por fileira tracionada, uma fileira por lado (nb = 1, leitura literal da Tabela 6.2; 3 ou mais por fileira: LIMITE DO METODO);
//   - esforco axial de COMPRESSAO ou nulo (tracao axial: sem evidencia); lado esquerdo tracionado e direito comprimido (Tabela 6.7); ambos comprimidos ou ambos
//     tracionados: fora da tabela implementada;
//   - o concreto trabalha a no maximo kMaxConcreteUtilization de FC,Rd no estado resistente: acima disso o PBE do manual Gerdau (NBR 8800:2008) fica 26 % a 96 %
//     ABAIXO do calculo pela EN (N = 492, 615, 737 kN); abaixo, a EN esta entre -11 % e +3 % do manual (N = 0 a 369 kN) e os exemplos P398 E.1 batem.
// Nada e presumido: numero de chumbadores por fileira, espessura do graute, altura da porca e comprimento embutido sao dados da ficha (FALTA INFORMAR).

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionService.h"
#include "design/JointComponents.h"

#include <optional>
#include <string>
#include <vector>

namespace Structura::App::Services {

struct BaseResistanceCase {
    std::string name;
    double axialKn {0.0}, momentKnm {0.0};
    bool inDomain {false};
    double mjRdKnm {0.0};
    double eta {0.0};          ///< |M| / Mj,Rd (informativo: nao altera o veredito da NBR)
    bool tensionGoverns {false};
    double concreteUtilization {0.0};   ///< C / FC,Rd no estado resistente
    std::string reason;        ///< fora do dominio: o motivo
};

struct BaseResistanceResult {
    bool applicable {false};
    bool available {false};    ///< todas as combinacoes no dominio
    double mjRdKnm {0.0};      ///< menor Mj,Rd entre as combinacoes (kN.m)
    ConnectionService::UnverifiableCause cause {ConnectionService::UnverifiableCause::None};
    std::string reason;        ///< quando indisponivel
    std::vector<BaseResistanceCase> cases;
    std::vector<std::string> lines;   ///< memoria do calculo
    [[nodiscard]] static std::string declaration();
};

/// Entradas da camada de componentes (mm, N, MPa). O fluxo da ficha as monta da ficha (Tabela 18 da NBR para a geometria dos chumbadores); os testes de evidencia as montam
/// da geometria publicada de cada exemplo: a conta e a MESMA.
struct BaseComponentsInput {
    double plateThickness {0.0}, plateFy {0.0}, fjd {0.0}, flangeThickness {0.0}, flangeWidth {0.0}, plateWidth {0.0};
    double m {0.0}, ex {0.0}, w {0.0}, e {0.0};        ///< T-stub tracionado: m (ja sem 0,8 a raiz 2), ex, w, e
    double leffOverride {0.0};                         ///< > 0: leff,1 dado (exemplo publicado); 0 = Tabela 6.6, fileira externa
    double zT {0.0}, zC {0.0};
    double anchorFtRd {0.0}, anchorStressArea {0.0};   ///< Ft,Rd e As de UM chumbador
    double elongationLength {0.0};                     ///< Lb
    double gammaM0 {1.10};
    int anchorsPerRow {2};
    double rowsForPrying {1.0};                        ///< nb: explicito (2 chumbadores = 1; leitura literal)
};
struct BaseComponentsResult {
    bool ok {false};
    Structura::Design::JointComponents::BaseTensionTStub tension;
    Structura::Design::JointComponents::BaseCompressionTStub compression;
    double leff {0.0};
};

class BaseResistanceService
{
public:
    /// Maior utilizacao de FC,Rd com evidencia concordante (PBE do manual: 0,571 em N = 369 kN, +3 %; a seguinte, 0,65, diverge +26 %); adotado abaixo do ultimo ponto que concorda.
    static constexpr double kMaxConcreteUtilization = 0.55;
    /// PONTO UNICO DE CONTROLE (decisao do dono, rodada N1): o Mj,Rd com tracao NAO e liberado ao usuario. Motivo: no PBE do manual Gerdau, 12 de 19 pontos de 5 perfis
    /// (W200x59, W200x100, W250x44,8, W250x38,5, W150x37,1) ficam CONTRA A SEGURANCA (ate +58,8 %). Com false, evaluate() devolve LIMITE DO METODO em todo o dominio; as
    /// funcoes (components, atAxial, baseMomentResistanceTensionCompression), os dados e os testes permanecem. Religar so por decisao do dono (criterio em MANUAL_LIGACOES_LIMITES.md).
    static inline bool releasedToUser = false;
    /// Camada de componentes: FT,Rd (T-stub tracionado, EN 6.2.6.11 e Tabela 6.2) e FC,Rd (concreto sob a mesa, 6.2.6.9).
    [[nodiscard]] static BaseComponentsResult components(const BaseComponentsInput &input);
    /// Mj,Rd para um esforco axial (+ tracao) e um momento. `gated` = true aplica o DOMINIO LIBERADO (compressao ou N = 0, tracao governando ou concreto <= 55 % de FC,Rd, Tabela 6.7);
    /// false devolve o numero da Tabela 6.7 onde ela se aplica, sem o portao (so para reproduzir exemplos publicados com outras configuracoes).
    [[nodiscard]] static BaseResistanceCase atAxial(const BaseComponentsInput &input, const BaseComponentsResult &parts, const std::string &name, double axialN, double momentNmm, bool gated);
    /// Portao da geometria: 4 chumbadores, 2 por fileira tracionada, uma fileira por lado. Vazio = dentro; senao a mensagem de LIMITE DO METODO.
    [[nodiscard]] static std::string geometryLimit(int anchors, int anchorsPerRow);
    [[nodiscard]] static BaseResistanceResult evaluate(const Structura::App::ProjectData::NodeConnection &connection, const std::optional<ConnectionService::Forces> &forces);
};

} // namespace Structura::App::Services
