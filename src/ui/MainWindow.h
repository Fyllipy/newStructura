#pragma once

#include <QMainWindow>
#include <QDialog>
#include <QPointer>
#include <QVector>
#include <QUuid>
#include <QString>
#include <QPoint>
#include <QVector3D>
#include <array>
#include <cstdint>
#include <QColor>
#include <QPair>
#include "app/SceneDataTypes.h"
#include "SelectionFilterDialog.h"
#include "PendingConnectionRequest.h"
#include "viz/structure/ElementAppearance.h"
#include <functional>
#include <QMap>
#include <vector>
#include "app/SolverBridge.h"
#include "app/GeometrySnapshot.h"
#include "app/services/ReportService.h"
#include "app/services/ModelCheckService.h"
#include "app/services/QuantityService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include <QHash>
#include "app/services/SheetBuilder.h"
#include "shell/ShellMesh.h"
#include "shell/ShellSelection.h"
#include "design/JointClassification.h"

#include <map>
#include "shell/ShellVisual.h"
#include "shell/ShellResults.h"
#include <optional>
#include <memory>

#include "SelectionModel.h"
#include "PropertiesPanel.h"
#include "core/model/Node.h"
#include "core/model/Bar.h"
#include "core/model/Material.h"
#include "core/model/Section.h"
#include "ui/AssignBarPropertiesDialog.h"
#include "ui/MainWindowPresenter.h"
#include "viz/postprocessor/PostProcessorDataTypes.h"

class QAction;
class QTimer;
class QTabWidget;
class QToolButton;
class QVTKOpenGLNativeWidget;
class SceneController;
namespace Structura::UI { class ProfileManagerDialog; class LoadsPanel; class DesignPanel; class GroupsPanel; class ViewCubeWidget; class ShellDialog; class RibbonPage; class ConnectionManagerPanel; class ConnectionMarks; class ConnectionSheet; }
struct DesignRunData;
class QDockWidget;
class QCheckBox;
class QSlider;
class QGridLayout;
class QLabel;
class QFrame;
class QComboBox;
class MaterialDialog;
class BarPropertiesDialog;
class NodalLoadDialog;
class DistributedLoadDialog;
class RestraintDialog;
class QHBoxLayout;


namespace Structura {
namespace App {
class UndoRedoService;
}
namespace UI {
class MainWindowPresenter;
class PlacementController;
class ViewOptionsBar;
class AxesPanel;
class SectionPlacementPanel;
class ViewportLabelOverlay;
class ColorLegendOverlay;
class SupportLegendOverlay;
}
namespace Visualization {
class PostProcessorRenderer;
}
}


class MainWindow : public QMainWindow
{
    Q_OBJECT
    friend class TestMainWindowUi;   // Y3(b): teste da janela principal

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    /// Abre um modelo .dat (usado tambem ao iniciar com um arquivo como argumento).
    bool openModelFile(const QString &filePath) { return loadFromDat(filePath); }
    /// Verificacao automatizada (variavel STRUCTURA_AUTOSHOT): analisa o modelo aberto, exibe os diagramas e grava capturas da tela em `directory`.
    void automatedCapture(const QString &directory);
    void selectBarForAutomation(int externalId);   ///< so desenvolvimento (STRUCTURA_SELECT_BAR): seleciona uma barra para a verificacao da interface
    /// Verificacao visual automatizada (so desenvolvimento): seleciona o no, abre a janela do comportamento requerido, grava as imagens das abas e encerra o programa.
    void openNodeBehaviorForAutomation(int nodeExternalId, const QString &shotPrefix);
    /// Verificacao automatizada do fluxo completo (so desenvolvimento): no -> tipologia -> configurador -> criacao -> salvamento -> retorno -> substituicao.
    void runNodeFlowForAutomation(int nodeExternalId, const QString &prefix);   ///< Incremento 1: comportamento estrutural requerido do nó selecionado (antes de definir a ligacao)
    void offerRecovery();

private slots:
    void onResetCamera();
    void onZoomExtents();
    void onApplyNodalLoad();
    void onApplyDistributedLoad();
    void onApplyMemberMoment();
    void onApplyMemberAction();
    void onWindStatic();
    void onWindShed();
    void onEditConnectivity();
    void onEditMemberEnds();
    void onNonlinearOptions();
    void onShowCapacityCurve();
    void onLoadCaseVisibility();
    void onEditLoadCases();
    void onGenerateCombinations();
    void onBucklingAnalysis();
    void onModalAnalysis();
    void onCheckConnections();
    void onOpenConnectionCalculator();
    void onShowQuantities();
    void rebuildResultViews();
    bool restoreStoredResults();
    void collectResultsForSave();
    void onExportDxf();
    void onExportDstv();
    void onExportIfc();
    Structura::App::Services::SheetBuilder::Input buildSheetInput();
    void onGenerateDrawings();
    void onApplyRestraints();
    void onCopyElements();
    void onMoveElements();
    void onSerialCopy();
    void onArrayCopy();
    void onRotateElements();
    void onMirrorElements();
    void onToggleAxesPanel();
    void onShowBarLCSToggled(bool checked);
    void onInsertBar();
    void onCreateMaterial();
    void onCreateSection();
    void onAssignProperties();
    void onOpenModel();
    void onSaveModel();
    void onSaveModelAs();
    void onDynamics();
    void onCompositeFloor();
    void onGenerateTruss();
    void onGenerateStair();
    void onEditStair();
    /// Abre o gerador de escadas: `editIndex` < 0 cria uma nova; senao regenera m_extras.stairs[editIndex].
    void runStairDialog(int editIndex);
    void onImportCad();
    void onShellEditor();
    /// Cria (sem exibir) a janela do editor de cascas; devolve a existente se ja foi criada.
    Structura::UI::ShellDialog *ensureShellDialog();
    bool newFromTemplateDialog();
    bool addSteelMaterial(const QString &name);
    void ensureDefaultMaterial();
    void syncConnectionVisuals();
    QString friendlySolverMessage(const QString &raw) const;
    /// Aviso do solver (texto da DLL, em ingles) em portugues.
    QString friendlySolverWarning(const QString &raw) const;
    void reportActionableError(const QString &title, const QString &raw);
    bool isModelDirty() const;
    void markModified();
    void updateWindowTitle();
    quint64 quickFingerprint() const;
    void markResultsCurrent();
    void updateStaleIndicator();
    void setupSessionServices();
    bool maybeSave();
    void removeRecoveryFiles();
    void autosaveNow();
    void updateDiagramProbe(const QPoint &widgetPos);
    void scheduleDiagramProbe(const QPoint &widgetPos);
    void updateDiagramInfo();
    void updateModelHover(const QPoint &widgetPos);
    void onDiagramLabelModeChanged(int index);
    void onDiagramHatchToggled(bool on);
    bool computeModal(const QString &source, int modes, Structura::App::SolverBridge::ModelData &model,
                      Structura::App::SolverBridge::Result &result, bool *includeMaterialMass, QString *error);
    void onDeleteSelected();
    void onInsertNode();
    void onNewModel();
    void onAbout();
    void onRunStructuralAnalysis();
    bool runStructuralAnalysis(bool showReport);
    bool executeAnalysis(QString *report = nullptr);
    void onDesignSettings();
    void onVerifyDesign();
    void onOptimizeDesign();
    void onBucklingLengths();   ///< define K ou comprimento efetivo de flambagem das barras selecionadas (so Comercial)
    void onChangeProfileForMember(int memberId);
    void focusMember(int memberId);
    void showDesignResults(bool optimized);
    bool buildDesignRun(DesignRunData &run);
    /// Grava na ligacao as barras que chegam ao seu no (`nmCount`, `nm<i>` = id da barra, `ne<i>` = no na extremidade j): base do equilibrio do no
    /// (cortante do pilar e esforco normal no painel de alma).
    void storeNodeMembers(Structura::App::ProjectData::NodeConnection &connection) const;
    void onCopyConnections();
    void onNodeRequiredBehavior();
    void onJointMomentRotation();   ///< "Grafico Momento-Rotacao": classificacao da rigidez da ligacao entre duas barras (NBR 8800:2024, 6.1.2)
    void updateJointAction();
    void refreshConnectionNodeMembers();
    QString designCacheKey() const;
    QVector<QUuid> expandWithGroups(const QVector<QUuid> &ids) const;
    void onCreateGroup();
    void onToggleGroupsPanel();
    void onCheckModel();
    void onStructuralIntegrity();
    void onNewFromTemplate();
    QVector<Structura::App::Services::ModelCheckService::Issue> checkModel();
    void focusCheckTarget(int kind, int id);
    void applyBarTypeOperation(int op);
    void syncAreaPanelVisuals();
    void onDeleteLoads();
    void onGenerateReport();
    void onBarReport();
    bool buildReportInput(Structura::App::Services::ReportService::Input &input, bool withDesign);
    void fillDesignReportInput(Structura::App::Services::ReportService::Input &input);   ///< dimensionamento e ligacoes do relatorio (so Comercial)
    void addConnectionQuantities(Structura::App::Services::QuantityService::Summary &summary) const;   ///< itens das ligacoes nos quantitativos (so Comercial)
    void onApplyAreaLoad();
    void refreshGroupsPanel();
    void setGroupHidden(int groupId, bool hidden);
    void adoptGroupProperties(int referenceMember, const QVector<int> &newMembers);
    void ensureDesignPanel();
    QUuid sectionForCandidate(const Structura::App::ProjectData::SectionInfo &candidate);
    void onRibbonTabChanged(int index);
    void onNodeCoordinateEdited(const QVector<QUuid> &ids, char axis, double value);
    void onBarMaterialEdited(const QVector<QUuid> &ids, const std::optional<QUuid> &materialId);
    void onBarSectionEdited(const QVector<QUuid> &ids, const std::optional<QUuid> &sectionId);
    void onBarCompositeGapEdited(const QVector<QUuid> &ids, double gapMm);
    void onBarCompositeEdited(const QVector<QUuid> &ids, double spacingMm, bool welded);
    void onBarPlacementEdited(const QVector<QUuid> &ids,
                              const Structura::App::ProjectData::MemberPlacementPatch &patch);
    /// Atualiza (se visivel) a janela de posicionamento com as barras selecionadas.
    void refreshPlacementPanel();
    // Pós-processador
    void onShowDiagrams(bool on);   ///< botao liga/desliga: ativo = comando mostrar diagramas em uso
    void onDiagramTypeChanged(int index);
    void onDiagramScaleChanged(int value);
    void onScaleModeChanged(int index);


private:
    /// Posicao 3D de cada ligacao (origem na face do apoio, eixos s/t/u) e quanto a barra deve ser recuada (mm) do no ate essa face.
    struct ConnectionPlacementInfo {
        int index {0};   ///< indice em m_extras.connections
        std::array<double, 3> origin {}, s {}, t {}, u {};
        double trimMm {0.0};
    };
    QVector<ConnectionPlacementInfo> connectionPlacements() const;
    using Presenter = Structura::UI::MainWindowPresenter;
    using MaterialInfo = Presenter::MaterialInfo;
    using SectionInfo = Presenter::SectionInfo;
    using NodeSupport = Presenter::NodeSupport;
    using NodalLoad = Presenter::NodalLoad;
    using MemberLoad = Presenter::MemberLoad;
    using NodalLoadPreset = Presenter::NodalLoadPreset;
    using DistributedLoadPreset = Presenter::DistributedLoadPreset;

    /// Estado completo do modelo (alem da cena) para o desfazer de cargas, grupos, materiais e opcoes.
    struct ModelState {
        QVector<MaterialInfo> materials;
        QVector<SectionInfo> sections;
        QVector<NodeSupport> supports;
        QVector<NodalLoad> nodalLoads;
        QVector<MemberLoad> memberLoads;
        Structura::App::ProjectData::ProjectExtras extras;
    };
    ModelState captureState() const;
    void applyState(const ModelState &state);
    quint64 stateFingerprint(bool includeConnections = true) const;

    /// Empilha um comando de desfazer ao fim do escopo se a acao alterou o estado.
    class StateGuard
    {
    public:
        StateGuard(MainWindow *window, const QString &text);
        ~StateGuard();
        StateGuard(const StateGuard &) = delete;
        StateGuard &operator=(const StateGuard &) = delete;

    private:
        MainWindow *m_window;
        QString m_text;
        ModelState m_before;
        quint64 m_fingerprint {0};
    };

    enum class Command {
        None,
        InsertBarFirst,
        InsertBarSecond,
        CopyElements,
        MoveElements,
        RotateElements,
        MirrorElements,
        InsertNode,
        Measure,
        Dimension,
        ShellPolygon,     ///< chapa por contorno (polilinha fechada)
        ShellRectangle,   ///< chapa retangular (dois cantos)
        ShellDisk,        ///< disco / anel (centro e raio)
        ShellExtrude,     ///< extrusao de uma linha (parede, casca reglada)
        ShellCylinder,    ///< cilindro / cone (circulo e altura)
        ShellRevolve,     ///< revolucao de um perfil em torno de um eixo
        ShellSweep,       ///< varredura de um perfil ao longo de um caminho
        ShellMove,
        ShellCopy
    };

    /// Etapas dos comandos de casca que exigem mais de um desenho (linha base e depois vetor de extrusao ou eixo).
    struct ShellDraft {
        int stage {0};
        std::vector<std::array<double, 3>> points;   ///< m
        bool closed {false};
        double radius {0.0};
    };
    ShellDraft m_shellDraft;
    Structura::Shell::Mesh m_shellMesh;
    int m_selectedShellObject {-1};
    bool m_shellResultsShown {false};
    // ---- Legenda e probe dos resultados de cascas na vista principal (Fase 1) ----
    std::shared_ptr<const Structura::Shell::RenderMesh> m_shellRender;   ///< malha colorida atual (so quando ha resultados)
    Structura::UI::ColorLegendOverlay *m_shellLegend {nullptr};
    class QLabel *m_shellProbeCard {nullptr};
    class QLabel *m_shellProbeDot {nullptr};
    QAction *m_shellProbeAction {nullptr};
    bool m_shellProbeActive {false};
    bool m_shellMeshVisible {false};
    int m_shellProbeQuad {-1};
    std::array<double, 3> m_shellProbePoint {{0.0, 0.0, 0.0}};   ///< ultimo ponto tocado (coordenadas da cena)
    std::uint64_t m_shellProbeRevision {0};
    /// Unico ponto de entrada da malha de cascas na cena: desenha, atualiza a legenda e o probe.
    void applyShellRenderMesh(const Structura::Shell::RenderMesh &mesh);
    void setShellViewVisible(bool visible);
    void updateShellLegend();
    void positionShellLegend();
    void setShellProbeActive(bool active);
    bool shellProbeClick(const QPoint &widgetPos);
    void showShellProbeCard(const QPoint &widgetPos, bool announce = true);
    void hideShellProbeCard();
    void refreshShellProbeCard();
    // ---- Selecao de nos de cascas (Fase 2): transitoria, guardada por coordenadas ----
    Structura::Shell::NodeSelection m_shellNodeSel;
    std::vector<Structura::Shell::NodeRef> m_shellSelRefs;
    Structura::Shell::NodeTable m_shellNodeTable;
    std::uint64_t m_shellNodeTableRevision {0};
    QAction *m_shellNodeSelectAction {nullptr};
    bool m_shellNodeSelectActive {false};
    void ensureShellNodeTable();
    [[nodiscard]] Structura::Shell::ScreenProjector shellProjector() const;
    void setShellNodeSelectActive(bool active);
    void clearShellNodeSelection();
    void updateShellSelectionVisual();
    void commitShellNodeSelection(const std::vector<int> &ids, Structura::Shell::NodeSelection::Mode mode);
    bool shellNodeClick(const QPoint &widgetPos, Qt::KeyboardModifiers modifiers);
    bool shellNodeRect(const QRect &rect, Qt::KeyboardModifiers modifiers);
    void reresolveShellNodeSelection();
    // ---- Apoios de cascas na vista (Fase 3) ----
    QAction *m_shellApplySupportAction {nullptr};
    QAction *m_shellRemoveSupportAction {nullptr};
    QAction *m_shellShowSupportsAction {nullptr};
    Structura::UI::SupportLegendOverlay *m_supportLegend {nullptr};
    bool m_shellSupportsShown {true};
    void refreshShellSupports();
    void setShellSupportsShown(bool shown);
    void positionSupportLegend();
    void applyShellSupportToSelection();
    void removeShellSupportFromSelection();
    // ---- Cargas de cascas dadas por clique (Fase 4) ----
    QAction *m_shellApplyLoadAction {nullptr};
    QAction *m_shellRemoveLoadAction {nullptr};
    QAction *m_shellShowLoadsAction {nullptr};
    bool m_shellLoadsShown {true};
    void refreshShellLoads();
    void setShellLoadsShown(bool shown);
    void applyShellLoadToSelection();
    void removeShellLoadFromSelection();
    double m_lastShellThickness {200.0};
    int m_lastShellMaterial {0};
    QAction *m_shellPolygonAction {nullptr};
    QAction *m_shellRectangleAction {nullptr};
    QAction *m_shellDiskAction {nullptr};
    QAction *m_shellExtrudeAction {nullptr};
    QAction *m_shellCylinderAction {nullptr};
    QAction *m_shellRevolveAction {nullptr};
    QAction *m_shellSweepAction {nullptr};
    QAction *m_shellDeleteAction {nullptr};
    double shellUnitsPerMeter() const;
    void refreshShellVisuals(bool force = false);
    int pickShellObjectAtWidgetPos(const QPoint &widgetPos) const;
    void selectShellObject(int id);
    QString shellKindLabel(int kind) const;
    bool commitShell(Structura::Shell::Object object, const QString &undoText);
    void restartShellStage();
    bool onShellShape(int mode, const std::vector<std::array<double, 3>> &points, bool closed);
    bool applyShellDisplacement(int mode, const std::array<double, 3> &from, const std::array<double, 3> &to);
    void deleteSelectedShell();
    void flipSelectedShell();
    void showShellContextMenu(const QPoint &globalPos);

    void onOptions();             ///< Arquivo > Opcoes
    void applyVisualOptions();    ///< aplica as opcoes visuais gravadas (tamanho do no)
    void createCommercialActions();   ///< acoes exclusivas da edicao Comercial (MainWindowCommercialActions.cpp)
    void createActions();
    void createRibbon();
    QWidget *createQuickAccessBar();
    bool eventFilter(QObject *obj, QEvent *event) override;
    void changeEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool handleWindowDragEvent(QEvent *event);
    bool handleViewportCommandEvent(QEvent *event);
    bool handleDefaultViewportEvent(QEvent *event);
    bool handleWindowDragMousePress(Qt::MouseButton button, const QPoint &globalPos);
    bool handleWindowDragMouseMove(const QPoint &globalPos);
    bool handleWindowDragMouseRelease(Qt::MouseButton button);
    bool handleWindowDragMouseDoubleClick(Qt::MouseButton button);
    void setCommand(Command command);
    void updateStatus();
    void showStatusMessage(const QString &message, int timeout = 0);
    int nextMaterialExternalId() const;
    int nextSectionExternalId() const;
    int nextBarExternalId() const;
    void applyRibbonLevel();
    void setRibbonCollapsed(bool collapsed);
    void showCommandHelp();
    void setupCentralLayouts();
    void setupRightToolColumn();
    void ensurePropertiesPanel();
    void refreshPropertiesPanel();
    /// Reaplica giro/excentricidade de secao aos desenhos (solidos, eixos locais, cargas).
    void syncPlacementVisuals();
    void syncBarTypeMarkers();
    QVector<QPair<QUuid, QString>> buildMaterialOptions() const;
    std::vector<AssignBarPropertiesDialog::BarInfo> buildAssignDialogBarInfos() const;
    std::vector<AssignBarPropertiesDialog::NodeInfo> buildAssignDialogNodeInfos() const;
    std::vector<QUuid> collectAssignDialogSelectionIds(const QList<int> &selection,
                                                       const std::vector<AssignBarPropertiesDialog::BarInfo> &bars) const;
    QPoint toDisplayPoint(const QPoint &widgetPos) const;
    QUuid pickNodeAtWidgetPos(const QPoint &widgetPos) const;
    QUuid pickBarAtWidgetPos(const QPoint &widgetPos) const;
    void updateHighlightedNodeAtWidgetPos(const QPoint &widgetPos);
    QVector<PropertiesPanel::NodeEntry> buildNodeEntries(const QSet<QUuid> &nodeIds) const;
    QVector<PropertiesPanel::BarEntry> buildBarEntries(const QSet<QUuid> &barIds) const;
    void setHoverInsertPoint(const std::optional<QVector3D> &point);
    QUuid findNodeAtPosition(const std::array<double, 3> &position) const;
    void setupPlacement();
    void setupViewOptions();
    void applyViewOption(const QString &key, bool on);
    bool diagramsShowing() const;
    void applyLoadVisibility();
    void applyViewOptionsFromExtras();
    void storeViewOptionsInExtras();
    void refreshElementLabels();
    void syncSolidVisuals();
    void refreshLevelSelector();
    QVector<QUuid> editNodeIds() const;
    void updateEditActionsEnabled();
    void beginDisplacementCommand(Command command);
    bool applyDisplacement(bool copy, const std::array<double, 3> &from, const std::array<double, 3> &to);
    bool applyTransform(bool copy, const std::function<std::array<double, 3>(const std::array<double, 3> &)> &map);
    bool applyRotation(const std::array<double, 3> &pivot);
    bool applyInsertNode(const std::array<double, 3> &point);
    void onSplitBars();
    /// Divide as barras nos nos das cascas que caem sobre o seu eixo (pre-requisito da continuidade barra-casca). Devolve o numero de cortes.
    int splitBarsAtShellNodes(bool apply = true);
    /// Divide as barras indicadas nos nos ja existentes sobre o seu eixo (barra criada passando por um no intermediario). Devolve o numero de barras divididas.
    int splitBarsAtIntermediateNodes(const QVector<QUuid> &barIds);
    void onShellCoupleToggled(bool on);
    bool coupledShellResults(const QStringList &cases, bool runAnalysis, Structura::Shell::Results &out, std::string &error);
    QAction *m_shellCoupleAction {nullptr};
    QAction *m_shellSplitAction {nullptr};
    QAction *m_shellMonolithicAction {nullptr};
    void onCompareResults();
    void setupViewCube();
    void positionViewCube();
    void saveCurrentView();
    void applySavedView(int index);
    void deleteSavedView(int index);
    void onMeasure();
    void onDimension();                                                          ///< comando Cota: dois pontos, a linha de cota fica no modelo
    bool applyDimension(const std::array<double, 3> &from, const std::array<double, 3> &to);
    void onClearDimensions();
    void syncDimensionVisuals();
    bool applyMeasure(const std::array<double, 3> &from, const std::array<double, 3> &to);
    /// Extremidade de barra que chega a um no (direcao saindo do no) - base das ligacoes viga-apoio.
    struct ConnectionEndRef {
        int memberId {0};
        bool atEnd {false};
        QUuid barId;
        double dx {0.0}, dy {0.0}, dz {0.0};
    };
    std::vector<ConnectionEndRef> connectionBarsAtNode(int nodeExternalId) const;
    /// Pergunta a barra de apoio entre as que chegam ao no (realce no modelo) e a grava na ligacao; false = cancelado. Usada pelo dialogo e pela ficha.
    /// Fluxo de criacao (tipologia ja escolhida): exige barra selecionada no modelo, pergunta a extremidade e a barra de apoio. id 0 = cancelado. Usado pelo dialogo e pelo gerenciador.
    Structura::App::ProjectData::NodeConnection createConnectionFlow(int catalogType);
    bool chooseSupportOn(Structura::App::ProjectData::NodeConnection &connection, const Structura::App::SceneBarInfo &beamBar, int nodeId);
    Structura::App::ProjectData::SectionInfo connectionSectionInfo(const QUuid &sectionId) const;
    /// Secao atual da barra no modelo (para comparar com as dimensoes gravadas nas ligacoes); vazio se a barra nao existe.
    std::optional<Structura::App::Services::ConnectionService::BeamInfo> connectionModelMember(int memberId) const;
    /// Inclinacao (graus) da barra `beamId` em relacao a normal da face do apoio no no `nodeId`, pela geometria do modelo; vazio se o no ou as barras nao existem.
    std::optional<double> connectionModelSkew(int nodeId, int beamId, int supportId) const;
    /// Ao abrir um projeto: avisa (sem corrigir) as ligacoes cujas dimensoes gravadas divergem da secao do modelo.
    void warnConnectionModelDivergences();
    /// Esforcos de calculo da ligacao (analise reaproveitada enquanto o modelo analisado nao muda).
    std::optional<Structura::App::Services::ConnectionService::Forces> connectionForcesFor(const Structura::App::ProjectData::NodeConnection &connection, const QVector<Structura::App::ProjectData::NodeConnection> &all);
    /// Fabrica das entradas do estado da ligacao (C0): contexto do modelo, E do aco e comparacao com o requerido. O modelo e montado uma vez por fabrica.
    std::function<Structura::App::Services::StateInputs(const Structura::App::ProjectData::NodeConnection &, const QVector<Structura::App::ProjectData::NodeConnection> &)> connectionStateInputsFactory();
    int createAndAddConnection(int type);   ///< cria pelo fluxo atual, valida (no, viga) e adiciona; devolve o id (0 = cancelado)
    void onNewConnectionFromPending();      ///< pedido da janela do no: cria e abre a ficha em edicao
    void onConnectionManager();        ///< C3: gerenciador de ligacoes (painel flutuante, somente leitura)
    void onNewConnectionFromRibbon();  ///< U6 (A6): botao "Nova" na ribbon
    void onAnalyzeNodeFromRibbon();    ///< Bloco 1 item 3: botao "Analisar no" na ribbon (02_no.html)
    void onVerifyAllConnectionsFromRibbon();   ///< U6 (A6): botao "Verificar todas" na ribbon
    void refreshConnectionManager();
    /// G1: projeto aberto/fechado/novo: limpa os estados, fecha as fichas abertas e recarrega o gerenciador.
    void onConnectionProjectReplaced();
    bool confirmDiscardConnectionDrafts();   ///< A4
    void updateConnectionMarks();       ///< C5: marcas com simbolo sobre o 3D
    void repositionConnectionMarks();
    class Structura::UI::ConnectionMarks *m_connectionMarks {nullptr};
    bool m_connectionMarksVisible {true};
    void notifyConnectionSheets();   ///< item 9: o modelo pode ter mudado (edicao, desfazer, nova analise): avisa as fichas abertas
    QPointer<Structura::UI::ConnectionSheet> m_connectionSheet;   ///< A1/A2: a ficha vive na area de trabalho (topo do splitter), nao numa janela
    QVector<int> m_removedGroups;   ///< tamanho de cada grupo excluido (lote volta inteiro)
    QSet<int> m_connectionHighlightIds;   ///< ligacoes dentro do filtro do gerenciador (o 3D apaga as demais)
    bool m_connectionHighlightActive {false};
    QVector<QPair<int, Structura::App::ProjectData::NodeConnection>> m_removedConnections;   ///< pilha de exclusoes (posicao e ligacao com o mesmo id) para "Desfazer exclusao"
    void openConnectionSheet(int connectionId, bool edit);   ///< C4: ficha da ligacao (leitura ou edicao), janela nao modal
    Structura::App::ProjectData::ConnectionEraSummary computeConnectionEra(const Structura::App::ProjectData::NodeConnection &c);
    QLabel *m_connectionLegend {nullptr};   ///< legenda do glifo 3D (cor + simbolo + palavra)
    QHash<int, Structura::App::Services::ConnectionState> m_connectionStates;   ///< estado C0 mais recente por id de ligacao (em memoria; o 3D le daqui)
    std::shared_ptr<DesignRunData> m_connectionRun;
    QString m_connectionRunFingerprint;
    class QSplitter *m_workSplitter {nullptr};   ///< A1: area central = splitter vertical (topo: gerenciador/ficha; base: o widget VTK, sem recriar o contexto)
    QWidget *m_workTop {nullptr};
    class QStackedWidget *m_workStack {nullptr};   ///< pagina 0 = gerenciador, 1 = ficha
    class QLabel *m_workTitle {nullptr};
    void showWorkPage(int page);
    int m_workPage {0};
    void hideWorkTop();
    Structura::UI::ConnectionManagerPanel *m_connectionManagerPanel {nullptr};
    std::optional<std::array<std::array<double, 3>, 3>> connectionBarAxes(const Structura::App::SceneBarInfo &bar) const;
    Structura::App::Services::ConnectionService::BeamInfo connectionBeamInfo(const Structura::App::ProjectData::SectionInfo &section, int memberId) const;
    /// Grava na ligacao a barra de apoio escolhida: face (mesa ou alma), dimensoes do perfil e o numero da barra (supMember = 0 remove o apoio).
    void attachConnectionToSupport(Structura::App::ProjectData::NodeConnection &connection, const Structura::App::SceneBarInfo &beamBar, int nodeId,
                                   int supportMemberId) const;
    /// Ligacao de no de trelica (usesBraces) ou tubular para o banzo `bar` no no `nodeId`: identifica as diagonais que chegam ao no; `announce` avisa quando nao ha nenhuma.
    Structura::App::ProjectData::NodeConnection makeBracedConnection(int catalogType, const Structura::App::SceneBarInfo &bar, int nodeId, bool announce);
    struct SplitPlan {
        std::size_t barIndex {0};
        std::vector<std::pair<double, QUuid>> cuts;   ///< (fracao do comprimento, no)
    };
    void splitCore(Structura::App::GeometrySnapshot &after, ModelState &state, const std::vector<SplitPlan> &plan);
    void applyTopology(const Structura::App::GeometrySnapshot &geometry, const ModelState &state);
    bool applyMirror(const std::array<double, 3> &a, const std::array<double, 3> &b);
    void showResultView(int index);
    QStringList loadCaseNames() const;
    QString dialogLoadCase() const;
    void rebuildResultViewSelector();
    void rebuildCaseSelector();
    void updateAxisLabels();
    bool handleDefaultViewportMouseMove(const QPoint &widgetPos);
    bool handleDefaultViewportMousePress(Qt::MouseButton button, Qt::KeyboardModifiers modifiers, const QPoint &widgetPos);
    bool handleDefaultViewportLeave();
    bool handleDefaultViewportMouseRelease(Qt::MouseButton button, const QPoint &widgetPos, const QPoint &globalPos);
    void clickSelect(const QPoint &widgetPos, Qt::KeyboardModifiers modifiers);
    void selectInRect(const QRect &rect, bool crossing, Qt::KeyboardModifiers modifiers);
    void showViewportContextMenu(const QPoint &widgetPos, const QPoint &globalPos);
    bool nodePassesFilter(const Structura::App::SceneNodeInfo &node) const;
    bool barPassesFilter(const Structura::App::SceneBarInfo &bar, const QHash<QUuid, Structura::App::SceneNodeInfo> &nodes) const;
    bool isNodeHidden(const QUuid &id) const;
    bool isBarHidden(const QUuid &id) const;
    void applyAppearance();
    void updateLegend(const QString &title, const QVector<QPair<QString, QColor>> &entries);
    void positionLegend();
    void onSelectionFilter();
    void onOpenProfileManager();
    void ensureProfileManager();
    void assignSectionToSelection(const QUuid &sectionId);
    void syncProfileManager();
    void onShowLoadsPanel();
    void refreshLoadsPanel();
    void onLoadsPanelEdit(int kind, int index);
    void onLoadsPanelDelete(const QVector<QPair<int, int>> &items);
    QUuid resolveSectionId(const QUuid &id);
    void onSelectMatching();
    void onInvertSelection();
    void onHideSelected();
    void onIsolateSelected();
    void onShowAllElements();
    void updateLoadActionsEnabled();
    void syncLoadVisuals();
    void syncSupportVisuals();
    void setupFooterBar();
    static bool isZeroNodalLoad(double fx, double fy, double fz, double mx, double my, double mz);
    static bool isZeroDistributedLoad(double qx, double qy, double qz);

    SceneController *m_sceneController;
    Structura::SelectionModel *m_selectionModel;
    QVTKOpenGLNativeWidget *m_vtkWidget;
    QTabWidget *m_ribbon;
    QWidget *m_quickBar;
    QLabel *m_titleLabel;
    QToolButton *m_minimizeButton;
    QToolButton *m_maximizeButton;
    QToolButton *m_closeButton;
    QToolButton *m_homeTabButton;
    QToolButton *m_helpButton {nullptr};
    QToolButton *m_ribbonCollapseButton {nullptr};
    QVector<Structura::UI::RibbonPage *> m_ribbonPages;
    int m_ribbonLevel {-1};
    bool m_processMef {false};   ///< janela Processar: "Analisar MEF" (analisa as cascas junto, qualquer que seja a opcao)
    int m_processChoice {0};   ///< ultima escolha da janela Processar: 0 = so analise, 1 = analise + verificar, 2 = analise + dimensionar
    bool m_ribbonCollapsed {false};

    QAction *m_applyNodalLoadAction;
    QAction *m_applyDistributedLoadAction;
    QAction *m_applyMemberMomentAction {nullptr};
    QAction *m_applyMemberActionAction {nullptr};
    QAction *m_connectivityAction {nullptr};
    QAction *m_memberEndsAction {nullptr};
    QAction *m_nonlinearOptionsAction {nullptr};
    QAction *m_capacityCurveAction {nullptr};
    QAction *m_copyElementsAction {nullptr};
    QAction *m_moveElementsAction {nullptr};
    QAction *m_serialCopyAction {nullptr};
    QAction *m_arrayCopyAction {nullptr};
    QAction *m_rotateElementsAction {nullptr};
    QAction *m_mirrorElementsAction {nullptr};
    QAction *m_loadCasesAction {nullptr};
    QAction *m_genCombinationsAction {nullptr};
    QAction *m_bucklingAction {nullptr};
    QAction *m_dynamicsAction {nullptr};
    QAction *m_modalAction {nullptr};
    QAction *m_connectionsAction {nullptr};
    QAction *m_connectionManagerAction {nullptr};
    QAction *m_newConnectionAction {nullptr};
    QAction *m_analyzeNodeAction {nullptr};
    QAction *m_verifyAllConnectionsAction {nullptr};
    QAction *m_compositeAction {nullptr};
    QAction *m_shellAction {nullptr};
    QPointer<Structura::UI::ShellDialog> m_shellDialog;
    QAction *m_quantitiesAction {nullptr};
    QAction *m_exportDxfAction {nullptr};
    QAction *m_exportDstvAction {nullptr};
    QAction *m_exportIfcAction {nullptr};
    QAction *m_importCadAction {nullptr};
    QAction *m_sheetsAction {nullptr};
    QAction *m_applyRestraintsAction;
    QAction *m_resetCameraAction;
    QAction *m_zoomExtentsAction;
    QAction *m_insertBarAction;
    QAction *m_insertNodeAction {nullptr};
    QAction *m_splitBarsAction {nullptr};
    QAction *m_copyConnectionsAction {nullptr};
    QAction *m_jointMomentRotationAction {nullptr};
    QAction *m_nodeBehaviorAction {nullptr};
    /// Pedido vindo da janela "Comportamento requerido do no": o configurador de ligacoes existente o usa para nao perguntar de novo a viga, a extremidade e o apoio.
    Structura::UI::PendingConnectionRequest m_pendingConnection;
    QString m_nodeBehaviorShotPrefix;
    std::map<QString, Structura::Design::JointClass::JointBehavior> m_jointBehaviors;   ///< dados de ligacao informados na sessao (no:barraA:barraB)
    QAction *m_generateTrussAction {nullptr};
    QAction *m_generateStairAction {nullptr};
    QAction *m_editStairAction {nullptr};
    QAction *m_compareAction {nullptr};
    QAction *m_measureAction {nullptr};
    QAction *m_dimensionAction {nullptr};
    QAction *m_clearDimensionsAction {nullptr};
    class QLabel *m_measureCard {nullptr};
    Structura::UI::ViewCubeWidget *m_viewCube {nullptr};
    QAction *m_deleteElementsAction {nullptr};
    QAction *m_createMaterialAction;
    QAction *m_createSectionAction;
    QAction *m_assignPropertiesAction;
    QAction *m_openModelAction;
    QAction *m_saveModelAction;
    QAction *m_saveAsModelAction;
    QAction *m_newModelAction;
    QAction *m_optionsAction {nullptr};
    QAction *m_aboutAction;
    QAction *m_runAnalysisAction;
    QAction *m_undoAction;
    QAction *m_redoAction;
    Structura::App::UndoRedoService *m_undoService;

    Command m_command { Command::None };
    QUuid m_firstBarNodeId;
    QWidget *m_footerBar {nullptr};
    QLabel *m_statusLabel {nullptr};
    QToolButton *m_footerResetCameraButton {nullptr};
    QToolButton *m_footerZoomExtentsButton {nullptr};
    QSlider *m_glyphScaleSlider {nullptr};
    QWidget *m_toolColumn {nullptr};
    QToolButton *m_propertiesToolButton {nullptr};
    QToolButton *m_showBarLCSToolButton {nullptr};
    QFrame *m_propertiesContainer {nullptr};
    bool m_adjustingProperties {false};
    PropertiesPanel *m_propertiesPanel {nullptr};
    QHBoxLayout *m_contentLayout {nullptr};

    Structura::UI::PlacementController *m_placement {nullptr};
    Structura::UI::ViewportLabelOverlay *m_labelOverlay {nullptr};
    Structura::UI::ViewOptionsBar *m_viewOptionsBar {nullptr};
    Structura::UI::AxesPanel *m_axesPanel {nullptr};
    QAction *m_designSettingsAction {nullptr};
    QAction *m_verifyDesignAction {nullptr};
    QAction *m_createGroupAction {nullptr};
    QAction *m_checkModelAction {nullptr};
    QAction *m_integrityAction {nullptr};
    QAction *m_templateAction {nullptr};
    QAction *m_reportAction {nullptr};
    QString m_projectName;
    QAction *m_areaLoadAction {nullptr};
    QAction *m_loadCaseVisibilityAction {nullptr};
    QAction *m_deleteLoadsAction {nullptr};
    QAction *m_windStaticAction {nullptr};
    QAction *m_windShedAction {nullptr};
    QAction *m_groupsPanelAction {nullptr};
    class QDockWidget *m_groupsDock {nullptr};
    Structura::UI::GroupsPanel *m_groupsPanel {nullptr};
    QAction *m_optimizeDesignAction {nullptr};
    QAction *m_bucklingLengthsAction {nullptr};
    Structura::UI::DesignPanel *m_designPanel {nullptr};
    QDockWidget *m_designDock {nullptr};
    QHash<int, double> m_designEta;   ///< barra (id externo) -> aproveitamento, para colorir
    QAction *m_axesAction {nullptr};
    QTimer *m_cameraSyncTimer {nullptr};

    struct CaseRun {
        Structura::App::SolverBridge::ModelData model;
        Structura::App::SolverBridge::Result result;
    };
    struct ResultView {
        QString name;
        bool isCombination {false};
        Structura::App::SolverBridge::Result result;
        std::vector<std::pair<QString, double>> terms;
        /// Estrutura nt da combinacao (Anexo C.2.1; so na analise de 1a ordem com B1/B2): nos dos andares impedidos de se deslocar horizontalmente.
        Structura::App::SolverBridge::Result resultNt;
        bool hasNt {false};
    };
    QMap<QString, CaseRun> m_caseRuns;
    QString m_analysisFingerprint;   ///< modelo analisado em m_caseRuns (gravado junto dos resultados)
    QVector<ResultView> m_resultViews;

    Presenter *m_presenter;
    QVector<MaterialInfo> m_materials;
    Structura::UI::SelectionFilter m_selectionFilter;
    Structura::UI::ProfileManagerDialog *m_profileManager {nullptr};
    Structura::UI::LoadsPanel *m_loadsPanel {nullptr};
    QAction *m_profileManagerAction {nullptr};
    struct PressState {
        bool left {false};
        bool dragging {false};
        bool right {false};
        bool rightMoved {false};
        QPoint pos;
        QPoint rightPos;
        Qt::KeyboardModifiers mods;
    } m_press;
    QWidget *m_rubberBand {nullptr};   ///< retangulo de selecao (janela azul / cruzamento verde tracejado)
    class QFrame *m_legend {nullptr};
    QSet<QUuid> m_hiddenNodes;
    QSet<QUuid> m_hiddenBars;
    void updatePlaneLabel();
    void positionPlaneLabel();
    QToolButton *m_planeLabel {nullptr};
    QWidget *m_viewPanel {nullptr};   ///< botoes de vista flutuantes no canto da viewport
    static QString positionKey(double x, double y, double z);
    QSet<QUuid> m_effHiddenNodes;
    QSet<QString> m_offNodeKeys; ///< Posicoes de nos esmaecidos/ocultos (apoios e cargas nao sao desenhados)
    QSet<QString> m_offBarKeys;  ///< Extremos de barras esmaecidas/ocultas
    QSet<QUuid> m_effHiddenBars;
    QSet<int> m_hiddenNodeExt;
    QSet<int> m_hiddenBarExt;
    Structura::Visualization::AppearanceMap m_barAppearance;
    QVector<SectionInfo> m_sections;
    QUuid m_lastMaterialId;
    QUuid m_lastSectionId;
    QVector<NodeSupport> m_supports;
    QVector<NodalLoad> m_nodalLoads;
    QVector<MemberLoad> m_memberLoads;
    Structura::App::ProjectData::ProjectExtras m_extras;
    // Casos de carregamento exibidos (janela "Casos visiveis"): so a exibicao muda, a analise usa todos
    bool m_filterVisibleLoadCases {false};
    QSet<QString> m_visibleLoadCases;
    bool loadCaseShown(const QString &loadCase) const;
    // Comando de carga sem selecao previa: os alvos sao escolhidos na viewport e o comando conclui com Enter ou botao direito
    static constexpr int kDisplacementDiagram = 100;   ///< item "Deslocamentos" do seletor de diagramas (os demais sao Structura::Visualization::DiagramType)
    enum class LoadPick { None, Nodal, Distributed, Moment, Positioned, Custom };
    /// O que o comando precisa ter selecionado para ser executado.
    enum class PickNeed { Nodes, Bars, NodesOrBars };
    /// Comandos que dependem de selecao: sem nada selecionado, o comando fica "armado" (escolha os alvos na viewport e conclua com Enter ou botao
    /// direito; Esc cancela); com a selecao pronta, executa de imediato. Devolve true quando ficou aguardando (o chamador deve retornar);
    /// `retry` reexecuta o comando quando a escolha termina.
    bool deferForSelection(PickNeed need, const QString &commandName, std::function<void()> retry);
    PickNeed m_pickNeed {PickNeed::Bars};
    QString m_pickName;
    std::function<void()> m_pickRetry;
    LoadPick m_loadPick {LoadPick::None};
    void beginLoadPick(LoadPick kind);
    void cancelLoadPick();
    void finishLoadPick();
    bool handleLoadPickKey(class QKeyEvent *event);
    // Selecao individual de cargas na viewport (destaque + exclusao)
    bool trySelectLoadAt(const QPoint &widgetPos);
    void clearSelectedLoad();
    bool deleteSelectedLoad();
    // Cargas de barra com posicao (trapezoidal/parcial, pontual, momento pontual, temperatura, retracao)
    QString describeMemberAction(const Structura::App::ProjectData::MemberAction &action) const;
    bool editMemberAction(int index);
    NodalLoadPreset m_lastNodalPreset;
    DistributedLoadPreset m_lastDistributedPreset;

    void updateMaximizeButtonIcon();
    void toggleMaximized();
    QString datDialogInitialDirectory() const;
    void showDatStatusMessage(const QString &prefix, const QString &filePath);
    bool loadFromDat(const QString &filePath);
    bool saveToDat(const QString &filePath, bool remember = true);
    void resetModel();

    QString m_lastDatDirectory;
    bool m_extraDirty {false};              ///< alteracoes fora da pilha de desfazer (carimbo, vistas...)
    std::shared_ptr<DesignRunData> m_designCache;   ///< esforcos de projeto da ultima analise (reutilizados)
    QString m_designCacheKey;
    quint64 m_resultsFingerprint {0};       ///< modelo no momento da ultima analise
    class QLabel *m_staleLabel {nullptr};
    class QTimer *m_autosaveTimer {nullptr};
    QString m_currentFilePath;   ///< .dat aberto/salvo (vazio = modelo ainda sem arquivo)
    bool m_draggingWindow { false };
    QPoint m_dragOffset;
    std::optional<QVector3D> m_hoverInsertPoint;

    // ── Pós-processador ─────────────────────────────────────────────────────
    std::unique_ptr<Structura::Visualization::PostProcessorRenderer> m_postProcessor;
    int m_analysisRevision{0};

    // Ações da ribbon (aba Resultados)
    QAction *m_showDiagramsAction{nullptr};

    // Controles da footer bar
    QComboBox *m_diagramCombo{nullptr};       ///< N / Vy / Vz / Mt / My / Mz
    QSlider   *m_diagramScaleSlider{nullptr}; ///< 1..100 → 0.1..5.0
    QComboBox *m_diagramLabelCombo{nullptr};
    class QTimer *m_diagramScaleTimer{nullptr};
    class QTimer *m_probeTimer{nullptr};
    QPoint m_probePos;
    double m_pendingDiagramScale{1.72};   ///< escala do controle na posicao inicial (slider em 33)
    class QCheckBox *m_diagramHatchCheck{nullptr};
    class QLabel *m_probeCard{nullptr};
    class QLabel *m_probeDot{nullptr};
    class QLabel *m_diagramInfo{nullptr};
    QComboBox *m_scaleModeCombo{nullptr};     ///< Global / Caso Atual / Selecionados
};
