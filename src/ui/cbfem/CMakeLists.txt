# Interface do modulo CBFEM (janela propria). So entra no build com STRUCTURA_CBFEM_UI=ON (desligada por padrao; o dono liga depois).
# Pode ser compilada sozinha: cmake -S src/ui/cbfem -B build-cbfem/ui (so Qt Widgets e Qt Test).
cmake_minimum_required(VERSION 3.20)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(StructuraCbfemUi LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_AUTOMOC ON)
    enable_testing()
endif()
if(NOT TARGET Qt6::Widgets)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Test)
endif()
if(NOT TARGET Qt6::Test)
    find_package(Qt6 REQUIRED COMPONENTS Test)
endif()

set(CBFEM_UI_SOURCES
    CbfemResult.h CbfemResult.cpp
    CbfemMomentRotationWidget.h CbfemMomentRotationWidget.cpp
    CbfemVerificationPage.h CbfemVerificationPage.cpp)

add_library(StructuraCbfemUi STATIC ${CBFEM_UI_SOURCES})
set_target_properties(StructuraCbfemUi PROPERTIES AUTOMOC ON)
target_link_libraries(StructuraCbfemUi PUBLIC Qt6::Widgets)
# DesignColors.h (so cabecalho, src/ui) e usado sem alteracao
target_include_directories(StructuraCbfemUi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../..)

add_executable(TestCbfemUi TestCbfemUi.cpp)
set_target_properties(TestCbfemUi PROPERTIES AUTOMOC ON)
target_link_libraries(TestCbfemUi PRIVATE StructuraCbfemUi Qt6::Test)
add_test(NAME TestCbfemUi COMMAND TestCbfemUi)
set_tests_properties(TestCbfemUi PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)

# Exportacao do Structura para o modulo (Fase D): so dados, sem depender do restante do programa.
add_library(StructuraCbfemExport STATIC export/CbfemExport.h export/CbfemExport.cpp export/CbfemExportDialog.h export/CbfemExportDialog.cpp)
target_link_libraries(StructuraCbfemExport PUBLIC Qt6::Widgets)
target_include_directories(StructuraCbfemExport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/export)
add_executable(TestCbfemExport export/TestCbfemExport.cpp)
set_target_properties(TestCbfemExport PROPERTIES AUTOMOC ON)
target_link_libraries(TestCbfemExport PRIVATE StructuraCbfemExport Qt6::Test)
add_test(NAME TestCbfemExport COMMAND TestCbfemExport)
set_tests_properties(TestCbfemExport PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)

# Executavel proprio da interface (Adendo 10, 2.2): cbfem_app. Roda o cbfem_host como processo separado (Job Object). Nao toca no Structura.
if(WIN32)
    add_library(StructuraCbfemApp STATIC
        app/AppArgs.h app/AppArgs.cpp app/LicenseGate.h app/LicenseGate.cpp
        app/HostRunner.h app/HostRunner.cpp app/PlateDxf.h app/PlateDxf.cpp app/ReportPage.h app/ReportPage.cpp app/ModelPage.h app/ModelPage.cpp app/FieldMapView.h app/FieldMapView.cpp app/NodeView.h app/NodeView.cpp CbfemLauncher.h CbfemLauncher.cpp app/CbfemMainWindow.h app/CbfemMainWindow.cpp app/CbfemIcons.h app/CbfemIcons.cpp app/cbfem_icons.qrc)
    set_target_properties(StructuraCbfemApp PROPERTIES AUTOMOC ON AUTORCC ON)
    find_package(Qt6 REQUIRED COMPONENTS Svg)
    target_link_libraries(StructuraCbfemApp PUBLIC StructuraCbfemUi Qt6::Widgets Qt6::Svg)
    target_include_directories(StructuraCbfemApp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app)
    # mapa de cor embutido: reaproveita o cbfem_viewer quando ha VTK (BSD-3); sem VTK a aba informa que nao esta disponivel
    if(NOT TARGET cbfem_viewer_lib)
        find_package(VTK QUIET COMPONENTS CommonCore CommonDataModel FiltersGeneral FiltersCore IOXML IOImage RenderingCore RenderingOpenGL2
                                          InteractionStyle RenderingAnnotation RenderingFreeType)
        if(VTK_FOUND)
            add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/cbfem_viewer cbfem_viewer)
        endif()
    endif()
    if(TARGET cbfem_viewer_lib)
        target_link_libraries(StructuraCbfemApp PUBLIC cbfem_viewer_lib)
        target_compile_definitions(StructuraCbfemApp PUBLIC CBFEM_APP_VTK)
    endif()

    add_executable(cbfem_app app/main.cpp)
    target_link_libraries(cbfem_app PRIVATE StructuraCbfemApp)

    add_executable(FakeHost app/FakeHost.cpp)   # so para os testes
    add_executable(TestCbfemApp app/TestCbfemApp.cpp)
    set_target_properties(TestCbfemApp PROPERTIES AUTOMOC ON)
    target_link_libraries(TestCbfemApp PRIVATE StructuraCbfemApp Qt6::Test)
    add_dependencies(TestCbfemApp FakeHost)
    add_test(NAME TestCbfemApp COMMAND TestCbfemApp)
    set_tests_properties(TestCbfemApp PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)
endif()
