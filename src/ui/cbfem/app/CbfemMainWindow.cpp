#include "CbfemMainWindow.h"
#include "PlateDxf.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QVBoxLayout>

namespace Structura::Cbfem {

namespace {

const char *const kStyle = "QMainWindow,QWidget#page{background:#f2f5fa;} QPushButton{background:#0d7fb9;color:white;border:0;padding:6px 14px;border-radius:3px;}"
                           "QPushButton:disabled{background:#a9bccb;} QPushButton:hover:!disabled{background:#0a6a9b;} QLabel{color:#1b2430;}";

QString comma(double v, int digits) { return QString::number(v, 'f', digits).replace('.', ','); }

} // namespace

ProgressDialog::ProgressDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Calculando…"));
    setModal(true);
    auto *layout = new QVBoxLayout(this);
    m_text = new QLabel(QStringLiteral("Preparando o cálculo…"));
    m_bar = new QProgressBar;
    m_bar->setRange(0, 0);   // sem total conhecido: a barra corre
    m_cancel = new QPushButton(QStringLiteral("Cancelar"));
    layout->addWidget(m_text);
    layout->addWidget(m_bar);
    layout->addWidget(m_cancel);
}

void ProgressDialog::setProgress(int step, double loadFactor)
{
    m_text->setText(QStringLiteral("Passo %1 · fator de carga %2").arg(step).arg(comma(loadFactor, 4)));
}

CbfemMainWindow::CbfemMainWindow(const AppArgs &args, const LicenseGate &license, QWidget *parent)
    : QMainWindow(parent), m_args(args), m_license(license)
{
    setWindowTitle(QStringLiteral("Structura CBFEM"));
    setStyleSheet(QLatin1String(kStyle));
    m_hostExecutable = QCoreApplication::applicationDirPath() + QStringLiteral("/cbfem_host.exe");
    m_runner = new HostRunner(this);
    m_progress = new ProgressDialog(this);
    connect(m_runner, &HostRunner::progress, m_progress, &ProgressDialog::setProgress);
    connect(m_runner, &HostRunner::finished, this, &CbfemMainWindow::onHostFinished);
    connect(m_progress->cancelButton(), &QPushButton::clicked, m_runner, &HostRunner::cancel);

    auto *central = new QWidget;
    auto *layout = new QVBoxLayout(central);
    m_banner = new QLabel;
    m_banner->setWordWrap(true);
    m_banner->setStyleSheet(QStringLiteral("background:#fff4d6;color:#6b4e00;padding:6px;"));
    m_tabs = new QTabWidget;
    m_status = new QLabel;
    layout->addWidget(m_banner);
    layout->addWidget(m_tabs, 1);
    layout->addWidget(m_status);
    setCentralWidget(central);
    buildHome();
    buildModel();
    buildVerification();
    buildRigidity();
    buildReport();
    m_map = new FieldMapView;
    m_tabs->addTab(m_map, QStringLiteral("Mapa"));
    // modo somente leitura: o aviso diz o motivo; nao calcula
    m_banner->setVisible(readOnly());
    if (readOnly()) {
        m_banner->setText(QStringLiteral("Modo somente leitura: ") + m_license.readOnlyReason() + QStringLiteral(". Abre resultados já calculados, mas não calcula."));
    }
    if (!m_license.requiresEntitlement()) {
        m_banner->setVisible(true);
        m_banner->setText(QStringLiteral("BUILD DE DESENVOLVIMENTO: proteções desligadas, o cálculo não exige o token do módulo. Não distribuir."));
    }
    m_calculate->setEnabled(false);
    if (!m_args.modelPath.isEmpty()) {
        openModel(m_args.modelPath);
    }
    if (!m_args.resultFolder.isEmpty()) {
        openResultFolder(m_args.resultFolder);
    }
}

void CbfemMainWindow::buildHome()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    auto *title = new QLabel(QStringLiteral("Structura CBFEM"));
    title->setStyleSheet(QStringLiteral("font-size:20px;font-weight:700;color:#0a6a9b;"));
    layout->addWidget(title);
    layout->addWidget(new QLabel(QStringLiteral("Verificação de ligações por elementos finitos (INDICATIVO enquanto o selo do resultado não disser o contrário).")));
    layout->addWidget(new QLabel(QStringLiteral("Abra um modelo (.cbfem.json) para calcular ou uma pasta de resultados para ver a verificação e a rigidez.")));
    auto *openModelButton = new QPushButton(QStringLiteral("Abrir modelo…"));
    openModelButton->setObjectName(QStringLiteral("openModelButton"));
    connect(openModelButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Abrir modelo"), {}, QStringLiteral("Modelo CBFEM (*.json)"));
        if (!path.isEmpty() && openModel(path)) {
            m_tabs->setCurrentIndex(1);
        }
    });
    auto *openResultButton = new QPushButton(QStringLiteral("Abrir resultado…"));
    openResultButton->setObjectName(QStringLiteral("openResultButton"));
    connect(openResultButton, &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, QStringLiteral("Pasta de resultados"));
        if (!folder.isEmpty()) {
            openResultFolder(folder);
            m_tabs->setCurrentIndex(2);
        }
    });
    auto *row = new QHBoxLayout;
    row->addWidget(openModelButton);
    row->addWidget(openResultButton);
    row->addStretch(1);
    layout->addLayout(row);
    layout->addStretch(1);
    m_tabs->addTab(page, QStringLiteral("Início"));
}

void CbfemMainWindow::buildModel()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    m_modelPage = new ModelPage;
    m_modelPage->setGeneratorExecutable(QCoreApplication::applicationDirPath() + QStringLiteral("/cbfem_generate.exe"));
    connect(m_modelPage->generateButton(), &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, QStringLiteral("Pasta do modelo"));
        if (!folder.isEmpty()) {
            m_modelPage->generate(folder);
        }
    });
    connect(m_modelPage, &ModelPage::generated, this, [this](const QString &path) { openModel(path); });
    layout->addWidget(m_modelPage, 1);
    m_modelInfo = new QLabel(QStringLiteral("Nenhum modelo aberto."));
    m_modelInfo->setWordWrap(true);
    layout->addWidget(m_modelInfo);
    m_calculate = new QPushButton(QStringLiteral("Calcular"));
    connect(m_calculate, &QPushButton::clicked, this, [this] { calculate(); });
    layout->addWidget(m_calculate);
    m_dxf = new QPushButton(QStringLiteral("Exportar DXF das chapas…"));
    m_dxf->setEnabled(false);
    connect(m_dxf, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exportar DXF"), {}, QStringLiteral("DXF (*.dxf)"));
        if (!path.isEmpty()) {
            m_status->setText(exportPlateDxf(path) ? QStringLiteral("DXF gravado: ") + path : QStringLiteral("⊘ não foi possível gravar o DXF"));
        }
    });
    layout->addWidget(m_dxf);
    m_tabs->addTab(page, QStringLiteral("Modelo"));
}

void CbfemMainWindow::buildVerification()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    m_verification = new CbfemVerificationPage;
    layout->addWidget(m_verification, 1);
    m_details = new QTabWidget;
    const auto addTable = [this](const QString &title, const QStringList &headers) {
        auto *table = new QTableWidget(0, static_cast<int>(headers.size()));
        table->setHorizontalHeaderLabels(headers);
        table->horizontalHeader()->setStretchLastSection(true);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_details->addTab(table, title);
    };
    addTable(QStringLiteral("Chapas"), {QStringLiteral("Chapa"), QStringLiteral("Aproveitamento"), QStringLiteral("Observação")});
    addTable(QStringLiteral("Parafusos"), {QStringLiteral("Caso"), QStringLiteral("Parafuso"), QStringLiteral("Força (kN)"), QStringLiteral("Aproveitamento")});
    addTable(QStringLiteral("Soldas"), {QStringLiteral("Solda"), QStringLiteral("ε pl máx."), QStringLiteral("Aproveitamento")});
    addTable(QStringLiteral("Contato"), {QStringLiteral("Contato")});
    layout->addWidget(m_details);
    auto *row = new QHBoxLayout;
    struct Field { const char *label, *array; double scale; };
    const Field fields[] = {{"Tensão equivalente", "vonMisesMax", 0.0}, {"Deformação plástica", "equivalentPlasticStrain", 0.0}, {"Malha", "", 0.0},
                            {"Deformada", "", 10.0}, {"Forças nos parafusos", "connectorForce", 0.0}};
    for (const Field &f : fields) {
        auto *button = new QPushButton(QString::fromUtf8(f.label));
        const QString array = QString::fromLatin1(f.array);
        const double scale = f.scale;
        connect(button, &QPushButton::clicked, this, [this, array, scale] { showField(array, scale); });
        button->setProperty("array", array);
        button->setProperty("scale", scale);
        m_fieldButtons.append(button);
        row->addWidget(button);
    }
    row->addStretch(1);
    layout->addLayout(row);
    m_tabs->addTab(page, QStringLiteral("Verificação"));
}

void CbfemMainWindow::buildRigidity()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    m_rigiditySummary = new QLabel(QStringLiteral("Rigidez: ⊘ sem resultado aberto"));
    m_rigiditySummary->setWordWrap(true);
    m_rigidityTable = new QTableWidget(0, 2);
    m_rigidityTable->setHorizontalHeaderLabels({QStringLiteral("Momento (kN·m)"), QStringLiteral("Rotação (mrad)")});
    m_rigidityTable->horizontalHeader()->setStretchLastSection(true);
    m_rigidityTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    auto *export_ = new QPushButton(QStringLiteral("Exportar CSV"));
    connect(export_, &QPushButton::clicked, this, [this] {
        const QString target = (m_resultFolder.isEmpty() ? QDir::currentPath() : m_resultFolder) + QStringLiteral("/momento_rotacao.csv");
        m_status->setText(exportRigidityCsv(target) ? QStringLiteral("CSV gravado em ") + target : QStringLiteral("⊘ sem curva momento-rotação para exportar"));
    });
    layout->addWidget(m_rigiditySummary);
    auto *point = new QCheckBox(QStringLiteral("CSV com ponto decimal e vírgula entre colunas"));
    point->setObjectName(QStringLiteral("csvPointOption"));
    layout->addWidget(m_rigidityTable, 1);
    layout->addWidget(point);
    layout->addWidget(export_);
    m_tabs->addTab(page, QStringLiteral("Rigidez"));
}

void CbfemMainWindow::buildReport()
{
    m_report = new ReportPage;
    m_report->setObjectName(QStringLiteral("page"));
    m_report->setMemorialExecutable(QCoreApplication::applicationDirPath() + QStringLiteral("/cbfem_memorial.exe"));
    m_tabs->addTab(m_report, QStringLiteral("Relatório"));
}

bool CbfemMainWindow::openResultFolder(const QString &folder)
{
    m_resultFolder = folder;
    const bool ok = m_verification->loadFolder(folder);
    showResult(readResultFile(QDir(folder).filePath(QStringLiteral("result.json"))));
    m_report->load(folder, m_rigidity);
    m_map->load(folder);
    m_status->setText(ok ? QStringLiteral("Resultado aberto: ") + folder : QStringLiteral("⊘ resultado não lido: ") + folder);
    if (ok) {
        m_tabs->setCurrentIndex(2);
    }
    return ok;
}

void CbfemMainWindow::showResult(const ResultData &result)
{
    showDetails(result);
    m_rigidityTable->setRowCount(0);
    m_rigidity.reset();
    if (!result.valid) {
        m_rigiditySummary->setText(QStringLiteral("Rigidez: ⊘ ") + result.error);
        return;
    }
    for (const CaseData &c : result.cases) {
        if (c.rigidity && (!m_rigidity || c.id == result.governingCase)) {
            m_rigidity = c.rigidity;
        }
    }
    if (!m_rigidity) {
        m_rigiditySummary->setText(QStringLiteral("Rigidez: ⊘ nenhum caso do resultado tem momento aplicado"));
        return;
    }
    const RigidityData &r = *m_rigidity;
    QString text = QStringLiteral("Mj,Rd = %1 kN·m · Sj,ini = %2 kN·m/rad · φCd = %3 mrad · 2/3 Mj,Rd: S = %4 kN·m/rad · MEd = %5 kN·m")
                       .arg(comma(r.mjRd / 1e6, 2), comma(r.sjIni / 1e6, 1), comma(r.phiCd * 1e3, 3), comma(r.secantTwoThirds / 1e6, 1), comma(r.med / 1e6, 2));
    if (r.hasClassification) {
        const QString name = r.className == QStringLiteral("pinned") ? QStringLiteral("rotulada")
                             : r.className == QStringLiteral("rigid") ? QStringLiteral("rígida")
                                                                      : QStringLiteral("semirrígida");
        text += QStringLiteral("\nClassificação: %1 (%2)").arg(name, r.rule);
        if (r.pinnedLimit && r.rigidLimit) {
            text += QStringLiteral(" · Sj,P = %1 · Sj,R = %2 kN·m/rad").arg(comma(*r.pinnedLimit / 1e6, 1), comma(*r.rigidLimit / 1e6, 1));
        }
        if (r.globalStiffness) {
            text += QStringLiteral("\nRigidez para a análise global: %1 kN·m/rad").arg(comma(*r.globalStiffness / 1e6, 1));
        }
        for (const QString &note : r.notes) {
            text += QStringLiteral("\n• ") + note;
        }
    } else {
        text += QStringLiteral("\nClassificação: ⊘ falta informar E Iv/Lv da viga");
    }
    text += QStringLiteral("\nStatus do critério: ") + CbfemVerificationPage::sealText(result);
    m_rigiditySummary->setText(text);
    for (const MomentPoint &p : r.points) {
        const int row = m_rigidityTable->rowCount();
        m_rigidityTable->insertRow(row);
        m_rigidityTable->setItem(row, 0, new QTableWidgetItem(comma(p.moment / 1e6, 3)));
        m_rigidityTable->setItem(row, 1, new QTableWidgetItem(comma(p.rotation * 1e3, 4)));
    }
}

void CbfemMainWindow::showDetails(const ResultData &result)
{
    const auto table = [this](int tab) { return qobject_cast<QTableWidget *>(m_details->widget(tab)); };
    for (int i = 0; i < m_details->count(); ++i) {
        table(i)->setRowCount(0);
    }
    const auto add = [&table](int tab, const QStringList &cells) {
        QTableWidget *t = table(tab);
        const int row = t->rowCount();
        t->insertRow(row);
        for (int column = 0; column < cells.size(); ++column) {
            t->setItem(row, column, new QTableWidgetItem(cells[column]));
        }
    };
    const QString absent = QStringLiteral("⊘");
    const auto percent = [&absent](std::optional<double> v) { return v ? comma(100.0 * *v, 1) + QStringLiteral(" %") : absent; };
    if (result.valid && result.status == QLatin1String("ok")) {
        // o result.json so informa a chapa quando ela governa
        if (result.governing.startsWith(QLatin1String("plate:"))) {
            add(0, {result.governing.mid(6), percent(result.utilization), QStringLiteral("chapa governante, caso ") + result.governingCase});
        }
        for (const CaseData &c : result.cases) {
            for (const BoltData &b : c.bolts) {
                add(1, {c.id, QStringLiteral("%1 #%2").arg(b.group).arg(b.position), comma(b.force / 1.0e3, 1), percent(b.ratio)});
            }
        }
        for (std::size_t i = 0; i < result.weldIds.size(); ++i) {
            add(2, {result.weldIds[i], comma(result.weldStrains[i], 5),
                    percent(result.strainLimit > 0.0 ? std::optional<double>(result.weldStrains[i] / result.strainLimit) : std::nullopt)});
        }
    }
    if (table(0)->rowCount() == 0) {
        add(0, {absent + QStringLiteral(" o result.json não traz aproveitamento por chapa (só da governante)")});
    }
    if (table(1)->rowCount() == 0) {
        add(1, {absent + QStringLiteral(" sem parafusos no resultado")});
    }
    if (table(2)->rowCount() == 0) {
        add(2, {absent + QStringLiteral(" sem soldas no resultado")});
    }
    add(3, {absent + QStringLiteral(" o result.json não traz dados de contato; ver os campos no visualizador")});
}

bool CbfemMainWindow::exportRigidityCsv(const QString &path) const
{
    if (!m_rigidity || m_rigidity->points.empty()) {
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    // padrao: ';' entre colunas e virgula decimal (o Excel em portugues le sem ajuste); opcao: ponto decimal e ',' entre colunas
    const QCheckBox *option = findChild<QCheckBox *>(QStringLiteral("csvPointOption"));
    const bool point = option && option->isChecked();
    const QChar column = point ? QLatin1Char(',') : QLatin1Char(';');
    const auto number = [point](double value) {
        const QString text = QString::number(value, 'g', 12);
        return point ? text : QString(text).replace('.', ',');
    };
    QTextStream out(&file);
    out.setGenerateByteOrderMark(true);   // UTF-8 com BOM
    out << "momento_Nmm" << column << "rotacao_rad\n";
    for (const MomentPoint &p : m_rigidity->points) {
        out << number(p.moment) << column << number(p.rotation) << '\n';
    }
    return true;
}

namespace {

/// Origem de um modelo vindo do Structura: ligacoes, barras, esforcos e o que falta informar.
QString describeSource(const QJsonObject &source)
{
    if (source.isEmpty()) {
        return {};
    }
    QStringList lines {QStringLiteral("Origem: nó %1 do projeto").arg(source.value(QLatin1String("nodeId")).toInt())};
    for (const QJsonValue &v : source.value(QLatin1String("connections")).toArray()) {
        const QJsonObject c = v.toObject();
        lines << QStringLiteral("ligação %1 (%2), barra %3").arg(c["id"].toInt()).arg(c["typeName"].toString()).arg(c["memberId"].toInt());
    }
    for (const QJsonValue &v : source.value(QLatin1String("members")).toArray()) {
        const QJsonObject m = v.toObject();
        lines << QStringLiteral("barra %1, ponta %2: %3, %4").arg(m["memberId"].toInt()).arg(m["end"].toString(), m["section"].toString(), m["material"].toString());
    }
    for (const QJsonValue &v : source.value(QLatin1String("loadCases")).toArray()) {
        const QJsonObject load = v.toObject();
        for (const QJsonValue &e : load["members"].toArray()) {
            const QJsonObject m = e.toObject();
            QString line = QStringLiteral("%1, barra %2:").arg(load["combination"].toString()).arg(m["memberId"].toInt());
            for (const char *key : {"N", "Vy", "Vz", "T", "My", "Mz"}) {
                line += QStringLiteral(" %1=%2").arg(QLatin1String(key), QString::number(m[QLatin1String(key)].toDouble(), 'g', 12));
            }
            lines << line;
        }
    }
    for (const QJsonValue &v : source.value(QLatin1String("missing")).toArray()) {
        lines << QStringLiteral("falta informar: ") + v.toString();
    }
    return lines.join(QLatin1Char('\n'));
}

} // namespace

bool CbfemMainWindow::openModel(const QString &path)
{
    QFile file(path);
    QJsonParseError error;
    const QJsonDocument doc = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll(), &error) : QJsonDocument();
    if (!doc.isObject() || doc.object().value(QLatin1String("schema")).toString() != QLatin1String("structura.cbfem.input")) {
        m_modelInfo->setText(QStringLiteral("⊘ modelo não lido: ") + path);
        return false;
    }
    const QJsonObject o = doc.object();
    m_modelPath = path;
    m_modelInfo->setText(QStringLiteral("Modelo: %1 · versão %2 · tipologia %3 · origem %4").arg(QFileInfo(path).fileName()).arg(o.value(QLatin1String("version")).toInt())
                             .arg(o.value(QLatin1String("typology")).toString(QStringLiteral("custom")), o.value(QLatin1String("origin")).toObject().value(QLatin1String("kind")).toString(QStringLiteral("new"))));
    m_calculate->setEnabled(!readOnly());
    m_dxf->setEnabled(true);   // nao calcula nada: vale tambem em somente leitura
    m_modelPage->showModel(o);
    m_sourceText = describeSource(o.value(QLatin1String("source")).toObject());
    if (!m_sourceText.isEmpty()) {
        m_modelInfo->setText(m_modelInfo->text() + QLatin1Char('\n') + m_sourceText);
    }
    m_calculate->setToolTip(readOnly() ? m_license.readOnlyReason() : QString());
    return true;
}

QJsonObject CbfemMainWindow::hostModel() const
{
    QFile in(m_modelPath);
    QJsonObject model = !m_modelPath.isEmpty() && in.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(in.readAll()).object() : QJsonObject();
    model.remove(QLatin1String("source"));   // dados do Structura: o host recusa campo desconhecido
    return model;
}

bool CbfemMainWindow::exportPlateDxf(const QString &path) const
{
    QFile in(m_modelPath);
    if (m_modelPath.isEmpty() || !in.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QString dxf = buildPlateDxf(QJsonDocument::fromJson(in.readAll()).object());
    QFile out(path);
    return !dxf.isEmpty() && out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(dxf.toLatin1()) == dxf.size();
}

bool CbfemMainWindow::calculate()
{
    if (readOnly() || m_modelPath.isEmpty()) {
        return false;
    }
    QJsonObject model = hostModel();
    if (model.isEmpty()) {
        return false;
    }
    QJsonObject limits = model.value(QLatin1String("limits")).toObject();
    if (!limits.contains(QLatin1String("memoryMB"))) {
        limits.insert(QLatin1String("memoryMB"), 2048);
    }
    if (m_timeoutSeconds > 0 && !limits.contains(QLatin1String("timeSeconds"))) {
        limits.insert(QLatin1String("timeSeconds"), m_timeoutSeconds);
    }
    if (m_maxSteps > 0 && !limits.contains(QLatin1String("maxSteps"))) {
        limits.insert(QLatin1String("maxSteps"), m_maxSteps);
    }
    model.insert(QLatin1String("limits"), limits);
    const QString job = m_modelPath + QStringLiteral(".job");
    QDir().mkpath(job);
    QFile out(job + QStringLiteral("/input.json"));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QJsonDocument(model).toJson(QJsonDocument::Compact)) < 0) {
        m_status->setText(QStringLiteral("⊘ não foi possível preparar a pasta do cálculo"));
        return false;
    }
    out.close();
    m_resultFolder = job;
    if (!m_runner->start(m_hostExecutable, job, m_license.requiresEntitlement(), m_license.hostInput(), m_timeoutSeconds > 0 ? (m_timeoutSeconds + 30) * 1000 : 0)) {
        m_status->setText(HostRunner::outcomeText(HostRunner::Outcome::StartFailed));
        return false;
    }
    m_progress->setProgress(0, 0.0);
    m_progress->show();
    return true;
}

void CbfemMainWindow::onHostFinished(HostRunner::Outcome outcome, int)
{
    m_progress->hide();
    if (outcome == HostRunner::Outcome::NotLicensed) {
        m_license.revoke(QStringLiteral("o módulo recusou o token de direito"));
        m_banner->setText(QStringLiteral("Modo somente leitura: ") + m_license.readOnlyReason());
        m_banner->setVisible(true);
        m_calculate->setEnabled(false);
    }
    if (outcome == HostRunner::Outcome::Done) {
        openResultFolder(m_resultFolder);
        return;
    }
    // sem result.json desta execucao: o motivo vem do processo (cancelado, tempo esgotado, entrada invalida...)
    m_status->setText(QStringLiteral("Cálculo não concluído: ") + HostRunner::outcomeText(outcome));
}

void CbfemMainWindow::showField(const QString &arrayName, double deformationScale)
{
    if (!m_map->show(arrayName, deformationScale)) {
        m_status->setText(QStringLiteral("⊘ mapa indisponível: ") + (FieldMapView::available() ? QStringLiteral("nenhum resultado com este campo") : QStringLiteral("build sem VTK")));
        return;
    }
    m_tabs->setCurrentWidget(m_map);
}

} // namespace Structura::Cbfem
