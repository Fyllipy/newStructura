# Visualizador de campos do modulo CBFEM (A4). Ferramenta de desenvolvimento: NAO entra no aplicativo nem no instalador.
# Liga so com o VTK (BSD-3). Ativa-se com -DSTRUCTURA_CBFEM_VIEWER=ON no CMakeLists da raiz (padrao OFF).
cmake_minimum_required(VERSION 3.20)
if(NOT TARGET cbfem_viewer_lib)
    project(cbfem_viewer CXX)
    set(CMAKE_CXX_STANDARD 17)
endif()

find_package(VTK REQUIRED COMPONENTS CommonCore CommonDataModel FiltersGeneral FiltersCore IOXML IOImage
    RenderingCore RenderingOpenGL2 InteractionStyle RenderingAnnotation RenderingFreeType)

add_library(cbfem_viewer_lib STATIC viewer.cpp viewer.h)
target_include_directories(cbfem_viewer_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cbfem_viewer_lib PUBLIC ${VTK_LIBRARIES})
vtk_module_autoinit(TARGETS cbfem_viewer_lib MODULES ${VTK_LIBRARIES})

add_executable(cbfem_viewer main.cpp)
target_link_libraries(cbfem_viewer PRIVATE cbfem_viewer_lib)
vtk_module_autoinit(TARGETS cbfem_viewer MODULES ${VTK_LIBRARIES})

add_executable(cbfem_viewer_tests viewer_tests.cpp)
target_link_libraries(cbfem_viewer_tests PRIVATE cbfem_viewer_lib)
vtk_module_autoinit(TARGETS cbfem_viewer_tests MODULES ${VTK_LIBRARIES})
if(MSVC)
    # wmain: argumentos em UTF-8 convertidos de UTF-16
    foreach(t cbfem_viewer cbfem_viewer_tests)
        target_link_options(${t} PRIVATE /ENTRY:wmainCRTStartup)
    endforeach()
endif()
