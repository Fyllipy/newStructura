#include "viewer.h"

#include <vtkActor.h>
#include <vtkCamera.h>
#include <vtkCellData.h>
#include <vtkCellDataToPointData.h>
#include <vtkCellType.h>
#include <vtkDataArray.h>
#include <vtkDataSetMapper.h>
#include <vtkDoubleArray.h>
#include <vtkFieldData.h>
#include <vtkIdList.h>
#include <vtkLookupTable.h>
#include <vtkNew.h>
#include <vtkPNGWriter.h>
#include <vtkPointData.h>
#include <vtkPointSet.h>
#include <vtkPoints.h>
#include <vtkProperty.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkRendererCollection.h>
#include <vtkScalarBarActor.h>
#include <vtkSmartPointer.h>
#include <vtkTextProperty.h>
#include <vtkUnsignedCharArray.h>
#include <vtkUnstructuredGrid.h>
#include <vtkWarpVector.h>
#include <vtkWindowToImageFilter.h>
#include <vtkXMLUnstructuredGridReader.h>
#include <vtkImageData.h>

#include <cmath>
#include <cstring>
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

std::string shortTitle(const std::string &array)
{
    if (array == "equivalentPlasticStrain") {
        return "eps pl";
    }
    if (array == "vonMisesMax") {
        return "von Mises (MPa)";
    }
    if (array == "connectorForce") {
        return "F paraf. (N)";
    }
    return array;
}

void configureScalarBar(vtkScalarBarActor *bar, vtkLookupTable *table, const std::string &arrayName)
{
    bar->SetLookupTable(table);
    bar->SetTitle(shortTitle(arrayName).c_str());
    bar->SetNumberOfLabels(5);
    bar->SetWidth(0.065);
    bar->SetHeight(0.42);
    bar->SetPosition(0.91, 0.28);
    bar->SetMaximumWidthInPixels(85);
    bar->SetMaximumHeightInPixels(280);
    bar->SetTitleRatio(0.18);
    bar->SetTextPad(2);
    bar->UnconstrainedFontSizeOn();
    if (auto *tp = bar->GetTitleTextProperty()) {
        tp->SetFontSize(11);
        tp->BoldOff();
        tp->ItalicOff();
        tp->ShadowOff();
    }
    if (auto *lp = bar->GetLabelTextProperty()) {
        lp->SetFontSize(10);
        lp->BoldOff();
        lp->ItalicOff();
        lp->ShadowOff();
    }
}

/// Extruda cada elemento de casca (VTK_QUAD) pela sua espessura real (+/- t/2) para exibicao 3D solida sem frestas visuais entre alma e mesas.
vtkSmartPointer<vtkUnstructuredGrid> extrudeShellThickness(vtkDataSet *ds, const std::string &arrayName)
{
    vtkDataArray *thickArr = ds ? ds->GetCellData()->GetArray("componentThickness") : nullptr;
    vtkDataArray *ptScalars = ds ? ds->GetPointData()->GetArray(arrayName.c_str()) : nullptr;
    if (!thickArr || !ptScalars) {
        return nullptr;
    }
    auto out = vtkSmartPointer<vtkUnstructuredGrid>::New();
    vtkNew<vtkPoints> pts;
    vtkNew<vtkDoubleArray> outScalars;
    outScalars->SetName(arrayName.c_str());
    outScalars->SetNumberOfComponents(1);

    const vtkIdType nCells = ds->GetNumberOfCells();
    vtkNew<vtkIdList> ids;
    for (vtkIdType c = 0; c < nCells; ++c) {
        const int type = ds->GetCellType(c);
        ds->GetCellPoints(c, ids);
        const double t = thickArr->GetTuple1(c);
        if (type == VTK_QUAD && ids->GetNumberOfIds() == 4 && t > 1e-6) {
            double p[4][3];
            double s[4];
            for (int i = 0; i < 4; ++i) {
                ds->GetPoint(ids->GetId(i), p[i]);
                s[i] = ptScalars->GetTuple1(ids->GetId(i));
            }
            const double ux = p[1][0] - p[0][0], uy = p[1][1] - p[0][1], uz = p[1][2] - p[0][2];
            const double vx = p[3][0] - p[0][0], vy = p[3][1] - p[0][1], vz = p[3][2] - p[0][2];
            double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
            const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (nl > 1e-12) {
                nx /= nl; ny /= nl; nz /= nl;
            }
            const double h = 0.5 * t;
            vtkIdType hex[8];
            for (int i = 0; i < 4; ++i) {
                hex[i] = pts->InsertNextPoint(p[i][0] - h * nx, p[i][1] - h * ny, p[i][2] - h * nz);
                outScalars->InsertNextValue(s[i]);
            }
            for (int i = 0; i < 4; ++i) {
                hex[4 + i] = pts->InsertNextPoint(p[i][0] + h * nx, p[i][1] + h * ny, p[i][2] + h * nz);
                outScalars->InsertNextValue(s[i]);
            }
            out->InsertNextCell(VTK_HEXAHEDRON, 8, hex);
        } else if (type == VTK_LINE && ids->GetNumberOfIds() == 2) {
            vtkIdType ln[2];
            for (int i = 0; i < 2; ++i) {
                double pt[3];
                ds->GetPoint(ids->GetId(i), pt);
                ln[i] = pts->InsertNextPoint(pt);
                outScalars->InsertNextValue(ptScalars->GetTuple1(ids->GetId(i)));
            }
            out->InsertNextCell(VTK_LINE, 2, ln);
        }
    }
    if (out->GetNumberOfCells() == 0) {
        return nullptr;
    }
    out->SetPoints(pts);
    out->GetPointData()->AddArray(outScalars);
    out->GetPointData()->SetActiveScalars(arrayName.c_str());
    return out;
}

struct Scene {
    vtkNew<vtkRenderer> renderer;
    vtkNew<vtkRenderWindow> window;
    vtkSmartPointer<vtkUnstructuredGrid> grid;
    vtkNew<vtkCellDataToPointData> cellToPoint;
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
    scene.table->SetNumberOfTableValues(12);   // faixas de contorno suaves
    scene.table->SetHueRange(0.667, 0.0);
    scene.table->SetTableRange(range[0], range[1]);
    scene.table->Build();
    scene.cellToPoint->SetInputData(shown);
    scene.cellToPoint->PassCellDataOn();
    scene.cellToPoint->Update();
    if (auto solid = extrudeShellThickness(scene.cellToPoint->GetOutput(), options.array)) {
        scene.mapper->SetInputData(solid);
    } else {
        scene.mapper->SetInputConnection(scene.cellToPoint->GetOutputPort());
    }
    scene.mapper->SetScalarModeToUsePointFieldData();
    scene.mapper->SelectColorArray(options.array.c_str());
    scene.mapper->SetLookupTable(scene.table);
    scene.mapper->SetScalarRange(range[0], range[1]);
    scene.mapper->InterpolateScalarsBeforeMappingOn();
    scene.mapper->ScalarVisibilityOn();
    scene.actor->SetMapper(scene.mapper);
    scene.actor->GetProperty()->EdgeVisibilityOn();
    scene.actor->GetProperty()->SetEdgeColor(0.20, 0.22, 0.26);
    scene.actor->GetProperty()->SetLineWidth(0.5);
    scene.actor->GetProperty()->SetAmbient(0.45);
    scene.actor->GetProperty()->SetDiffuse(0.65);
    scene.actor->GetProperty()->SetSpecular(0.05);
    configureScalarBar(scene.bar, scene.table, options.array);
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

struct Session::Impl {
    Scene scene;
    vtkNew<vtkWindowToImageFilter> grab;
    bool loaded {false};
    std::string activeArray;
    double activeScale {-1.0};
    double center[3] {};
    double radius {100.0};
};

Session::Session() : m_impl(std::make_unique<Impl>()) {}
Session::~Session() = default;
Session::Session(Session &&) noexcept = default;
Session &Session::operator=(Session &&) noexcept = default;

bool Session::load(const std::string &path, std::string &error)
{
    m_impl->loaded = false;
    m_impl->activeArray.clear();
    m_impl->activeScale = -1.0;

    const std::string vtu = resolveVtu(path, error);
    if (vtu.empty()) {
        return false;
    }
    m_impl->scene.grid = read(vtu, error);
    if (!m_impl->scene.grid) {
        return false;
    }
    double b[6] {};
    m_impl->scene.grid->GetBounds(b);
    m_impl->center[0] = 0.5 * (b[0] + b[1]);
    m_impl->center[1] = 0.5 * (b[2] + b[3]);
    m_impl->center[2] = 0.5 * (b[4] + b[5]);
    const double dx = b[1] - b[0], dy = b[3] - b[2], dz = b[5] - b[4];
    m_impl->radius = std::max(1.0, 0.5 * std::sqrt(dx * dx + dy * dy + dz * dz));

    m_impl->scene.table->SetNumberOfTableValues(12);
    m_impl->scene.table->SetHueRange(0.667, 0.0);
    m_impl->scene.actor->SetMapper(m_impl->scene.mapper);
    m_impl->scene.actor->GetProperty()->EdgeVisibilityOn();
    m_impl->scene.actor->GetProperty()->SetEdgeColor(0.20, 0.22, 0.26);
    m_impl->scene.actor->GetProperty()->SetLineWidth(0.5);
    m_impl->scene.actor->GetProperty()->SetAmbient(0.45);
    m_impl->scene.actor->GetProperty()->SetDiffuse(0.65);
    m_impl->scene.actor->GetProperty()->SetSpecular(0.05);
    m_impl->scene.renderer->RemoveAllViewProps();
    m_impl->scene.renderer->AddActor(m_impl->scene.actor);
    m_impl->scene.renderer->AddActor2D(m_impl->scene.bar);
    m_impl->scene.renderer->SetBackground(0.12, 0.13, 0.15);
    if (m_impl->scene.window->GetRenderers()->GetNumberOfItems() == 0) {
        m_impl->scene.window->AddRenderer(m_impl->scene.renderer);
    }
    m_impl->scene.window->SetOffScreenRendering(1);
    m_impl->grab->SetInput(m_impl->scene.window);
    m_impl->grab->SetInputBufferTypeToRGBA();
    m_impl->grab->ReadFrontBufferOff();
    m_impl->loaded = true;
    return true;
}

bool Session::renderRgba(const RenderOptions &options, std::vector<unsigned char> &rgba, int &outWidth, int &outHeight, std::string &error)
{
    if (!m_impl->loaded || !m_impl->scene.grid) {
        error = "nenhum campo carregado";
        return false;
    }
    Scene &scene = m_impl->scene;
    const bool dataChanged = (options.array != m_impl->activeArray) || (options.deformationScale != m_impl->activeScale);
    if (dataChanged) {
        vtkDataArray *array = scene.grid->GetCellData()->GetArray(options.array.c_str());
        if (!array) {
            error = "campo inexistente: " + options.array;
            return false;
        }
        double range[2];
        array->GetRange(range);
        if (range[1] <= range[0]) {
            range[1] = range[0] + 1e-12;
        }
        vtkSmartPointer<vtkPointSet> shown = scene.grid;
        if (options.deformationScale > 0.0 && scene.grid->GetPointData()->GetArray("displacement")) {
            scene.grid->GetPointData()->SetActiveVectors("displacement");
            scene.warp->SetInputData(scene.grid);
            scene.warp->SetScaleFactor(options.deformationScale);
            scene.warp->Update();
            shown = vtkPointSet::SafeDownCast(scene.warp->GetOutput());
        }
        scene.table->SetTableRange(range[0], range[1]);
        scene.table->Build();
        scene.cellToPoint->SetInputData(shown);
        scene.cellToPoint->PassCellDataOn();
        scene.cellToPoint->Update();
        if (auto solid = extrudeShellThickness(scene.cellToPoint->GetOutput(), options.array)) {
            scene.mapper->SetInputData(solid);
        } else {
            scene.mapper->SetInputConnection(scene.cellToPoint->GetOutputPort());
        }
        scene.mapper->SetScalarModeToUsePointFieldData();
        scene.mapper->SelectColorArray(options.array.c_str());
        scene.mapper->SetLookupTable(scene.table);
        scene.mapper->SetScalarRange(range[0], range[1]);
        scene.mapper->InterpolateScalarsBeforeMappingOn();
        scene.mapper->ScalarVisibilityOn();
        configureScalarBar(scene.bar, scene.table, options.array);
        m_impl->activeArray = options.array;
        m_impl->activeScale = options.deformationScale;
    }

    const int w = std::max(options.width, 64);
    const int h = std::max(options.height, 64);
    const int *curSize = scene.window->GetSize();
    if (curSize[0] != w || curSize[1] != h) {
        scene.window->SetSize(w, h);
    }

    // Camera CAD tipo mesa giratoria (eixo Z sempre para cima, horizonte nivelado)
    constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
    const double az = (options.azimuth - 35.0) * kDegToRad;
    const double el = std::clamp(options.elevation + 25.0, -89.0, 89.0) * kDegToRad;
    const double zoom = std::max(options.zoom, 0.1);
    const double dist = (2.8 * m_impl->radius) / zoom;

    const double dirX = std::cos(el) * std::sin(az);
    const double dirY = -std::cos(el) * std::cos(az);
    const double dirZ = std::sin(el);
    // Eixo direito e eixo cima no plano da tela (para pan)
    const double rightX = std::cos(az);
    const double rightY = std::sin(az);
    const double rightZ = 0.0;
    const double upX = -std::sin(el) * std::sin(az);
    const double upY = std::sin(el) * std::cos(az);
    const double upZ = std::cos(el);

    const double panScale = m_impl->radius / zoom;
    const double fx = m_impl->center[0] + (options.panX * rightX + options.panY * upX) * panScale;
    const double fy = m_impl->center[1] + (options.panX * rightY + options.panY * upY) * panScale;
    const double fz = m_impl->center[2] + (options.panX * rightZ + options.panY * upZ) * panScale;

    vtkCamera *cam = scene.renderer->GetActiveCamera();
    cam->SetViewAngle(30.0);
    cam->SetFocalPoint(fx, fy, fz);
    cam->SetPosition(fx + dist * dirX, fy + dist * dirY, fz + dist * dirZ);
    cam->SetViewUp(0.0, 0.0, 1.0);
    cam->OrthogonalizeViewUp();
    scene.renderer->ResetCameraClippingRange();

    scene.window->Render();
    m_impl->grab->Modified();
    m_impl->grab->Update();
    vtkImageData *image = m_impl->grab->GetOutput();
    if (!image) {
        error = "falha ao capturar quadro";
        return false;
    }
    int dims[3] {};
    image->GetDimensions(dims);
    outWidth = dims[0];
    outHeight = dims[1];
    auto *pixels = vtkUnsignedCharArray::SafeDownCast(image->GetPointData()->GetScalars());
    if (!pixels || outWidth <= 0 || outHeight <= 0) {
        error = "quadro vazio";
        return false;
    }
    const std::size_t rowBytes = static_cast<std::size_t>(outWidth) * 4;
    rgba.resize(rowBytes * static_cast<std::size_t>(outHeight));
    const unsigned char *src = pixels->GetPointer(0);
    // VTK tem origem embaixo-esquerda; Qt QImage tem origem em cima-esquerda
    for (int y = 0; y < outHeight; ++y) {
        std::memcpy(rgba.data() + static_cast<std::size_t>(outHeight - 1 - y) * rowBytes,
                    src + static_cast<std::size_t>(y) * rowBytes, rowBytes);
    }
    return true;
}

} // namespace cbfem_viewer
