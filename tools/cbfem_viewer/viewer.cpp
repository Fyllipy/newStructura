#include "viewer.h"

#include <vtkActor.h>
#include <vtkCamera.h>
#include <vtkCellData.h>
#include <vtkDataArray.h>
#include <vtkDataSetMapper.h>
#include <vtkFieldData.h>
#include <vtkLookupTable.h>
#include <vtkNew.h>
#include <vtkPNGWriter.h>
#include <vtkPointData.h>
#include <vtkPointSet.h>
#include <vtkProperty.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkScalarBarActor.h>
#include <vtkSmartPointer.h>
#include <vtkUnsignedCharArray.h>
#include <vtkUnstructuredGrid.h>
#include <vtkWarpVector.h>
#include <vtkWindowToImageFilter.h>
#include <vtkXMLUnstructuredGridReader.h>
#include <vtkImageData.h>

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

namespace cbfem_viewer {

namespace fs = std::filesystem;

std::string resolveVtu(const std::string &path, std::string &error)
{
    fs::path p = fs::u8path(path);
    if (fs::is_directory(p)) {
        p /= "fields.pvd";
    }
    if (!fs::exists(p)) {
        error = "arquivo ou pasta inexistente: " + path;
        return {};
    }
    if (p.extension() == ".pvd") {
        std::ifstream in(p, std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        const std::string content = text.str();
        std::string last;
        const std::regex file("file=\"([^\"]+)\"");
        for (auto it = std::sregex_iterator(content.begin(), content.end(), file); it != std::sregex_iterator(); ++it) {
            last = (*it)[1];
        }
        if (last.empty()) {
            error = "o .pvd nao lista nenhum campo";
            return {};
        }
        const fs::path vtu = p.parent_path() / fs::u8path(last);
        if (!fs::exists(vtu)) {
            error = "o .pvd cita um arquivo que nao existe: " + last;
            return {};
        }
        return vtu.u8string();
    }
    return p.u8string();
}

namespace {

vtkSmartPointer<vtkUnstructuredGrid> read(const std::string &vtu, std::string &error)
{
    vtkNew<vtkXMLUnstructuredGridReader> reader;
    if (!reader->CanReadFile(vtu.c_str())) {
        error = "o VTK nao reconhece o arquivo como VTU: " + vtu;
        return nullptr;
    }
    reader->SetFileName(vtu.c_str());
    reader->Update();
    vtkUnstructuredGrid *grid = reader->GetOutput();
    if (!grid || grid->GetNumberOfPoints() == 0) {
        error = "o arquivo nao tem pontos";
        return nullptr;
    }
    auto copy = vtkSmartPointer<vtkUnstructuredGrid>::New();
    copy->ShallowCopy(grid);
    return copy;
}

} // namespace

Summary summarize(const std::string &path)
{
    Summary s;
    const std::string vtu = resolveVtu(path, s.error);
    if (vtu.empty()) {
        return s;
    }
    s.path = vtu;
    const auto grid = read(vtu, s.error);
    if (!grid) {
        return s;
    }
    s.points = grid->GetNumberOfPoints();
    s.cells = grid->GetNumberOfCells();
    grid->GetBounds(s.bounds);
    for (int i = 0; i < grid->GetPointData()->GetNumberOfArrays(); ++i) {
        s.pointArrays.push_back(grid->GetPointData()->GetArrayName(i));
    }
    for (int i = 0; i < grid->GetCellData()->GetNumberOfArrays(); ++i) {
        s.cellArrays.push_back(grid->GetCellData()->GetArrayName(i));
    }
    if (auto *version = grid->GetFieldData()->GetArray("structura.cbfem.fields.version")) {
        s.schemaVersion = static_cast<int>(version->GetTuple1(0));
    }
    if (auto *notes = grid->GetFieldData()->GetArray("structura.cbfem.notes")) {
        for (vtkIdType i = 0; i < notes->GetNumberOfTuples(); ++i) {
            const int c = static_cast<int>(notes->GetTuple1(i));
            if (c == 0) {
                break;
            }
            s.notes.push_back(static_cast<char>(c));
        }
    }
    return s;
}

namespace {

struct Scene {
    vtkNew<vtkRenderer> renderer;
    vtkNew<vtkRenderWindow> window;
    vtkSmartPointer<vtkUnstructuredGrid> grid;
    vtkNew<vtkDataSetMapper> mapper;
    vtkNew<vtkActor> actor;
    vtkNew<vtkScalarBarActor> bar;
    vtkNew<vtkLookupTable> table;
    vtkNew<vtkWarpVector> warp;
};

std::string build(Scene &scene, const std::string &vtuPath, const RenderOptions &options)
{
    std::string error;
    const std::string vtu = resolveVtu(vtuPath, error);
    if (vtu.empty()) {
        return error;
    }
    scene.grid = read(vtu, error);
    if (!scene.grid) {
        return error;
    }
    vtkDataArray *array = scene.grid->GetCellData()->GetArray(options.array.c_str());
    if (!array) {
        return "campo inexistente: " + options.array;
    }
    double range[2];
    array->GetRange(range);
    if (range[1] <= range[0]) {
        range[1] = range[0] + 1e-12;   // campo constante: escala nao degenerada
    }
    vtkSmartPointer<vtkPointSet> shown = scene.grid;
    if (options.deformationScale > 0.0 && scene.grid->GetPointData()->GetArray("displacement")) {
        scene.grid->GetPointData()->SetActiveVectors("displacement");
        scene.warp->SetInputData(scene.grid);
        scene.warp->SetScaleFactor(options.deformationScale);
        scene.warp->Update();
        shown = vtkPointSet::SafeDownCast(scene.warp->GetOutput());
    }
    scene.table->SetNumberOfTableValues(10);   // dez faixas, como a legenda do aplicativo
    scene.table->SetHueRange(0.667, 0.0);
    scene.table->SetTableRange(range[0], range[1]);
    scene.table->Build();
    scene.mapper->SetInputData(shown);
    scene.mapper->SetScalarModeToUseCellFieldData();
    scene.mapper->SelectColorArray(options.array.c_str());
    scene.mapper->SetLookupTable(scene.table);
    scene.mapper->SetScalarRange(range[0], range[1]);
    scene.mapper->ScalarVisibilityOn();
    scene.actor->SetMapper(scene.mapper);
    scene.actor->GetProperty()->EdgeVisibilityOn();
    scene.bar->SetLookupTable(scene.table);
    scene.bar->SetTitle(options.array.c_str());
    scene.bar->SetNumberOfLabels(5);
    scene.renderer->AddActor(scene.actor);
    scene.renderer->AddActor2D(scene.bar);
    scene.renderer->SetBackground(0.12, 0.13, 0.15);
    scene.window->AddRenderer(scene.renderer);
    scene.window->SetSize(options.width, options.height);
    scene.renderer->ResetCamera();
    vtkCamera *camera = scene.renderer->GetActiveCamera();
    camera->Azimuth(options.azimuth);
    camera->Elevation(options.elevation);
    camera->OrthogonalizeViewUp();
    camera->Zoom(options.zoom > 0.0 ? options.zoom : 1.0);
    scene.renderer->ResetCameraClippingRange();
    return {};
}

} // namespace

std::string renderToPng(const std::string &vtuPath, const RenderOptions &options, const std::string &pngPath, double *colored)
{
    Scene scene;
    if (const std::string error = build(scene, vtuPath, options); !error.empty()) {
        return error;
    }
    scene.window->SetOffScreenRendering(1);
    scene.window->Render();
    vtkNew<vtkWindowToImageFilter> grab;
    grab->SetInput(scene.window);
    grab->ReadFrontBufferOff();
    grab->Update();
    if (colored) {
        vtkImageData *image = grab->GetOutput();
        auto *pixels = vtkUnsignedCharArray::SafeDownCast(image->GetPointData()->GetScalars());
        long long different = 0;
        const long long n = pixels ? pixels->GetNumberOfTuples() : 0;
        for (long long i = 0; i < n; ++i) {
            unsigned char px[4] {};
            pixels->GetTypedTuple(i, px);
            const bool background = std::abs(px[0] - 31) < 4 && std::abs(px[1] - 33) < 4 && std::abs(px[2] - 38) < 4;
            different += background ? 0 : 1;
        }
        *colored = n ? static_cast<double>(different) / static_cast<double>(n) : 0.0;
    }
    vtkNew<vtkPNGWriter> writer;
    writer->SetFileName(pngPath.c_str());
    writer->SetInputConnection(grab->GetOutputPort());
    writer->Write();
    return fs::exists(fs::u8path(pngPath)) ? std::string() : "nao gravou o PNG";
}

std::string showInteractive(const std::string &vtuPath, const RenderOptions &options)
{
    Scene scene;
    if (const std::string error = build(scene, vtuPath, options); !error.empty()) {
        return error;
    }
    vtkNew<vtkRenderWindowInteractor> interactor;
    interactor->SetRenderWindow(scene.window);
    scene.window->Render();
    interactor->Start();
    return {};
}

} // namespace cbfem_viewer
