#include "ModelPage.h"

#include "PlateDxf.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QPainter>
#include <QProcess>
#include <QVBoxLayout>

#include <cmath>

namespace Structura::Cbfem {

namespace {

/// Roda o gerador sem shell e devolve a saida; vazio se nao terminar.
QByteArray run(const QString &program, const QStringList &arguments, int *exitCode)
{
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(1000);
        return {};
    }
    if (exitCode) {
        *exitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    }
    return process.readAllStandardOutput();
}

QJsonObject readObject(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) && file.size() < 8 * 1024 * 1024 ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

} // namespace

PlatePreview::PlatePreview(QWidget *parent) : QWidget(parent) { setMinimumSize(320, 220); }

void PlatePreview::setModel(const QJsonObject &model)
{
    m_lines.clear();
    m_circles.clear();
    // pares (codigo, valor) do mesmo DXF que se exporta
    const QStringList text = buildPlateDxf(model).split(QLatin1Char('\n'));
    QString entity;
    double v[4] = {0, 0, 0, 0}, radius = 0.0;
    const auto flush = [&] {
        if (entity == QLatin1String("LINE")) {
            m_lines.append(QLineF(v[0], v[1], v[2], v[3]));
        } else if (entity == QLatin1String("CIRCLE")) {
            m_circles.append(QRectF(v[0] - radius, v[1] - radius, 2 * radius, 2 * radius));
        }
    };
    for (int i = 0; i + 1 < text.size(); i += 2) {
        const int code = text[i].toInt();
        const QString &value = text[i + 1];
        if (code == 0) {
            flush();
            entity = value;
        } else if (code == 10) {
            v[0] = value.toDouble();
        } else if (code == 20) {
            v[1] = value.toDouble();
        } else if (code == 11) {
            v[2] = value.toDouble();
        } else if (code == 21) {
            v[3] = value.toDouble();
        } else if (code == 40) {
            radius = value.toDouble();
        }
    }
    flush();
    update();
}

void PlatePreview::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), Qt::white);
    if (m_lines.isEmpty()) {
        painter.setPen(QColor(0x1b, 0x24, 0x30));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("Sem prévia"));
        return;
    }
    QRectF box(m_lines.front().p1(), QSizeF(0, 0));
    for (const QLineF &line : m_lines) {
        for (const QPointF &p : {line.p1(), line.p2()}) {
            box.setLeft(std::min(box.left(), p.x()));
            box.setRight(std::max(box.right(), p.x()));
            box.setTop(std::min(box.top(), p.y()));
            box.setBottom(std::max(box.bottom(), p.y()));
        }
    }
    const double scale = std::min((width() - 20.0) / std::max(box.width(), 1.0), (height() - 20.0) / std::max(box.height(), 1.0));
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(width() / 2.0, height() / 2.0);
    painter.scale(scale, -scale);   // v para cima
    painter.translate(-box.center());
    QPen pen(QColor(0x0a, 0x6a, 0x9b), 2.0);
    pen.setCosmetic(true);
    painter.setPen(pen);
    painter.drawLines(m_lines);
    for (const QRectF &circle : m_circles) {
        painter.drawEllipse(circle);
    }
}

ModelPage::ModelPage(QWidget *parent)
    : QWidget(parent), m_templates(new QComboBox), m_mode(new QComboBox), m_fields(new QTableWidget(0, 3)),
      m_generate(new QPushButton(QStringLiteral("Gerar modelo"))), m_problems(new QPlainTextEdit), m_preview(new PlatePreview)
{
    auto *layout = new QHBoxLayout(this);
    auto *left = new QVBoxLayout;
    m_mode->addItem(QStringLiteral("Produto (NBR 8800)"), QStringLiteral("product"));
    m_mode->addItem(QStringLiteral("Comparação (EN 1993-1-8)"), QStringLiteral("comparison"));
    m_fields->setHorizontalHeaderLabels({QStringLiteral("Parâmetro"), QStringLiteral("Valor"), QStringLiteral("Unidade")});
    m_fields->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_fields->verticalHeader()->setVisible(false);
    m_problems->setReadOnly(true);
    m_problems->setMaximumHeight(90);
    m_generate->setEnabled(false);
    left->addWidget(m_templates);
    left->addWidget(m_mode);
    left->addWidget(m_fields, 1);
    left->addWidget(m_generate);
    left->addWidget(m_problems);
    layout->addLayout(left, 3);
    layout->addWidget(m_preview, 2);
    connect(m_templates, &QComboBox::currentIndexChanged, this, &ModelPage::showFields);
}

bool ModelPage::setGeneratorExecutable(const QString &path)
{
    m_executable = path;
    m_templates->clear();
    m_generate->setEnabled(false);
    int code = -1;
    const QByteArray out = QFileInfo::exists(path) ? run(path, {QStringLiteral("--describe")}, &code) : QByteArray();
    m_described = code == 0 ? QJsonDocument::fromJson(out).object().value(QLatin1String("templates")).toArray() : QJsonArray();
    if (m_described.isEmpty()) {
        m_problems->setPlainText(QStringLiteral("⊘ Gerador (cbfem_generate) não disponível: não é possível criar modelos aqui."));
        return false;
    }
    m_problems->clear();
    for (const QJsonValue &t : m_described) {
        m_templates->addItem(t.toObject().value(QLatin1String("label")).toString(), t.toObject().value(QLatin1String("id")).toString());
    }
    m_generate->setEnabled(true);
    return true;
}

void ModelPage::showFields(int index)
{
    const QJsonArray fields = index >= 0 && index < m_described.size() ? m_described[index].toObject().value(QLatin1String("fields")).toArray() : QJsonArray();
    m_fields->setRowCount(0);
    m_fields->setRowCount(static_cast<int>(fields.size()));
    for (int row = 0; row < fields.size(); ++row) {
        const QJsonObject f = fields[row].toObject();
        auto *label = new QTableWidgetItem(f.value(QLatin1String("label")).toString());
        label->setData(Qt::UserRole, f.value(QLatin1String("name")).toString());
        label->setFlags(Qt::ItemIsEnabled);
        auto *unit = new QTableWidgetItem(f.value(QLatin1String("unit")).toString());
        unit->setFlags(Qt::ItemIsEnabled);
        m_fields->setItem(row, 0, label);
        m_fields->setItem(row, 1, new QTableWidgetItem);
        m_fields->setItem(row, 2, unit);
    }
}

QString ModelPage::generate(const QString &folder)
{
    QJsonObject parameters;
    QStringList wrong;
    for (int row = 0; row < m_fields->rowCount(); ++row) {
        const QString text = m_fields->item(row, 1)->text().trimmed();
        if (text.isEmpty()) {
            continue;   // o gerador diz o que falta
        }
        bool ok = false;
        const double value = QString(text).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (!ok || !std::isfinite(value)) {
            wrong.append(m_fields->item(row, 0)->text() + QStringLiteral(": não é um número (") + text + QLatin1Char(')'));
            continue;
        }
        parameters.insert(m_fields->item(row, 0)->data(Qt::UserRole).toString(), value);
    }
    if (!wrong.isEmpty()) {
        m_problems->setPlainText(wrong.join(QLatin1Char('\n')));
        return {};
    }
    const QDir dir(folder);
    const QJsonObject request {{"template", m_templates->currentData().toString()}, {"mode", m_mode->currentData().toString()}, {"parameters", parameters}};
    QFile out(dir.filePath(QStringLiteral("request.json")));
    if (!dir.mkpath(QStringLiteral(".")) || !out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QJsonDocument(request).toJson(QJsonDocument::Compact)) < 0) {
        m_problems->setPlainText(QStringLiteral("⊘ não foi possível gravar na pasta escolhida"));
        return {};
    }
    out.close();
    QFile::remove(dir.filePath(QStringLiteral("input.json")));
    QFile::remove(dir.filePath(QStringLiteral("problems.json")));
    int code = -1;
    run(m_executable, {QDir::toNativeSeparators(folder)}, &code);
    const QString input = dir.filePath(QStringLiteral("input.json"));
    if (code != 0 || !QFileInfo::exists(input)) {
        QStringList problems;
        for (const QJsonValue &p : readObject(dir.filePath(QStringLiteral("problems.json"))).value(QLatin1String("problems")).toArray()) {
            problems.append(p.toString());
        }
        m_problems->setPlainText(problems.isEmpty() ? QStringLiteral("⊘ o gerador não respondeu") : problems.join(QLatin1Char('\n')));
        return {};
    }
    m_problems->clear();
    m_preview->setModel(readObject(input));
    emit generated(input);
    return input;
}

} // namespace Structura::Cbfem
