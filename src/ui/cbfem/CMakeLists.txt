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
