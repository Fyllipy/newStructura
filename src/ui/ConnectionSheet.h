#pragma once

// C4 (Proposta C) — FICHA DA LIGACAO em duas partes: LEITURA (visao geral, geometria, resposta mecanica, verificacoes, classificacao) e EDICAO (rascunho com Aplicar /
// Reverter / Desfazer, campos do modelo travados, validacao ao vivo). Widget independente do conteiner (hoje uma janela nao modal aberta pelo gerenciador).
//
// Regra para mudanca do modelo durante a edicao: a ficha guarda a impressao digital das entradas (ConnectionStateService::fingerprint) no inicio da edicao. Se o modelo
// mudar, a ficha NAO sobrescreve o modelo nem o rascunho: marca "o modelo mudou", BLOQUEIA Aplicar e oferece "Recarregar do modelo (descarta o rascunho)" ou
// "Continuar sobre a versao antiga" (so leitura do resultado). Nenhuma gravacao silenciosa.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"

#include <QBoxLayout>
#include <QSplitter>
#include <QHash>
#include <QSet>
#include <QWidget>

#include <functional>
#include <optional>
#include <vector>

class QComboBox;
class QLabel;
class QDoubleSpinBox;
class QPushButton;
class QTableWidget;
class QTabWidget;
class QTextEdit;
class QFormLayout;
class QHBoxLayout;

namespace Structura::UI {

class ConnectionSheet final : public QWidget
{
    Q_OBJECT

public:
    using NodeConnection = Structura::App::ProjectData::NodeConnection;

    struct Callbacks {
        /// Esforcos de calculo da ligacao (envoltoria das combinacoes ultimas).
        std::function<std::optional<Structura::App::Services::ConnectionService::Forces>(const NodeConnection &)> forces;
        /// Contexto ATUAL do modelo (barras, andar, declaracoes, analise), E do aco e comparacao com o requerido.
        std::function<Structura::App::Services::StateInputs(const NodeConnection &)> stateInputs;
        Structura::App::Services::ConnectionService::MemberLookup modelMember;
        /// "Barra de apoio...": escolhe e grava a barra de apoio no rascunho; false = cancelado.
        std::function<bool(NodeConnection &)> chooseSupport;
        /// Grava a ligacao no projeto (MESMO id; nenhuma recriacao).
        std::function<void(const NodeConnection &)> apply;
        /// Ligacao como esta AGORA no projeto (para Recarregar do modelo); vazio = foi excluida.
        std::function<std::optional<NodeConnection>(int connectionId)> reload;
        /// Seleciona a viga no modelo.
        std::function<void(const NodeConnection &)> focus;
        /// A2: "◂ Gerenciador": volta a lista (a ficha continua aberta no mesmo lugar do topo do splitter).
        std::function<void()> back;
        /// A2: ligacao anterior (-1) ou proxima (+1) na ordem da tabela do gerenciador; 0 = nao ha.
        std::function<int(int connectionId, int direction)> neighbour;
        /// A2: abre a ficha da ligacao dada (em leitura).
        std::function<void(int connectionId)> openConnection;
        /// A2: pergunta antes de descartar um rascunho alterado ao navegar; true = pode descartar.
        std::function<bool(const QString &)> confirm;
        /// Fase 4 (C6): historico de versoes da ligacao (mais antiga -> mais recente; retorna v1 implicita se sem historico).
        /// Quando fornecido, habilita a aba "Historico" e o bloco "Comparacao entre versoes".
        std::function<QVector<Structura::App::ProjectData::ConnectionVersion>(int connectionId)> versions;
        /// Fase 4 (C6): restaura `targetVersion` criando v(N+1) ("Restauração de vK"); retorna a ligacao atualizada ou vazio.
        std::function<std::optional<NodeConnection>(int connectionId, int targetVersion)> restoreVersion;
        /// Fase 4 (C6): edita a observacao de uma versao (marca projeto modificado).
        std::function<bool(int connectionId, int versionNumber, const QString &note)> setVersionNote;
        /// Fase 4 (C6): alterna o marco fixado de uma versao (marca projeto modificado).
        std::function<bool(int connectionId, int versionNumber, bool pinned)> setVersionPinned;
        /// Fase 4 (C6): entrada de texto opcional para "Editar observacao" (quando vazio usa QInputDialog::getText).
        std::function<std::optional<QString>(const QString &currentNote)> editNotePrompt;
    };

    explicit ConnectionSheet(Callbacks callbacks, QWidget *parent = nullptr);

    /// Modo LEITURA da ligacao dada (descarta qualquer edicao em curso).
    void showConnection(const NodeConnection &connection);

    // ---- leitura (textos das abas; tambem usados nos testes) ----
    [[nodiscard]] QString overviewText() const;
    [[nodiscard]] QString overviewHtml() const;   ///< X3(j): o resumo exibido (tabela curta)
    [[nodiscard]] QString geometryText() const;
    [[nodiscard]] QString mechanicalText() const;
    [[nodiscard]] QString verificationsText() const;   ///< o memorial (ConnectionService::memorialText)
    [[nodiscard]] QString classificationText() const;
    [[nodiscard]] QString partsText() const { return Structura::App::Services::ConnectionService::partsText(m_evaluation); }
    [[nodiscard]] bool hasMechanicalChart() const { return m_chart != nullptr; }
    /// Texto do grafico M-teta para o sentido sem curva ("SO RESISTENCIA ..." x "INDISPONIVEL"); vazio com curva.
    [[nodiscard]] QString chartStatusText(bool positive) const;
    [[nodiscard]] QStringList tabTitles() const;
    [[nodiscard]] Structura::App::Services::ConnectionState state() const { return m_state; }
    // ---- A2: cabecalho e navegacao ----
    [[nodiscard]] QString titleText() const;       ///< "Ligacao N — tipologia"
    [[nodiscard]] QString subtitleText() const;    ///< "no X · viga Y → apoio Z · requerido R"
    [[nodiscard]] QString resistanceChipText() const;
    [[nodiscard]] QString requirementChipText() const;
    [[nodiscard]] bool historyTabEnabled() const;  ///< sempre falso: "disponivel na Fase 4"
    [[nodiscard]] int currentConnectionId() const { return m_base.id; }
    bool goBack();                                 ///< "◂ Gerenciador": pergunta antes de descartar rascunho alterado; false = ficou
    bool navigate(int direction);                  ///< anterior (-1) / proxima (+1); false = nao ha vizinha ou o usuario manteve o rascunho
    [[nodiscard]] bool canNavigate(int direction) const;

    // ---- edicao ----
    void beginEdit();
    [[nodiscard]] bool isEditing() const { return m_editing; }
    void setDraftValue(const QString &key, double value);   ///< altera um campo do rascunho (a interface chama o mesmo caminho)
    [[nodiscard]] NodeConnection draft() const { return m_draft; }
    [[nodiscard]] bool isFieldLocked(const QString &key) const;   ///< valor que vem do modelo (travado)
    [[nodiscard]] bool canUndo() const { return !m_undo.empty(); }
    bool undo();
    void revertEdit();             ///< descarta o rascunho (volta ao valor do inicio da edicao)
    bool applyEdit();              ///< grava via callback; false se bloqueado (modelo mudou, nao verificavel por dominio inexistente etc.)
    [[nodiscard]] bool applyEnabled() const;   ///< edicao, rascunho ALTERADO, modelo inalterado e nao sobre a versao antiga
    [[nodiscard]] bool isModified() const;
    [[nodiscard]] bool hasUnsavedDraft() const { return m_editing && isModified(); }
    /// A4: pergunta (via `ask`) antes de descartar rascunhos alterados; true = pode descartar. Sem rascunho alterado nao pergunta.
    static bool confirmDiscard(const QList<ConnectionSheet *> &sheets, const std::function<bool(const QString &)> &ask);      ///< o rascunho difere da ligacao no projeto (valores ou parafuso)
    /// Compara o modelo de agora com o do inicio da edicao; marca "o modelo mudou" e bloqueia Aplicar. Chamado ao exibir, ao focar e antes de aplicar.
    bool checkModelChanged();
    [[nodiscard]] bool modelChanged() const { return m_modelChanged; }
    void reloadFromModel();        ///< descarta o rascunho e recarrega a ligacao do modelo
    /// Aviso do programa: o modelo pode ter mudado (edicao, desfazer, nova analise). Avisos em rajada viram uma checagem (atraso curto). Sem polling.
    void modelMayHaveChanged();
    /// Opcao `continuar com o rascunho`: reavalia o rascunho contra o modelo ATUAL (secoes, aco, esforcos, outras ligacoes do no) e exige a conferencia do novo estado.
    [[nodiscard]] bool canKeepDraft() const;
    void keepDraftOnCurrentModel();
    void confirmReview();
    [[nodiscard]] bool reviewPending() const { return m_reviewPending; }
    [[nodiscard]] QString reviewText() const;
    bool proposeLighter();
    // D2: recursos que so o dialogo antigo tinha
    [[nodiscard]] bool oneRowAvailable() const;   ///< chapa de extremidade com 2+ fileiras tracionadas (limite da verificacao de 6.3.5.4)
    [[nodiscard]] QString oneRowNotice() const;
    bool useOneRow();
    [[nodiscard]] QStringList presetSteelNames() const;
    bool applyPresetSteel(const QString &name);   ///< preenche fy e fu da chapa/cantoneira com o aco da biblioteca
    void setThread(bool throughThread);           ///< plano de corte passa pela rosca
    [[nodiscard]] bool thread() const;
    bool chooseSupport();            ///< "Barra de apoio…" (edicao): escolhe e grava a barra de apoio no rascunho (desfazivel)
    [[nodiscard]] bool hasModelDivergence() const;   ///< o rascunho diverge das secoes/aco do modelo
    bool useModelDimensions();       ///< "Usar as dimensoes do modelo" por ligacao (edicao): grava no rascunho as dimensoes e o aco do modelo; false se nada diverge         ///< aplica a proposta mais leve ao RASCUNHO; false se bloqueada ou sem proposta
    [[nodiscard]] bool proposalAvailable() const;
    /// Altura inicial do painel da ficha dentro da area de `total` px (a divisao escolhida pelo usuario prevalece).
    [[nodiscard]] static int preferredTopHeight(int total);
    [[nodiscard]] QString memorial() const { return verificationsText(); }
    // ---- A3/A4: estrutura visivel (para testes) ----
    [[nodiscard]] class ConnectionChecksTable *checksTable() const { return m_checksVerif; }
    [[nodiscard]] class ConnectionChecksTable *geometryChecksTable() const { return m_checksGeo; }
    [[nodiscard]] QStringList editorGroupTitles() const;                 ///< grupos recolhiveis do formulario de edicao
    void setEditorGroupCollapsed(const QString &title, bool collapsed);
    [[nodiscard]] bool isEditorGroupCollapsed(const QString &title) const { return m_collapsedGroups.contains(title); }
    [[nodiscard]] int editableFieldCount() const;                        ///< campos numericos habilitados no formulario (sempre visivel)
    bool editField(const QString &key, double value);                    ///< digita o valor no campo da tela (abre o rascunho se preciso)
    [[nodiscard]] QStringList missingRequiredKeys() const;               ///< P1: chaves obrigatorias ausentes (sem origem no modelo)
    /// "Ir para o campo": abre o rascunho, mostra a aba Geometria, expande o grupo e leva o foco ao campo `key` (o primeiro dado que falta, se vazio). false = campo nao encontrado.
    bool goToField(const QString &key = QString());
    [[nodiscard]] QPushButton *goToFieldButton() const { return m_goToField; }
    [[nodiscard]] QString lastGoToFieldKey() const { return m_lastGoToKey; }   ///< campo para onde "Ir para o campo" levou o foco por ultimo
    [[nodiscard]] bool fieldVisible(const QString &key) const;               ///< o campo existe e esta visivel na aba atual
    [[nodiscard]] QString focusedFieldKey() const;                       ///< codigo do campo que tem o foco (testes)
    [[nodiscard]] QString missingDataText() const;                       ///< mensagem "Falta informar: ..." do que falta (vazia se nada falta)
    bool fillMissingWithDefaults();                                      ///< P1: "Preencher com o valor padrao para eu revisar" (so na edicao; desfazivel)
    [[nodiscard]] QString presumedWarningText() const;
    [[nodiscard]] QStringList pendingDefaultKeys() const;                ///< P1: chaves com origem "padrao (revisar)"
    [[nodiscard]] QStringList divergentFieldKeys() const;                ///< campos do rascunho que divergem da secao do modelo
    [[nodiscard]] QString dimensionsText() const;                        ///< legenda dimensionada do desenho (do rascunho)
    [[nodiscard]] QStringList footerButtonTexts() const;                 ///< rodape fixo: Editar, Aplicar, Reverter, Desfazer (+ Mais)
    void setMemorialExpanded(bool expanded);
    [[nodiscard]] bool memorialExpanded() const;

signals:
    void applied(int connectionId);

protected:
    void resizeEvent(class QResizeEvent *event) override;
    bool eventFilter(QObject *watched, class QEvent *event) override;

private:
    void buildUi();
    void applyMechanicalVisibility(bool validated);   // R7: esconde M-theta, rigidez e classificacao das tipologias sem modelo mecanico validado
    void refresh();                       // recalcula estado e avaliacao e atualiza as abas
    void rebuildEditor();                 // formulario do rascunho
    [[nodiscard]] int desiredEditorColumns() const;
    void fitDirectionalTable();
    void arrangeForWidth();   ///< X3(b): desenho acima dos campos e Visao geral empilhada quando a ficha e estreita
    static constexpr int kStackBelowWidth = 1000;
    static constexpr int kFieldLabelWidth = 300;
    QSplitter *m_geoSplitter {nullptr};
    QBoxLayout *m_overviewLayout {nullptr};
    void pushUndo();
    [[nodiscard]] const NodeConnection &current() const { return m_editing ? m_draft : m_base; }
    [[nodiscard]] Structura::App::Services::StateInputs inputs(const NodeConnection &c) const;
    // Fase 4 (C6): aba Historico e bloco Comparacao entre versoes
    [[nodiscard]] int currentVersionNumber() const;
    void refreshHistoryTab();
    void updateHistoryButtons();
    void refreshVersionComparison();
    void compareVersionsInClassification(int verA, int verB);

    Callbacks m_cb;
    class QTimer *m_watch {nullptr};
    NodeConnection m_base;     ///< ligacao no projeto (valor do inicio da edicao)
    NodeConnection m_draft;
    bool m_editing {false};
    bool m_modelChanged {false};
    bool m_oldVersion {false};   ///< (legado, sempre false)
    bool m_reviewPending {false};   ///< rascunho reavaliado contra o modelo atual: Aplicar so apos conferir o novo estado
    QString m_baselineFingerprint;
    std::vector<NodeConnection> m_undo;
    std::optional<Structura::App::Services::ConnectionService::Forces> m_forces;
    Structura::App::Services::ConnectionService::Evaluation m_evaluation;
    Structura::App::Services::ConnectionState m_state;

    QTabWidget *m_tabs {nullptr};
    QLabel *m_header {nullptr};
    QLabel *m_title {nullptr};
    QLabel *m_subtitle {nullptr};
    QLabel *m_chipResistance {nullptr};
    QLabel *m_chipRequirement {nullptr};
    QLabel *m_noMechanicalLine {nullptr};
    QPushButton *m_backButton {nullptr};
    QLabel *m_methodNote {nullptr};   ///< metodo usado na rigidez
    QPushButton *m_prevButton {nullptr};
    QPushButton *m_nextButton {nullptr};
    bool askDiscard();
    void ensureDraft();   ///< abre o rascunho sem reconstruir o formulario (o foco do campo nao se perde)
    QHash<QString, QDoubleSpinBox *> m_fieldBoxes;
    QLabel *m_banner {nullptr};
    QLabel *m_proposalNotice {nullptr};   ///< resultado de "Propor mais leve" sem proposta
    QTextEdit *m_overview {nullptr};
    QWidget *m_geometryPage {nullptr};
    QTextEdit *m_geometryText {nullptr};
    QWidget *m_editor {nullptr};
    QFormLayout *m_editorForm {nullptr};
    QTextEdit *m_mechanical {nullptr};
    class MechanicalCurveWidget *m_chart {nullptr};   ///< grafico M-teta compartilhado com o dialogo do no
    QTextEdit *m_verifications {nullptr};
    QTextEdit *m_classification {nullptr};
    QPushButton *m_edit {nullptr};
    QPushButton *m_apply {nullptr};
    QPushButton *m_revert {nullptr};
    QPushButton *m_undoButton {nullptr};
    QPushButton *m_support {nullptr};
    QPushButton *m_propose {nullptr};
    QPushButton *m_goTo {nullptr};
    QPushButton *m_copy {nullptr};
    QPushButton *m_reload {nullptr};
    QPushButton *m_keepOld {nullptr};
    QPushButton *m_useModel {nullptr};
    class ConnectionChecksTable *m_checksVerif {nullptr};   ///< A4: aba Verificacoes (tabela com barras)
    class ConnectionChecksTable *m_checksGeo {nullptr};     ///< A3: tabela de verificacoes ordenada pela razao, embaixo da geometria
    class ConnectionPreview *m_geoPreview {nullptr};        ///< A3: desenho que acompanha o rascunho
    QLabel *m_dimensions {nullptr};                          ///< A3: dimensoes (mm) do rascunho, ao lado do desenho
    QPushButton *m_memorialToggle {nullptr};
    QPushButton *m_fillDefaults {nullptr};
    QPushButton *m_goToField {nullptr};
    QLabel *m_missingText {nullptr};
    QString m_lastGoToKey;
    QPushButton *m_markReviewed {nullptr};   ///< IM-11: confirma os valores "padrao (revisar)"
    QLabel *m_presumed {nullptr};   ///< P1: avisos dos valores presumidos / padroes a revisar
    QSet<QString> m_collapsedGroups;                         ///< A3: grupos recolhidos (sobrevivem a reconstrucao do formulario)
    int m_editorColumns {0};                                 ///< Bloco 1 item 2: 1 ou 2 colunas na Geometria conforme a largura disponivel
    class ConnectionPreview *m_preview {nullptr};   ///< desenho esquemático da ligacao (o mesmo do dialogo)
    QPushButton *m_review {nullptr};
    // U3 (06_classificacao.html): dois cartoes de veredito, regua logaritmica, caixa "Por que nao atende" e tabela direcional
    QLabel *m_verdictResBadge {nullptr};
    QLabel *m_verdictResDetail {nullptr};
    QLabel *m_verdictReqBadge {nullptr};
    QLabel *m_verdictReqDetail {nullptr};
    class StiffnessRulerWidget *m_stiffnessRuler {nullptr};
    QLabel *m_whyNotMeeting {nullptr};
    QTableWidget *m_directionalTable {nullptr};
    // U5 (05_resultados.html / A5): cartoes KPI, sobreposicao do mesmo no, desenho com limitante e tabela agrupada de componentes
    QLabel *m_kpiSjIni {nullptr};
    QLabel *m_kpiMjRd {nullptr};
    QLabel *m_kpiRigidTarget {nullptr};
    QLabel *m_kpiLimiting {nullptr};
    QWidget *m_mechViewport {nullptr};                 ///< IM-6: area visivel da aba Resposta mecanica
    QWidget *m_mechChartHost {nullptr};
    class QHBoxLayout *m_mechKpiRow {nullptr};
    void fitMechanicalChart();
    QWidget *m_overlayStrip {nullptr};
    QHBoxLayout *m_overlayLayout {nullptr};
    int m_overlayConnId {0};
    class ConnectionPreview *m_mechPreview {nullptr};
    QTableWidget *m_componentsTable {nullptr};
    // Fase 4 (C6 — A1/A2): aba Historico e bloco Comparacao entre versoes na aba Classificacao
    QWidget *m_versionComparisonSection {nullptr};
    QComboBox *m_compareVerACombo {nullptr};
    QComboBox *m_compareVerBCombo {nullptr};
    QLabel *m_compareIncompatibleLabel {nullptr};
    QLabel *m_compareSingleNotice {nullptr};
    QWidget *m_compareSelectors {nullptr};
    QWidget *m_compareBody {nullptr};
    QLabel *m_compareEraNotice {nullptr};
    QTableWidget *m_compareParamsTable {nullptr};
    QTableWidget *m_compareResultsTable {nullptr};
    class MechanicalCurveWidget *m_compareChart {nullptr};
    bool m_updatingCompareCombos {false};
    QTableWidget *m_historyTable {nullptr};
    QPushButton *m_historyCompareCurrentBtn {nullptr};
    QPushButton *m_historyCompareTwoBtn {nullptr};
    QPushButton *m_historyEditNoteBtn {nullptr};
    QPushButton *m_historyPinBtn {nullptr};
    QPushButton *m_historyRestoreBtn {nullptr};
    QVector<Structura::App::ProjectData::ConnectionVersion> m_cachedVersions;
};

} // namespace Structura::UI
