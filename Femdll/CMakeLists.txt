cmake_minimum_required(VERSION 3.15)
project(FemShell CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Hardening de Seguranca, Ocultacao de Simbolos e Anti-Tamper (M5)
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/SecurityHardening.cmake")
	include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/SecurityHardening.cmake")
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/build/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/build/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/build/lib)

# Eigen do solver de barras (somente cabecalhos)
set(EIGEN_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Structuradll/libs)

add_library(fem_core STATIC
    src/fem_types.h
    src/shell_q4.h
    src/shell_q4.cpp
    src/fem_model.h
    src/fem_model.cpp)
target_include_directories(fem_core PUBLIC ${EIGEN_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
if (MSVC)
    target_compile_options(fem_core PRIVATE /O2 /bigobj)
endif()

add_library(fem_dll SHARED src/fem_api.cpp include/fem_interface.h)
target_include_directories(fem_dll PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(fem_dll PRIVATE fem_core)
target_compile_definitions(fem_dll PRIVATE FEM_DLL_EXPORTS)
set_target_properties(fem_dll PROPERTIES OUTPUT_NAME "mefs")

if (MSVC)
    target_compile_options(fem_core PRIVATE /GR- /Gy /Gw $<$<CONFIG:Release>:/GL /GS- /Ob2>)
    target_compile_options(fem_dll PRIVATE /O2 /GR- /Gy /Gw $<$<CONFIG:Release>:/GL /GS- /Ob2>)
    target_link_options(fem_dll PRIVATE
        /OPT:REF /OPT:ICF /DEBUG:NONE /NOCOFFGRPINFO /BREPRO
        $<$<CONFIG:Release>:/LTCG>
    )
    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        # Quando compilado com clang-cl + XOLLVM / OLLVM, ativa os passes nativos de ofuscacao LLVM
        target_compile_options(fem_core PRIVATE -mllvm -fla -mllvm -sub -mllvm -bcf)
        target_compile_options(fem_dll PRIVATE -mllvm -fla -mllvm -sub -mllvm -bcf)
    endif()
endif()

# D11 (CBFEM): a protecao do binario so pode ser desligada em build de desenvolvimento. Padrao: ligada, como sempre.
option(STRUCTURA_FEM_PROTECT "Aplica protect_pe.py e copia mefs.dll para a raiz (desligar so em desenvolvimento)" ON)
if (STRUCTURA_FEM_PROTECT)
    add_custom_command(TARGET fem_dll POST_BUILD
        COMMAND python "${CMAKE_CURRENT_SOURCE_DIR}/../tools/protect_pe.py" "$<TARGET_FILE:fem_dll>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:fem_dll>" "${CMAKE_CURRENT_SOURCE_DIR}/../mefs.dll"
        COMMENT "Hardening mefs.dll and deploying to repository root"
    )
elseif (NOT STRUCTURA_DEV_BUILD)
    message(FATAL_ERROR "STRUCTURA_FEM_PROTECT=OFF so e permitido com STRUCTURA_DEV_BUILD=ON (build de desenvolvimento)")
endif()

add_executable(fem_tests tests/fem_tests.cpp)
target_include_directories(fem_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(fem_tests PRIVATE fem_core)
enable_testing()
add_test(NAME fem_tests COMMAND fem_tests)

# CBFEM (marco G1a): nucleo numerico novo, em biblioteca separada. A mefs.dll ainda NAO o usa.
add_library(cbfem_core STATIC
    src/cbfem/plane_stress_j2.h
    src/cbfem/plane_stress_j2.cpp
    src/cbfem/shell_ep.h
    src/cbfem/shell_ep.cpp
    src/cbfem/analysis.h
    src/cbfem/analysis.cpp
    src/cbfem/buckling.cpp
    src/cbfem/elements.h
    src/cbfem/elements.cpp
    src/cbfem/weld.h
    src/cbfem/weld.cpp
    src/cbfem/plate_mesh.h
    src/cbfem/plate_mesh.cpp
    src/cbfem/unstructured_mesh.h
    src/cbfem/unstructured_mesh.cpp
    src/cbfem/coupling.h
    src/cbfem/coupling.cpp
    src/cbfem/strain_measure.h
    src/cbfem/strain_measure.cpp
    src/cbfem/rigidity.h
    src/cbfem/rigidity.cpp
    src/cbfem/reference.h
    src/cbfem/reference.cpp
    src/cbfem/reference_table.inc
    src/cbfem/joint_model.h
    src/cbfem/joint_model.cpp
    src/cbfem/mesher.h
    src/cbfem/mesher.cpp
    src/cbfem/joint_analysis.h
    src/cbfem/joint_analysis.cpp
    src/cbfem/vtu.h
    src/cbfem/vtu.cpp)
target_link_libraries(cbfem_core PUBLIC fem_core)
if (MSVC)
    target_compile_options(cbfem_core PRIVATE /O2 /bigobj)
endif()

# Templates: o unico lugar que conhece tipologia (o nucleo nao depende deles)
add_library(cbfem_templates STATIC src/cbfem/templates/tstub_template.h src/cbfem/templates/tstub_template.cpp
    src/cbfem/templates/connection_templates.h src/cbfem/templates/connection_templates.cpp
    src/cbfem/templates/node_builder.h src/cbfem/templates/node_builder.cpp)
target_link_libraries(cbfem_templates PUBLIC cbfem_core)
target_include_directories(cbfem_templates PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Hospedeiro em processo separado (D12). nlohmann/json 3.12.0 (MIT), ja versionado em Structuradll/libs.
# NAO ligado a mefs.dll.
add_library(cbfem_json STATIC src/cbfem/host/joint_json.h src/cbfem/host/joint_json.cpp src/cbfem/host/generate.h src/cbfem/host/generate.cpp)
target_include_directories(cbfem_json PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../Structuradll/libs/nlohmann_json/include)
target_link_libraries(cbfem_json PUBLIC cbfem_core cbfem_templates)
# D9: verificacao do token de direito (Ed25519). tweetnacl e dominio publico; copia em src/cbfem/host/vendor (ver LEIA-ME.txt).
enable_language(C)
add_library(cbfem_entitlement STATIC src/cbfem/host/entitlement.h src/cbfem/host/entitlement.cpp
            src/cbfem/host/vendor/ed25519_compact.cpp src/cbfem/host/vendor/tweetnacl.c)
target_include_directories(cbfem_entitlement PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/../Structuradll/libs/nlohmann_json/include)
target_link_libraries(cbfem_entitlement PUBLIC bcrypt)
add_executable(cbfem_host src/cbfem/host/cbfem_host.cpp)
target_link_libraries(cbfem_host PRIVATE cbfem_json cbfem_entitlement bcrypt)

add_executable(cbfem_joint_tests tests/cbfem_joint_tests.cpp tests/cbfem_test_util.h tests/tstub_book.h)
target_link_libraries(cbfem_joint_tests PRIVATE cbfem_templates)
add_test(NAME cbfem_joint_tests COMMAND cbfem_joint_tests)
add_executable(cbfem_host_tests tests/cbfem_host_tests.cpp tests/cbfem_test_util.h tests/tstub_book.h)
target_link_libraries(cbfem_host_tests PRIVATE cbfem_json cbfem_templates cbfem_entitlement)
add_dependencies(cbfem_host_tests cbfem_host)
add_test(NAME cbfem_host_tests COMMAND cbfem_host_tests $<TARGET_FILE:cbfem_host>)

# gerador de entradas pelos modelos parametrizados (aba Modelo do app)
add_executable(cbfem_generate src/cbfem/host/cbfem_generate.cpp)
target_link_libraries(cbfem_generate PRIVATE cbfem_json)

# memorial do lado do motor (Adendo 10, 2.4): so le input.json e result.json
add_executable(cbfem_memorial src/cbfem/host/cbfem_memorial.cpp src/cbfem/host/memorial.cpp src/cbfem/host/memorial.h)
target_link_libraries(cbfem_memorial PRIVATE cbfem_json)
add_executable(cbfem_memorial_tests tests/cbfem_memorial_tests.cpp src/cbfem/host/memorial.cpp)
target_include_directories(cbfem_memorial_tests PRIVATE src/cbfem/host)
target_link_libraries(cbfem_memorial_tests PRIVATE cbfem_json)
target_compile_definitions(cbfem_memorial_tests PRIVATE GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
add_test(NAME cbfem_memorial_tests COMMAND cbfem_memorial_tests)

add_executable(cbfem_tests tests/cbfem_tests.cpp)
target_link_libraries(cbfem_tests PRIVATE cbfem_core)
add_test(NAME cbfem_tests COMMAND cbfem_tests)
add_executable(cbfem_engine_tests tests/cbfem_engine_tests.cpp tests/cbfem_test_util.h)
target_link_libraries(cbfem_engine_tests PRIVATE cbfem_core)
add_test(NAME cbfem_engine_tests COMMAND cbfem_engine_tests)
add_test(NAME cbfem_engine_lento COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:cbfem_engine_tests> -DGROUP=furo-motor-fino -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_slow.cmake)
set_tests_properties(cbfem_engine_lento PROPERTIES LABELS lento SKIP_REGULAR_EXPRESSION "NAO EXECUTADO" TIMEOUT 3600)
add_executable(cbfem_tstub_tests tests/cbfem_tstub_tests.cpp tests/cbfem_test_util.h)
target_link_libraries(cbfem_tstub_tests PRIVATE cbfem_core)
add_test(NAME cbfem_tstub_tests COMMAND cbfem_tstub_tests)
# Lento: fora do ctest padrao (aparece como nao executado); rodar em todo relatorio de portao com
#   CBFEM_LENTO=1 ctest -C Release -L lento
add_test(NAME cbfem_lento COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:cbfem_tests> -DGROUP=furo-fino -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_slow.cmake)
set_tests_properties(cbfem_lento PROPERTIES LABELS lento SKIP_REGULAR_EXPRESSION "NAO EXECUTADO" TIMEOUT 3600)
# C1: convergencia da malha do T-stub (3, 2 e 1,5 mm); minutos, so com CBFEM_LENTO=1
add_test(NAME cbfem_tstub_lento COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:cbfem_tstub_tests> -DGROUP=malha-fina -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_slow.cmake)
set_tests_properties(cbfem_tstub_lento PROPERTIES LABELS lento SKIP_REGULAR_EXPRESSION "NAO EXECUTADO" TIMEOUT 7200)
