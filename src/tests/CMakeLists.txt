
enable_testing()

find_package(Qt6 REQUIRED COMPONENTS Test)

# testes que precisam do solver sem licenca (so o build de desenvolvimento o carrega)
set(STRUCTURA_DEV_ONLY_TESTS
    TestProjectIoAndSolver TestDesign TestGoldenNumerics TestShell TestShellCoupling
    TestShellUi TestShellLoads TestJointClassification TestTowerModel)

function(add_structura_test TARGET_NAME SOURCE_FILE)
    add_executable(${TARGET_NAME}
        ${SOURCE_FILE}
    )

    target_link_libraries(${TARGET_NAME}
        PRIVATE
            StructuraLib
            Qt6::Test
            ${VTK_LIBRARIES}
    )

    target_include_directories(${TARGET_NAME}
        PRIVATE
            ${CMAKE_SOURCE_DIR}/src
    )

    target_compile_definitions(${TARGET_NAME}
        PRIVATE
            STRUCTURA_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
            # solvers que os testes carregam pelo caminho: a mesma pasta das DLLs de desenvolvimento (padrao: raiz)
            STRUCTURA_TEST_SOLVER_DIR="${STRUCTURA_DEV_SOLVER_DIR}"
    )

    if (MSVC)
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_RUNTIME_DLLS:${TARGET_NAME}> $<TARGET_FILE_DIR:${TARGET_NAME}>
            COMMAND_EXPAND_LISTS
        )
        # testes de interface rodam em modo offscreen: o plugin de plataforma fica ao lado de cada executavel
        # (sem ele o Qt informa que o unico plugin disponivel e "windows")
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${TARGET_NAME}>/platforms
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}/platforms/qoffscreen.dll"
                    $<TARGET_FILE_DIR:${TARGET_NAME}>/platforms/qoffscreen.dll
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}/platforms/qwindows.dll"
                    $<TARGET_FILE_DIR:${TARGET_NAME}>/platforms/qwindows.dll
        )
        # Fornece os solvers cifrados para os testes unitarios
        if (EXISTS "${CMAKE_SOURCE_DIR}/rds.enc")
            add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${CMAKE_SOURCE_DIR}/rds.enc" $<TARGET_FILE_DIR:${TARGET_NAME}>/rds.enc
            )
        endif()
        if (EXISTS "${CMAKE_SOURCE_DIR}/mefs.enc")
            add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${CMAKE_SOURCE_DIR}/mefs.enc" $<TARGET_FILE_DIR:${TARGET_NAME}>/mefs.enc
            )
        endif()
        # Build de desenvolvimento: os solvers em claro (sem servidor/licenca) ao lado dos testes; em release nunca
        if (STRUCTURA_DEV_BUILD)
            foreach (_plain rds.dll mefs.dll)
                if (EXISTS "${STRUCTURA_DEV_SOLVER_DIR}/${_plain}")
                    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
                        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                                "${STRUCTURA_DEV_SOLVER_DIR}/${_plain}" $<TARGET_FILE_DIR:${TARGET_NAME}>/${_plain}
                    )
                endif()
            endforeach()
        endif()
    endif()

    # Build PROTEGIDO (STRUCTURA_DEV_BUILD=OFF): o solver recusa a chave de teste, entao estes testes nao podem rodar.
    # Ficam marcados como "nao executados" (Skipped), nunca como passando; no build de desenvolvimento rodam todos.
    if (NOT STRUCTURA_DEV_BUILD AND TARGET_NAME IN_LIST STRUCTURA_DEV_ONLY_TESTS)
        add_test(NAME ${TARGET_NAME} COMMAND ${CMAKE_COMMAND} -E echo "NAO EXECUTADO (requer-build-de-desenvolvimento): ${TARGET_NAME}")
        set_tests_properties(${TARGET_NAME} PROPERTIES SKIP_REGULAR_EXPRESSION "NAO EXECUTADO" LABELS "requer-build-de-desenvolvimento")
    else()
        add_test(NAME ${TARGET_NAME} COMMAND ${TARGET_NAME})
        set_tests_properties(${TARGET_NAME} PROPERTIES ENVIRONMENT "STRUCTURA_TEST_DLL_KEY=689e4efd8e345fb49aeeae4ab42d29689d2eba244eedfcebc3900bdf92066d10;QT_QPA_PLATFORM=offscreen")
    endif()
endfunction()

add_structura_test(TestCoreModels TestCoreModels.cpp)
add_structura_test(TestIdGeneratorService TestIdGeneratorService.cpp)
add_structura_test(TestProductIdentity TestProductIdentity.cpp)
add_structura_test(TestDatPreservation TestDatPreservation.cpp)
add_structura_test(TestArchitectureBoundaries TestArchitectureBoundaries.cpp)
add_structura_test(TestEditionBoundaries TestEditionBoundaries.cpp)
target_compile_definitions(TestEditionBoundaries PRIVATE STRUCTURA_EXE_PATH="$<TARGET_FILE:StructuraRibbon3D>")
add_dependencies(TestEditionBoundaries StructuraRibbon3D)
add_structura_test(TestSectionShapes TestSectionShapes.cpp)
add_structura_test(TestProjectIoAndSolver TestProjectIoAndSolver.cpp)
add_structura_test(TestProfileUi TestProfileUi.cpp)
add_structura_test(TestUiLicenseIntegration TestUiLicenseIntegration.cpp)

add_structura_test(TestAppearanceRender TestAppearanceRender.cpp)
vtk_module_autoinit(TARGETS TestAppearanceRender MODULES ${VTK_LIBRARIES})
# Testes dos recursos exclusivos da edicao Comercial (dimensionamento, relatorio de memoria, ligacoes e rede de seguranca numerica)
if (STRUCTURA_EDITION STREQUAL "COMMERCIAL")
    add_structura_test(TestDesign TestDesign.cpp)
    add_structura_test(TestReport TestReport.cpp)
    add_structura_test(TestDocxEncoding TestDocxEncoding.cpp)
    add_structura_test(TestMomentRotationRegression TestMomentRotationRegression.cpp)
    add_structura_test(TestPostA2Sanitation TestPostA2Sanitation.cpp)
    vtk_module_autoinit(TARGETS TestPostA2Sanitation MODULES ${VTK_LIBRARIES})
    add_structura_test(TestConnectionCatalog TestConnectionCatalog.cpp)
    add_structura_test(TestDetailing TestDetailing.cpp)
    add_structura_test(TestNbrConference TestNbrConference.cpp)
    add_structura_test(TestConnectionGallery TestConnectionGallery.cpp)
    add_structura_test(TestGoldenNumerics TestGoldenNumerics.cpp)
    add_structura_test(TestMcalcligValidation TestMcalcligValidation.cpp)
    add_structura_test(TestKFactorDialog TestKFactorDialog.cpp)
endif()
add_structura_test(TestShell TestShell.cpp)
add_structura_test(TestShellMeshQuality TestShellMeshQuality.cpp)
add_structura_test(TestShellCoupling TestShellCoupling.cpp)
add_structura_test(TestRibbonWidgets TestRibbonWidgets.cpp)
add_structura_test(TestShellUi TestShellUi.cpp)
add_structura_test(TestShellProbe TestShellProbe.cpp)
vtk_module_autoinit(TARGETS TestShellProbe MODULES ${VTK_LIBRARIES})
add_structura_test(TestShellSelection TestShellSelection.cpp)
vtk_module_autoinit(TARGETS TestShellSelection MODULES ${VTK_LIBRARIES})
add_structura_test(TestShellSupports TestShellSupports.cpp)
vtk_module_autoinit(TARGETS TestShellSupports MODULES ${VTK_LIBRARIES})
add_structura_test(TestShellLoads TestShellLoads.cpp)
vtk_module_autoinit(TARGETS TestShellLoads MODULES ${VTK_LIBRARIES})
add_structura_test(TestStairGenerator TestStairGenerator.cpp)
add_structura_test(TestJointClassification TestJointClassification.cpp)
vtk_module_autoinit(TARGETS TestJointClassification MODULES ${VTK_LIBRARIES})
add_structura_test(TestTowerModel TestTowerModel.cpp)
vtk_module_autoinit(TARGETS TestShellUi MODULES ${VTK_LIBRARIES})

# Micro-benchmarks (ferramentas de desenvolvimento; fora do build padrao): cmake --build build --target BenchDesign BenchServices
add_executable(BenchDesign EXCLUDE_FROM_ALL BenchDesign.cpp)
target_link_libraries(BenchDesign PRIVATE StructuraLib Qt6::Test ${VTK_LIBRARIES})
target_include_directories(BenchDesign PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_executable(BenchServices EXCLUDE_FROM_ALL BenchServices.cpp)
target_link_libraries(BenchServices PRIVATE StructuraLib Qt6::Test ${VTK_LIBRARIES})
target_include_directories(BenchServices PRIVATE ${CMAKE_SOURCE_DIR}/src)

add_structura_test(TestInputValidation TestInputValidation.cpp)
vtk_module_autoinit(TARGETS TestInputValidation MODULES ${VTK_LIBRARIES})


add_structura_test(TestTStub TestTStub.cpp)
add_structura_test(TestTStubStiffness TestTStubStiffness.cpp)
add_structura_test(TestJointEngineContracts TestJointEngineContracts.cpp)
add_structura_test(TestJointFingerprint TestJointFingerprint.cpp)
add_structura_test(TestJointEngineRegression TestJointEngineRegression.cpp)
add_structura_test(TestJointEngineResistanceWrappers TestJointEngineResistanceWrappers.cpp)
add_structura_test(TestWeldLegLimits TestWeldLegLimits.cpp)
add_structura_test(TestWeldBaseMetalShared TestWeldBaseMetalShared.cpp)
add_structura_test(TestWeldPieceSteel TestWeldPieceSteel.cpp)
add_structura_test(TestSupportWeldLengths TestSupportWeldLengths.cpp)
add_structura_test(TestConnectionMechanicalResponse TestConnectionMechanicalResponse.cpp)
vtk_module_autoinit(TARGETS TestConnectionMechanicalResponse MODULES ${VTK_LIBRARIES})
add_structura_test(TestMechanicalDirections TestMechanicalDirections.cpp)
vtk_module_autoinit(TARGETS TestMechanicalDirections MODULES ${VTK_LIBRARIES})
add_structura_test(TestBeamSplice TestBeamSplice.cpp)
vtk_module_autoinit(TARGETS TestBeamSplice MODULES ${VTK_LIBRARIES})
add_structura_test(TestRealVsRequired TestRealVsRequired.cpp)
vtk_module_autoinit(TARGETS TestRealVsRequired MODULES ${VTK_LIBRARIES})
add_structura_test(TestRequiredBehavior TestRequiredBehavior.cpp)
vtk_module_autoinit(TARGETS TestRequiredBehavior MODULES ${VTK_LIBRARIES})
add_structura_test(TestJointEngineRepresentability TestJointEngineRepresentability.cpp)
vtk_module_autoinit(TARGETS TestJointEngineRepresentability MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestJointFingerprint MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestTStub MODULES ${VTK_LIBRARIES})
add_structura_test(TestConnectionUiDefects TestConnectionUiDefects.cpp)
vtk_module_autoinit(TARGETS TestConnectionUiDefects MODULES ${VTK_LIBRARIES})
add_structura_test(TestConnectionFamilyGate TestConnectionFamilyGate.cpp)
vtk_module_autoinit(TARGETS TestConnectionFamilyGate MODULES ${VTK_LIBRARIES})
add_structura_test(TestConnectionRelationalChecks TestConnectionRelationalChecks.cpp)
add_structura_test(TestConnectionState TestConnectionState.cpp)
vtk_module_autoinit(TARGETS TestConnectionState MODULES ${VTK_LIBRARIES})
add_structura_test(TestConnectionManager TestConnectionManager.cpp)
if (NOT STRUCTURA_DEV_BUILD)   # duas funcoes que precisam do solver fazem QSKIP; as demais rodam
    set_property(TEST TestConnectionManager APPEND PROPERTY LABELS "requer-build-de-desenvolvimento-parcial")
endif()
add_structura_test(TestConnectionSheet TestConnectionSheet.cpp)
add_structura_test(TestRequiredKeys TestRequiredKeys.cpp)
add_structura_test(TestConnectionDuplicates TestConnectionDuplicates.cpp)
add_structura_test(TestBasePublishedExamples TestBasePublishedExamples.cpp)
add_structura_test(TestTubularPublishedExamples TestTubularPublishedExamples.cpp)
add_structura_test(TestEvidenceQ1 TestEvidenceQ1.cpp)
add_structura_test(TestEvidenceR TestEvidenceR.cpp)
add_structura_test(TestEvidenceT TestEvidenceT.cpp)
add_structura_test(TestTubularNbr16239 TestTubularNbr16239.cpp)
add_structura_test(TestConnectionMarks TestConnectionMarks.cpp)
if (NOT STRUCTURA_DEV_BUILD)
    add_structura_test(TestProtectedBuildRefusesTestKey TestProtectedBuildRefusesTestKey.cpp)
    target_include_directories(TestProtectedBuildRefusesTestKey PRIVATE ${CMAKE_SOURCE_DIR}/client ${CMAKE_SOURCE_DIR}/Structuradll/src/core)
endif()

add_structura_test(TestConnectionMethodGroups TestConnectionMethodGroups.cpp)
vtk_module_autoinit(TARGETS TestConnectionMethodGroups MODULES ${VTK_LIBRARIES})
add_structura_test(TestWorkAreaSplitter TestWorkAreaSplitter.cpp)
add_structura_test(TestMainWindowUi TestMainWindowUi.cpp)
add_structura_test(TestConnectionManagerModel TestConnectionManagerModel.cpp)
vtk_module_autoinit(TARGETS TestConnectionManagerModel MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestWorkAreaSplitter MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestMainWindowUi MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestConnectionMarks MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestConnectionSheet MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestConnectionManager MODULES ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS TestConnectionRelationalChecks MODULES ${VTK_LIBRARIES})

# Utilitario somente leitura: audita as ligacoes gravadas em .dat (divergencia com o modelo, dominio dos campos, resistencia invalida). Nao e teste.
add_executable(StructuraDatAudit ${CMAKE_SOURCE_DIR}/src/tools/DatConnectionAudit.cpp)
target_link_libraries(StructuraDatAudit PRIVATE StructuraLib Qt6::Core ${VTK_LIBRARIES})
target_include_directories(StructuraDatAudit PRIVATE ${CMAKE_SOURCE_DIR}/src)
vtk_module_autoinit(TARGETS StructuraDatAudit MODULES ${VTK_LIBRARIES})
if (MSVC)
    add_custom_command(TARGET StructuraDatAudit POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:StructuraDatAudit> $<TARGET_FILE_DIR:StructuraDatAudit>
        COMMAND_EXPAND_LISTS)
endif()
