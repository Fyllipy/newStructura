#include "CbfemExportDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>

namespace Structura::Cbfem {

QString writeExport(const ExportSource &source, const ExportRequest &request, const QString &folder, QString *error)
{
    const QJsonObject o = buildExport(source, request, error);
    if (o.isEmpty()) {
        return {};
    }
    QFile file(QDir(folder).filePath(QStringLiteral("no%1.cbfem.json").arg(request.nodeId)));
    const QByteArray text = QJsonDocument(o).toJson();
    if (!QDir().mkpath(folder) || !file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(text) != text.size()) {
        if (error) {
            *error = QStringLiteral("não foi possível gravar em %1").arg(folder);
        }
        return {};
    }
    return file.fileName();
}

CbfemExportDialog::CbfemExportDialog(const ExportSource &source, QWidget *parent)
    : QDialog(parent), m_source(source), m_nodes(new QComboBox), m_connections(new QComboBox), m_choice(new QComboBox), m_combinations(new QListWidget)
{
    setWindowTitle(QStringLiteral("CBFEM — o que exportar"));
    auto *layout = new QFormLayout(this);
    QList<int> nodeIds;
    for (const ExportConnection &c : m_source.connections) {
        if (!nodeIds.contains(c.nodeId)) {
            nodeIds.append(c.nodeId);
            m_nodes->addItem(QStringLiteral("Nó %1").arg(c.nodeId), c.nodeId);
        }
    }
    m_choice->addItem(QStringLiteral("Combinações críticas (máximo e mínimo de cada esforço)"));
    m_choice->addItem(QStringLiteral("Todas as combinações"));
    m_choice->addItem(QStringLiteral("Escolhidas"));
    for (const ExportCombination &combination : m_source.combinations) {
        auto *item = new QListWidgetItem(combination.name, m_combinations);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
    }
    m_combinations->setEnabled(false);
    layout->addRow(QStringLiteral("Nó"), m_nodes);
    layout->addRow(QStringLiteral("Ligação"), m_connections);
    layout->addRow(QStringLiteral("Esforços"), m_choice);
    layout->addRow(m_combinations);
    if (!m_source.noResultsReason.isEmpty()) {
        auto *note = new QLabel(QStringLiteral("⊘ Sem esforços: ") + m_source.noResultsReason);
        note->setWordWrap(true);
        layout->addRow(note);
    }
    auto *buttons = new QDialogButtonBox;
    QPushButton *send = buttons->addButton(QStringLiteral("Exportar e abrir"), QDialogButtonBox::AcceptRole);
    QPushButton *without = buttons->addButton(QStringLiteral("Abrir sem exportar"), QDialogButtonBox::ActionRole);
    buttons->addButton(QStringLiteral("Cancelar"), QDialogButtonBox::RejectRole);
    send->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(without, &QPushButton::clicked, this, [this] {
        m_without = true;
        accept();
    });
    layout->addRow(buttons);
    connect(m_nodes, &QComboBox::currentIndexChanged, this, [this] { showConnections(); });
    connect(m_choice, &QComboBox::currentIndexChanged, this, [this](int index) { m_combinations->setEnabled(index == 2); });
    showConnections();
}

void CbfemExportDialog::showConnections()
{
    m_connections->clear();
    m_connections->addItem(QStringLiteral("Todas as ligações do nó"), 0);
    const int node = m_nodes->currentData().toInt();
    for (const ExportConnection &c : m_source.connections) {
        if (c.nodeId == node) {
            m_connections->addItem(QStringLiteral("%1 (barra %2)").arg(c.typeName).arg(c.memberId), c.id);
        }
    }
}

ExportRequest CbfemExportDialog::request() const
{
    static constexpr CombinationChoice kChoices[3] = {CombinationChoice::Critical, CombinationChoice::All, CombinationChoice::Chosen};
    ExportRequest r {m_nodes->currentData().toInt(), m_connections->currentData().toInt(), kChoices[std::max(0, m_choice->currentIndex())], {}};
    for (int i = 0; i < m_combinations->count(); ++i) {
        if (m_combinations->item(i)->checkState() == Qt::Checked) {
            r.chosen.append(m_combinations->item(i)->text());
        }
    }
    return r;
}

namespace {

std::optional<QString> exportToTemp(const ExportSource &source, const ExportRequest &request, QWidget *parent)
{
    QString error;
    const QString path = writeExport(source, request, QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(QStringLiteral("structura-cbfem")), &error);
    if (path.isEmpty()) {
        QMessageBox::warning(parent, QStringLiteral("CBFEM"), error);
        return std::nullopt;
    }
    return path;
}

} // namespace

std::optional<QString> launchExport(const ExportSource &source, int selectedNodeId, QWidget *parent)
{
    if (selectedNodeId > 0) {
        return exportToTemp(source, {selectedNodeId, 0, CombinationChoice::Critical, {}}, parent);   // direto, sem dialogo
    }
    return runExportDialog(source, parent);
}

std::optional<QString> runExportDialog(const ExportSource &source, QWidget *parent)
{
    if (source.connections.isEmpty()) {
        return QString();   // nada a exportar: abre o modulo como antes
    }
    CbfemExportDialog dialog(source, parent);
    if (dialog.exec() != QDialog::Accepted) {
        return std::nullopt;
    }
    if (dialog.openWithoutExporting()) {
        return QString();
    }
    return exportToTemp(source, dialog.request(), parent);
}

} // namespace Structura::Cbfem
