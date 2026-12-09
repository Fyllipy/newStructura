# Teste da distribuicao do cbfem_host (D9): so a Comercial leva o host; a Demonstrativa nunca.
#   cmake -DWORK=<pasta temporaria> -DREPO=<raiz> -P cmake/tests/distribute_host_test.cmake
if (NOT DEFINED WORK OR NOT DEFINED REPO)
    message(FATAL_ERROR "defina WORK e REPO")
endif()
set(_failures 0)
macro(expect text)
    if (NOT (${ARGN}))
        message(SEND_ERROR "FALHA: ${text}")
        math(EXPR _failures "${_failures} + 1")
    else()
        message(STATUS "ok: ${text}")
    endif()
endmacro()

function(distribute name edition host)
    file(REMOVE_RECURSE "${WORK}/${name}")
    file(MAKE_DIRECTORY "${WORK}/${name}/bin")
    file(WRITE "${WORK}/${name}/bin/Structura.exe" "MZ")
    # sobra de uma instalacao/compilacao anterior da outra edicao
    file(MAKE_DIRECTORY "${WORK}/${name}/bin/cbfem")
    file(WRITE "${WORK}/${name}/bin/cbfem/cbfem_host.exe" "STALE")
    set(args -DSOURCE_DIR=${WORK}/${name}/bin -DDIST_DIR=${WORK}/${name}/dist -DREPO_DIR=${REPO})
    if (NOT edition STREQUAL "")
        list(APPEND args -DEDITION=${edition})
    endif()
    if (NOT host STREQUAL "")
        list(APPEND args -DCBFEM_HOST=${host})
    endif()
    execute_process(COMMAND ${CMAKE_COMMAND} ${args} -P ${REPO}/cmake/Distribute.cmake RESULT_VARIABLE r OUTPUT_QUIET ERROR_QUIET)
    if (NOT r EQUAL 0)
        message(SEND_ERROR "Distribute.cmake falhou (${r}) em ${name}")
    endif()
endfunction()

file(WRITE "${WORK}/host/cbfem_host.exe" "HOST-BYTES")

distribute(comercial COMMERCIAL "${WORK}/host/cbfem_host.exe")
expect("Comercial recebe o host em cbfem/" EXISTS "${WORK}/comercial/dist/cbfem/cbfem_host.exe")
file(READ "${WORK}/comercial/dist/cbfem/cbfem_host.exe" _b)
expect("o host copiado e o informado, nao o resto antigo" _b STREQUAL "HOST-BYTES")

distribute(demo DEMO "${WORK}/host/cbfem_host.exe")
expect("Demonstrativa nao recebe o host" NOT EXISTS "${WORK}/demo/dist/cbfem/cbfem_host.exe")
expect("Demonstrativa nao tem nem a pasta cbfem" NOT EXISTS "${WORK}/demo/dist/cbfem")

distribute(comercial_sem_host COMMERCIAL "")
expect("Comercial sem host informado: nada de host antigo" NOT EXISTS "${WORK}/comercial_sem_host/dist/cbfem/cbfem_host.exe")

distribute(edicao_ausente "" "${WORK}/host/cbfem_host.exe")
expect("edicao nao informada: fail-closed, sem host" NOT EXISTS "${WORK}/edicao_ausente/dist/cbfem")

distribute(edicao_estranha "OUTRA" "${WORK}/host/cbfem_host.exe")
expect("edicao desconhecida: sem host" NOT EXISTS "${WORK}/edicao_estranha/dist/cbfem")

distribute(host_inexistente COMMERCIAL "${WORK}/nao_existe.exe")
expect("host inexistente: nao copia nada" NOT EXISTS "${WORK}/host_inexistente/dist/cbfem/cbfem_host.exe")

if (_failures GREATER 0)
    message(FATAL_ERROR "${_failures} falha(s)")
endif()
