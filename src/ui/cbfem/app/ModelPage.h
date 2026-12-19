#pragma once
// Aba Modelo (Adendo 11, C2-c): escolhe um modelo parametrizado, informa os parametros, gera o input.json pelo cbfem_generate
// (processo separado) e mostra a previa 2D das chapas. Nada e preenchido por conta propria: campo vazio nao e enviado.
#include <QComboBox>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

#include <optional>

namespace Structura::Cbfem {

/// Previa 2D: desenha as mesmas linhas e circulos do DXF das chapas.
class PlatePreview final : public QWidget
{
public:
    explicit PlatePreview(QWidget *parent = nullptr);
    void setModel(const QJsonObject &model);
    [[nodiscard]] int lineCount() const { return static_cast<int>(m_lines.size()); }
    [[nodiscard]] int circleCount() const { return static_cast<int>(m_circles.size()); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QList<QLineF> m_lines;
    QList<QRectF> m_circles;
};

class ModelPage final : public QWidget
{
    Q_OBJECT
public:
    explicit ModelPage(QWidget *parent = nullptr);

    /// Le os modelos e campos do gerador (--describe). Falso, com o motivo, se nao puder.
    bool setGeneratorExecutable(const QString &path);
    [[nodiscard]] bool hasGenerator() const;
    /// Lista de modelos no formato do --describe (usada pela leitura do gerador e pelos testes).
    void setTemplates(const QJsonArray &described);
    /// Preenche, com o que o projeto informa sobre o no (`source`) na combinacao dada, os campos do modelo escolhido. Nada e suposto:
    /// campo sem dado no projeto fica vazio. So escreve em campo vazio ou preenchido antes por esta funcao.
    void setNodeData(const QJsonObject &source, const QString &combination);
    /// Ligacao escolhida (source.options): seleciona o modelo de calculo correspondente e preenche com os valores dela. Sem modelo
    /// correspondente, o calculo fica bloqueado com o motivo.
    void setOption(const QJsonObject &option);
    /// Duas ou mais ligacoes no no (ou tala de alma / no automatico): gera o modelo 3D completo do no via NodeBuilder.
    void setWholeNode(int connections, const QJsonArray &options = {});
    /// Ligacao em branco: mostra apenas as barras que chegam ao no para modelagem do zero.
    void setBlankNode();
    /// Copia fy e fu do aco da barra para a chapa (acao explicita do usuario: a chapa nao esta no projeto).
    bool useMemberSteel();
    /// Grava <folder>/request.json, roda o gerador e le input.json ou problems.json. Devolve o caminho do input.json; vazio se nao gerou.
    QString generate(const QString &folder);

    [[nodiscard]] QComboBox *templates() const { return m_templates; }
    [[nodiscard]] QComboBox *mode() const { return m_mode; }
    [[nodiscard]] QComboBox *analysisType() const { return m_analysisType; }
    [[nodiscard]] QTableWidget *fields() const { return m_fields; }
    [[nodiscard]] QPushButton *generateButton() const { return m_generate; }
    [[nodiscard]] QString problems() const { return m_problems->toPlainText(); }
    [[nodiscard]] PlatePreview *preview() const { return m_preview; }
    void showModel(const QJsonObject &model) { m_preview->setModel(model); }

signals:
    void generated(const QString &inputPath);

private:
    void showFields(int index);

    void prefill();

    QString m_executable;
    QJsonObject m_source;
    QString m_combination;
    QJsonObject m_option;
    QJsonArray m_nodeOptions;
    bool m_wholeNodeMode {false};
    std::optional<double> m_plateFy, m_plateFu;
    QJsonArray m_described;
    QComboBox *m_templates, *m_mode, *m_analysisType;
    QTableWidget *m_fields;
    QPushButton *m_generate;
    QPlainTextEdit *m_problems;
    PlatePreview *m_preview;
};

} // namespace Structura::Cbfem
