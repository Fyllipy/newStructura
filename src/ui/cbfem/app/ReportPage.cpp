#include "ReportPage.h"

#include "CbfemMomentRotationWidget.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QPageSize>
#include <QPdfWriter>
#include <QProcess>
#include <QRegularExpression>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>

#include <memory>

namespace Structura::Cbfem {

namespace {

const char *const kChart = "grafico-rigidez";

} // namespace

ReportPage::ReportPage(QWidget *parent) : QWidget(parent), m_preview(new QTextBrowser), m_pdf(new QPushButton(QStringLiteral("Exportar PDF…")))
{
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_preview, 1);
    layout->addWidget(m_pdf);
    m_preview->setOpenLinks(false);   // o memorial vem de arquivo: nada de abrir enderecos
    m_pdf->setEnabled(false);
    connect(m_pdf, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exportar PDF"), {}, QStringLiteral("PDF (*.pdf)"));
        if (!path.isEmpty()) {
            m_pdf->setText(exportPdf(path) ? QStringLiteral("PDF gravado. Exportar outro…") : QStringLiteral("⊘ não foi possível gravar. Tentar de novo…"));
        }
    });
}

bool ReportPage::load(const QString &folder, const std::optional<RigidityData> &rigidity)
{
    m_pdf->setEnabled(false);
    m_pdf->setText(QStringLiteral("Exportar PDF…"));
    const QString file = QDir(folder).filePath(QStringLiteral("memorial.html"));
    if (!QFileInfo::exists(file) && QFileInfo::exists(m_executable)) {
        QProcess process;
        process.start(m_executable, {QDir::toNativeSeparators(folder)});   // sem shell
        if (!process.waitForFinished(30000)) {
            process.kill();
        }
    }
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly) || in.size() > 8 * 1024 * 1024) {
        m_preview->setPlainText(QStringLiteral("⊘ Sem memorial nesta pasta (memorial.html não encontrado e não foi possível gerá-lo)."));
        return false;
    }
    QString html = QString::fromUtf8(in.readAll());
    // o QTextDocument nao desenha SVG em linha: o grafico entra como imagem
    const bool chart = rigidity.has_value() && rigidity->points.size() >= 2;
    static const QRegularExpression svg(QStringLiteral("<svg\\b.*?</svg>"), QRegularExpression::DotMatchesEverythingOption);
    html.replace(svg, chart ? QStringLiteral("<img src=\"%1\" width=\"600\">").arg(QLatin1String(kChart)) : QStringLiteral("<p>⊘ gráfico não disponível</p>"));
    auto *document = new QTextDocument(m_preview);
    if (chart) {
        CbfemMomentRotationWidget widget;
        widget.resize(600, 320);
        widget.setRigidity(rigidity);
        QImage image(1200, 640, QImage::Format_ARGB32);
        image.setDevicePixelRatio(2.0);
        image.fill(Qt::white);
        widget.render(&image);
        document->addResource(QTextDocument::ImageResource, QUrl(QLatin1String(kChart)), image);
    }
    document->setHtml(html);
    m_preview->setDocument(document);   // o anterior, filho do editor, e apagado pelo proprio Qt
    m_pdf->setEnabled(true);
    return true;
}

bool ReportPage::exportPdf(const QString &path) const
{
    if (!m_pdf->isEnabled()) {
        return false;
    }
    {
        QFile probe(path);   // QPdfWriter nao informa falha de gravacao
        if (!probe.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return false;
        }
    }
    QPdfWriter writer(path);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(96);
    const std::unique_ptr<QTextDocument> copy(m_preview->document()->clone());
    // o clone nao leva os recursos acrescentados
    const QVariant image = m_preview->document()->resource(QTextDocument::ImageResource, QUrl(QLatin1String(kChart)));
    if (image.isValid()) {
        copy->addResource(QTextDocument::ImageResource, QUrl(QLatin1String(kChart)), image);
    }
    copy->print(&writer);
    return QFileInfo(path).size() > 0;
}

} // namespace Structura::Cbfem
