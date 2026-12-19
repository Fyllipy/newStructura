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
QByteArray run(const QString &program, const QStringList &arguments, int *exitCode, QByteArray *stderrOut = nullptr)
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
    if (stderrOut) {
        *stderrOut = process.readAllStandardError();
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
    : QWidget(parent), m_templates(new QComboBox), m_mode(new QComboBox), m_analysisType(new QComboBox), m_fields(new QTableWidget(0, 3)),
      m_generate(new QPushButton(QStringLiteral("Gerar modelo"))), m_problems(new QPlainTextEdit), m_preview(new PlatePreview)
{
    auto *layout = new QVBoxLayout(this);
    auto *left = layout;
    m_mode->addItem(QStringLiteral("Produto (NBR 8800)"), QStringLiteral("product"));
    m_mode->addItem(QStringLiteral("Comparação (EN 1993-1-8)"), QStringLiteral("comparison"));
    m_analysisType->addItem(QStringLiteral("DR — Capacidade limite"), false);
    m_analysisType->addItem(QStringLiteral("EPS — Tensão/deformação na carga"), true);
    m_fields->setHorizontalHeaderLabels({QStringLiteral("Parâmetro"), QStringLiteral("Valor"), QStringLiteral("Unidade")});
    m_fields->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_fields->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_fields->setColumnWidth(1, 90);
    m_fields->setMinimumHeight(320);
    m_fields->setWordWrap(true);
    m_fields->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_problems->setVisible(false);   // so aparece quando ha o que dizer
    connect(m_problems, &QPlainTextEdit::textChanged, this, [this] { m_problems->setVisible(!m_problems->toPlainText().isEmpty()); });
    m_fields->verticalHeader()->setVisible(false);
    m_problems->setReadOnly(true);
    m_problems->setMaximumHeight(90);
    m_generate->setEnabled(false);
    left->addWidget(m_templates);
    left->addWidget(m_mode);
    left->addWidget(m_analysisType);
    left->addWidget(m_fields, 1);
    left->addWidget(m_generate);
    left->addWidget(m_problems);
    m_preview->setMinimumHeight(150);
    layout->addWidget(m_preview);
    connect(m_templates, &QComboBox::currentIndexChanged, this, &ModelPage::showFields);
}

bool ModelPage::hasGenerator() const
{
    return !m_executable.isEmpty() && QFileInfo::exists(m_executable);
}

bool ModelPage::setGeneratorExecutable(const QString &path)
{
    m_executable = path;
    m_templates->clear();
    m_generate->setEnabled(false);
    int code = -1;
    const QByteArray out = QFileInfo::exists(path) ? run(path, {QStringLiteral("--describe")}, &code) : QByteArray();
    const QJsonArray described = code == 0 ? QJsonDocument::fromJson(out).object().value(QLatin1String("templates")).toArray() : QJsonArray();
    if (described.isEmpty()) {
        m_described = {};
        m_problems->setPlainText(QStringLiteral("⊘ Gerador (cbfem_generate) não disponível: não é possível criar modelos aqui."));
        return false;
    }
    m_problems->clear();
    setTemplates(described);
    return true;
}

void ModelPage::showFields(int index)
{
    m_fields->setVisible(true);
    m_generate->setEnabled(true);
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
    prefill();
}

namespace {

/// Barra principal do modelo: pilar (vertical), viga (horizontal) ou diagonal. Vazio se o no nao tem barra nesse papel.
QJsonObject mainMember(const QJsonObject &source, const QString &templateId)
{
    const bool column = templateId == QLatin1String("columnbase") || templateId == QLatin1String("baseplate");
    const bool diagonal = templateId == QLatin1String("gusset");
    QJsonObject best;
    double depth = -1.0;
    for (const QJsonValue &v : source.value(QLatin1String("members")).toArray()) {
        const QJsonObject m = v.toObject();
        const QJsonArray direction = m.value(QLatin1String("direction")).toArray();
        if (direction.size() != 3) {
            continue;
        }
        const double vertical = std::abs(direction[2].toDouble());
        const bool fits = column ? vertical >= 0.7 : diagonal ? vertical > 0.3 && vertical < 0.7 : vertical <= 0.3;
        const double d = m.value(QLatin1String("geometry")).toObject().value(QLatin1String("d")).toDouble();
        if (fits && d > depth) {
            best = m;
            depth = d;
        }
    }
    return best;
}

/// Esforcos internos da barra na combinacao (N positivo = tracao): a analise da a acao sobre a barra; na ponta I troca o sinal.
QJsonObject internalForces(const QJsonObject &source, const QString &combination, int memberId)
{
    for (const QJsonValue &v : source.value(QLatin1String("loadCases")).toArray()) {
        if (v.toObject().value(QLatin1String("combination")).toString() != combination) {
            continue;
        }
        for (const QJsonValue &e : v.toObject().value(QLatin1String("members")).toArray()) {
            QJsonObject m = e.toObject();
            if (m.value(QLatin1String("memberId")).toInt() == memberId) {
                const double sign = m.value(QLatin1String("end")).toString() == QLatin1String("I") ? -1.0 : 1.0;
                for (const char *key : {"N", "Vy", "Vz", "T", "My", "Mz"}) {
                    m.insert(QLatin1String(key), sign * m.value(QLatin1String(key)).toDouble() + 0.0);
                }
                return m;
            }
        }
    }
    return {};
}

} // namespace

void ModelPage::setTemplates(const QJsonArray &described)
{
    m_described = described;
    m_templates->clear();
    for (const QJsonValue &t : m_described) {
        m_templates->addItem(t.toObject().value(QLatin1String("label")).toString(), t.toObject().value(QLatin1String("id")).toString());
    }
    m_generate->setEnabled(!m_described.isEmpty());
}

namespace {
/// Modelo de calculo que corresponde a tipologia base do Structura; vazio = o modulo ainda nao calcula essa tipologia.
QString templateFor(int baseType)
{
    switch (baseType) {
    case 1: return QStringLiteral("doubleangle");
    case 2: return QStringLiteral("gusset");
    case 3: return QStringLiteral("splice");
    case 4: return QStringLiteral("columnbase");
    case 7: return QStringLiteral("endplate");
    default: return {};
    }
}

/// Parametros do modelo que a ligacao do Structura informa; o resto fica vazio.
void fromConnection(const QString &id, const QJsonObject &v, QHash<QString, double> &known)
{
    const auto take = [&](const char *field, const char *key, double factor = 1.0) {
        if (v.value(QLatin1String(key)).toDouble() > 0.0) {
            known.insert(QLatin1String(field), v.value(QLatin1String(key)).toDouble() * factor);
        }
    };
    const auto bolts = [&](const char *diameter, const char *ultimate) {
        take("boltDiameter", diameter);
        take("boltUltimate", ultimate);
        const double db = v.value(QLatin1String(diameter)).toDouble();
        if (db > 0.0) {
            known.insert(QStringLiteral("holeDiameter"), db + (db <= 24.0 ? 1.5 : 3.0));   // furo padrao, NBR 8800 Tabela 14
            known.insert(QStringLiteral("boltEffectiveArea"), std::round(0.75 * 3.14159265358979 * db * db / 4.0 * 10.0) / 10.0);
        }
    };
    constexpr double kThroat = 0.7071067811865;   // garganta = perna x cos 45
    if (id == QLatin1String("endplate")) {
        take("plateThickness", "plateT"), take("plateWidth", "plateW"), take("gauge", "gauge"), take("beamWebThickness", "tw");
        take("fy", "plateFy"), take("fu", "plateFu"), take("weldThroat", "weldW", kThroat), take("weldStrength", "weldFw");
        bolts("db", "boltFub");
    } else if (id == QLatin1String("doubleangle")) {
        take("thickness", "angleT"), take("webThickness", "webT"), take("boltCount", "rows"), take("boltPitch", "pitch"), take("boltEdge", "edgeV");
        take("boltGauge", "gaugeWeb"), take("fy", "angleFy"), take("fu", "angleFu");
        if (v.contains(QLatin1String("rows"))) {
            known.insert(QStringLiteral("legLength"), (v["rows"].toDouble() - 1.0) * v["pitch"].toDouble() + 2.0 * v["edgeV"].toDouble());
            known.insert(QStringLiteral("legWidth"), v["gaugeWeb"].toDouble() + v["webEnd"].toDouble());
        }
        bolts("db", "boltFub");
    } else if (id == QLatin1String("splice")) {
        take("thickness", "opT"), take("plateWidth", "opW"), take("boltCount", "fLines"), take("boltPitch", "fGauge"), take("fy", "plateFy"), take("fu", "plateFu");
        bolts("db", "boltFub");
    } else if (id == QLatin1String("gusset")) {
        take("gussetThickness", "gT"), take("gussetWidth", "gWidth"), take("weldThroat", "weldLeg", kThroat), take("weldStrength", "weldFw");
        take("fy", "gFy"), take("fu", "gFu");
    } else if (id == QLatin1String("columnbase")) {
        take("plateThickness", "plateT"), take("fy", "plateFy"), take("fu", "plateFu"), take("weldThroat", "weldLeg", kThroat), take("weldStrength", "weldFw");
        bolts("anchorD", "anchorFub");
    }
}
} // namespace

void ModelPage::setOption(const QJsonObject &option)
{
    m_option = option;
    m_wholeNodeMode = false;
    m_nodeOptions = {};
    const int baseType = option.value(QLatin1String("baseType")).toInt(-1);
    const int index = option.isEmpty() ? -1 : m_templates->findData(templateFor(baseType));
    if (index >= 0) {
        m_templates->setCurrentIndex(index);
        m_generate->setEnabled(true);
        m_fields->setVisible(true);
        m_templates->setVisible(true);
        m_mode->setVisible(true);
        m_analysisType->setVisible(true);
        prefill();
        m_problems->setPlainText(QStringLiteral("Atenção: o cálculo usa o modelo simplificado \"%1\", não a ligação inteira mostrada na vista.").arg(m_templates->currentText()));
    } else if (!option.isEmpty()) {
        m_generate->setEnabled(false);
        m_fields->setVisible(false);   // os campos sao de outra tipologia
        m_templates->setVisible(false);
        m_mode->setVisible(false);
        m_analysisType->setVisible(false);
        m_problems->setPlainText(QStringLiteral("O CBFEM ainda não calcula \"%1\". A vista mostra a ligação como o Structura a descreve.")
                                     .arg(option.value(QLatin1String("typeName")).toString()));
    }
    m_problems->setVisible(!m_problems->toPlainText().isEmpty());
}

void ModelPage::setWholeNode(int connections, const QJsonArray &options)
{
    m_option = {};
    m_nodeOptions = options;
    m_fields->setVisible(false);
    m_templates->setVisible(false);

    const auto isSupportedBaseType = [](int baseType) {
        return baseType == 0 || baseType == 1 || baseType == 2 || baseType == 3 || baseType == 4 || baseType == 7 || baseType == 100;
    };

    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    QHash<int, QList<QJsonObject>> optionsByMember;
    for (const QJsonValue &ov : options) {
        const QJsonObject o = ov.toObject();
        if (o.contains(QLatin1String("memberId"))) {
            optionsByMember[o.value(QLatin1String("memberId")).toInt()].append(o);
        }
    }

    // Identifica barra de apoio: campo explicito "bearing": true no source, ou heuristica (sem ligacao > vertical > maior altura)
    int bearingId = -1;
    for (const QJsonValue &mv : members) {
        const QJsonObject m = mv.toObject();
        if (m.value(QLatin1String("bearing")).toBool(false)) {
            bearingId = m.value(QLatin1String("memberId")).toInt();
            break;
        }
    }
    if (bearingId < 0) {
        double bestScore = -1e300;
        for (const QJsonValue &mv : members) {
            const QJsonObject m = mv.toObject();
            const int mid = m.value(QLatin1String("memberId")).toInt();
            const QJsonArray dir = m.value(QLatin1String("direction")).toArray();
            double vertical = 0.0;
            if (dir.size() == 3) {
                const double nx = dir[0].toDouble(), ny = dir[1].toDouble(), nz = dir[2].toDouble();
                const double norm = std::sqrt(nx * nx + ny * ny + nz * nz);
                vertical = norm > 1e-9 ? std::abs(nz) / norm : 0.0;
            }
            const QJsonObject g = m.value(QLatin1String("geometry")).toObject();
            const double d = g.value(QLatin1String("d")).toDouble() > 0.0
                                 ? g.value(QLatin1String("d")).toDouble()
                                 : (g.value(QLatin1String("h")).toDouble() > 0.0 ? g.value(QLatin1String("h")).toDouble() : 200.0);
            const bool isConnected = optionsByMember.contains(mid);
            const double score = (isConnected ? 0.0 : 10000.0) + (vertical > 0.7 ? 5000.0 : 0.0) + d;
            if (score > bestScore) {
                bestScore = score;
                bearingId = mid;
            }
        }
    }

    QStringList reasons;
    if (members.isEmpty() || bearingId < 0) {
        reasons.append(QStringLiteral("sem barra de apoio no nó"));
    } else {
        int arrivingCount = 0;
        for (const QJsonValue &mv : members) {
            const int mid = mv.toObject().value(QLatin1String("memberId")).toInt();
            if (mid == bearingId) {
                continue;
            }
            ++arrivingCount;
            const QList<QJsonObject> barOps = optionsByMember.value(mid);
            if (barOps.isEmpty()) {
                reasons.append(QStringLiteral("barra %1: sem operação").arg(mid));
                continue;
            }
            int supportedCount = 0;
            for (const QJsonObject &op : barOps) {
                const int bt = op.value(QLatin1String("baseType")).toInt(op.value(QLatin1String("type")).toInt(-1));
                if (isSupportedBaseType(bt)) {
                    ++supportedCount;
                } else {
                    const QString typeName = op.value(QLatin1String("typeName")).toString();
                    reasons.append(typeName.isEmpty()
                                       ? QStringLiteral("barra %1: tipologia ainda sem cálculo").arg(mid)
                                       : QStringLiteral("barra %1: tipologia ainda sem cálculo (%2)").arg(mid).arg(typeName));
                }
            }
            if (supportedCount == 0 && reasons.isEmpty()) {
                reasons.append(QStringLiteral("barra %1: tipologia ainda sem cálculo").arg(mid));
            }
        }
        if (arrivingCount == 0) {
            bool hasBasePlate = false;
            for (const QJsonObject &op : optionsByMember.value(bearingId)) {
                const int bt = op.value(QLatin1String("baseType")).toInt(op.value(QLatin1String("type")).toInt(-1));
                if (bt == 4) {
                    hasBasePlate = true;
                } else if (!isSupportedBaseType(bt)) {
                    reasons.append(QStringLiteral("barra %1: tipologia ainda sem cálculo").arg(bearingId));
                }
            }
            if (!hasBasePlate) {
                reasons.append(QStringLiteral("sem barra chegando na barra de apoio"));
            }
        }
    }

    m_wholeNodeMode = reasons.isEmpty();
    m_mode->setVisible(m_wholeNodeMode);
    m_analysisType->setVisible(m_wholeNodeMode);
    m_generate->setEnabled(m_wholeNodeMode);
    if (m_wholeNodeMode) {
        m_problems->setPlainText(QStringLiteral("Nó inteiro automático (apoio: barra %1 · %2 operação(ões)): clique em \"Gerar modelo\" para montar o modelo 3D completo.")
                                     .arg(bearingId)
                                     .arg(connections > 0 ? connections : static_cast<int>(options.size())));
    } else {
        m_problems->setPlainText(QStringLiteral("Nó inteiro indisponível:\n") + reasons.join(QLatin1Char('\n')));
    }
    m_problems->setVisible(true);
}

void ModelPage::setBlankNode()
{
    m_option = {};
    m_nodeOptions = {};
    m_wholeNodeMode = false;
    m_fields->setVisible(false);
    m_templates->setVisible(false);
    m_mode->setVisible(true);
    m_analysisType->setVisible(true);
    m_generate->setEnabled(false);
    m_problems->setPlainText(QStringLiteral("Ligação em branco: apenas as barras que chegam ao nó. Escolha uma tipologia no cardápio ou adicione operações de fabricação para modelar do zero."));
    m_problems->setVisible(true);
}

void ModelPage::setNodeData(const QJsonObject &source, const QString &combination)
{
    if (source != m_source) {
        m_option = {};
        m_nodeOptions = {};
        m_wholeNodeMode = false;
        m_plateFy.reset();
        m_plateFu.reset();
        m_generate->setEnabled(true);
        m_fields->setVisible(true);
        m_templates->setVisible(true);
        m_mode->setVisible(true);
        m_analysisType->setVisible(true);
    }
    m_source = source;
    m_combination = combination;
    prefill();
}

void ModelPage::prefill()
{
    const QString id = m_templates->currentData().toString();
    QJsonObject member = id == QLatin1String("tstub") ? QJsonObject() : mainMember(m_source, id);
    const bool chosen = !m_option.isEmpty() && templateFor(m_option.value(QLatin1String("baseType")).toInt()) == id;
    if (chosen) {   // a barra da ligacao escolhida prevalece sobre a escolha pela inclinacao
        for (const QJsonValue &v : m_source.value(QLatin1String("members")).toArray()) {
            if (v.toObject().value(QLatin1String("memberId")).toInt() == m_option.value(QLatin1String("memberId")).toInt()) {
                member = v.toObject();
            }
        }
    }
    const QJsonObject any = member.isEmpty() ? m_source.value(QLatin1String("members")).toArray().first().toObject() : member;
    const QJsonObject forces = member.isEmpty() ? QJsonObject() : internalForces(m_source, m_combination, member.value(QLatin1String("memberId")).toInt());
    const QJsonObject g = member.value(QLatin1String("geometry")).toObject();

    QHash<QString, double> known;
    const auto take = [&known](const char *field, const QJsonObject &from, const char *key, bool magnitude = false) {
        const QJsonValue v = from.value(QLatin1String(key));
        if (v.isDouble()) {
            known.insert(QLatin1String(field), magnitude ? std::abs(v.toDouble()) : v.toDouble());
        }
    };
    take("E", any, "E");
    take("nu", any, "nu");
    if (id == QLatin1String("columnbase")) {
        take("columnDepth", g, "d");
        take("columnFlangeWidth", g, "bf");
        take("columnFlangeThickness", g, "tf");
        take("columnWebThickness", g, "tw");
        take("axialForce", forces, "N");
        take("moment", forces, "Mz", true);   // momento no plano da alma = Mz do referencial das barras
    } else if (id == QLatin1String("baseplate")) {
        take("axialForce", forces, "N");
    } else if (id == QLatin1String("endplate")) {
        take("beamWebThickness", g, "tw");
    } else if (id == QLatin1String("doubleangle")) {
        take("webThickness", g, "tw");
        take("shear", forces, "Vy", true);
    } else if (id == QLatin1String("gusset") || id == QLatin1String("splice")) {
        take("force", forces, "N", true);
    }

    if (chosen) {
        fromConnection(id, m_option.value(QLatin1String("values")).toObject(), known);
    }

    for (int row = 0; row < m_fields->rowCount(); ++row) {
        const QString name = m_fields->item(row, 0)->data(Qt::UserRole).toString();
        QTableWidgetItem *value = m_fields->item(row, 1);
        const bool automatic = value->data(Qt::UserRole).toString() == value->text() && !value->text().isEmpty();
        if (!automatic && !value->text().isEmpty()) {
            continue;   // o que o usuario digitou fica
        }
        const QString text = known.contains(name) ? QString::number(known.value(name), 'g', 12) : QString();
        value->setData(Qt::UserRole, text);
        value->setText(text);
        value->setToolTip(text.isEmpty() ? QString() : QStringLiteral("do Structura (barra %1)").arg(any.value(QLatin1String("memberId")).toInt()));
        value->setBackground(text.isEmpty() ? QBrush() : QBrush(QColor(0xdc, 0xec, 0xf7)));
    }
}

bool ModelPage::useMemberSteel()
{
    if (m_wholeNodeMode || m_fields->isHidden()) {
        const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
        QJsonObject chosen;
        for (const QJsonValue &mv : members) {
            const QJsonObject m = mv.toObject();
            if (m.value(QLatin1String("fy")).toDouble() > 0.0) {
                chosen = m;
                if (!m.value(QLatin1String("bearing")).toBool(false)) {
                    break;
                }
            }
        }
        if (chosen.isEmpty()) {
            return false;
        }
        m_plateFy = chosen.value(QLatin1String("fy")).toDouble();
        if (chosen.value(QLatin1String("fu")).toDouble() > 0.0) {
            m_plateFu = chosen.value(QLatin1String("fu")).toDouble();
        } else {
            m_plateFu.reset();
        }
        return true;
    }
    const QJsonObject member = mainMember(m_source, m_templates->currentData().toString());
    const QJsonObject any = member.isEmpty() ? m_source.value(QLatin1String("members")).toArray().first().toObject() : member;
    bool used = false;
    for (int row = 0; row < m_fields->rowCount(); ++row) {
        const QString name = m_fields->item(row, 0)->data(Qt::UserRole).toString();
        if ((name == QLatin1String("fy") || name == QLatin1String("fu")) && any.value(name).isDouble()) {
            m_fields->item(row, 1)->setText(QString::number(any.value(name).toDouble(), 'g', 12));
            used = true;
        }
    }
    return used;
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
    const bool eps = m_analysisType->currentData().toBool();
    QJsonObject request;
    if (m_wholeNodeMode) {
        // Remove malhas 3D de exibicao (mesh) e opcoes duplicadas de source para manter request.json enxuto
        QJsonObject sourceSlim = m_source;
        sourceSlim.remove(QLatin1String("options"));
        QJsonArray optionsSlim;
        for (const QJsonValue &ov : m_nodeOptions) {
            QJsonObject o = ov.toObject();
            o.remove(QLatin1String("mesh"));
            optionsSlim.append(o);
        }
        QJsonObject nodeParams;
        if (m_plateFy && *m_plateFy > 0.0) {
            nodeParams.insert(QLatin1String("plateFy"), *m_plateFy);
        }
        if (m_plateFu && *m_plateFu > 0.0) {
            nodeParams.insert(QLatin1String("plateFu"), *m_plateFu);
        }
        request = QJsonObject {{"template", QStringLiteral("node")}, {"mode", m_mode->currentData().toString()},
                               {"stopAtUnitLoad", eps}, {"parameters", nodeParams}, {"source", sourceSlim},
                               {"options", optionsSlim}, {"combination", m_combination}};
    } else {
        request = QJsonObject {{"template", m_templates->currentData().toString()}, {"mode", m_mode->currentData().toString()},
                               {"stopAtUnitLoad", eps}, {"parameters", parameters}};
    }
    QFile out(dir.filePath(QStringLiteral("request.json")));
    if (!dir.mkpath(QStringLiteral(".")) || !out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QJsonDocument(request).toJson(QJsonDocument::Compact)) < 0) {
        m_problems->setPlainText(QStringLiteral("⊘ não foi possível gravar na pasta escolhida"));
        return {};
    }
    out.close();
    QFile::remove(dir.filePath(QStringLiteral("input.json")));
    QFile::remove(dir.filePath(QStringLiteral("problems.json")));
    int code = -1;
    QByteArray stderrOut;
    run(m_executable, {QDir::toNativeSeparators(folder)}, &code, &stderrOut);
    const QString input = dir.filePath(QStringLiteral("input.json"));
    if (code != 0 || !QFileInfo::exists(input)) {
        QStringList problems;
        for (const QJsonValue &p : readObject(dir.filePath(QStringLiteral("problems.json"))).value(QLatin1String("problems")).toArray()) {
            problems.append(p.toString());
        }
        const QString errText = QString::fromUtf8(stderrOut).trimmed();
        m_problems->setPlainText(!problems.isEmpty() ? problems.join(QLatin1Char('\n'))
                                 : !errText.isEmpty() ? QStringLiteral("⊘ gerador: ") + errText
                                                      : QStringLiteral("⊘ o gerador não respondeu"));
        return {};
    }
    if (m_wholeNodeMode) {
        m_problems->setPlainText(QStringLiteral("Nó inteiro automático: modelo 3D pronto para calcular."));
        m_problems->setVisible(true);
    } else {
        m_problems->clear();
    }
    m_preview->setModel(readObject(input));
    emit generated(input);
    return input;
}

} // namespace Structura::Cbfem
