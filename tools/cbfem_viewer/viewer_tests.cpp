// Testes do visualizador: roda com um VTU gerado pelo proprio modulo (variavel CBFEM_VIEWER_VTU ou 1o argumento) e com arquivos sinteticos.
// Sem o VTU do modulo, o grupo "campos-do-modulo" aparece como NAO EXECUTADO (com motivo), nunca como aprovado.
#include "viewer.h"

#include <vtkCellData.h>
#include <vtkDoubleArray.h>
#include <vtkNew.h>
#include <vtkPoints.h>
#include <vtkPointData.h>
#include <vtkQuad.h>
#include <vtkUnstructuredGrid.h>
#include <vtkXMLUnstructuredGridWriter.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
static int failures = 0;

static void check(bool ok, const std::string &what)
{
    std::printf("[%s] %s\n", ok ? "ok" : "FALHA", what.c_str());
    failures += ok ? 0 : 1;
}

static std::string synthetic(const fs::path &dir, bool withPlastic)
{
    vtkNew<vtkPoints> points;
    points->InsertNextPoint(0, 0, 0);
    points->InsertNextPoint(10, 0, 0);
    points->InsertNextPoint(10, 10, 0);
    points->InsertNextPoint(0, 10, 0);
    vtkNew<vtkUnstructuredGrid> grid;
    grid->SetPoints(points);
    vtkNew<vtkQuad> quad;
    for (int i = 0; i < 4; ++i) {
        quad->GetPointIds()->SetId(i, i);
    }
    grid->InsertNextCell(quad->GetCellType(), quad->GetPointIds());
    vtkNew<vtkDoubleArray> value;
    value->SetName(withPlastic ? "equivalentPlasticStrain" : "outro");
    value->InsertNextValue(0.03);
    grid->GetCellData()->AddArray(value);
    vtkNew<vtkDoubleArray> displacement;
    displacement->SetName("displacement");
    displacement->SetNumberOfComponents(3);
    for (int i = 0; i < 4; ++i) {
        displacement->InsertNextTuple3(0.5 * i, 0, 0.1 * i);
    }
    grid->GetPointData()->AddArray(displacement);
    const std::string path = (dir / (withPlastic ? "s.vtu" : "t.vtu")).string();
    vtkNew<vtkXMLUnstructuredGridWriter> writer;
    writer->SetFileName(path.c_str());
    writer->SetInputData(grid);
    writer->Write();
    return path;
}

static int run(int argc, char **argv)
{
    const fs::path dir = fs::temp_directory_path() / "cbfem_viewer_tests";
    fs::create_directories(dir);
    const std::string s = synthetic(dir, true);
    const auto info = cbfem_viewer::summarize(s);
    check(info.error.empty() && info.points == 4 && info.cells == 1, "sintetico: 4 pontos e 1 celula (" + info.error + ")");
    check(info.cellArrays.size() == 1 && info.cellArrays[0] == "equivalentPlasticStrain", "sintetico: campo de celula listado");
    check(std::abs(info.bounds[1] - 10.0) < 1e-12 && std::abs(info.bounds[3] - 10.0) < 1e-12, "sintetico: limites");
    double colored = 0.0;
    std::string error = cbfem_viewer::renderToPng(s, {}, (dir / "s.png").string(), &colored);
    check(error.empty() && fs::exists(dir / "s.png") && fs::file_size(dir / "s.png") > 500, "sintetico: PNG gravado (" + error + ")");
    check(colored > 0.05, "sintetico: algo foi desenhado (" + std::to_string(colored) + " dos pixels nao sao fundo)");
    cbfem_viewer::RenderOptions warped;
    warped.deformationScale = 5.0;
    double warpedColored = 0.0;
    check(cbfem_viewer::renderToPng(s, warped, (dir / "w.png").string(), &warpedColored).empty(), "sintetico: com deformada");
    check(std::abs(warpedColored - colored) > 1e-4, "sintetico: a deformada muda o desenho (" + std::to_string(colored) + " contra " + std::to_string(warpedColored) + ")");
    cbfem_viewer::RenderOptions missing;
    missing.array = "nao-existe";
    check(cbfem_viewer::renderToPng(s, missing, (dir / "m.png").string()).find("campo inexistente") == 0, "campo pedido inexistente: erro claro");
    check(!cbfem_viewer::summarize((dir / "nada.vtu").string()).error.empty(), "arquivo inexistente: erro");
    { std::ofstream(dir / "lixo.vtu") << "isto nao e VTU"; }
    check(cbfem_viewer::summarize((dir / "lixo.vtu").string()).error.find("nao reconhece") != std::string::npos, "arquivo que nao e VTU: erro que diz isso");
    { std::ofstream(dir / "vazio.pvd") << "<VTKFile type=\"Collection\"><Collection></Collection></VTKFile>"; }
    check(!cbfem_viewer::summarize((dir / "vazio.pvd").string()).error.empty(), ".pvd sem campos: erro");
    { std::ofstream(dir / "quebra.pvd") << "<VTKFile><Collection><DataSet file=\"nao_ha.vtu\"/></Collection></VTKFile>"; }
    check(cbfem_viewer::summarize((dir / "quebra.pvd").string()).error.find("nao existe") != std::string::npos, ".pvd que cita arquivo inexistente: erro que diz isso");
    { std::ofstream(dir / "ok.pvd") << "<VTKFile><Collection><DataSet file=\"t.vtu\"/><DataSet file=\"s.vtu\"/></Collection></VTKFile>"; }
    synthetic(dir, false);
    check(cbfem_viewer::summarize((dir / "ok.pvd").string()).path.find("s.vtu") != std::string::npos, ".pvd: usa o ultimo passo");

    const char *real = argc > 1 ? argv[1] : std::getenv("CBFEM_VIEWER_VTU");
    if (!real) {
        std::printf("[NAO EXECUTADO] campos-do-modulo: sem CBFEM_VIEWER_VTU nem argumento (VTU gerado pelo cbfem_host)\n");
    } else {
        const auto m = cbfem_viewer::summarize(real);
        check(m.error.empty() && m.points > 100 && m.cells > 100, "modulo: VTU lido pelo VTK (" + m.error + ")");
        check(m.schemaVersion >= 1, "modulo: versao do esquema de campos presente");
        for (const char *name : {"vonMisesMax", "equivalentPlasticStrain", "contactPressure", "utilization", "connectorForce"}) {
            bool found = false;
            for (const auto &a : m.cellArrays) {
                found = found || a == name;
            }
            check(found, std::string("modulo: campo ") + name);
        }
        double c = 0.0;
        const std::string drawn = cbfem_viewer::renderToPng(real, {}, (dir / "real.png").string(), &c);
        check(drawn.empty() && c > 0.05, "modulo: renderizado (" + std::to_string(c) + " dos pixels nao sao fundo) " + drawn);
        cbfem_viewer::RenderOptions stress;
        stress.array = "vonMisesMax";
        stress.deformationScale = 5.0;
        check(cbfem_viewer::renderToPng(real, stress, (dir / "real2.png").string(), &c).empty() && c > 0.05, "modulo: tensao de von Mises com deformada");
    }
    std::printf("\n%d falha(s)\n", failures);
    return failures ? 1 : 0;
}

#ifdef _WIN32
#include <windows.h>
int wmain(int argc, wchar_t **wargv)   // argv em UTF-8 (o VTK espera UTF-8)
{
    std::vector<std::string> storage;
    std::vector<char *> argv;
    for (int i = 0; i < argc; ++i) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
        storage.emplace_back(static_cast<std::size_t>(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, storage.back().data(), n, nullptr, nullptr);
    }
    for (auto &s : storage) {
        argv.push_back(s.data());
    }
    return run(argc, argv.data());
}
#else
int main(int argc, char **argv)
{
    return run(argc, argv);
}
#endif
