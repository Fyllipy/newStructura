#pragma once

#include "app/ProjectDataTypes.h"
#include "design/EndPlateConnection.h"
#include "design/ShearConnections.h"

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <optional>

namespace Structura::App::Services {

/**
 * @brief Ligacoes do modelo: valores padrao, verificacao, proposta automatica e lista de pecas.
 *
 * Tipologias: chapa de cisalhamento e cantoneira dupla (viga-apoio), chapa de no (gusset) de trelica/contraventamento,
 * emenda de viga parafusada, base de pilar com chumbadores (NBR 8800:2024, 6.7) e ligacoes soldadas de trelica tubular (CIDECT DG1).
 * Os parametros ficam em `NodeConnection::values` (chaves abaixo); esforcos em N e N.mm.
 */
class ConnectionService
{
public:
    struct FieldDef {
        QString key;
        QString label;
        double min {0.0};
        double max {1e6};
        int decimals {1};
        QString suffix;
        QString group;          ///< titulo da secao do formulario
        QStringList options;    ///< se nao vazio, campo de escolha (o valor guardado e o indice)
        QString tip;
    };

    /// Barra (viga, pilar, diagonal ou banzo) a que a ligacao se refere.
    struct BeamInfo {
        QString name;
        QString family;
        QMap<QString, double> geometry;
        double depth {0.0};   ///< mm
        double bf {0.0};
        double tw {0.0};     ///< 0 = nao informado (nunca presumido)
        double tf {0.0};     ///< 0 = nao informado (nunca presumido)
        double area {0.0};    ///< mm2
        double fy {0.0};      ///< 0 = aco nao informado no modelo (nunca presumido 250)
        double fu {0.0};      ///< 0 = aco nao informado no modelo (nunca presumido 400)
        double youngMPa {0.0};   ///< E do material da barra (0 = nao informado)
        QString steelOrigin;  ///< de onde vem o aco: "aço da barra: X" ou "padrão do projeto: X" (so informativo)
        QString materialName;       ///< material atribuido a barra no modelo (F9: so para avisar quando difere do aco usado)
        double materialFy {0.0};    ///< MPa; 0 = o material nao informa
        double materialFu {0.0};
        /// Inclinacao (graus) da barra em relacao a normal da face do apoio `supportId` no no `nodeId`, DERIVADA da geometria do no pelo modelo (nao grava nada). Vazio = nao informada.
        std::function<std::optional<double>(int nodeId, int supportId)> skewToSupport;
    };

    /// Diagonal ou montante que chega ao no do banzo (ligacao tubular).
    /// Secao ATUAL de uma barra do modelo (por id externo); vazio se a barra nao existe. Contexto do modelo para os bloqueios da avaliacao.
    using MemberLookup = std::function<std::optional<BeamInfo>(int memberId)>;
    /// F9: avisos quando o material atribuido a viga ou ao apoio tem fy/fu diferentes do aco que a ligacao usa. Nao altera calculo.
    [[nodiscard]] static QStringList materialSteelWarnings(const Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);

    struct BraceInfo {
        int memberId {0};
        bool atEnd {false};
        QString family;           ///< familia da secao da diagonal (a ligacao tubular so aceita tubular circular)
        double d {0.0};
        double t {0.0};
        double fy {355.0};
        double angleDeg {90.0};   ///< angulo entre a diagonal e o eixo do banzo (0 a 90)
        bool sameSideAsFirst {true};
        // ligacoes de no de trelica (barras de perfil laminado ou formado a frio)
        double area {0.0};        ///< mm2
        double legB {0.0};        ///< largura da aba ligada (mm)
        double legT {0.0};        ///< espessura da aba (mm)
        double ec {0.0};          ///< excentricidade do centroide (mm)
        double fu {400.0};
        bool alongChord {true};   ///< a barra se afasta do no no mesmo sentido do eixo do banzo (do no para dentro dele)
    };

    /// Combinacao de esforcos (N, N.mm) na extremidade da barra.
    struct ForceCase {
        QString name;
        double shear {0.0};
        double axial {0.0};   ///< + tracao
        double moment {0.0};
        QVector<double> braceAxial;   ///< modulo da forca axial de cada diagonal (ligacao tubular)
        QVector<double> braceSigned;  ///< idem, com sinal (+ tracao): ligacoes de no de trelica
        /// Cortante no painel de alma do pilar (N) pelo equilibrio do no (mesas das vigas + cortante dos pilares, com sinal); < 0 = nao calculado
        double panelShear {-1.0};
        double columnAxial {0.0};     ///< esforco normal do pilar no no (N, modulo), com `panelShear`
        /// Momentos por eixo da secao da barra (N.mm, modulo): Major = Mx (eixo da inercia Iz do modelo), Minor = My. < 0 = nao informado (plano de flexao desconhecido).
        double momentMajor {-1.0};
        double momentMinor {-1.0};
    };

    struct Forces {
        double shear {0.0};         ///< N (resultante)
        double axial {0.0};         ///< N (+ tracao), dominante
        double tension {0.0};       ///< maior tracao (N)
        double compression {0.0};   ///< maior compressao (N)
        double moment {0.0};        ///< maior momento (N.mm)
        QVector<ForceCase> cases;   ///< por combinacao (usado por emenda, base e ligacao tubular)
        /// Solicitacao das OUTRAS ligacoes que chegam a mesma barra de apoio no mesmo no (N), somada a desta na verificacao do apoio.
        double hostTension {0.0};
        double hostCompression {0.0};
        int hostConnections {0};
    };

    /// Forcas (tracao, compressao; N) que a ligacao transmite normalmente a face da barra de apoio.
    static std::pair<double, double> supportDemand(const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces);

    struct Evaluation {
        std::vector<Structura::Design::Connections::Check> checks;
        std::vector<Structura::Design::Connections::Part> parts;
        double maxRatio {0.0};   ///< >= 1e9 quando ha verificacao nao verificavel ou nenhuma verificacao executada: nunca e aprovacao
        QString governing;
        QString governingCase;   ///< combinacao que governa (tipologias avaliadas por combinacao)
        QString description;     ///< resumo da ligacao projetada

        /// Resultado GLOBAL: APROVADA so com >= 1 verificacao executada, nenhuma reprovada e nenhuma NAO VERIFICAVEL (lista vazia nunca aprova).
        [[nodiscard]] Structura::Design::Connections::Summary summary() const { return Structura::Design::Connections::summarize(checks); }
        [[nodiscard]] bool approved() const { return summary().status == Structura::Design::Connections::Summary::Approved; }
        [[nodiscard]] bool incomplete() const { return summary().status == Structura::Design::Connections::Summary::Incomplete; }
        /// Rotulo do resultado: APROVADA / REPROVADA (+N nao verificaveis) / NAO VERIFICAVEL com a categoria real. "DADOS INSUFICIENTES" so quando a causa e dado ausente.
        [[nodiscard]] QString statusText() const;
        /// So o eixo da RESISTENCIA: ATENDE / NAO ATENDE (+N nao verificaveis) / NAO VERIFICAVEL — categoria. Nunca "aprovada": isso so existe na situacao geral (com o requerido).
        [[nodiscard]] QString resistanceLabel() const;
        /// Razoes pelas quais a ligacao nao pode ser apresentada como integralmente aprovada (verificacoes nao verificaveis, nenhuma verificacao).
        [[nodiscard]] QStringList problems() const
        {
            QStringList list;
            for (const std::string &p : summary().problems) {
                list << QString::fromStdString(p);
            }
            return list;
        }
    };

    /// Dados da ligacao rigida por chapa de extremidade (tipo kEndPlate ou variante do catalogo), sem esforcos: geometria e acos.
    static Structura::Design::Connections::EndPlateInput endPlateInput(const Structura::App::ProjectData::NodeConnection &connection);
    /// Assinatura da geometria/aco do pilar informados a mao: a confirmacao (`supConfirmed`) so vale enquanto a assinatura gravada (`supConfirmedSig`) coincidir com a atual.
    static double columnSignature(const Structura::App::ProjectData::NodeConnection &connection);
    static QVector<FieldDef> fields(int type);
    /// Campos da verificacao de fadiga (NBR 8800:2024, Anexo H, H.5 e H.6) das ligacoes parafusadas e por pino.
    static QVector<FieldDef> fatigueFields();
    /// Categoria real de UMA verificacao nao verificavel (mesma regra usada no selo e na tabela de verificacoes).
    static QString unverifiableCategoryForCheck(const Structura::Design::Connections::Check &check);
    /// Codigo da causa do NAO VERIFICAVEL (nao depende de texto exibido). Botao "Ir para o campo" e estado usam este codigo.
    enum class UnverifiableCause { None, MissingInput, InvalidInput, MethodLimit, Other };
    [[nodiscard]] static UnverifiableCause unverifiableCauseForCheck(const Structura::Design::Connections::Check &check);
    /// Rotulo exibido da causa: FALTA INFORMAR, DADO INVALIDO, LIMITE DO METODO; vazio para None/Other.
    [[nodiscard]] static QString unverifiableCauseLabel(UnverifiableCause cause);
    /// Item que falta ("campo (aba, grupo)") de uma verificacao FALTA INFORMAR; vazio nos demais.
    [[nodiscard]] static QString missingItemOfCheck(const Structura::Design::Connections::Check &check);
    /// Causa e item da 1a verificacao nao verificavel da avaliacao.
    [[nodiscard]] static UnverifiableCause unverifiableCause(const Evaluation &evaluation);
    /// Categoria real do NAO VERIFICAVEL para o resumo do veredito: a da primeira verificacao nao verificavel (perfil incompativel, divergencia com o modelo, fora do dominio,
    /// dados ausentes, peca que nao cabe, limite do metodo), seguida de "+N" quando ha outras. Sem verificacao executada: "nenhuma verificacao executada".
    static QString unverifiableCategory(const Evaluation &evaluation);
    /// A ligacao foi bloqueada pelas condicoes de contexto (perfil, dominio, divergencia, dados ausentes, barra ou modelo indisponiveis): nenhuma verificacao foi executada.
    /// NAO inclui o NAO VERIFICAVEL de um calculo comum (ex.: sem pilar padrao), onde ainda ha verificacoes executadas e a proposta faz sentido.
    static bool gateBlocked(const Evaluation &evaluation);
    static QString typeName(int type);
    static QString typeSummary(int type);
    /// A tipologia usa parafusos (grau e plano de corte no formulario).
    static bool usesBolts(int type);
    /// Chaves de fy/fu da chapa principal (preenchidas pelo atalho de aco); vazio se nao ha.
    static QPair<QString, QString> steelKeys(int type);

    /// Valores iniciais a partir da barra e do aco padrao das chapas.
    static Structura::App::ProjectData::NodeConnection makeDefault(int type, const BeamInfo &beam, double plateFy, double plateFu);
    /// Valores iniciais para criacao interativa (Nova ligacao / lote): igual a `makeDefault`, mas com kEndPlate em 1 fileira tracionada (verificavel).
    static Structura::App::ProjectData::NodeConnection interactiveDefaults(int type, const BeamInfo &beam, double plateFy, double plateFu);
    static Structura::App::ProjectData::NodeConnection makeDefaultRaw(int type, const BeamInfo &beam, double plateFy, double plateFu);
    /// Idem, para a ligacao tubular (banzo + diagonais que chegam ao no).
    static Structura::App::ProjectData::NodeConnection makeTubular(const BeamInfo &chord, const QVector<BraceInfo> &braces);

    /// Verifica a ligacao com os esforcos dados. Ligacoes de NBR 8800 (exceto diagonais/contraventamentos, nos de trelica, tubulares e perfis formados a frio) sao
    /// dimensionadas, no minimo, para 45 kN em qualquer direcao (6.1.5.2): esforcos menores sao elevados proporcionalmente a 45 kN.
    /// BLOQUEIA (sem numeros) quando algum campo numerico gravado esta fora do dominio [min, max] do formulario da tipologia (`domainViolations`): o resultado e
    /// NAO VERIFICAVEL com a causa, e o valor gravado e preservado. Os limites dos campos sao do formulario, nao da norma.
    /// `lookup` e OBRIGATORIO: da o contexto do modelo (familia do perfil, divergencia com a secao, barra inexistente). Quem calcula sem modelo (calculadora
    /// avulsa, pecas de desenho) declara isso com `withoutModel()`; entao nenhum bloqueio de contexto se aplica.
    static Evaluation evaluate(const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces, const MemberLookup &lookup);
    /// Tipo proprio do "sem modelo" DECLARADO: diferencia-se de uma `MemberLookup` vazia (consulta nao informada por esquecimento), que e NAO VERIFICAVEL
    /// ("modelo indisponivel"). Nenhuma barra e conhecida e os bloqueios por contexto do modelo nao se aplicam.
    struct NoModel {
        std::optional<BeamInfo> operator()(int) const { return std::nullopt; }
    };
    static MemberLookup withoutModel() { return NoModel {}; }
    static bool isModelDeclaredAbsent(const MemberLookup &lookup) { return lookup.template target<NoModel>() != nullptr; }
    /// `evaluate` sem o bloqueio por dominio. Para uso INTERNO dos catalogos que delegam a outra tipologia (os dominios de cada formulario sao diferentes).
    static Evaluation evaluateUngated(const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces);
    /// Verificacoes do pilar (NBR 8800:2024, 5.7) da ligacao em que a viga e soldada direto a ele (flangeada fora do no): geometria da barra de apoio ou
    /// informada e confirmada; sem ela, NAO VERIFICAVEL. Avalia cada combinacao e devolve a mais desfavoravel (nome em `governingCase`).
    static std::vector<Structura::Design::Connections::Check> flangedColumnChecks(const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces,
                                                                                  QString *governingCase = nullptr);
    /// `evaluateExact` (esforcos como informados, SEM o minimo de 45 kN) com os mesmos bloqueios de `evaluate`: dominio dos campos, resistencia invalida e
    /// precedencia da reprovacao no aproveitamento. Para quem precisa dos esforcos exatos (verificacoes de integridade estrutural).
    static Evaluation evaluateExactGated(const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces, const MemberLookup &lookup);
    /// Bloqueios aplicados a uma avaliacao ja calculada (ver `evaluate` e `evaluateExactGated`).
    static Evaluation applyGates(const Structura::App::ProjectData::NodeConnection &connection, Evaluation evaluation, const MemberLookup &lookup);

    /// Situacao do ultimo resultado de RESISTENCIA guardado na ligacao (`eta`/`verified`). O aproveitamento >= kUnverifiableEtaFloor nunca e numero: e NAO VERIFICAVEL.
    enum class ResistanceState { NotRun, Unverifiable, Passes, Fails };
    static ResistanceState resistanceState(const Structura::App::ProjectData::NodeConnection &connection);
    static QString resistanceStateText(ResistanceState state);

    /// Campo numerico gravado fora do dominio do formulario da tipologia.
    struct DomainViolation {
        QString key;
        QString label;
        QString suffix;
        double value {0.0};
        double min {0.0};
        double max {0.0};
        [[nodiscard]] QString message() const;
    };
    /// Campos de `ConnectionService::fields(connection.type)` cujo valor gravado esta fora de [min, max]. Campos ausentes e campos de escolha nao entram.
    static QVector<DomainViolation> domainViolations(const Structura::App::ProjectData::NodeConnection &connection);
    /// Dimensao gravada na ligacao que difere da secao da barra no modelo (viga ou apoio). So SINALIZA: o dado gravado nunca e corrigido em silencio.
    struct ModelDivergence {
        int connectionId {0};
        int memberId {0};
        bool support {false};   ///< true = barra de apoio (pilar / viga principal); false = a viga ligada
        QString key;            ///< chave gravada na ligacao (ex.: beamD)
        QString label;          ///< grandeza (ex.: "altura d")
        double stored {0.0};    ///< mm, gravado na ligacao
        double model {0.0};     ///< mm, secao da barra no modelo
        QString unit {QStringLiteral("mm")};   ///< unidade das duas grandezas ("MPa" para fy/fu)
        [[nodiscard]] QString message() const;
    };
    /// Classe da seccao para as ligacoes. I/H aceitos: W Laminado e I Soldado SIMETRICO (bfi/tfi iguais a bf/tf ou 0). I Laminado so em ligacoes que usam a alma.
    /// I Alma Variavel e I Soldado monossimetrico sao recusados. A familia vem de `BeamInfo::family` (nunca da presenca de chaves tf/tw).
    enum class SectionClass { IHSymmetric, IRolled, IVariableWeb, IMonosymmetric, Channel, RoundTube, Other, Unknown };
    static SectionClass sectionClass(const QString &family, const QMap<QString, double> &geometry);
    static QString sectionClassName(SectionClass sectionClass);
    /// Como a tipologia usa o perfil da VIGA: Any = nao depende de I/H (treliça, cobrejuntas, pino, gusset, formado a frio); WebOnly = so a alma
    /// (chapas/cantoneiras de alma); Flanged = depende das mesas e da alma (chapa de extremidade, momento, emendas de viga, base de pilar, mistas);
    /// RoundTube = ligacao tubular (CHS): so em barra de familia tubular circular (Tubular Circular, Tubo Soldado).
    enum class ProfileUse { Any, WebOnly, Flanged, RoundTube };
    static ProfileUse beamProfileUse(int type);
    /// Causas pelas quais o contexto do modelo bloqueia a verificacao: familia da viga e do apoio vinculado incompativel com a tipologia (F6).
    /// Vazio sem `lookup`, para tipologias que nao dependem de I/H e para barras inexistentes (nada e presumido).
    // ---- P1/P11: chaves obrigatorias (lista aprovada) ----
    /// Chaves obrigatorias ausentes no arquivo e que o modelo tambem nao entrega; nao vazia = NAO VERIFICAVEL "Dados ausentes" (nenhum valor presumido).
    static QStringList requiredMissingKeys(const Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);
    /// Local no formulario de um dado: "rotulo (aba Geometria, grupo G)". Nunca devolve o codigo interno: sem definicao de campo, devolve "dado da ligacao".
    static QString fieldPlace(int type, const QString &key);
    /// Mensagem para o usuario quando faltam dados: O QUE falta, ONDE preencher (aba e campo) e POR QUE. Nao usa codigos internos.
    static QString missingDataMessage(int type, const QStringList &keys);
    /// Quais campos (codigos, para a acao "Ir para o campo") a mensagem cita; `Falta informar` na ficha/gerenciador leva ao primeiro.
    static QStringList missingKeysOf(const Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);
    /// Copia com as chaves obrigatorias ausentes que o MemberLookup entrega preenchidas com o valor do modelo (`filled` = quais; origem "modelo").
    static Structura::App::ProjectData::NodeConnection withModelFill(const Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup, QStringList *filled = nullptr);
    /// "Preencher com o valor padrao para eu revisar": grava as ausentes com o valor padrao da tipologia e marca cada uma (`pad_<chave>`); devolve as preenchidas.
    static QStringList fillMissingWithDefaults(Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);
    /// Chaves cujo valor e padrao ainda nao revisado (marca `pad_<chave>`).
    static QStringList pendingDefaultKeys(const Structura::App::ProjectData::NodeConnection &connection);
    /// Neutras com aviso visivel (valor presumido conservador) que estao ausentes: o calculo usa o presumido e o aviso diz qual.
    /// Avisos visiveis (texto) dos valores presumidos: neutras com aviso ausentes (eletrodo fw = padrao do projeto, rosca, 3 lados...) e padroes ainda nao revisados.
    static QStringList presumedWarnings(const Structura::App::ProjectData::NodeConnection &connection);
    static QStringList warnedPresumedKeys(const Structura::App::ProjectData::NodeConnection &connection);
    static QStringList profileViolations(const Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);
    /// `profileViolations` + dimensoes gravadas que DIVERGEM da secao do modelo (decisao 5: nao verificavel ate "Usar as dimensoes do modelo").
    static QStringList contextViolations(const Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);
    /// "Usar as dimensoes do modelo": grava na ligacao as dimensoes da viga e do apoio vindas das secoes atuais (so as que divergem); devolve quantas mudou.
    /// Depois disso o dominio dos campos e a validacao relacional continuam valendo (a ligacao pode seguir nao verificavel por outro motivo).
    static int applyModelDimensions(Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);
    /// Excentricidade do centro de cisalhamento de um perfil U (mm, a partir do plano da alma, fora da alma); 0 se a geometria nao permite calcular.
    static double channelShearCenterOffset(const QMap<QString, double> &geometry);

    /// Dimensao de uma barra do MODELO que a ligacao grava sob a chave `key` (ex.: beamD, supTw); vazio se a chave nao e uma dimensao do modelo.
    struct ModelDimension {
        int memberId {0};
        bool support {false};
        QString label;
        double model {0.0};   ///< mm, secao atual da barra
        QString unit {QStringLiteral("mm")};   ///< "MPa" para fy/fu da barra
        QString origin;   ///< so para fy/fu: origem do aco (BeamInfo::steelOrigin)
    };
    static std::optional<ModelDimension> modelDimension(const Structura::App::ProjectData::NodeConnection &connection, const QString &key, const MemberLookup &lookup);
    /// Compara as dimensoes gravadas (altura, largura e espessuras da mesa e da alma da viga e do apoio vinculado) com a secao atual de cada barra no modelo.
    /// Tolerancia: 0,05 mm ou 0,5 %. Dimensao ausente na secao do modelo nao e comparada (nenhum valor e presumido).
    static QVector<ModelDivergence> modelDivergences(const Structura::App::ProjectData::NodeConnection &connection, const MemberLookup &lookup);
    /// Idem, sem o minimo de 6.1.5.2 (esforcos usados como informados). Barra inclinada em relacao a face do apoio (`skew` > 0 nos valores da ligacao):
    /// cada verificacao fica com a mais desfavoravel entre os esforcos nos eixos da barra e os resolvidos no plano do apoio (`interfaceForces`).
    static Evaluation evaluateExact(const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces);
    /// Evaluacao com os esforcos exatamente como informados (sem resolver a inclinacao).
    static Evaluation evaluateExactBeamFrame(const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces);

    /// Angulo (graus) entre o eixo da barra e a normal da face do apoio (0 = perpendicular a face; barra de tesoura sobre pilar: a inclinacao do banzo).
    /// Inclinacao da viga em relacao ao apoio, pela geometria do no: a viga (`beamAxis`, direcao do no para fora) contra o eixo local y ou z do apoio que mais se alinha com
    /// ela (mesma regra de attachConnectionToSupport). nullopt: sem apoio (supportId <= 0 ou igual a viga), sem eixo da viga ou do apoio, ou eixo nulo. Funcao pura (sem janela).
    static std::optional<double> modelSkewDegrees(int beamId, int supportId, const std::optional<std::array<double, 3>> &beamAxis,
                                                  const std::optional<std::array<std::array<double, 3>, 3>> &supportAxes);
    static double skewDegrees(const std::array<double, 3> &beamAxis, const std::array<double, 3> &faceNormal);
    /// Esforcos de uma barra que chega inclinada de `skewDeg` em relacao a normal da face, resolvidos no plano do apoio (normal a face e paralelo a ela):
    /// N_n = |N| cos a + |V| sen a (soma em modulo: sentido de V no plano desconhecido) e V_p = |N| sen a + |V|. Conservador; igual aos esforcos da barra para a = 0.
    static Forces interfaceForces(const Forces &forces, double skewDeg);
    /// A forca minima de 6.1.5.2 vale para esta tipologia?
    static bool minimumForceApplies(const Structura::App::ProjectData::NodeConnection &connection);
    static constexpr double kMinimumDesignForce = 45000.0;   ///< N (6.1.5.2)

    /// Verificacao local do perfil de apoio (mesa ou alma onde a ligacao se solda), conforme `supType`/`supD`... de `connection.values`.
    /// `lengthAlong`/`lengthTransverse`: dimensoes da area carregada (mm); `tension`/`compression`: forcas normais a face (N).
    static void appendSupportLocal(Evaluation &evaluation, const Structura::App::ProjectData::NodeConnection &connection, const Forces &forces,
                                   double lengthAlong, double lengthTransverse, double tension, double compression);

    /// Substitui geometria pela proposta mais leve que atende; false se nenhuma atende (ou a tipologia nao tem proposta automatica).
    static bool propose(Structura::App::ProjectData::NodeConnection &connection, const Forces &forces);
    static bool hasProposal(int type);
    /// IM-10: proposta mais leve da chapa de extremidade (7, 147, 135). Varia SO a espessura da chapa, o diametro e os filetes (fileiras, gabarito e demais
    /// distancias ficam intactos) e so aceita a candidata em que TODAS as verificacoes da avaliacao completa atendem. false = nada muda na ligacao.
    static bool proposeEndPlate(Structura::App::ProjectData::NodeConnection &connection, const Forces &forces);

    /// Memorial de calculo em texto (o que "Copiar memorial" copia): ligacao, esforcos, resultado, causas e cada verificacao com formulas. UM texto para o dialogo e a ficha.
    /// Comportamento requerido (NBR 8800:2024, 6.1.2) como entra no memorial: SEPARADO da resistencia. Sem informacao = NotCalculated (nunca presumido atendido).
    enum class RequirementVerdict { NotCalculated, Meets, DoesNotMeet, Indeterminate, NotApplicable };
    /// "Pecas: 2 × Chapa …; …. Massa aproximada: X kg." (lista de pecas do dialogo e da ficha).
    /// Id da ligacao que ja existe para o par (no, viga); 0 = nenhuma. Regra: uma ligacao por (no, viga).
    static int duplicateOf(const QVector<Structura::App::ProjectData::NodeConnection> &connections, int nodeId, int memberId);
    static QString partsText(const Evaluation &evaluation);
    static QString memorialText(const Structura::App::ProjectData::NodeConnection &connection, const std::optional<Forces> &forces, const Evaluation &evaluation,
                                RequirementVerdict requirement = RequirementVerdict::NotCalculated);

    /// Resumo em uma linha ("Chapa 9,5 mm, 3 parafusos d20 A325, solda 6 mm").
    static QString describe(const Structura::App::ProjectData::NodeConnection &connection);
    /// X2(a): premissas que o programa adota e que o usuario NAO informou (furo padrao, Cts, borda da alma derivada, aco inicial 250/400 MPa, gamma, etc.), uma frase por item,
    /// para a ficha (Visao geral) e para o memorial. Vazia so quando nada e presumido.
    /// X3(d): aproveitamento SEPARADO entre resistencia (verificacoes com esforco: razao demanda/resistencia) e detalhamento (regras geometricas: minimos, maximos, faixas de validade).
    struct SplitUtilization {
        double resistanceEta {0.0};
        QString resistanceGoverning;
        double detailingEta {0.0};
        QString detailingGoverning;
    };
    static SplitUtilization splitUtilization(const Evaluation &evaluation);
    /// X3(e): aviso quando a tipologia e flexivel por concepcao (so alma/chapa parcial) e o no exige ligacao rigida: o que ha de errado e como proceder. Vazio nas demais.
    static QString flexibleAgainstRigidWarning(int type);
    static QStringList assumedPremises(const Structura::App::ProjectData::NodeConnection &connection);
};

} // namespace Structura::App::Services
