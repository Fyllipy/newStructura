# Testes lentos do cbfem: so rodam com CBFEM_LENTO=1 no ambiente.
if (NOT "$ENV{CBFEM_LENTO}" STREQUAL "1")
    message("NAO EXECUTADO: defina CBFEM_LENTO=1 para rodar os testes lentos")
    return()
endif()
execute_process(COMMAND ${EXE} ${GROUP} RESULT_VARIABLE result)
if (NOT result EQUAL 0)
    message(FATAL_ERROR "${GROUP} falhou")
endif()
