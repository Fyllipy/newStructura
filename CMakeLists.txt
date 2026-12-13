cmake_minimum_required(VERSION 3.21)

project(Structura LANGUAGES C CXX)

# Identidade do produto (nome, versao, edicao, executavel): cmake/ProductInfo.cmake
include(${CMAKE_SOURCE_DIR}/cmake/ProductInfo.cmake)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Hardening de Seguranca, Ocultacao de Simbolos e Anti-Tamper (M5)
include(${CMAKE_SOURCE_DIR}/cmake/SecurityHardening.cmake)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Instalacoes de Qt e VTK (padroes do ambiente de desenvolvimento; substitua com -DSTRUCTURA_QT_PREFIX=... -DSTRUCTURA_VTK_PREFIX=... ou use CMAKE_PREFIX_PATH)
set(STRUCTURA_QT_PREFIX "D:/Qt/6.9.3/msvc2022_64" CACHE PATH "Prefixo de instalacao do Qt")
set(STRUCTURA_VTK_PREFIX "D:/src/vtk" CACHE PATH "Prefixo de instalacao/build do VTK")
list(APPEND CMAKE_PREFIX_PATH "${STRUCTURA_QT_PREFIX}" "${STRUCTURA_VTK_PREFIX}")

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Svg)

if (QT_VERSION_MAJOR EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS OpenGLWidgets)
endif()

find_package(VTK REQUIRED COMPONENTS
    CommonCore
    CommonDataModel
    FiltersSources
    FiltersCore          # vtkPolyDataNormals
    FiltersGeneral       # vtkContourTriangulator
    RenderingCore
    RenderingOpenGL2
    InteractionStyle
    RenderingAnnotation
    RenderingFreeType    # vtkVectorText: letras das bolhas dos eixos de referencia
    GUISupportQt
)

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)

# --- Source Groups ---

set(CORE_SOURCES
    src/core/section/DesignTypes.h
    src/core/section/GrossSection.h
    src/core/section/GrossSection.cpp
    src/core/section/DesignSection.h
    src/core/section/DesignSection.cpp
    src/core/section/Sectorial.h
    src/core/section/Sectorial.cpp
    src/core/math/Vec3Ops.h
    src/core/model/Vector3.h
    src/core/model/Node.h
    src/core/model/Bar.h
    src/core/model/Material.h
    src/core/model/Section.h
)

set(VIZ_SOURCES
    src/viz/SceneController.h
    src/viz/SceneController.cpp
    src/viz/LocalCoordinateSystem.h
    src/viz/LocalCoordinateSystem.cpp
    src/viz/DimensionRenderer.h
    src/viz/DimensionRenderer.cpp
    src/viz/LoadSupportVisualMapper.h
    src/viz/LoadSupportVisualMapper.cpp
    src/viz/CustomInteractorStyle.h
    src/viz/CustomInteractorStyle.cpp
    # ── Plano de construcao (grid, eixos e snaps) ────────────────────
    src/viz/construction/ConstructionPlane.h
    src/viz/AreaPanelRenderer.h
    src/viz/AreaPanelRenderer.cpp
    src/viz/construction/ConstructionGridRenderer.h
    src/viz/construction/ConstructionGridRenderer.cpp
    src/viz/construction/ReferenceAxesRenderer.h
    src/viz/construction/ReferenceAxesRenderer.cpp
    src/viz/construction/ConstructionScene.h
    src/viz/construction/ConstructionScene.cpp
    src/viz/construction/PlacementSolver.h
    src/viz/construction/PlacementSolver.cpp
    # ── Structure Rendering ──────────────────────────────────────────
    src/viz/structure/NodeRenderer.h
    src/viz/structure/NodeRenderer.cpp
    src/viz/structure/MemberRenderer.h
    src/viz/structure/MemberRenderer.cpp
    src/viz/structure/StructureRenderer.h
    src/viz/structure/StructureRenderer.cpp
    src/viz/loads/LoadActionRenderer.h
    src/viz/loads/LoadActionRenderer.cpp
    src/viz/structure/SolidMemberRenderer.h
    src/viz/structure/SolidMemberRenderer.cpp
    src/viz/structure/SectionCatalog.h
    src/viz/structure/SectionCatalog.cpp
    src/viz/structure/SectionShapes.h
    src/viz/structure/SectionShapes.cpp
    src/viz/structure/SupportMeshBuilder.h
    src/viz/structure/SupportMeshBuilder.cpp
    # ── Pós-Processador ──────────────────────────────────────────────
    src/viz/postprocessor/PostProcessorDataTypes.h
    src/viz/postprocessor/VisualizationTheme.h
    src/viz/postprocessor/InternalForceEvaluator.h
    src/viz/postprocessor/UniformLoadForceEvaluator.h
    src/viz/postprocessor/UniformLoadForceEvaluator.cpp
    src/viz/postprocessor/DiagramGeometryCache.h
    src/viz/postprocessor/DiagramGeometryCache.cpp
    src/viz/postprocessor/DiagramScaleManager.h
    src/viz/postprocessor/DiagramScaleManager.cpp
    src/viz/postprocessor/DiagramMeshBuilder.h
    src/viz/postprocessor/DiagramMeshBuilder.cpp
    src/viz/postprocessor/DiagramExtremaFinder.h
    src/viz/postprocessor/DiagramExtremaFinder.cpp
    src/viz/postprocessor/DiagramLabelManager.h
    src/viz/postprocessor/DiagramLabelManager.cpp
    src/viz/postprocessor/SupportGlyphFactory.h
    src/viz/postprocessor/SupportGlyphFactory.cpp
    src/viz/postprocessor/DeformedShapeRenderer.h
    src/viz/postprocessor/PostProcessorRenderer.h
    src/viz/postprocessor/PostProcessorRenderer.cpp
    src/viz/postprocessor/DeformedShapeRenderer.cpp
)

set(APP_SOURCES
    src/app/ISceneEditGateway.h
    src/app/ISceneModelGateway.h
    src/app/ProjectDataTypes.h
    src/app/SceneDataTypes.h
    src/app/UndoRedoService.h
    src/app/UndoRedoService.cpp
    src/app/SolverBridge.h
    src/app/SolverBridge.cpp
    src/app/services/IdGeneratorService.h
    src/app/services/IdGeneratorService.cpp
    src/app/services/DatModelIoService.h
    src/app/services/DatModelIoService.cpp
    src/app/services/AnalysisService.h
    src/app/services/AnalysisService.cpp
    src/app/services/ShellCouplingService.h
    src/app/services/ShellCouplingService.cpp
    src/app/services/CombinationService.h
    src/app/services/CombinationService.cpp
    src/app/services/SectionPlacementService.h
    src/app/services/SectionPlacementService.cpp

    src/report/ReportModel.h
    src/report/DocxWriter.h
    src/report/DocxWriter.cpp
    src/report/ReportHtml.h
    src/report/ReportHtml.cpp
    src/report/MathParser.h
    src/report/MathParser.cpp
    src/report/FormulaText.h
    src/report/FormulaText.cpp
    src/report/MathRenderer.h
    src/report/MathRenderer.cpp
    src/app/services/DimensionService.h
    src/app/services/DimensionService.cpp
    src/app/services/LoadMassService.h
    src/app/services/LoadMassService.cpp
    src/app/services/ReportService.h
    src/app/services/ReportService.cpp
    src/app/services/SectionPropertiesService.h
    src/app/services/SectionPropertiesService.cpp
    src/app/services/MaterialLibrary.h
    src/app/services/MaterialLibrary.cpp
    src/app/services/UserLibrary.h
    src/app/services/UserLibrary.cpp
    src/app/services/UserDataMigration.h
    src/app/services/UserDataMigration.cpp
    src/app/Product.h
    src/app/Edition.h
    src/app/services/ModelCheckService.h
    src/app/services/ModelCheckService.cpp
    src/app/services/ModelTemplateService.h
    src/app/services/ModelTemplateService.cpp
)

set(UI_SOURCES
    src/ui/LoginDialog.h
    src/ui/LoginDialog.cpp
    src/ui/qrcodegen.hpp
    src/ui/qrcodegen.cpp
    src/ui/MainWindow.h
    src/ui/OptionsDialog.h
    src/ui/Theme.h
    src/ui/Theme.cpp
    src/ui/OptionsDialog.cpp
    src/app/AppSettings.h
    src/ui/MainWindow.cpp
    src/ui/MainWindowActions.cpp
    src/ui/MainWindowRibbon.cpp
    src/ui/RibbonWidgets.h
    src/ui/RibbonWidgets.cpp
    src/ui/MainWindowEventFilter.cpp
    src/ui/MainWindowViewportInteraction.cpp
    src/ui/MainWindowGridStatus.cpp
    src/ui/MainWindowCommands.cpp
    src/ui/MainWindowWindowState.cpp
    src/ui/MainWindowProperties.cpp
    src/ui/MainWindowLoads.cpp
    src/ui/MainWindowLoadPicking.cpp
    src/ui/LoadCaseVisibilityDialog.h
    src/ui/LoadCaseVisibilityDialog.cpp
    src/ui/MainWindowAnalysisIo.cpp
    src/ui/BeamResultsBuilder.h
    src/ui/BeamResultsBuilder.cpp
    src/ui/MainWindowPlacement.cpp
    src/ui/MainWindowViewOptions.cpp
    src/ui/MainWindowEditing.cpp
    src/ui/MainWindowTopology.cpp
    src/ui/MainWindowProfiles.cpp
    src/ui/MainWindowGroups.cpp
    src/ui/MainWindowBarTypes.cpp
    src/ui/MainWindowReport.cpp
    src/ui/ReportDialogs.h
    src/ui/ReportDialogs.cpp
    src/ui/MainWindowAreaLoads.cpp
    src/ui/MainWindowUndoState.cpp
    src/ui/MainWindowModelCheck.cpp
    src/ui/LineChartWidget.h
    src/ui/LineChartWidget.cpp
    src/ui/MainWindowSession.cpp
    src/ui/MainWindowErrors.cpp
    src/ui/MainWindowShell.cpp
    src/ui/LegalNoticesDialog.h
    src/ui/LegalNoticesDialog.cpp
    src/ui/ShellDialog.h
    src/ui/ShellDialog.cpp
    src/ui/BusyProgress.h
    src/ui/BusyProgress.cpp
    src/ui/MainWindowCompare.cpp
    src/ui/CompareResultsDialog.h
    src/ui/CompareResultsDialog.cpp
    src/ui/MainWindowViews.cpp
    src/ui/ViewCubeWidget.h
    src/ui/ViewCubeWidget.cpp
    src/ui/SplitBarDialog.h
    src/ui/SplitBarDialog.cpp
    src/ui/MainWindowDiagramProbe.cpp
    src/app/services/TrussGenerator.h
    src/app/services/TrussGenerator.cpp
    src/ui/NewProjectWizard.h
    src/ui/NewProjectWizard.cpp
    src/ui/TrussDialog.h
    src/ui/TrussDialog.cpp
    src/app/services/StairGenerator.h
    src/app/services/StairGenerator.cpp
    src/ui/StairDialog.h
    src/ui/StairDialog.cpp
    src/app/services/CadImport.h
    src/app/services/CadImport.cpp
    src/viz/structure/ShellRenderer.h
    src/viz/structure/ShellRenderer.cpp
    src/app/services/NotionalLoadService.h
    src/app/services/NotionalLoadService.cpp
    src/ui/MainWindowDocs.cpp
    src/ui/TitleBlockDialog.h
    src/ui/TitleBlockDialog.cpp
    src/ui/View3DDialog.h
    src/ui/View3DDialog.cpp
    src/ui/QuantityDialog.h
    src/ui/QuantityDialog.cpp
    src/app/services/QuantityService.h
    src/app/services/QuantityService.cpp
    src/app/services/ResultsPersistence.h
    src/app/services/ResultsPersistence.cpp
    src/app/services/DxfExporter.h
    src/app/services/DxfExporter.cpp
    src/viz/BarTypeRenderer.h
    src/viz/BarTypeRenderer.cpp
    src/ui/ModelCheckDialog.h
    src/ui/ModelCheckDialog.cpp
    src/ui/TemplateDialog.h
    src/ui/TemplateDialog.cpp
    src/ui/MainWindowDeleteLoads.cpp
    src/ui/DeleteLoadsDialog.h
    src/ui/DeleteLoadsDialog.cpp
    src/ui/AreaLoadDialog.h
    src/ui/AreaLoadDialog.cpp
    src/app/services/AreaLoadService.h
    src/app/services/AreaLoadService.cpp
    src/ui/GroupsPanel.h
    src/ui/GroupsPanel.cpp
    src/ui/ProfileLibrary.h
    src/ui/ProfileLibrary.cpp
    src/ui/ProfilePropertiesDialog.h
    src/ui/ProfilePropertiesDialog.cpp
    src/ui/ProfileManagerDialog.h
    src/ui/ProfileManagerDialog.cpp
    src/ui/SectionPreviewWidget.h
    src/ui/SectionPreviewWidget.cpp
    src/ui/ProfileBrowser.h
    src/ui/ProfileBrowser.cpp
    src/ui/ProfileEditorWidget.h
    src/ui/ProfileEditorWidget.cpp
    src/ui/ProfilePickerDialog.h
    src/ui/ProfilePickerDialog.cpp
    src/ui/LoadsPanel.h
    src/ui/LoadsPanel.cpp
    src/ui/MainWindowSelection.cpp
    src/ui/MainWindowAppearance.cpp
    src/ui/SelectionFilterDialog.h
    src/ui/SelectionFilterDialog.cpp
    src/ui/TransformDialogs.h
    src/ui/TransformDialogs.cpp
    src/ui/ViewOptionsBar.h
    src/ui/ViewOptionsBar.cpp
    src/ui/AxesPanel.h
    src/ui/AxesPanel.cpp
    src/ui/SectionPlacementWidget.h
    src/ui/SectionPlacementWidget.cpp
    src/ui/SectionPlacementPanel.h
    src/ui/SectionPlacementPanel.cpp
    src/ui/SvgIcons.h
    src/ui/SvgIcons.cpp
    src/ui/PlacementController.h
    src/ui/PlacementController.cpp
    src/ui/ColorLegendOverlay.h
    src/ui/ColorLegendOverlay.cpp
    src/ui/MainWindowShellProbe.cpp
    src/ui/MainWindowShellSelect.cpp
    src/ui/MainWindowShellSupports.cpp
    src/ui/MainWindowShellLoads.cpp
    src/ui/ShellLoadDialog.h
    src/ui/ShellLoadDialog.cpp
    src/ui/ShellSupportDialog.h
    src/ui/ShellSupportDialog.cpp
    src/ui/SupportLegendOverlay.h
    src/ui/SupportLegendOverlay.cpp
    src/ui/PlacementOverlay.h
    src/ui/PlacementOverlay.cpp
    src/ui/MainWindowPresenter.h
    src/ui/MainWindowPresenter.cpp
    src/ui/TemporaryAnalysisResultsDialog.h
    src/ui/TemporaryAnalysisResultsDialog.cpp
    src/ui/MaterialDialog.h
    src/ui/MaterialDialog.cpp
    src/ui/BarPropertiesDialog.h
    src/ui/BarPropertiesDialog.cpp
    src/ui/AssignBarPropertiesDialog.h
    src/ui/AssignBarPropertiesDialog.cpp
    src/ui/NodalLoadDialog.h
    src/ui/NodalLoadDialog.cpp
    src/ui/DistributedLoadDialog.h
    src/ui/DistributedLoadDialog.cpp
    src/ui/MemberMomentDialog.h
    src/ui/MemberMomentDialog.cpp
    src/ui/MemberActionDialog.h
    src/ui/MemberActionDialog.cpp
    src/ui/MainWindowMemberActions.cpp
    src/ui/MainWindowConstraints.cpp
    src/app/services/LoadHypothesisService.h
    src/app/services/LoadHypothesisService.cpp
    src/app/services/ResultsEnvelopeService.h
    src/app/services/ResultsEnvelopeService.cpp
    src/app/services/ConstructionStageService.h
    src/app/services/ConstructionStageService.cpp
    src/app/services/ResultsBinaryStore.h
    src/app/services/ResultsBinaryStore.cpp
    src/ui/MainWindowWind.cpp
    src/ui/WindStaticDialog.h
    src/ui/WindStaticDialog.cpp
    src/ui/WindShedDialog.h
    src/ui/WindShedDialog.cpp
    src/ui/TopographicFactorDialog.h
    src/ui/TopographicFactorDialog.cpp
    src/app/services/WindStaticService.h
    src/app/services/WindStaticService.cpp
    src/app/services/WindShedService.h
    src/app/services/WindShedService.cpp
    src/ui/ConnectivityDialog.h
    src/ui/ConnectivityDialog.cpp
    src/ui/MemberEndsDialog.h
    src/ui/MemberEndsDialog.cpp
    src/ui/NonlinearOptionsDialog.h
    src/ui/NonlinearOptionsDialog.cpp
    src/ui/CapacityCurveDialog.h
    src/ui/CapacityCurveDialog.cpp
    src/ui/LoadCasesDialog.h
    src/ui/LoadCasesDialog.cpp
    src/ui/CombinationGeneratorDialog.h
    src/ui/CombinationGeneratorDialog.cpp
    src/app/services/CombinationGenerator.h
    src/app/services/CombinationGenerator.cpp
    src/ui/RestraintDialog.h
    src/ui/RestraintDialog.cpp
    src/ui/SelectionModel.h
    src/ui/SelectionModel.cpp
    src/ui/PropertiesPanel.h
    src/ui/PropertiesPanel.cpp
    src/ui/PropertiesPanelEntryBuilder.h
    src/ui/PropertiesPanelEntryBuilder.cpp
)

set(SHELL_SOURCES
    src/shell/ShellModel.h
    src/shell/ShellMesh.h
    src/shell/ShellMesh.cpp
    src/shell/ShellTributary.h
    src/shell/ShellTributary.cpp
    src/shell/ShellFactory.h
    src/shell/ShellFactory.cpp
    src/shell/ShellJob.h
    src/shell/ShellJob.cpp
    src/shell/ShellMeshQuality.h
    src/shell/ShellMeshQuality.cpp
    src/shell/ShellResults.h
    src/shell/ShellResults.cpp
    src/shell/ShellVisual.h
    src/shell/ShellVisual.cpp
    src/shell/ShellProbe.h
    src/shell/ShellProbe.cpp
    src/shell/ShellSelection.h
    src/shell/ShellSelection.cpp
    src/shell/ShellSupports.h
    src/shell/ShellSupports.cpp
    src/shell/ShellLoads.h
    src/shell/ShellLoads.cpp
    src/app/ShellSolverBridge.h
    src/app/ShellSolverBridge.cpp
)

# Exclusivos da edicao Comercial: dimensionamento, ligacoes, detalhamento, flambagem, modal e dinamica. A Demonstrativa nao os compila.
set(STRUCTURA_DESIGN_SOURCES
    src/ui/KFactorDialog.h
    src/ui/KFactorDialog.cpp
    src/ui/MainWindowKFactors.cpp
    src/ui/MainWindowCommercialActions.cpp
    src/ui/JointCharts.h
    src/ui/JointCharts.cpp
    src/ui/JointAnalysisDialog.h
    src/ui/JointAnalysisDialog.cpp
    src/design/JointClassification.h
    src/design/JointClassification.cpp
    src/design/JointMemory.cpp
    src/app/services/JointAnalysisService.h
    src/app/services/JointAnalysisService.cpp
    src/app/services/NodeBehaviorService.h
    src/app/services/NodeBehaviorService.cpp
    src/app/services/TypologyCapabilityService.h
    src/app/services/TypologyCapabilityService.cpp
    src/app/services/ConnectionMechanicalResponseService.h
    src/app/services/ConnectionMechanicalResponseService.cpp
    src/app/services/BaseStiffnessService.h
    src/app/services/BaseStiffnessService.cpp
    src/app/services/BaseResistanceService.h
    src/app/services/BaseResistanceService.cpp
    src/app/services/ConnectionDuplicateService.cpp
    src/app/services/ConnectionRequirementService.h
    src/app/services/ConnectionRequirementService.cpp
    src/app/services/ConnectionStateService.cpp
    src/app/services/JointComponentService.h
    src/app/services/JointComponentService.cpp
    src/app/services/JointTopologyAdapter.h
    src/app/services/JointTopologyAdapter.cpp
    src/design/JointComponents.h
    src/design/JointComponents.cpp
    src/ui/MainWindowJoints.cpp
    src/ui/NodeBehaviorDialog.h
    src/ui/NodeBehaviorDialog.cpp
    src/ui/MainWindowConnectionsView.cpp
    src/ui/MainWindowConnectionStates.cpp
    src/ui/ConnectionManagerPanel.cpp
    src/ui/ConnectionSheet.cpp
    src/ui/ConnectionChecksTable.cpp
    src/app/services/ConnectionRequiredKeys.cpp
    src/app/services/ConnectionRequiredKeysData.cpp
    src/ui/ConnectionMarks.cpp
    src/ui/ConnectionManagerModel.cpp
    src/ui/MainWindowFabrication.cpp
    src/ui/MainWindowAutomation.cpp
    src/ui/ShellDialogDesign.cpp
    src/ui/MainWindowReportDesign.cpp
    src/app/services/ReportServiceDesign.cpp
    src/design/BeamExtras.h
    src/design/BeamExtras.cpp
    src/design/StiffenerDesign.h
    src/design/StiffenerDesign.cpp
    src/design/LatticedColumn.h
    src/design/LatticedColumn.cpp
    src/design/CompositeColumn.h
    src/design/CompositeColumn.cpp
    src/design/TaperedMember.h
    src/design/TaperedMember.cpp
    src/design/Connections.h
    src/design/Connections.cpp
    src/design/InputValidation.h
    src/design/TStub.h
    src/design/TStub.cpp
    src/design/TStubStiffness.h
    src/design/TStubStiffness.cpp
    src/design/jointengine/Types.h
    src/design/jointengine/Types.cpp
    src/design/jointengine/Materials.h
    src/design/jointengine/Materials.cpp
    src/design/jointengine/Descriptor.h
    src/design/jointengine/Descriptor.cpp
    src/design/jointengine/Component.h
    src/design/jointengine/Response.h
    src/design/jointengine/Response.cpp
    src/design/jointengine/Topology.h
    src/design/jointengine/Topology.cpp
    src/design/jointengine/Fingerprint.h
    src/design/jointengine/Fingerprint.cpp
    src/design/jointengine/Capability.h
    src/design/jointengine/EnComponentMethodModel.h
    src/design/jointengine/EnComponentMethodModel.cpp
    src/design/jointengine/NbrClassifier.h
    src/design/jointengine/NbrClassifier.cpp
    src/design/jointengine/ResistanceWrappers.h
    src/design/jointengine/ResistanceWrappers.cpp
    src/design/jointengine/RequiredBehavior.h
    src/design/jointengine/RequiredBehavior.cpp
    src/design/jointengine/RealVsRequired.cpp
    src/design/ColumnFlangeLever.h
    src/design/ColumnFlangeLever.cpp
    src/design/InputValidation.cpp
    src/design/ShearConnections.h
    src/design/ShearConnections.cpp
    src/design/ConnectionHelpers.h
    src/design/TrussConnections.h
    src/design/TrussConnections.cpp
    src/design/PinConnection.h
    src/design/PinConnection.cpp
    src/design/BasePlate.h
    src/design/BasePlate.cpp
    src/design/SupportWeld.h
    src/design/SupportWeld.cpp
    src/design/ColdFormedConnections.h
    src/design/ColdFormedConnections.cpp
    src/design/EndPlateConnection.h
    src/design/EndPlateConnection.cpp
    src/design/WebShearConnection.h
    src/design/WebShearConnection.cpp
    src/design/TrussNodeConnection.h
    src/design/TrussNodeConnection.cpp
    src/design/CoverSplice.h
    src/design/CoverSplice.cpp
    src/design/MomentConnection.h
    src/design/MomentConnection.cpp
    src/design/FlexEndPlate.h
    src/design/FlexEndPlate.cpp
    src/design/CompositeConnection.h
    src/design/CompositeConnection.cpp
    src/design/TubularJoints.h
    src/design/TubularJoints.cpp
    src/design/TubularEn.h
    src/design/TubularEn.cpp
    src/design/TubularNbr16239.h
    src/design/TubularNbr16239.cpp
    src/design/CompositeFloor.h
    src/design/CompositeFloor.cpp
    src/design/SupportChecks.h
    src/design/SupportChecks.cpp
    src/design/Nbr8800.h
    src/design/Nbr8800.cpp
    src/design/Nbr14762.h
    src/design/Nbr14762.cpp
    src/design/Nbr14323.h
    src/design/Nbr14323.cpp
    src/design/FiniteStrip.h
    src/design/FiniteStrip.cpp
    src/design/BarDesign.h
    src/design/BarDesign.cpp
    src/report/CalcCardBuilder.h
    src/report/CalcCardBuilder.cpp
    src/app/services/DesignService.h
    src/app/services/DesignService.cpp
    src/app/services/IntegrityService.h
    src/app/services/IntegrityService.cpp
    src/app/services/StructuralChecks.h
    src/app/services/StructuralChecks.cpp
    src/ui/MainWindowDesign.cpp
    src/ui/MainWindowIntegrity.cpp
    src/ui/MainWindowConnections.cpp
    src/ui/ConnectionDialog.h
    src/ui/ConnectionDialog.cpp
    src/ui/ConnectionCopyPanel.h
    src/ui/ConnectionCopyPanel.cpp
    src/ui/PendingConnectionRequest.h
    src/ui/MainWindowModal.cpp
    src/ui/ModalDialog.h
    src/ui/DynamicsDialog.h
    src/ui/DynamicsDialog.cpp
    src/ui/MainWindowDynamics.cpp
    src/ui/ConnectionPreview.h
    src/ui/ConnectionPreview.cpp
    src/ui/CompositeDialog.h
    src/ui/CompositeDialog.cpp
    src/ui/MainWindowComposite.cpp
    src/ui/ModalDialog.cpp
    src/app/services/ModalService.h
    src/app/services/ModalService.cpp
    src/app/services/DynamicsService.h
    src/app/services/DynamicsService.cpp
    src/app/services/WindDynamicsService.h
    src/app/services/WindDynamicsService.cpp
    src/app/services/ConnectionSolids.h
    src/app/services/ConnectionSolids.cpp
    src/app/services/FabricationModel.h
    src/app/services/FabricationModel.cpp
    src/app/services/IfcExporter.h
    src/app/services/IfcExporter.cpp
    src/app/services/CutListService.h
    src/app/services/CutListService.cpp
    src/app/services/MemberFabrication.h
    src/app/services/MemberFabrication.cpp
    src/app/services/DstvExporter.h
    src/app/services/DstvExporter.cpp
    src/app/services/FabricationDrawing.cpp
    src/drawing/DrawingSymbols.h
    src/drawing/DrawingSymbols.cpp
    src/drawing/SheetGroups.h
    src/drawing/SheetGroups.cpp
    src/app/services/ConnectionCatalog.h
    src/app/services/ConnectionCatalog.cpp
    src/app/services/ConnectionCatalogInternal.h
    src/app/services/ConnectionCatalogWebShear.cpp
    src/app/services/ConnectionCatalogTruss.cpp
    src/app/services/ConnectionCatalogPin.cpp
    src/app/services/ConnectionCatalogEndPlateSplice.cpp
    src/app/services/ConnectionCatalogSplices.cpp
    src/app/services/ConnectionCatalogMoment.cpp
    src/app/services/ConnectionCatalogFlexEndPlate.cpp
    src/app/services/ConnectionCatalogComposite.cpp
    src/app/services/NodeEquilibrium.h
    src/app/services/NodeEquilibrium.cpp
    src/app/services/ConnectionCatalogVariants.cpp
    src/viz/structure/ConnectionRenderer.h
    src/viz/structure/ConnectionRenderer.cpp
    src/ui/MainWindowDrawings.cpp
    src/ui/DrawingDialog.h
    src/ui/DrawingDialog.cpp
    src/app/services/ConnectionService.h
    src/app/services/ConnectionService.cpp
    src/app/services/ConnectionCopyReport.h
    src/app/services/ConnectionCopyReport.cpp
    src/app/services/SheetBuilder.h
    src/app/services/SheetBuilder.cpp
    src/app/services/SheetBuilderInternal.h
    src/app/services/ConnectionDrawing.cpp
    src/drawing/DrawingModel.h
    src/drawing/SheetPainter.h
    src/drawing/SheetPainter.cpp
    src/drawing/HiddenLine.h
    src/drawing/HiddenLine.cpp
    src/ui/MainWindowBuckling.cpp
    src/ui/BucklingDialog.h
    src/ui/BucklingDialog.cpp
    src/viz/ModeShapeRenderer.h
    src/viz/ModeShapeRenderer.cpp
    src/app/services/BucklingService.h
    src/app/services/BucklingService.cpp
    src/ui/IntegrityDialog.h
    src/ui/IntegrityDialog.cpp
    src/ui/DesignDialogs.h
    src/ui/DesignDialogs.cpp
    src/ui/DesignPanel.h
    src/ui/DesignPanel.cpp
    src/ui/DesignColors.h
    src/ui/EffectiveLengthDialog.h
    src/ui/EffectiveLengthDialog.cpp
    src/app/services/EffectiveLengthService.h
    src/app/services/EffectiveLengthService.cpp
    src/shell/ShellDesign.h
    src/shell/ShellDesign.cpp
)

set(RESOURCES
    resources.qrc
)

# --- Cliente de Licenciamento, Criptografia e Integridade (M2-M6) ---
set(CLIENT_SOURCES
    client/dll_cipher.h
    client/dll_cipher.cpp
    client/ed25519_compact.h
    client/ed25519_compact.cpp
    client/export_gatekeeper.h
    client/export_gatekeeper.cpp
    client/hkdf.h
    client/integrity_client.h
    client/integrity_client.cpp
    client/json_helper.h
    client/module_token.h
    client/module_token.cpp
    client/module_token_request.cpp
    client/license_client.h
    client/license_client.cpp
    client/license_config.h
    client/license_config.cpp
    client/sha256.h
    client/tweetnacl.h
    client/tweetnacl.c
    client/vm_detect.h
    client/vm_detect.cpp
    client/winhttp_client.h
    client/winhttp_client.cpp
)
add_library(StructuraClient STATIC ${CLIENT_SOURCES})
target_compile_definitions(StructuraClient PRIVATE STRUCTURA_APP_VERSION="${STRUCTURA_VERSION_DISPLAY}")
# URL HTTPS do servidor de licencas em producao (embutida no executavel). Ex.: https://1-2-3-4.sslip.io
set(STRUCTURA_PRODUCTION_SERVER_URL "" CACHE STRING "URL HTTPS do servidor de licencas de producao")
if (STRUCTURA_PRODUCTION_SERVER_URL)
    target_compile_definitions(StructuraClient PRIVATE STRUCTURA_PRODUCTION_SERVER_URL="${STRUCTURA_PRODUCTION_SERVER_URL}")
endif()
target_include_directories(StructuraClient PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/client
    ${CMAKE_CURRENT_SOURCE_DIR}/Structuradll/src/core
)
if (WIN32)
    target_link_libraries(StructuraClient PUBLIC winhttp bcrypt crypt32)
endif()

# --- Library ---

# StructuraCore: tudo o que as duas edicoes compartilham (modelo, analise, visualizacao, interface, importacao/exportacao).
add_library(StructuraCore STATIC
    ${CORE_SOURCES}
    ${VIZ_SOURCES}
    ${APP_SOURCES}
    ${SHELL_SOURCES}
    ${UI_SOURCES}
    ${RESOURCES}
)

target_compile_definitions(StructuraCore PUBLIC STRUCTURA_EDITION_${STRUCTURA_EDITION})

target_link_libraries(StructuraCore
    PUBLIC
        StructuraClient
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Svg
        $<$<STREQUAL:${QT_VERSION_MAJOR},6>:Qt6::OpenGLWidgets>
        ${VTK_LIBRARIES}
)

target_include_directories(StructuraCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${STRUCTURA_GENERATED_DIR}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Structuradll/libs)

vtk_module_autoinit(
    TARGETS StructuraCore
    MODULES ${VTK_LIBRARIES}
)

# Cabecalho pre-compilado so com a biblioteca padrao: os modulos de calculo, relatorio e cascas nao dependem do Qt (e os cabecalhos do Qt definem
# macros como `emit` que conflitam com nomes desses modulos); nao altera o comportamento, so o tempo de compilacao.
set(STRUCTURA_PCH <algorithm> <array> <cmath> <functional> <map> <memory> <string> <vector>)
target_precompile_headers(StructuraCore PRIVATE ${STRUCTURA_PCH})

# StructuraDesign: exclusivo da edicao Comercial (dimensionamento, ligacoes, detalhamento, flambagem, modal e dinamica).
# A Demonstrativa nao compila nenhum destes arquivos. As duas bibliotecas se referenciam (a interface compartilhada chama os recursos
# comerciais): o ciclo e permitido entre bibliotecas estaticas.
if (STRUCTURA_EDITION STREQUAL "COMMERCIAL")
    add_library(StructuraDesign STATIC ${STRUCTURA_DESIGN_SOURCES})
    target_link_libraries(StructuraDesign PUBLIC StructuraCore)
    target_link_libraries(StructuraCore PUBLIC StructuraDesign)
    target_include_directories(StructuraDesign PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Structuradll/libs)
    vtk_module_autoinit(
        TARGETS StructuraDesign
        MODULES ${VTK_LIBRARIES}
    )
    target_precompile_headers(StructuraDesign PRIVATE ${STRUCTURA_PCH})
endif()

# StructuraDemo: so da edicao Demonstrativa. Definicoes vazias dos pontos de entrada dos recursos comerciais (nenhum codigo de calculo).
if (STRUCTURA_EDITION STREQUAL "DEMO")
    add_library(StructuraDemo STATIC src/demo/DemoStubs.cpp)
    target_link_libraries(StructuraDemo PUBLIC StructuraCore)
    target_link_libraries(StructuraCore PUBLIC StructuraDemo)
endif()

# StructuraLib: ponto unico de ligacao do executavel e dos testes (a edicao escolhe o que entra).
add_library(StructuraLib INTERFACE)
target_link_libraries(StructuraLib INTERFACE StructuraCore)

# --- Executable ---

# WIN32: executavel de interface grafica (nao abre terminal); o ponto de entrada main() e mantido pelo Qt6::EntryPoint
add_executable(StructuraRibbon3D WIN32
    src/main.cpp
    $<$<BOOL:${WIN32}>:${STRUCTURA_GENERATED_DIR}/app.rc>
)

target_link_libraries(StructuraRibbon3D
    PRIVATE
        StructuraLib
)

# nome do executavel vem de cmake/ProductInfo.cmake (o alvo CMake mantem o nome interno)
set_target_properties(StructuraRibbon3D PROPERTIES OUTPUT_NAME ${STRUCTURA_EXE_NAME})

# Marco M5: Os solvers rds e mefs sao carregados exclusivamente cifrados em repouso (.enc)
# via ScopedDecryptedDll em memoria, sem dependencia de PE import estatico.
if (EXISTS "${CMAKE_SOURCE_DIR}/rds.enc")
    add_custom_command(TARGET StructuraRibbon3D POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_SOURCE_DIR}/rds.enc" "$<TARGET_FILE_DIR:StructuraRibbon3D>"
        VERBATIM
    )
    message(STATUS "Using encrypted solver (rds.enc) from repository root")
endif()

if (EXISTS "${CMAKE_SOURCE_DIR}/mefs.enc")
    add_custom_command(TARGET StructuraRibbon3D POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_SOURCE_DIR}/mefs.enc" "$<TARGET_FILE_DIR:StructuraRibbon3D>"
        VERBATIM
    )
    message(STATUS "Using encrypted FEM shell (mefs.enc) from repository root")
endif()

# pasta das DLLs em claro do build de desenvolvimento (tools/preparar_worktree.ps1 aponta para uma pasta isolada)
set(STRUCTURA_DEV_SOLVER_DIR "${CMAKE_SOURCE_DIR}" CACHE PATH "Pasta com rds.dll e mefs.dll de desenvolvimento")

if (STRUCTURA_DEV_BUILD)
    if (EXISTS "${STRUCTURA_DEV_SOLVER_DIR}/rds.dll")
        add_custom_command(TARGET StructuraRibbon3D POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${STRUCTURA_DEV_SOLVER_DIR}/rds.dll" "$<TARGET_FILE_DIR:StructuraRibbon3D>"
            VERBATIM
        )
    endif()
    if (EXISTS "${STRUCTURA_DEV_SOLVER_DIR}/mefs.dll")
        add_custom_command(TARGET StructuraRibbon3D POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${STRUCTURA_DEV_SOLVER_DIR}/mefs.dll" "$<TARGET_FILE_DIR:StructuraRibbon3D>"
            VERBATIM
        )
    endif()
endif()

# --- Enable Testing ---
enable_testing()
add_subdirectory(src/tests)

# --- Link Libraries ---

target_link_libraries(StructuraRibbon3D
    PRIVATE
        Qt${QT_VERSION_MAJOR}::Widgets
        $<$<STREQUAL:${QT_VERSION_MAJOR},6>:Qt6::OpenGLWidgets>
        ${VTK_LIBRARIES}
)

vtk_module_autoinit(
    TARGETS StructuraRibbon3D
    MODULES ${VTK_LIBRARIES}
)

# Windows runtime deployment: copy dependent DLLs and deploy Qt plugins
if (MSVC)
    # Copy all runtime DLLs of the target and its dependencies (CMake >= 3.21)
    add_custom_command(TARGET StructuraRibbon3D POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E echo "Copying runtime DLLs to output dir"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:StructuraRibbon3D> $<TARGET_FILE_DIR:StructuraRibbon3D>
        COMMAND_EXPAND_LISTS
    )

    # Try to locate windeployqt and deploy Qt runtime/plugins next to the exe
    if (QT_VERSION_MAJOR EQUAL 6)
        # Common hints: from Qt6_DIR and CMAKE_PREFIX_PATH
        get_filename_component(_qt6_dir_root "${Qt6_DIR}/../../.." ABSOLUTE)
        find_program(WINDEPLOYQT_EXECUTABLE windeployqt
            HINTS
                "${_qt6_dir_root}/bin"
                "$ENV{Qt6_DIR}/../../bin"
                "$ENV{QT_ROOT}/bin"
        )
        if (WINDEPLOYQT_EXECUTABLE)
            add_custom_command(TARGET StructuraRibbon3D POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}" --release --no-compiler-runtime
                        --no-system-dxc-compiler --no-system-d3d-compiler --no-opengl-sw
                        --translations pt_BR,en
                        --dir "$<TARGET_FILE_DIR:StructuraRibbon3D>"
                        "$<TARGET_FILE:StructuraRibbon3D>"
                VERBATIM
            )
        endif()
    endif()

    # Solvers em claro (rds.dll, mefs.dll): so o build de DESENVOLVIMENTO os mantem ao lado do executavel
    # (carga sem servidor/licenca). Em release (STRUCTURA_DEV_BUILD=OFF) sao sempre removidos.
    set(_structura_plain_solvers "")
    if (NOT STRUCTURA_DEV_BUILD)
        set(_structura_plain_solvers
            "$<TARGET_FILE_DIR:StructuraRibbon3D>/rds.dll"
            "$<TARGET_FILE_DIR:StructuraRibbon3D>/mefs.dll")
    endif()
    add_custom_command(TARGET StructuraRibbon3D POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rm -f
                ${_structura_plain_solvers}
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/solver_dll.dll"
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/fem_dll.dll"
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/vtkx11-9.5.dll"
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/vtkRenderingVolume-9.5.dll"
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/dxcompiler.dll"
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/dxil.dll"
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/D3Dcompiler_47.dll"
                "$<TARGET_FILE_DIR:StructuraRibbon3D>/opengl32sw.dll"
        COMMENT "Removendo DLLs nao utilizadas e solvers desprotegidos da pasta de build"
        VERBATIM
    )
endif()

# --- Distribuicao ---
# A cada compilacao, a pasta dist/<edicao> recebe o executavel, as DLLs (Qt, VTK e solver), os plugins do Qt,
# os exemplos e a documentacao, pronta para ser copiada ou compactada.
set(STRUCTURA_DIST_DIR "${CMAKE_SOURCE_DIR}/dist/${STRUCTURA_DIST_NAME}" CACHE PATH "Pasta de distribuicao do programa")
# cbfem_host.exe (modulo CBFEM, D9): caminho do executavel ja construido; vazio = a distribuicao sai sem o modulo. So a Comercial o recebe.
set(STRUCTURA_CBFEM_HOST "" CACHE FILEPATH "Caminho do cbfem_host.exe a incluir na edicao Comercial")
add_custom_command(TARGET StructuraRibbon3D POST_BUILD
    COMMAND ${CMAKE_COMMAND}
            -DSOURCE_DIR=$<TARGET_FILE_DIR:StructuraRibbon3D>
            -DDIST_DIR=${STRUCTURA_DIST_DIR}
            -DREPO_DIR=${CMAKE_SOURCE_DIR}
            -DEDITION=${STRUCTURA_EDITION}
            "-DCBFEM_HOST=${STRUCTURA_CBFEM_HOST}"
            -P ${CMAKE_SOURCE_DIR}/cmake/Distribute.cmake
    COMMENT "Montando a pasta de distribuicao em ${STRUCTURA_DIST_DIR}"
    VERBATIM
)

# --- Instalador (NSIS) ---
# cmake --build <pasta> --target installer  ->  dist/installers/<APP_ID>-Setup-<versao>.exe (um por edicao; usa a pasta de distribuicao ja montada)
find_program(STRUCTURA_MAKENSIS makensis HINTS "C:/Program Files (x86)/NSIS" "C:/Program Files/NSIS")
if (STRUCTURA_MAKENSIS)
    file(TO_NATIVE_PATH "${STRUCTURA_GENERATED_DIR}/product.nsh" STRUCTURA_PRODUCT_NSH_NATIVE)
    add_custom_target(installer
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/dist/installers"
        COMMAND "${STRUCTURA_MAKENSIS}" -V2 "-DPRODUCT_NSH=${STRUCTURA_PRODUCT_NSH_NATIVE}" structura.nsi
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/installer"
        DEPENDS StructuraRibbon3D
        COMMENT "Gerando o instalador de ${STRUCTURA_DISPLAY_NAME}"
        VERBATIM)
endif()

# Visualizador de campos do modulo CBFEM (A4): ferramenta de desenvolvimento, fora do aplicativo e do instalador.
option(STRUCTURA_CBFEM_VIEWER "Compila tools/cbfem_viewer (VTK)" OFF)
if(STRUCTURA_CBFEM_VIEWER)
    add_subdirectory(tools/cbfem_viewer)
endif()

# Interface do modulo CBFEM (janela propria): esqueleto em src/ui/cbfem, desligado por padrao (o dono liga depois). Nao altera nenhum arquivo existente de src/ui.
option(STRUCTURA_CBFEM_UI "Compila a interface do modulo CBFEM (src/ui/cbfem)" OFF)
if(STRUCTURA_CBFEM_UI)
    add_subdirectory(src/ui/cbfem)
    # Botao no Structura (Adendo 10-B): so abre o cbfem_app ao lado do Structura.exe. Com a opcao desligada nada disto entra no build.
    target_sources(StructuraCore PRIVATE src/ui/cbfem/CbfemLauncher.h src/ui/cbfem/CbfemLauncher.cpp)
    target_link_libraries(StructuraCore PUBLIC StructuraCbfemExport)
    set_source_files_properties(src/ui/MainWindowRibbon.cpp TARGET_DIRECTORY StructuraCore PROPERTIES COMPILE_DEFINITIONS STRUCTURA_CBFEM_UI)
endif()

# Teste do botao CBFEM. Com a opcao desligada fica fora do "build tudo" e do ctest (compila-se a pedido para provar que o botao nao existe).
find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(TestCbfemButton EXCLUDE_FROM_ALL src/ui/cbfem/TestCbfemButton.cpp)
set_target_properties(TestCbfemButton PROPERTIES AUTOMOC ON)
target_link_libraries(TestCbfemButton PRIVATE StructuraLib Qt6::Test ${VTK_LIBRARIES})
target_include_directories(TestCbfemButton PRIVATE ${CMAKE_SOURCE_DIR}/src)
vtk_module_autoinit(TARGETS TestCbfemButton MODULES ${VTK_LIBRARIES})
if(MSVC)   # Qt e VTK ao lado do teste, como nos demais (add_structura_test)
    add_custom_command(TARGET TestCbfemButton POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:TestCbfemButton> $<TARGET_FILE_DIR:TestCbfemButton>
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:TestCbfemButton>/platforms
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}/platforms/qoffscreen.dll" $<TARGET_FILE_DIR:TestCbfemButton>/platforms/qoffscreen.dll
        COMMAND_EXPAND_LISTS)
endif()
if(STRUCTURA_CBFEM_UI)
    target_compile_definitions(TestCbfemButton PRIVATE CBFEM_BUTTON_EXPECTED)
    set_target_properties(TestCbfemButton PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME TestCbfemButton COMMAND TestCbfemButton)
    set_tests_properties(TestCbfemButton PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
endif()
