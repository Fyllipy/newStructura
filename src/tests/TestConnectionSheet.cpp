// C4 (Proposta C): ficha da ligacao. Leitura com as 5 abas, edicao com rascunho/Aplicar/Reverter/Desfazer, campos do modelo travados, validacao ao vivo e a regra
// para mudanca do modelo durante a edicao (bloqueia Aplicar; nenhuma gravacao silenciosa).
#include "app/services/ConnectionHistoryService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/ConnectionCatalog.h"
#include "app/services/MaterialLibrary.h"
#include "app/services/ConnectionRequiredKeys.h"
#include "ui/ConnectionChecksTable.h"
#include "design/BasePlate.h"
#include "design/EndPlateConnection.h"
#include "design/jointengine/RequiredBehavior.h"
#include "ui/ConnectionPreview.h"
#include "ui/MechanicalCurveWidget.h"
#include "ui/ConnectionSheet.h"
#include "ui/WorkSplitter.h"
#include "ui/TypologySelectionDialog.h"
#include "ui/Theme.h"
#include "app/services/TypologyCapabilityService.h"
#include "design/TubularNbr16239.h"

#include <QApplication>
#include <QSettings>
#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QAbstractScrollArea>
#include <QScrollBar>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QMessageBox>
#include <QTimer>
#include <QTextStream>
#include <QFile>
#include <QFrame>
#include <QHeaderView>
#include <QClipboard>
#include <QPushButton>
#include <QLabel>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTabWidget>
#include <QUndoCommand>
#include <QUndoStack>
#include <QRegularExpression>
#include <QTextEdit>
#include <QDir>
#include <QtTest/QtTest>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using Structura::UI::ConnectionSheet;

namespace {

ConnectionService::BeamInfo ipe300()
{
    ConnectionService::BeamInfo b;
    b.fy = 250.0;
    b.fu = 400.0;
    b.name = "IPE300";
    b.family = "W Laminado";
    b.geometry = {{"d", 300.0}, {"bf", 150.0}, {"tw", 7.1}, {"tf", 10.7}};
    b.depth = 300.0;
    b.bf = 150.0;
    b.tw = 7.1;
    b.tf = 10.7;
    return b;
}

struct Model {
    QString columnSection {QStringLiteral("HE260")};
    QVector<NodeConnection> sameNode;
    NodeConnection stored;
    int applyCount {0};
    NodeConnection lastApplied;

    static ConnectionService::MemberLookup lookup()
    {
        return [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId == 14) {
                return ipe300();
            }
            if (memberId != 9) {
                return std::nullopt;
            }
            auto b = ipe300();
            b.name = "HE260";
            b.geometry = {{"d", 260.0}, {"bf", 146.0}, {"tw", 7.6}, {"tf", 12.7}, {"r", 10.0}};
            b.depth = 260.0;
            b.bf = 146.0;
            b.tw = 7.6;
            b.tf = 12.7;
            return b;
        };
    }

    ConnectionSheet::Callbacks callbacks()
    {
        ConnectionSheet::Callbacks cb;
        cb.forces = [](const NodeConnection &) {
            ConnectionService::Forces f;
            f.shear = 20.0e3;
            f.moment = 20.0e6;
            return std::optional<ConnectionService::Forces>(f);
        };
        cb.modelMember = lookup();
        cb.stateInputs = [this](const NodeConnection &) {
            StateInputs in;
            in.context.lookup = lookup();
            MemberStamp stamp;
            stamp.memberId = 9;
            stamp.section = columnSection;
            in.context.members = {stamp};
            in.context.sameNode = sameNode;
            in.youngMPa = 200000.0;
            return in;
        };
        cb.apply = [this](const NodeConnection &c) {
            ++applyCount;
            lastApplied = c;
            stored = c;
        };
        cb.reload = [this](int) { return std::optional<NodeConnection>(stored); };
        return cb;
    }
};

NodeConnection endPlate()
{
    NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
    c.id = 7;
    c.nodeId = 10;
    c.memberId = 14;
    c.values["tRows"] = 1.0;
    for (const auto &kv : std::vector<std::pair<QString, double>> {{"supMember", 9.0}, {"supType", 1.0}, {"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}}) {
        c.values[kv.first] = kv.second;
    }
    return c;
}

} // namespace

class TestConnectionSheet : public QObject
{
    Q_OBJECT

private slots:
    void readModeHasTheFiveTabsAndTheSharedInformation()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        QCOMPARE(sheet.tabTitles(), (QStringList {QStringLiteral("Visão geral"), QStringLiteral("Geometria"), QStringLiteral("Resposta mecânica"), QStringLiteral("Verificações"), QStringLiteral("Classificação"), QStringLiteral("Histórico")}));
        QVERIFY(!sheet.isEditing());
        const QString overview = sheet.overviewText();
        QVERIFY2(overview.contains(ConnectionService::typeName(NodeConnection::kEndPlate)) && overview.contains(QStringLiteral("nó 10")) && overview.contains(QStringLiteral("Resistência")) && overview.contains(QStringLiteral("Requerido")), qPrintable(overview));
        QVERIFY2(overview.contains(QStringLiteral("V = ")) && overview.contains(QStringLiteral("N = ")) && overview.contains(QStringLiteral("M = ")), "item 10: a ficha mostra V, N e M");
        const QString geometry = sheet.geometryText();
        const auto fields = ConnectionService::fields(NodeConnection::kEndPlate);
        QVERIFY(!fields.isEmpty());
        QVERIFY2(geometry.contains(fields.first().label), qPrintable(geometry));
        QVERIFY2(geometry.contains(QStringLiteral("do modelo")), "dimensoes do modelo identificadas");
        // memorial identico ao do dialogo (servico unico)
        const auto forces = m.callbacks().forces(m.stored);
        const auto evaluation = ConnectionService::evaluate(m.stored, forces.value_or(ConnectionService::Forces {}), Model::lookup());
        QCOMPARE(sheet.verificationsText(), ConnectionService::memorialText(m.stored, forces, evaluation));
        QVERIFY(sheet.mechanicalText().contains(QStringLiteral("Resposta mecânica")));
        QVERIFY(sheet.classificationText().contains(QStringLiteral("requerido"), Qt::CaseInsensitive));
    }

    void editWithDraftApplyRevertAndUndo()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        const double plateT = m.stored.values.value("plateT");
        sheet.beginEdit();
        QVERIFY(sheet.isEditing());
        QVERIFY(!sheet.canUndo());
        sheet.setDraftValue("plateT", plateT + 2.0);
        sheet.setDraftValue("plateT", plateT + 4.0);
        QCOMPARE(sheet.draft().values.value("plateT"), plateT + 4.0);
        QCOMPARE(m.stored.values.value("plateT"), plateT);   // o projeto nao muda ate Aplicar
        QVERIFY(sheet.canUndo());
        QVERIFY(sheet.undo());
        QCOMPARE(sheet.draft().values.value("plateT"), plateT + 2.0);
        sheet.revertEdit();
        QCOMPARE(sheet.draft().values.value("plateT"), plateT);
        QCOMPARE(m.applyCount, 0);
        sheet.setDraftValue("plateT", plateT + 3.0);
        QSignalSpy spy(&sheet, &ConnectionSheet::applied);
        QVERIFY(sheet.applyEdit());
        QCOMPARE(m.applyCount, 1);
        QCOMPARE(m.lastApplied.id, 7);   // mesmo id: nada foi recriado
        QCOMPARE(m.lastApplied.values.value("plateT"), plateT + 3.0);
        QCOMPARE(spy.count(), 1);
        QVERIFY(!sheet.isEditing());
    }

    void modelFieldsAreLockedAndLiveValidationFlagsTheDomain()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        QVERIFY(sheet.isFieldLocked("beamD"));
        const double before = sheet.draft().values.value("beamD");
        sheet.setDraftValue("beamD", before + 50.0);
        QCOMPARE(sheet.draft().values.value("beamD"), before);   // travado: so muda alterando a secao da barra
        sheet.setDraftValue("plateT", 5000.0);   // fora do dominio: validacao ao vivo
        QCOMPARE(sheet.state().resistance, ResistanceStatus::Unverifiable);
        QVERIFY2(sheet.state().category.contains(QStringLiteral("FORA DO DOMÍNIO")), qPrintable(sheet.state().category));
        QVERIFY(sheet.verificationsText().contains(QStringLiteral("NÃO VERIFICÁVEL")));
    }

    void modelChangeDuringEditBlocksApplyAndNeverWritesSilently()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        const double plateT = m.stored.values.value("plateT");
        sheet.setDraftValue("plateT", plateT + 2.0);
        const QString fingerprintBefore = sheet.state().fingerprint;   // estado do rascunho com o modelo ANTIGO
        QVERIFY(!sheet.checkModelChanged());
        QVERIFY(sheet.applyEnabled());   // ha alteracao no rascunho
        m.columnSection = QStringLiteral("HE300");   // o pilar mudou de secao enquanto a ficha estava aberta
        QVERIFY(sheet.checkModelChanged());
        QVERIFY(sheet.modelChanged());
        QVERIFY2(!sheet.applyEnabled(), "Aplicar bloqueado");
        QVERIFY(!sheet.applyEdit());
        QCOMPARE(m.applyCount, 0);   // nenhuma gravacao silenciosa
        QCOMPARE(sheet.draft().values.value("plateT"), plateT + 2.0);   // o rascunho nao foi sobrescrito
        // item 8: continuar com o rascunho REAVALIA-O contra o modelo atual e mostra o novo estado; Aplicar so libera depois da confirmacao desse novo estado
        QVERIFY(sheet.canKeepDraft());
        sheet.keepDraftOnCurrentModel();
        QVERIFY2(!sheet.modelChanged(), "o rascunho foi reavaliado contra o modelo atual");
        QVERIFY(sheet.reviewPending());
        QVERIFY2(sheet.state().fingerprint != fingerprintBefore, "novo estado calculado com o modelo atual");
        QVERIFY(sheet.reviewText().contains(QStringLiteral("modelo atual")));
        QVERIFY2(!sheet.applyEnabled(), "Aplicar so libera apos conferir o novo estado");
        QVERIFY(!sheet.applyEdit());
        QCOMPARE(m.applyCount, 0);
        QCOMPARE(sheet.draft().values.value("plateT"), plateT + 2.0);   // o rascunho foi mantido
        sheet.confirmReview();
        QVERIFY(!sheet.reviewPending());
        QVERIFY(sheet.applyEnabled());
        // outra mudanca do modelo depois disso bloqueia de novo
        m.columnSection = QStringLiteral("HE340");
        QVERIFY(sheet.checkModelChanged());
        QVERIFY(!sheet.applyEnabled());
        QVERIFY(!sheet.applyEdit());
        QCOMPARE(m.applyCount, 0);
        // recarregar do modelo: descarta o rascunho
        sheet.reloadFromModel();
        QVERIFY(!sheet.isEditing());
        QVERIFY(!sheet.modelChanged());
        sheet.beginEdit();
        QCOMPARE(sheet.draft().values.value("plateT"), plateT);
        QVERIFY2(!sheet.applyEnabled(), "sem alteracao: nada a aplicar");
    }

    // item 8: sem como reavaliar (sem esforcos/contexto), a opcao nao existe
    void keepDraftIsRemovedWhenItCannotBeReevaluated()
    {
        Model m;
        m.stored = endPlate();
        auto cb = m.callbacks();
        cb.forces = nullptr;
        ConnectionSheet sheet(cb);
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        QVERIFY(!sheet.canKeepDraft());
    }

    void anotherConnectionOfTheSameNodeCountsAsAModelChange()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        QVERIFY(!sheet.checkModelChanged());
        NodeConnection other = endPlate();
        other.id = 8;
        m.sameNode = {other};   // outra ligacao chegou ao mesmo no durante a edicao
        QVERIFY(sheet.checkModelChanged());
        QVERIFY(!sheet.applyEnabled());
    }

    // o modelo e vigiado sozinho enquanto a ficha esta em edicao (sem depender de clique em Aplicar)
    // item 9: aviso de mudanca do modelo (sinal do programa) no lugar da verificacao a cada 3 s: sem aviso, nada e recalculado; com aviso, a ficha reage (com atraso curto)
    void modelChangeNoticeReplacesPolling()
    {
        Model m;
        m.stored = endPlate();
        int contextCalls = 0;
        auto cb = m.callbacks();
        auto inner = cb.stateInputs;
        cb.stateInputs = [&contextCalls, inner](const NodeConnection &c) {
            ++contextCalls;
            return inner(c);
        };
        ConnectionSheet sheet(cb);
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        const int afterBegin = contextCalls;
        m.columnSection = QStringLiteral("HE320");
        QTest::qWait(500);
        QCOMPARE(contextCalls, afterBegin);   // sem polling: nenhuma remontagem do contexto sem aviso
        QVERIFY(!sheet.modelChanged());
        sheet.modelMayHaveChanged();          // o programa avisa (edicao do modelo, desfazer, nova analise)
        sheet.modelMayHaveChanged();          // avisos em rajada viram uma unica checagem
        QTest::qWait(500);
        QVERIFY2(sheet.modelChanged(), "a ficha deve reagir ao aviso");
        QVERIFY2(contextCalls - afterBegin <= 3, qPrintable(QString::number(contextCalls - afterBegin)));
        QVERIFY(!sheet.applyEnabled());
        QCOMPARE(m.applyCount, 0);
    }

    // Item 6b: "Aplicar" so habilita com alteracao no rascunho.
    void applyIsDisabledWithoutChanges()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        QVERIFY(!sheet.isModified());
        QVERIFY(!sheet.applyEnabled());
        QVERIFY(!sheet.applyEdit());
        QCOMPARE(m.applyCount, 0);
        const double plateT = m.stored.values.value("plateT");
        sheet.setDraftValue("plateT", plateT + 1.0);
        QVERIFY(sheet.isModified() && sheet.applyEnabled());
        sheet.setDraftValue("plateT", plateT);   // voltou ao valor original
        QVERIFY(!sheet.isModified() && !sheet.applyEnabled());
        sheet.setDraftValue("plateT", plateT + 1.0);
        sheet.revertEdit();
        QVERIFY(!sheet.applyEnabled());
    }

    // Item 6a: nomes de campo de duas linhas nao podem ficar cortados.
    void twoLineFieldNamesAreNotCut()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.resize(520, 700);   // estreita: forca quebra de linha nos rotulos
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        sheet.show();
        QTest::qWait(100);
        int wrapped = 0;
        for (auto *label : sheet.findChildren<QLabel *>()) {
            if (!label->isVisible() || !label->wordWrap() || label->text().isEmpty()) {
                continue;
            }
            const int needed = label->heightForWidth(label->width());
            QVERIFY2(needed <= label->height() + 1, qPrintable(QStringLiteral("rotulo \"%1\" cortado: precisa de %2 px, tem %3").arg(label->text()).arg(needed).arg(label->height())));
            wrapped += needed > label->fontMetrics().height() * 3 / 2 ? 1 : 0;
        }
        Q_UNUSED(wrapped)
    }

    // equivalencia: "Barra de apoio…" ligado e "Usar as dimensoes do modelo" por ligacao
    void supportChoiceAndModelDimensionsPerConnection()
    {
        Model m;
        m.stored = endPlate();
        auto cb = m.callbacks();
        cb.chooseSupport = [](NodeConnection &c) {
            c.values["supMember"] = 11.0;   // outra barra escolhida pelo usuario
            return true;
        };
        ConnectionSheet sheet(cb);
        sheet.showConnection(m.stored);
        QVERIFY2(!sheet.chooseSupport(), "so na edicao");
        sheet.beginEdit();
        QVERIFY(sheet.chooseSupport());
        QCOMPARE(sheet.draft().values.value("supMember"), 11.0);
        QVERIFY(sheet.isModified() && sheet.canUndo());
        QVERIFY(sheet.undo());
        QCOMPARE(sheet.draft().values.value("supMember"), 9.0);
        // dimensoes do modelo por ligacao: o rascunho diverge do modelo e o botao grava as do modelo
        Model other;
        other.stored = endPlate();
        other.stored.values["beamD"] = 280.0;   // diverge da secao do modelo (300)
        ConnectionSheet divergent(other.callbacks());
        divergent.showConnection(other.stored);
        divergent.beginEdit();
        QVERIFY(divergent.hasModelDivergence());
        QVERIFY2(divergent.state().resistance == ResistanceStatus::Unverifiable, "divergente e NAO VERIFICAVEL");
        QVERIFY(divergent.useModelDimensions());
        QCOMPARE(divergent.draft().values.value("beamD"), 300.0);
        QVERIFY(!divergent.hasModelDivergence());
        QVERIFY(divergent.isModified() && divergent.canUndo());
        QVERIFY(!divergent.useModelDimensions());   // nada a aplicar
    }

    // equivalencia: "Propor mais leve" da ficha = proposta do dialogo antigo (mesmo servico, mesmos esforcos)
    void proposalEqualsTheOldDialogProposal()
    {
        auto shear = []() {
            NodeConnection c = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
            c.id = 7;
            c.nodeId = 10;
            c.memberId = 14;
            return c;
        };
        Model m;
        m.stored = shear();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        QVERIFY(sheet.proposeLighter());
        NodeConnection expected = shear();
        ConnectionService::Forces forces;
        forces.shear = 20.0e3;
        forces.moment = 20.0e6;
        QVERIFY(ConnectionService::propose(expected, forces));
        for (auto it = sheet.draft().values.constBegin(); it != sheet.draft().values.constEnd(); ++it) {
            if (expected.values.contains(it.key()) && sheet.draft().type == expected.type) {
                QVERIFY2(std::abs(expected.values.value(it.key()) - it.value()) < 1e-9, qPrintable(QStringLiteral("%1: ficha %2, servico %3").arg(it.key()).arg(it.value()).arg(expected.values.value(it.key()))));
            }
        }
        QCOMPARE(sheet.draft().grade, expected.grade);
    }

    // equivalencia: formulario de cada familia abre, edita e verifica (viga-viga, base de pilar, no de trelica, tubular e todas as demais do catalogo)
    void everyFamilyOpensEditsAndVerifies()
    {
        QVector<int> types;
        for (int legacy = 0; legacy <= 7; ++legacy) {
            types << legacy;
        }
        for (const auto &entry : ConnectionCatalog::entries()) {
            if (!types.contains(entry.id)) {
                types << entry.id;
            }
        }
        QVERIFY(types.size() > 20);
        QStringList failures;
        int edited = 0;
        for (const int type : types) {
            Model m;
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 7;
            c.nodeId = 10;
            c.memberId = 14;
            m.stored = c;
            const auto fields = ConnectionService::fields(c.type);
            if (fields.isEmpty()) {
                failures << QStringLiteral("tipo %1: sem campos").arg(type);
                continue;
            }
            ConnectionSheet sheet(m.callbacks());
            sheet.showConnection(c);
            const QString geometry = sheet.geometryText();
            for (const auto &def : fields) {
                if (!geometry.contains(def.label)) {
                    failures << QStringLiteral("tipo %1: campo \"%2\" ausente na geometria").arg(type).arg(def.label);
                    break;
                }
            }
            if (sheet.verificationsText().isEmpty() || sheet.overviewText().isEmpty()) {
                failures << QStringLiteral("tipo %1: abas vazias").arg(type);
            }
            sheet.beginEdit();
            QString key;
            for (const auto &def : fields) {
                if (def.options.isEmpty() && !sheet.isFieldLocked(def.key) && def.max > def.min) {
                    key = def.key;
                    break;
                }
            }
            if (key.isEmpty()) {
                continue;
            }
            const auto def = [&]() { for (const auto &d : fields) { if (d.key == key) { return d; } } return fields.first(); }();
            const double current = sheet.draft().values.value(key, def.min);
            const double next = current + (def.max - def.min) * 0.01 > def.max ? current - (def.max - def.min) * 0.01 : current + (def.max - def.min) * 0.01;
            sheet.setDraftValue(key, next);
            if (!sheet.isModified()) {
                failures << QStringLiteral("tipo %1: edicao de \"%2\" nao alterou o rascunho").arg(type).arg(key);
                continue;
            }
            if (!sheet.applyEnabled() || !sheet.applyEdit() || m.applyCount != 1 || m.lastApplied.id != 7) {
                failures << QStringLiteral("tipo %1: Aplicar falhou").arg(type);
                continue;
            }
            ++edited;
        }
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("; "))));
        QVERIFY(edited > 20);
    }

    // A4: abrir/novo/fechar projeto e sair com rascunho ALTERADO numa ficha pergunta antes de descartar; sem alteracao nao pergunta.
    void unsavedDraftAsksBeforeBeingDiscarded()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet clean(m.callbacks());
        clean.showConnection(m.stored);
        clean.beginEdit();
        ConnectionSheet dirty(m.callbacks());
        dirty.showConnection(m.stored);
        dirty.beginEdit();
        dirty.setDraftValue("plateT", m.stored.values.value("plateT") + 1.0);
        QVERIFY(!clean.hasUnsavedDraft());
        QVERIFY(dirty.hasUnsavedDraft());
        int asked = 0;
        QString text;
        auto ask = [&](const QString &t) {
            ++asked;
            text = t;
            return false;   // o usuario recusa
        };
        QVERIFY2(!ConnectionSheet::confirmDiscard({&clean, &dirty}, ask), "recusou: nao descarta");
        QCOMPARE(asked, 1);
        QVERIFY2(text.contains(QStringLiteral("7")) && text.contains(QStringLiteral("rascunho")), qPrintable(text));
        QVERIFY(dirty.isEditing() && dirty.hasUnsavedDraft());   // nada foi descartado
        asked = 0;
        QVERIFY(ConnectionSheet::confirmDiscard({&clean}, ask));   // so rascunho sem alteracao: nao pergunta
        QCOMPARE(asked, 0);
        auto yes = [&](const QString &) {
            ++asked;
            return true;
        };
        QVERIFY(ConnectionSheet::confirmDiscard({&clean, &dirty}, yes));
        QCOMPARE(asked, 1);
        QVERIFY(ConnectionSheet::confirmDiscard({}, ask));
    }

    // D2: recursos do dialogo antigo na ficha: aco pre-definido da chapa, plano de corte pela rosca e "Usar 1 fileira" (com o aviso do limite de 6.3.5.4).
    void d2_presetSteelThreadAndOneRowAreInTheSheet()
    {
        Model m;
        m.stored = endPlate();
        m.stored.values["tRows"] = 2.0;
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        QVERIFY(!sheet.oneRowAvailable());   // so na edicao
        sheet.beginEdit();
        QVERIFY2(sheet.oneRowAvailable(), "2 fileiras: oferece Usar 1 fileira");
        QVERIFY2(sheet.oneRowNotice().contains(QStringLiteral("6.3.5.4")), qPrintable(sheet.oneRowNotice()));
        QVERIFY(sheet.useOneRow());
        QCOMPARE(sheet.draft().values.value("tRows"), 1.0);
        QVERIFY(!sheet.oneRowAvailable());
        QVERIFY(sheet.canUndo() && sheet.undo());
        QCOMPARE(sheet.draft().values.value("tRows"), 2.0);
        // aco pre-definido: preenche fy e fu da chapa
        const auto keys = ConnectionService::steelKeys(m.stored.type);
        QVERIFY(!keys.first.isEmpty());
        QVERIFY(sheet.presetSteelNames().size() > 3);
        const QString name = sheet.presetSteelNames().at(2);
        QVERIFY(sheet.applyPresetSteel(name));
        const auto steel = MaterialLibrary::findSteel(name);
        QVERIFY(steel.has_value());
        QCOMPARE(sheet.draft().values.value(keys.first), steel->fy);
        QCOMPARE(sheet.draft().values.value(keys.second), steel->fu);
        // rosca
        sheet.setThread(false);
        QCOMPARE(sheet.draft().values.value("thread"), 0.0);
        QVERIFY(sheet.thread() == false);
        sheet.setThread(true);
        QCOMPARE(sheet.draft().values.value("thread"), 1.0);
    }

    // D2: grafico M-teta na ficha (componente compartilhado): curva onde ha, "so resistencia" (Mj,Rd) e "indisponivel" distintos (ES2).
    void d2_mechanicalChartIsInTheSheet()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        QVERIFY2(sheet.hasMechanicalChart(), "a aba Resposta mecanica tem o grafico");
        // viga-pilar com chapa de extremidade tem curva nos dois sentidos: nenhuma mensagem de indisponivel
        QVERIFY2(sheet.chartStatusText(true).isEmpty() || !sheet.chartStatusText(true).contains(QStringLiteral("INDISPONÍVEL")), qPrintable(sheet.chartStatusText(true)));
        // perfil T (143): so resistencia, nao indisponivel
        NodeConnection tStub = ConnectionService::makeDefault(143, ipe300(), 250.0, 400.0);
        tStub.id = 9;
        tStub.nodeId = 10;
        tStub.memberId = 14;
        for (const auto &kv : std::vector<std::pair<QString, double>> {{"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}, {"supConfirmed", 1.0}}) {
            tStub.values[kv.first] = kv.second;
        }
        Model m2;
        m2.stored = tStub;
        ConnectionSheet sheet2(m2.callbacks());
        sheet2.showConnection(tStub);
        const QString text = sheet2.chartStatusText(true);
        QVERIFY2(text.contains(QStringLiteral("SÓ RESISTÊNCIA")) && !text.contains(QStringLiteral("INDISPONÍVEL")), qPrintable(text));
        // tipologia sem modelo mecanico: indisponivel
        NodeConnection tab = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        tab.id = 10;
        tab.nodeId = 10;
        tab.memberId = 14;
        Model m3;
        m3.stored = tab;
        ConnectionSheet sheet3(m3.callbacks());
        sheet3.showConnection(tab);
        QVERIFY2(sheet3.chartStatusText(true).contains(QStringLiteral("INDISPONÍVEL")), qPrintable(sheet3.chartStatusText(true)));
    }

    // PARIDADE: para cada familia (legadas 0-7 e todo o catalogo), a MESMA ligacao da na ficha e no dialogo antigo as mesmas verificacoes e razoes, estados, memorial,
    // lista de pecas e proposta "mais leve".
    void parityBetweenSheetAndOldDialogForEveryFamily()
    {
        QVector<int> types;
        for (int legacy = 0; legacy <= 7; ++legacy) {
            types << legacy;
        }
        for (const auto &entry : ConnectionCatalog::entries()) {
            if (!types.contains(entry.id)) {
                types << entry.id;
            }
        }
        // caixas modais do dialogo antigo (ex.: "nenhuma combinacao atende") fecham sozinhas e contam como diferenca
        int modalCount = 0;
        QTimer closer;
        connect(&closer, &QTimer::timeout, &closer, [&modalCount]() {
            if (auto *w = QApplication::activeModalWidget()) {
                ++modalCount;
                w->close();
            }
        });
        closer.start(30);
        QStringList differences;
        QStringList report;
        int compared = 0, proposals = 0;
        for (const int type : types) {
            Model m;
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 7;
            c.nodeId = 10;
            c.memberId = 14;
            // normaliza como o formulario do dialogo: chave ausente aparece com o MINIMO do campo e "Propor" a grava (readForm). A ficha nao grava em silencio; para comparar
            // resultados, ambos partem da ligacao com todas as chaves presentes (ver R3-1 em PENDENCIAS).
            for (const auto &def : ConnectionService::fields(c.type)) {
                if (def.options.isEmpty() && !c.values.contains(def.key)) {
                    c.values[def.key] = def.min;
                }
            }
            for (const auto &def : ConnectionService::fields(c.type)) {
                if (!def.options.isEmpty() && !c.values.contains(def.key)) {
                    c.values[def.key] = 0.0;   // lista: indice 0
                }
            }
            if (ConnectionService::usesBolts(c.type)) {
                if (!c.values.contains(QStringLiteral("thread"))) {
                    c.values[QStringLiteral("thread")] = 1.0;   // o formulario mostra a rosca marcada
                }
                bool known = false;
                for (const auto &g : Structura::Design::Connections::boltGrades()) {
                    known = known || QString::fromStdString(g.name) == c.grade;
                }
                if (!known) {
                    c.grade = QString::fromStdString(Structura::Design::Connections::boltGrades().at(2).name);   // o formulario escolhe o 3o parafuso da lista
                }
            }
            m.stored = c;
            // ficha
            ConnectionSheet sheet(m.callbacks());
            sheet.showConnection(c);
            // servico direto (mesmos esforcos, mesmo modelo)
            const auto forcesOpt = m.callbacks().forces(c);
            const auto eval = ConnectionService::evaluate(c, forcesOpt.value_or(ConnectionService::Forces {}), Model::lookup());
            // estados: resistencia e requerido iguais ao ConnectionStateService
            StateInputs stIn = m.callbacks().stateInputs(c);
            stIn.forces = forcesOpt;
            const auto serviceState = ConnectionStateService::compute(c, stIn);
            const QString serviceMemorial = ConnectionService::memorialText(c, forcesOpt, eval, ConnectionStateService::requirementVerdict(serviceState));
            const QString sheetMemorial = sheet.verificationsText();
            ++compared;
            if (serviceMemorial != sheetMemorial) {
                const QStringList a = serviceMemorial.split(QChar(10)), b = sheetMemorial.split(QChar(10));
                int line = 0;
                while (line < a.size() && line < b.size() && a.at(line) == b.at(line)) {
                    ++line;
                }
                differences << QStringLiteral("tipo %1: memorial difere na linha %2 (servico: \"%3\" | ficha: \"%4\")").arg(type).arg(line).arg(line < a.size() ? a.at(line).left(80) : QString(), line < b.size() ? b.at(line).left(80) : QString());
            }
            if (serviceState.resistance != sheet.state().resistance || serviceState.requirement != sheet.state().requirement || serviceState.category != sheet.state().category
                || serviceState.failedCount != sheet.state().failedCount || serviceState.unverifiableCount != sheet.state().unverifiableCount || std::abs(serviceState.eta - sheet.state().eta) > 1e-9) {
                differences << QStringLiteral("tipo %1: estado difere").arg(type);
            }
            // lista de pecas
            if (sheet.partsText() != ConnectionService::partsText(eval)) {
                differences << QStringLiteral("tipo %1: lista de pecas difere").arg(type);
            }
            // proposta "mais leve" (apenas quando nao bloqueada por estado/familia)
            if (ConnectionService::hasProposal(c.type)) {
                sheet.beginEdit();
                if (sheet.proposalAvailable()) {
                    NodeConnection proposed = c;
                    const bool serviceProposed = ConnectionService::propose(proposed, forcesOpt.value_or(ConnectionService::Forces {}));
                    const bool sheetOk = sheet.proposeLighter();
                    if (sheetOk != serviceProposed) {
                        differences << QStringLiteral("tipo %1: proposta existe so em um dos dois (ficha %2, servico %3)").arg(type).arg(sheetOk).arg(serviceProposed);
                    }
                    if (sheetOk && serviceProposed) {
                        ++proposals;
                        for (auto it = sheet.draft().values.constBegin(); it != sheet.draft().values.constEnd(); ++it) {
                            if (proposed.values.contains(it.key()) && std::abs(proposed.values.value(it.key()) - it.value()) > 1e-9) {
                                differences << QStringLiteral("tipo %1: proposta difere em %2 (ficha %3, servico %4)").arg(type).arg(it.key()).arg(it.value()).arg(proposed.values.value(it.key()));
                                break;
                            }
                        }
                        if (proposed.grade != sheet.draft().grade) {
                            differences << QStringLiteral("tipo %1: proposta difere no parafuso").arg(type);
                        }
                    }
                }
            }
            report << QStringLiteral("%1: %2").arg(type).arg(differences.isEmpty() || !differences.last().startsWith(QStringLiteral("tipo %1:").arg(type)) ? QStringLiteral("paridade") : QStringLiteral("DIFERENTE"));
        }
        QFile out(QDir::temp().filePath(QStringLiteral("structura_test_parity_report.txt")));   // saida gerada: diretorio temporario, nunca a raiz do repositorio
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream(&out) << report.join(QStringLiteral("\n")) << "\n" << differences.join(QStringLiteral("\n")) << "\n";
        }
        QVERIFY(compared > 20);
        QVERIFY2(differences.isEmpty(), qPrintable(differences.join(QStringLiteral("; "))));
        QVERIFY(proposals > 0);
    }

    // IM-10: "Propor mais leve" para a chapa de extremidade (7), a flangeada fora do no (147) e a emenda por chapa de topo (135)
    void im10_endPlateProposalIsLighterAndPassesTheFullVerification()
    {
        ConnectionService::Forces f;
        f.shear = 30.0e3;
        f.moment = 15.0e6;
        const auto support = [](NodeConnection &c) {
            for (const auto &kv : std::vector<std::pair<QString, double>> {{"supMember", 9.0}, {"supType", 1.0}, {"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}}) {
                c.values[kv.first] = kv.second;
            }
        };
        int proposed = 0;
        for (const int type : {static_cast<int>(NodeConnection::kEndPlate), 147, 135}) {
            NodeConnection heavy = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            heavy.id = 7;
            heavy.nodeId = 10;
            heavy.memberId = 14;
            heavy.values["tRows"] = 1.0;
            if (type != 135) {
                support(heavy);
            }
            heavy.values["plateT"] = 37.5;
            heavy.values["db"] = 24.0;
            heavy.values["weldF"] = 12.0;
            heavy.values["weldW"] = 10.0;
            QVERIFY2(ConnectionService::hasProposal(type), qPrintable(QString::number(type)));
            if (type == 147) {   // junta fora do no: a solda viga-apoio insuficiente tambem sobe na proposta completa
                heavy.values["supWeldKind"] = 1.0;
                heavy.values["supWeldLegF"] = 3.0;
                heavy.values["supWeldLegW"] = 3.0;
            }
            NodeConnection light = heavy;
            QVERIFY2(ConnectionService::propose(light, f), qPrintable(QStringLiteral("tipo %1 sem proposta").arg(type)));
            const auto full = ConnectionService::evaluate(light, f, Model::lookup());
            QVERIFY2(full.approved(), qPrintable(QStringLiteral("tipo %1: proposta nao passa na verificacao completa (%2: %3)").arg(type).arg(full.governing).arg(full.maxRatio)));
            const auto weight = [](const NodeConnection &c) { return c.values.value("plateT") * 1000.0 + c.values.value("db") * 10.0 + c.values.value("weldF") + c.values.value("weldW"); };
            QVERIFY2(weight(light) < weight(heavy), qPrintable(QStringLiteral("tipo %1 nao ficou mais leve").arg(type)));
            if (type == 147) {
                QVERIFY(light.values.value("supWeldLegF") > 3.0);
            }
            for (const char *kept : {"tRows", "sRows", "pitch", "firstRow", "edgeV", "gauge", "plateW"}) {
                QVERIFY2(light.values.value(QString::fromLatin1(kept)) == heavy.values.value(QString::fromLatin1(kept)), kept);
            }
            ++proposed;

            // com 2 fileiras tracionadas a alavanca e NAO VERIFICAVEL: nenhuma proposta, e nada e alterado para contornar
            NodeConnection twoRows = heavy;
            twoRows.values["tRows"] = 2.0;
            NodeConnection untouched = twoRows;
            QVERIFY2(!ConnectionService::propose(untouched, f), qPrintable(QStringLiteral("tipo %1 propos com 2 fileiras").arg(type)));
            QCOMPARE(untouched.values, twoRows.values);
        }
        QCOMPARE(proposed, 3);
    }

    // a barra de razao nunca passa por cima do numero (conferido nos pixels da celula)
    void checksTableRatioNumberAndBarNeverOverlap()
    {
        namespace D = Structura::Design::Connections;
        D::Check check;
        check.name = "Verificacao de teste";
        check.clause = "6.3";
        check.demand = 89.2;
        check.resistance = 100.0;
        check.unit = "kN";
        Structura::UI::ConnectionChecksTable table;
        table.resize(1200, 160);
        table.setChecks({check});
        table.show();
        QTest::qWait(50);
        const QRect cell = table.visualRect(table.model()->index(0, Structura::UI::ConnectionChecksTable::kRatio));
        QVERIFY(!cell.isEmpty());
        const QImage image = table.viewport()->grab(cell).toImage().convertToFormat(QImage::Format_RGB32);
        QRect bar, text;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor c = image.pixelColor(x, y);
                const bool green = std::abs(c.red() - 0x3c) < 8 && std::abs(c.green() - 0xaa) < 8 && std::abs(c.blue() - 0x5a) < 8;
                const bool ink = c.red() < 110 && c.green() < 110 && c.blue() < 130;
                if (green) {
                    bar |= QRect(x, y, 1, 1);
                }
                if (ink) {
                    text |= QRect(x, y, 1, 1);
                }
            }
        }
        QVERIFY2(!bar.isEmpty() && !text.isEmpty(), "barra ou numero nao desenhados");
        QVERIFY2(!bar.intersects(text), qPrintable(QStringLiteral("barra x=%1..%2 y=%3..%4 sobre o numero x=%5..%6 y=%7..%8").arg(bar.left()).arg(bar.right()).arg(bar.top()).arg(bar.bottom()).arg(text.left()).arg(text.right()).arg(text.top()).arg(text.bottom())));
        QVERIFY2(bar.left() > text.right(), "o numero fica a esquerda e a barra a direita");
        QVERIFY(bar.width() >= 30);
    }

    // com uma so versao nao ha v1 x v1: a Visao geral diz que so ha uma versao
    void versionComparisonWithASingleVersionSaysSoInsteadOfComparingItWithItself()
    {
        Model m;
        m.stored = endPlate();
        m.stored.id = 1;
        QVector<Structura::App::ProjectData::ConnectionVersion> versions;
        Structura::App::ProjectData::ConnectionVersion v1;
        v1.versionNumber = 1;
        v1.snapshot = m.stored;
        versions.append(v1);
        auto cb = m.callbacks();
        cb.versions = [&versions](int) { return versions; };
        ConnectionSheet sheet(cb);
        sheet.showConnection(m.stored);
        auto *single = sheet.findChild<QLabel *>(QStringLiteral("versionCompareSingleNotice"));
        QVERIFY(single);
        QVERIFY(!single->isHidden());
        QVERIFY2(single->text().contains(QStringLiteral("só há uma versão"), Qt::CaseInsensitive), qPrintable(single->text()));
        auto *section = sheet.findChild<QWidget *>(QStringLiteral("versionComparisonSection"));
        QVERIFY2(section && section->isHidden(), "X3(i): com uma so versao o bloco de comparacao some");
        auto *comboA = sheet.findChild<QComboBox *>(QStringLiteral("compareVersionACombo"));
        auto *table = sheet.findChild<QTableWidget *>(QStringLiteral("versionCompareParamsTable"));
        auto *chart = sheet.findChild<QWidget *>(QStringLiteral("versionCompareChart"));
        QVERIFY(section && comboA && table && chart);
        QVERIFY(!comboA->isVisibleTo(section));
        QVERIFY(!table->isVisibleTo(section));
        QVERIFY(!chart->isVisibleTo(section));
        // com a segunda versao a comparacao volta
        auto v2 = v1;
        v2.versionNumber = 2;
        v2.snapshot.values["plateT"] += 3.0;
        versions.append(v2);
        sheet.showConnection(v2.snapshot);
        QVERIFY(single->isHidden());
        QVERIFY(!section->isHidden());
        QVERIFY(comboA->isVisibleTo(section));
        QVERIFY(table->isVisibleTo(section));
    }

    // 147: quando nenhuma chapa atende tudo nao ha proposta parcial (nem so a solda); a ficha diz por que
    void endPlateWithoutPassingCandidateProposesNothingAndSaysSo()
    {
        Model m;
        m.stored = ConnectionService::makeDefault(147, ipe300(), 250.0, 400.0);
        m.stored.id = 7;
        m.stored.nodeId = 10;
        m.stored.memberId = 14;
        for (const auto &kv : std::vector<std::pair<QString, double>> {{"supMember", 9.0}, {"supType", 1.0}, {"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}}) {
            m.stored.values[kv.first] = kv.second;
        }
        m.stored.values["tRows"] = 1.0;
        m.stored.values["supWeldKind"] = 1.0;
        m.stored.values["supWeldLegF"] = 3.0;
        m.stored.values["supWeldLegW"] = 3.0;
        ConnectionService::Forces huge;
        huge.shear = 30.0e3;
        huge.moment = 900.0e6;
        NodeConnection direct = m.stored;
        QVERIFY(!ConnectionService::propose(direct, huge));
        QCOMPARE(direct.values, m.stored.values);

        auto cb = m.callbacks();
        cb.forces = [huge](const NodeConnection &) { return std::optional<ConnectionService::Forces>(huge); };
        ConnectionSheet sheet(cb);
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        QVERIFY(sheet.proposalAvailable());
        QVERIFY(!sheet.proposeLighter());
        auto *notice = sheet.findChild<QLabel *>(QStringLiteral("proposalNotice"));
        QVERIFY(notice);
        QVERIFY(!notice->isHidden());
        QVERIFY2(notice->text().contains(QStringLiteral("nenhuma chapa atende todas as verificações; sem proposta"), Qt::CaseInsensitive), qPrintable(notice->text()));
        QCOMPARE(sheet.draft().values, m.stored.values);
    }

    // Fase 10: quando ha rigidez, a ficha declara o metodo (EN 1993-1-8 como complementar; resistencia pela NBR 8800)
    void f10_sheetDeclaresTheComplementaryStiffnessMethodOnlyWhenThereIsACurve()
    {
        const QString expected = QStringLiteral("método complementar");
        Model m;
        m.stored = endPlate();
        auto cb = m.callbacks();
        cb.stateInputs = [orig = cb.stateInputs](const NodeConnection &c) {
            StateInputs in = orig(c);
            in.youngMPa = 200000.0;
            return in;
        };
        ConnectionSheet sheet(cb);
        sheet.showConnection(m.stored);
        QVERIFY2(sheet.mechanicalText().contains(expected) && sheet.mechanicalText().contains(QStringLiteral("EN 1993-1-8")) && sheet.mechanicalText().contains(QStringLiteral("NBR 8800")), qPrintable(sheet.mechanicalText()));
        QVERIFY(sheet.classificationText().contains(expected));
        auto *note = sheet.findChild<QLabel *>(QStringLiteral("mechanicalMethodNote"));
        QVERIFY(note && note->text().contains(expected) && !note->isHidden());

        Model other;
        other.stored = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        other.stored.id = 7;
        other.stored.nodeId = 10;
        other.stored.memberId = 14;
        ConnectionSheet shear(other.callbacks());
        shear.showConnection(other.stored);
        QVERIFY(!shear.mechanicalText().contains(expected));
        auto *none = shear.findChild<QLabel *>(QStringLiteral("mechanicalMethodNote"));
        QVERIFY(none && none->isHidden());
    }

    // o memorial diz o mesmo que a ficha para a ancoragem: limite do metodo, nunca "dados insuficientes"
    void anchorageMemorialSaysMethodLimitLikeTheSheet()
    {
        for (const int type : {4, 172, 173}) {
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 14;
            ConnectionService::Forces f;
            f.shear = 20.0e3;
            f.axial = -200.0e3;
            f.compression = 200.0e3;
            f.moment = 20.0e6;
            QVERIFY(ConnectionService::propose(c, f));
            const auto evaluation = ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
            const QString memorial = ConnectionService::memorialText(c, f, evaluation, ConnectionService::RequirementVerdict::Indeterminate);
            // a ancoragem por arrancamento/ruptura NAO e dado ausente (limite do metodo); a linha de aderencia, sem os dados do usuario, e a unica "dados insuficientes"
            QVERIFY2(!memorial.contains(QStringLiteral("DADOS INSUFICIENTES: ancoragem dos chumbadores no concreto")), qPrintable(memorial));
            QVERIFY(memorial.contains(QStringLiteral("NÃO VERIFICÁVEL — LIMITE DO MÉTODO: ancoragem")));
            QVERIFY(memorial.contains(QStringLiteral("FALTA INFORMAR: comprimento embutido disponível")));
            for (const auto &check : evaluation.checks) {
                if (check.name == "Ancoragem dos chumbadores no concreto") {
                    QCOMPARE(QString::fromStdString(check.statusLabel()), QStringLiteral("NÃO VERIFICÁVEL — LIMITE DO MÉTODO"));
                }
            }
        }
    }

    // diagnostico: ConnectionService::propose deve ser deterministico (mesma entrada, mesmo resultado, em qualquer ordem)
    void proposeIsDeterministic()
    {
        for (const int type : {4, 172, 173, static_cast<int>(NodeConnection::kShearTab)}) {
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 14;
            ConnectionService::Forces f;
            f.shear = 20.0e3;
            f.moment = 20.0e6;
            NodeConnection a = c, b = c, d = c;
            const bool first = ConnectionService::propose(a, f);
            const bool second = ConnectionService::propose(b, f);
            const bool third = ConnectionService::propose(d, f);
            QVERIFY2(first == second && second == third, qPrintable(QStringLiteral("tipo %1: %2 %3 %4").arg(type).arg(first).arg(second).arg(third)));
            QVERIFY2(a.values == b.values && b.values == d.values && a.grade == b.grade, qPrintable(QStringLiteral("tipo %1: resultados diferentes").arg(type)));
        }
    }

    void proposeLighterIsDisabledWhenBlocked()
    {
        Model m;
        m.stored = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        m.stored.id = 7;
        m.stored.nodeId = 10;
        m.stored.memberId = 14;
        QVERIFY(ConnectionService::hasProposal(m.stored.type));
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        QVERIFY2(!sheet.proposalAvailable(), "so na edicao");
        sheet.beginEdit();
        QVERIFY(sheet.proposalAvailable());
        const auto fields = ConnectionService::fields(m.stored.type);
        QString key;
        for (const auto &def : fields) {
            if (def.options.isEmpty() && !sheet.isFieldLocked(def.key)) {
                key = def.key;
                break;
            }
        }
        QVERIFY(!key.isEmpty());
        sheet.setDraftValue(key, 1.0e6);   // fora do dominio: bloqueada
        QVERIFY(!sheet.proposalAvailable());
        QVERIFY(!sheet.proposeLighter());
    }

    // validacao final: a ficha cabe e fica legivel em 1366x768 e 1600x900 com escalas 100/150/200 % (emuladas pela fonte; a tela logica = fisica / escala)
    void sheetIsReadableAtScales()
    {
        Model m;
        m.stored = endPlate();
        const QFont base = QApplication::font();
        for (const double scale : {1.0, 1.5, 2.0}) {
            for (const QSize physical : {QSize(1366, 768), QSize(1600, 900)}) {
                QFont scaled = base;
                scaled.setPointSizeF(base.pointSizeF() * scale);
                QApplication::setFont(scaled);
                ConnectionSheet sheet(m.callbacks());
                sheet.showConnection(m.stored);
                sheet.beginEdit();
                const QSize logical(static_cast<int>(physical.width() / scale), static_cast<int>(physical.height() / scale));
                sheet.resize(std::min(900, static_cast<int>(logical.width() * 0.9)), std::min(700, static_cast<int>(logical.height() * 0.9)));
                sheet.show();
                QTest::qWait(60);
                for (auto *label : sheet.findChildren<QLabel *>()) {
                    if (label->isVisible() && label->wordWrap() && !label->text().isEmpty()) {
                        QVERIFY2(label->width() >= 40 && label->heightForWidth(label->width()) <= label->height() + 1,
                                 qPrintable(QStringLiteral("rotulo \"%1\" ilegivel (escala %2, %3x%4)").arg(label->text().left(30)).arg(scale).arg(physical.width()).arg(physical.height())));
                    }
                }
                QApplication::setFont(base);
            }
        }
    }

    // ===== A2 (Fase 3): cabecalho, chips, navegacao e aba Historico =====
    void a2_headerShowsTheContextLineAndTheTwoChipsFromTheSingleState()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        QVERIFY2(sheet.titleText().startsWith(ConnectionStateService::idLabel(m.stored.id)), qPrintable(sheet.titleText()));
        QVERIFY(sheet.titleText().contains(ConnectionService::typeName(NodeConnection::kEndPlate)));
        const QString sub = sheet.subtitleText();
        QVERIFY2(sub.contains(QStringLiteral("nó %1").arg(m.stored.nodeId)) && sub.contains(QStringLiteral("viga %1").arg(m.stored.memberId)) && sub.contains(QStringLiteral("requerido")), qPrintable(sub));
        // os chips mostram o MESMO texto do estado unico (nao ha segundo calculo)
        QCOMPARE(sheet.resistanceChipText(), QStringLiteral("Resistência: ") + ConnectionStateService::resistanceChip(sheet.state()));
        QCOMPARE(sheet.requirementChipText(), QStringLiteral("Ao requerido: ") + ConnectionStateService::requirementText(sheet.state()));
        auto *res = sheet.findChild<QLabel *>(QStringLiteral("chipResistance"));
        auto *req = sheet.findChild<QLabel *>(QStringLiteral("chipRequirement"));
        QVERIFY(res && req);
        QCOMPARE(res->text(), sheet.resistanceChipText());
        QCOMPARE(req->text(), sheet.requirementChipText());
        QVERIFY(res->styleSheet().contains(QStringLiteral("background:#")));
        // com outro estado (divergente: nao verificavel) o chip muda junto: nao ha texto fixo
        Model other;
        other.stored = endPlate();
        other.stored.values["beamD"] = 280.0;
        ConnectionSheet divergent(other.callbacks());
        divergent.showConnection(other.stored);
        QVERIFY(divergent.state().resistance == ResistanceStatus::Unverifiable);
        QCOMPARE(divergent.resistanceChipText(), QStringLiteral("Resistência: ") + ConnectionStateService::resistanceChip(divergent.state()));
        QVERIFY(divergent.resistanceChipText() != sheet.resistanceChipText());
        QVERIFY(!divergent.resistanceChipText().contains(QStringLiteral("✔")));
    }

    void a2_historyTabIsDisabledWithoutHistorySource()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        QVERIFY(sheet.tabTitles().contains(QStringLiteral("Histórico")));
        QVERIFY(!sheet.historyTabEnabled());
        auto *tabs = sheet.findChild<QTabWidget *>();
        QVERIFY(tabs);
        QCOMPARE(tabs->tabToolTip(tabs->count() - 1), QStringLiteral("histórico indisponível nesta janela"));
    }

    void a2_backAndNeighbourNavigationAskBeforeDiscardingADraft()
    {
        Model m;
        m.stored = endPlate();
        auto cb = m.callbacks();
        int backCalls = 0, opened = 0, asked = 0;
        bool answer = false;
        cb.back = [&]() { ++backCalls; };
        cb.neighbour = [&](int id, int direction) { return id + direction == 6 ? 0 : id + direction; };   // nao ha vizinha abaixo de 7
        cb.openConnection = [&](int id) { opened = id; };
        cb.confirm = [&](const QString &) { ++asked; return answer; };
        ConnectionSheet sheet(cb);
        m.stored.id = 7;
        sheet.showConnection(m.stored);
        QVERIFY(!sheet.canNavigate(-1));
        QVERIFY(sheet.canNavigate(1));
        // leitura: navega e volta sem perguntar
        QVERIFY(sheet.navigate(1));
        QCOMPARE(opened, 8);
        QVERIFY(sheet.goBack());
        QCOMPARE(backCalls, 1);
        QCOMPARE(asked, 0);
        // rascunho alterado: pergunta; "nao" mantem a ficha e o rascunho
        sheet.beginEdit();
        sheet.setDraftValue(QStringLiteral("plateT"), sheet.draft().values.value(QStringLiteral("plateT"), 10.0) + 2.0);
        QVERIFY(sheet.hasUnsavedDraft());
        opened = 0;
        QVERIFY(!sheet.navigate(1));
        QVERIFY(!sheet.goBack());
        QCOMPARE(asked, 2);
        QCOMPARE(opened, 0);
        QCOMPARE(backCalls, 1);
        QVERIFY(sheet.hasUnsavedDraft());
        // "sim": descarta o rascunho e segue
        answer = true;
        QVERIFY(sheet.navigate(1));
        QCOMPARE(opened, 8);
        QVERIFY(!sheet.hasUnsavedDraft());
        QCOMPARE(asked, 3);
    }

    // ===== A4 (Fase 3): verificacoes em tabela =====
    void a4_checksTableIsOrderedByRatioAndKeepsTheMemorialNumbers()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        auto *table = sheet.checksTable();
        QVERIFY(table);
        QVERIFY2(table->checkCount() >= 3, "a ligacao tem varias verificacoes");
        // ordenada pela razao, a mais critica primeiro
        for (int row = 1; row < table->checkCount(); ++row) {
            QVERIFY2(table->ratioAt(row - 1) >= table->ratioAt(row), qPrintable(QStringLiteral("linha %1 fora de ordem").arg(row)));
        }
        // nenhum numero muda: toda razao calculada exibida esta no memorial do calculo
        const QString memorial = sheet.verificationsText();
        int numeric = 0;
        for (int row = 0; row < table->checkCount(); ++row) {
            QVERIFY(memorial.contains(table->nameAt(row)));
            const QString ratio = table->cellText(row, Structura::UI::ConnectionChecksTable::kRatio);
            if (!ratio.isEmpty() && ratio != QStringLiteral("—")) {
                ++numeric;
                QVERIFY2(memorial.contains(QStringLiteral("= %1").arg(QString(ratio).replace(QLatin1Char(','), QLatin1Char('.')))), qPrintable(table->nameAt(row) + QStringLiteral(" razao ") + ratio));
            }
        }
        QVERIFY(numeric > 0);
        // a mesma lista na aba Geometria
        QCOMPARE(sheet.geometryChecksTable()->checkCount(), table->checkCount());
        QCOMPARE(sheet.geometryChecksTable()->nameAt(0), table->nameAt(0));
    }

    void a4_eachRowExpandsItsMemorialAndTheFullMemorialIsCollapsible()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        auto *table = sheet.checksTable();
        int withDetail = -1;
        for (int row = 0; row < table->checkCount(); ++row) {
            if (!table->detailAt(row).isEmpty()) {
                withDetail = row;
                break;
            }
        }
        QVERIFY2(withDetail >= 0, "alguma verificacao traz formulas e valores");
        QVERIFY(!table->isDetailExpanded(withDetail));
        table->setDetailExpanded(withDetail, true);
        QVERIFY(table->isDetailExpanded(withDetail));
        QVERIFY(!sheet.memorialExpanded());
        sheet.setMemorialExpanded(true);
        QVERIFY(sheet.memorialExpanded());
        sheet.setMemorialExpanded(false);
        QVERIFY(!sheet.memorialExpanded());
    }

    // ===== A3 (Fase 3): geometria editavel =====
    void a3_editorGroupsCollapseAndKeepTheirStateWhenTheFormIsRebuilt()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        const QStringList groups = sheet.editorGroupTitles();
        QVERIFY2(groups.size() >= 2, "campos agrupados em secoes recolhiveis");
        QVERIFY(!sheet.isEditorGroupCollapsed(groups.first()));
        sheet.setEditorGroupCollapsed(groups.first(), true);
        QVERIFY(sheet.isEditorGroupCollapsed(groups.first()));
        sheet.revertEdit();
        sheet.showConnection(m.stored);
        sheet.beginEdit();   // o formulario e reconstruido: o grupo recolhido continua recolhido
        QVERIFY(sheet.isEditorGroupCollapsed(groups.first()));
        sheet.setEditorGroupCollapsed(groups.first(), false);
        QVERIFY(!sheet.isEditorGroupCollapsed(groups.first()));
    }

    void a3_drawingLegendAndTableFollowTheDraftAndFooterIsFixed()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        const QString before = sheet.dimensionsText();
        QVERIFY(!before.isEmpty());
        const double plateT = sheet.draft().values.value(QStringLiteral("plateT"), 10.0);
        sheet.setDraftValue(QStringLiteral("plateT"), plateT + 3.0);
        QVERIFY2(sheet.dimensionsText() != before, "a legenda dimensionada acompanha o rascunho");
        QVERIFY(sheet.dimensionsText().contains(QString::number(plateT + 3.0, 'f', 2)) || sheet.dimensionsText().contains(QString::number(plateT + 3.0, 'f', 1)));
        // a tabela da geometria tambem acompanha o rascunho
        QCOMPARE(sheet.geometryChecksTable()->checkCount(), sheet.checksTable()->checkCount());
        // rodape fixo
        QCOMPARE(sheet.footerButtonTexts(), (QStringList {QStringLiteral("Editar"), QStringLiteral("Aplicar"), QStringLiteral("Reverter"), QStringLiteral("Desfazer")}));
    }

    void a3_divergentFieldIsFlaggedOnTheFieldItself()
    {
        Model other;
        other.stored = endPlate();
        other.stored.values["beamD"] = 280.0;   // diverge da secao do modelo (300)
        ConnectionSheet sheet(other.callbacks());
        sheet.showConnection(other.stored);
        QVERIFY(sheet.divergentFieldKeys().contains(QStringLiteral("beamD")));   // ajuste 0.2: os campos estao sempre visiveis, a divergencia tambem
        sheet.beginEdit();
        QVERIFY(sheet.divergentFieldKeys().contains(QStringLiteral("beamD")));
        QVERIFY(sheet.useModelDimensions());
        QVERIFY(sheet.divergentFieldKeys().isEmpty());
    }

    // ===== P1/P11: "Preencher com o valor padrao para eu revisar" =====
    void p1_fillMissingDefaultsIsAnExplicitUndoableActionAndMarksTheOrigin()
    {
        setRequiredKeysEnforcedTypes({NodeConnection::kEndPlate});
        Model m;
        m.stored = endPlate();
        m.stored.values.remove(QStringLiteral("plateT"));
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        QVERIFY2(sheet.state().resistance == ResistanceStatus::Unverifiable, "chave obrigatoria ausente: NAO VERIFICAVEL");
        QVERIFY(sheet.verificationsText().contains(QStringLiteral("Dados ausentes")));
        QVERIFY(!sheet.fillMissingWithDefaults());   // so na edicao: nunca sozinho
        sheet.beginEdit();
        QVERIFY(sheet.missingRequiredKeys().contains(QStringLiteral("plateT")));
        QVERIFY(sheet.fillMissingWithDefaults());
        QVERIFY(sheet.missingRequiredKeys().isEmpty());
        QCOMPARE(sheet.pendingDefaultKeys(), (QStringList {QStringLiteral("plateT")}));
        QVERIFY(sheet.canUndo());
        sheet.setDraftValue(QStringLiteral("plateT"), 12.5);   // revisar o campo tira a marca
        QVERIFY(sheet.pendingDefaultKeys().isEmpty());
        QVERIFY(sheet.undo());
        QVERIFY(sheet.undo());
        QVERIFY(sheet.missingRequiredKeys().contains(QStringLiteral("plateT")));
        setRequiredKeysEnforcedTypes({});
    }

    // Fase 9, frente 2.3: a ficha diz o que falta, onde e por que, e "Ir para o campo" abre a edicao com o foco no campo
    void f9_missingDataMessageAndGoToField()
    {
        setRequiredKeysEnforcedTypes({NodeConnection::kEndPlate});
        Model m;
        m.stored = endPlate();
        m.stored.values.remove(QStringLiteral("plateT"));
        ConnectionSheet sheet(m.callbacks());
        sheet.resize(1200, 800);
        sheet.show();
        sheet.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&sheet));
        sheet.showConnection(m.stored);
        QVERIFY(sheet.missingDataText().startsWith(QStringLiteral("Falta informar: Espessura da chapa")));
        QVERIFY2(sheet.missingDataText().contains(QStringLiteral("aba Geometria")) && sheet.missingDataText().contains(QStringLiteral("Sem ele")), qPrintable(sheet.missingDataText()));
        QVERIFY(!sheet.missingDataText().contains(QStringLiteral("chave"), Qt::CaseInsensitive));
        QVERIFY(!sheet.goToFieldButton()->isHidden());   // a aba Geometria pode nao ser a atual
        QVERIFY(sheet.goToField());
        QTest::qWait(30);
        QCOMPARE(sheet.lastGoToFieldKey(), QStringLiteral("plateT"));   // o foco real depende da janela estar ativa (offscreen nao ativa); o alvo e a aba sao verificaveis
        QVERIFY(sheet.fieldVisible(QStringLiteral("plateT")));
        QVERIFY(sheet.isEditing());
        setRequiredKeysEnforcedTypes({});
    }

    // Ajuste 0.2: a geometria esta SEMPRE visivel e editavel; mexer num campo abre um rascunho (so vale ao Aplicar)
    void a3_fieldsAreAlwaysVisibleAndEditingAFieldStartsADraft()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.resize(1100, 700);
        sheet.show();
        sheet.showConnection(m.stored);
        QApplication::processEvents();
        QVERIFY2(!sheet.isEditing(), "abrir a ficha nao inicia edicao");
        QVERIFY2(sheet.editorGroupTitles().size() >= 2, "campos em grupos desde a abertura");
        QVERIFY2(sheet.editableFieldCount() > 5, "campos editaveis visiveis sem clicar em Editar");
        QVERIFY(sheet.geometryChecksTable()->minimumHeight() >= 150);
        const double before = m.stored.values.value(QStringLiteral("plateT"));
        QVERIFY(sheet.editField(QStringLiteral("plateT"), before + 2.0));   // o mesmo caminho do campo da tela
        QVERIFY(sheet.isEditing());
        QVERIFY(sheet.isModified());
        QCOMPARE(sheet.draft().values.value(QStringLiteral("plateT")), before + 2.0);
        QCOMPARE(m.stored.values.value(QStringLiteral("plateT")), before);   // nada vale ate Aplicar
        QVERIFY(sheet.applyEnabled());
        sheet.revertEdit();
        QVERIFY(!sheet.isModified());
    }

    // IM-3 (auditoria): a elevacao cotada representa a geometria REAL — mesmo numero de parafusos e mesma altura de chapa da lista de pecas, posicoes pelo passo real
    void im3_elevationMatchesThePartsList()
    {
        using Structura::UI::ConnectionPreview;
        ConnectionService::BeamInfo beam;
        beam.family = QStringLiteral("W Laminado");
        beam.depth = 310.0;
        beam.bf = 165.0;
        beam.tw = 5.8;
        beam.tf = 9.7;
        beam.area = 4940.0;
        beam.fy = 345.0;
        beam.fu = 450.0;
        for (const int type : {static_cast<int>(NodeConnection::kEndPlate), 147, static_cast<int>(NodeConnection::kShearTab), static_cast<int>(NodeConnection::kDoubleAngle)}) {
            NodeConnection c = ConnectionService::makeDefault(type, beam, 250.0, 400.0);
            if (type == NodeConnection::kEndPlate || type == 147) {
                c.values["tRows"] = 2.0;
                c.values["sRows"] = 1.0;
            } else {
                c.values["rows"] = 4.0;
            }
            const auto e = ConnectionService::evaluate(c, ConnectionService::Forces {}, ConnectionService::withoutModel());
            ConnectionService::Evaluation raw = ConnectionService::evaluateUngated(c, ConnectionService::Forces {});
            int boltsInParts = 0;
            double heightInParts = 0.0;
            auto parts = raw.parts;
            if (type == NodeConnection::kEndPlate || type == 147) {   // a lista de pecas da chapa de extremidade (a mesma funcao que a avaliacao usa)
                parts = Structura::Design::Connections::partsEndPlate(ConnectionService::endPlateInput(c));
            }
            for (const auto &part : parts) {
                const QString text = QString::fromStdString(part.description);
                if (boltsInParts == 0 && text.startsWith(QStringLiteral("Parafuso"))) {
                    boltsInParts = part.quantity;
                }
                const QRegularExpression chapa(QStringLiteral("^Chapa.* x (\\d+) mm|comprimento (\\d+) mm"));
                const auto match = chapa.match(text);
                if (heightInParts == 0.0 && match.hasMatch()) {
                    heightInParts = (match.captured(1).isEmpty() ? match.captured(2) : match.captured(1)).toDouble();
                }
            }
            const auto model = ConnectionPreview::elevation(c);
            const QString where = QStringLiteral("tipo %1").arg(type);
            QVERIFY2(model.faithful, qPrintable(where));
            QVERIFY2(boltsInParts > 0 && heightInParts > 0.0, qPrintable(where));
            QCOMPARE(static_cast<int>(model.boltRowsMm.size()) * model.boltsPerRow, boltsInParts);
            QVERIFY2(std::abs(model.plateHeightMm - heightInParts) <= 0.5, qPrintable(where + QStringLiteral(" chapa %1 x pecas %2").arg(model.plateHeightMm).arg(heightInParts)));
            // posicoes: fileiras consecutivas do mesmo lado distam exatamente o passo
            const double pitch = c.values.value(QStringLiteral("pitch"));
            bool pitchSeen = false;
            for (int i = 1; i < model.boltRowsMm.size(); ++i) {
                pitchSeen = pitchSeen || std::abs(std::abs(model.boltRowsMm.at(i) - model.boltRowsMm.at(i - 1)) - pitch) < 1e-6;
            }
            QVERIFY2(pitchSeen, qPrintable(where + QStringLiteral(" passo real")));
            Q_UNUSED(e);
        }
        // sem a altura da viga nao ha como ser fiel: esquema sem cotas
        NodeConnection poor = ConnectionService::makeDefault(NodeConnection::kEndPlate, beam, 250.0, 400.0);
        poor.values.remove(QStringLiteral("beamD"));
        QVERIFY(!ConnectionPreview::elevation(poor).faithful);
    }

    // IM-4 (auditoria): um so controle por valor no formulario (fadiga em 135/147/161, aco em 143, fw em 147, db em 125), sem perder nenhuma chave
    void im4_oneControlPerValueInTheEditorForm()
    {
        ConnectionService::BeamInfo beam;
        beam.family = QStringLiteral("W Laminado");
        beam.depth = 310.0;
        beam.bf = 165.0;
        beam.tw = 5.8;
        beam.tf = 9.7;
        beam.area = 4940.0;
        beam.fy = 345.0;
        beam.fu = 450.0;
        QStringList problems;
        for (const int type : {135, 147, 161, 162, 163, 164, 165, 143, 125}) {
            Model m;
            m.stored = ConnectionService::makeDefault(type, beam, 250.0, 400.0);
            m.stored.id = 7;
            m.stored.nodeId = 10;
            m.stored.memberId = 14;
            ConnectionSheet sheet(m.callbacks());
            sheet.showConnection(m.stored);
            sheet.beginEdit();
            QStringList keys;
            for (auto *w : sheet.findChildren<QWidget *>()) {
                const QString key = w->property("fieldKey").toString();
                if (!key.isEmpty()) {
                    keys << key;
                }
            }
            QSet<QString> expected;
            for (const auto &def : ConnectionService::fields(type)) {
                expected.insert(def.key);
            }
            if (keys.size() != expected.size() || QSet<QString>(keys.begin(), keys.end()) != expected) {
                problems << QStringLiteral("tipo %1: %2 controles para %3 chaves").arg(type).arg(keys.size()).arg(expected.size());
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
    }

    // IM-5 (auditoria): a legenda de dimensoes nunca cobre o desenho, em nenhuma altura da ficha
    void im5_dimensionsLegendNeverCoversTheDrawing()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        auto *tabs = sheet.findChild<QTabWidget *>();
        QVERIFY(tabs);
        tabs->setCurrentIndex(1);
        sheet.show();
        auto *preview = sheet.findChild<QWidget *>(QStringLiteral("geometryPreview"));
        auto *legend = sheet.findChild<QWidget *>(QStringLiteral("dimensionsLegend"));
        QVERIFY(preview && legend);
        for (const QSize size : {QSize(1600, 385), QSize(1366, 300), QSize(1366, 460), QSize(1600, 900), QSize(900, 600)}) {
            sheet.resize(size);
            QTest::qWait(60);
            const QRect drawing(preview->mapTo(&sheet, QPoint(0, 0)), preview->size());
            // a legenda visivel e o que o recipiente dela deixa aparecer
            const QRegion visible = legend->visibleRegion();
            const QRect legendRect = visible.isEmpty() ? QRect() : visible.boundingRect().translated(legend->mapTo(&sheet, QPoint(0, 0)));
            QVERIFY2(legendRect.isEmpty() || !drawing.intersects(legendRect),
                     qPrintable(QStringLiteral("%1x%2: legenda (%3..%4) sobre o desenho (%5..%6)").arg(size.width()).arg(size.height()).arg(legendRect.top()).arg(legendRect.bottom()).arg(drawing.top()).arg(drawing.bottom())));
            QVERIFY2(drawing.height() >= 40, qPrintable(QStringLiteral("%1x%2: desenho com altura %3").arg(size.width()).arg(size.height()).arg(drawing.height())));
        }
    }

    // IM-8 (auditoria): virgula decimal na tabela de verificacoes, lista de pecas, cotas e resumo do grafico
    void im8_decimalCommaInTableListAndChart()
    {
        Model m;
        m.stored = endPlate();
        m.stored.values["plateT"] = 22.4;
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        const QRegularExpression point(QStringLiteral("(?<![\\w.])\\d+\\.\\d+(?![\\d]|\\.\\d)"));
        auto *table = sheet.checksTable();
        QVERIFY(table && table->checkCount() > 0);
        using Table = Structura::UI::ConnectionChecksTable;
        for (int row = 0; row < table->checkCount(); ++row) {
            for (const int col : {Table::kDemand, Table::kResistance, Table::kRatio}) {
                const QString cell = table->cellText(row, col);
                QVERIFY2(!point.match(cell).hasMatch(), qPrintable(QStringLiteral("tabela: ") + cell));
            }
        }
        const QString overview = sheet.overviewText();
        const int parts = overview.indexOf(QStringLiteral("Chapa de extremidade 22"));
        QVERIFY2(parts >= 0, qPrintable(overview));
        QVERIFY2(overview.mid(parts).contains(QStringLiteral("22,4 mm")), qPrintable(overview.mid(parts)));
        Structura::UI::MechanicalCurveWidget::Series series;
        series.resistanceOnly = true;
        series.mjRd = 123.4;
        QVERIFY2(series.statusLine(true).contains(QStringLiteral("123,4 kN·m")), qPrintable(series.statusLine(true)));
        auto *preview = sheet.findChild<Structura::UI::ConnectionPreview *>(QStringLiteral("geometryPreview"));
        QVERIFY(preview);
        const QString callouts = preview->dimensionCallouts().join(QLatin1Char(' '));
        QVERIFY2(!point.match(callouts).hasMatch(), qPrintable(callouts));
    }

    // DE-3 (auditoria): nenhum texto de roteiro interno ("Fase 4") na ficha, e o requerido concorda com "ligacao" (Rígida)
    void de3_noInternalPhaseTextsAndFeminineRequiredKind()
    {
        namespace JE = Structura::Design::JointEngine;
        QCOMPARE(QString::fromStdString(JE::requiredKindName(JE::RequiredKind::Rigid)), QStringLiteral("Rígida"));
        QCOMPARE(QString::fromStdString(JE::requiredKindName(JE::RequiredKind::SemiRigid)), QStringLiteral("Semirrígida"));
        QCOMPARE(QString::fromStdString(JE::requiredKindName(JE::RequiredKind::Pinned)), QStringLiteral("Rotulada"));
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        for (auto *label : sheet.findChildren<QLabel *>()) {
            QVERIFY2(!label->text().contains(QStringLiteral("Fase 4")), qPrintable(label->text()));
        }
        for (auto *tabs : sheet.findChildren<QTabWidget *>()) {
            for (int i = 0; i < tabs->count(); ++i) {
                QVERIFY2(!tabs->tabToolTip(i).contains(QStringLiteral("Fase 4")), qPrintable(tabs->tabToolTip(i)));
            }
        }
    }

    // IM-13 (F9): material da barra com fy/fu diferentes do aco usado pela ligacao gera AVISO (os resultados nao mudam)
    void im13_warnsWhenTheBarMaterialDiffersFromTheSteelUsed()
    {
        Model m;
        m.stored = endPlate();
        double materialFy = 250.0;
        auto callbacks = m.callbacks();
        callbacks.modelMember = [&materialFy](int) {
            ConnectionService::BeamInfo info;
            info.family = QStringLiteral("W Laminado");
            info.depth = 310.0;
            info.bf = 165.0;
            info.tw = 5.8;
            info.tf = 9.7;
            info.fy = 345.0;
            info.fu = 450.0;
            info.materialName = QStringLiteral("MR250");
            info.materialFy = materialFy;
            info.materialFu = materialFy > 0.0 ? (materialFy == 345.0 ? 450.0 : 400.0) : 0.0;
            return std::optional<ConnectionService::BeamInfo>(info);
        };
        const auto warningFor = [&]() {
            ConnectionSheet sheet(callbacks);
            sheet.showConnection(m.stored);
            auto *label = sheet.findChild<QLabel *>(QStringLiteral("presumedWarning"));
            return std::make_pair(label ? label->text() : QString(), sheet.verificationsText());
        };
        const auto differs = warningFor();
        QVERIFY2(differs.first.contains(QStringLiteral("MR250")) && differs.first.contains(QStringLiteral("345")) && differs.first.contains(QStringLiteral("250")), qPrintable(differs.first));
        materialFy = 345.0;
        const auto same = warningFor();
        QVERIFY2(!same.first.contains(QStringLiteral("MR250")), qPrintable(same.first));
        QCOMPARE(differs.second, same.second);   // o aviso nao muda nenhum resultado
        materialFy = 0.0;
        QVERIFY(!warningFor().first.contains(QStringLiteral("MR250")));
    }

    // IM-11: os valores padrao pendentes podem ser confirmados na ficha (rascunho, desfazivel)
    void im11_pendingDefaultsCanBeMarkedAsReviewed()
    {
        Model m;
        m.stored = endPlate();
        m.stored.values["pad_plateT"] = 1.0;
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        auto *button = sheet.findChild<QPushButton *>(QStringLiteral("markDefaultsReviewed"));
        QVERIFY(button && !button->isHidden());
        const double plateT = m.stored.values.value("plateT");
        button->click();
        QVERIFY(sheet.pendingDefaultKeys().isEmpty());
        QVERIFY(sheet.isEditing());
        QCOMPARE(sheet.draft().values.value("plateT"), plateT);
    }

    // BL-2: a ancoragem dos chumbadores no concreto aparece como NAO VERIFICAVEL nas bases (4, 172, 173), sem mudar o caso nem a verificacao que governam
    void bl2_anchorageIsUnverifiableAndNeverChangesTheGoverningCase()
    {
        namespace D = Structura::Design::Connections;
        using Structura::App::Services::ConnectionStateService;
        const QString anchorage = QStringLiteral("Ancoragem dos chumbadores no concreto");
        const auto forcesWith = [](double moment) {
            ConnectionService::Forces f;
            f.shear = 20.0e3;
            f.axial = -200.0e3;
            f.compression = 200.0e3;
            f.moment = moment;
            ConnectionService::ForceCase a;
            a.name = QStringLiteral("ELU1");
            a.shear = 20.0e3;
            a.axial = -200.0e3;
            a.moment = 0.2 * moment;
            ConnectionService::ForceCase b = a;
            b.name = QStringLiteral("ELU2");
            b.moment = moment;
            f.cases = {a, b};
            return f;
        };
        for (const int type : {4, 172, 173}) {
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 14;
            QVERIFY(ConnectionService::propose(c, forcesWith(20.0e6)));
            // 1) base que atende todas as verificacoes calculadas: nunca "atende"
            const auto passing = ConnectionService::evaluate(c, forcesWith(20.0e6), ConnectionService::withoutModel());
            int found = 0;
            for (const auto &check : passing.checks) {
                if (QString::fromStdString(check.name) == anchorage) {
                    ++found;
                    QVERIFY(check.status == D::CheckStatus::Unverifiable);
                }
            }
            QCOMPARE(found, 1);
            QCOMPARE(passing.summary().failed, 0);
            QVERIFY(!passing.approved());
            QVERIFY(passing.maxRatio >= D::kUnverifiableEtaFloor);   // eta guardado: nunca um numero que pareca aprovacao
            QVERIFY2(passing.governing != anchorage && !passing.governing.isEmpty(), qPrintable(passing.governing));
            const auto passingCalculated = ConnectionService::evaluateUngated(c, forcesWith(20.0e6));
            QCOMPARE(passing.governing, passingCalculated.governing);
            QVERIFY(!passing.governingCase.isEmpty());
            QCOMPARE(passing.governingCase, passingCalculated.governingCase);
            const auto state = ConnectionStateService::fromEvaluation(c, passing);
            const QString text = ConnectionStateService::resistanceText(state);
            QVERIFY2(text.startsWith(QStringLiteral("⊘ não verificável")) && !text.contains(QStringLiteral("✔")), qPrintable(text));
            QVERIFY2(text.contains(QStringLiteral("LIMITE DO MÉTODO")), qPrintable(text));
            const auto exact = ConnectionService::evaluateExactGated(c, forcesWith(20.0e6), ConnectionService::withoutModel());
            QVERIFY(!exact.approved());
            // 2) base reprovada: razao, verificacao e caso governantes sao os do calculo (a ancoragem nao participa)
            const auto failing = ConnectionService::evaluate(c, forcesWith(900.0e6), ConnectionService::withoutModel());
            const auto calculated = ConnectionService::evaluateUngated(c, forcesWith(900.0e6));
            QVERIFY(failing.summary().failed > 0);
            QCOMPARE(failing.governing, calculated.governing);
            QCOMPARE(failing.governingCase, QStringLiteral("ELU2"));
            QVERIFY(failing.maxRatio < D::kUnverifiableEtaFloor);
            QCOMPARE(failing.checks.size(), calculated.checks.size() + 2);   // as duas linhas de ancoragem: arrancamento/ruptura (limite do metodo) e aderencia (dados ausentes)
        }
        // 3) ficha
        Model m;
        m.stored = ConnectionService::makeDefault(4, ipe300(), 250.0, 400.0);
        m.stored.id = 7;
        m.stored.nodeId = 10;
        m.stored.memberId = 14;
        QVERIFY(ConnectionService::propose(m.stored, forcesWith(20.0e6)));
        auto callbacks = m.callbacks();
        callbacks.forces = [forcesWith](const NodeConnection &) { return std::optional<ConnectionService::Forces>(forcesWith(20.0e6)); };
        ConnectionSheet sheet(callbacks);
        sheet.showConnection(m.stored);
        const auto *chip = sheet.findChild<QLabel *>(QStringLiteral("chipResistance"));
        QVERIFY(chip);
        QVERIFY2(chip->text().contains(QStringLiteral("⊘")) && !chip->text().contains(QStringLiteral("✔")), qPrintable(chip->text()));
        QVERIFY(sheet.verificationsText().contains(anchorage));
    }

    // Frente 2: ancoragem dos chumbadores POR ADERENCIA (NBR 6118:2023, 9.3.2.1, 9.4.2.4, 9.4.2.5). Calculo manual: fck = 25 MPa, phi = 25 mm, fyk = 250 MPa, gamac = 1,4:
    // fct,m = 0,3 x 25^(2/3) = 2,5650; fctd = 0,7 x 2,5650/1,4 = 1,2825 MPa; fyd = 250/1,15 = 217,39 MPa; Ft,Sd = 100 kN => As,calc = 460,0 mm2; As,ef = 490,87 mm2.
    // (a) CA-50 (eta1 = 2,25), boa (eta2 = 1,0), reta: fbd = 2,8856; phi fyd/(4 fbd) = 470,9 < 25 phi = 625 => lb = 625; lb,min = max(187,5 ; 250 ; 100) = 250; lb,nec = 625 x 0,9371 = 585,7 mm.
    // (b) CA-25 (eta1 = 1,0), ma (eta2 = 0,7), gancho (alpha = 0,7): fbd = 0,8977; lb = 1513,5 mm; lb,min = 454,0; lb,nec = 0,7 x 1513,5 x 0,9371 = 992,8 mm.
    // Sem tracao (Ft,Sd = 0) em (b): lb,nec = lb,min = 454,0 mm.
    void bl2_anchorageByBondFollowsNbr6118AndNeverReplacesTheOtherModes()
    {
        namespace D = Structura::Design::Connections;
        D::BasePlateInput in;
        in.fck = 25.0;
        in.gammaC = 1.4;
        in.anchorDiameter = 25.0;
        in.anchorFy = 250.0;
        in.anchorEmbed = 700.0;
        in.anchorHook = 1;
        in.anchorBond = 1;
        in.anchorSurface = 2;
        auto r = D::anchorageByBond(in, 100.0e3);
        QVERIFY(r.complete);
        QVERIFY(std::abs(r.fctd - 1.28248196) < 1e-6);
        QVERIFY(std::abs(r.fbd - 2.88558441) < 1e-6);
        QVERIFY(std::abs(r.fyd - 217.3913043) < 1e-6);
        QVERIFY(std::abs(r.lb - 625.0) < 1e-9);   // o minimo 25 phi (9.4.2.4) governa
        QVERIFY(std::abs(r.asCalc - 460.0) < 1e-9 && std::abs(r.asEf - 490.8738521) < 1e-6);
        QVERIFY(std::abs(r.lbMin - 250.0) < 1e-9);
        QVERIFY(std::abs(r.lbNec - 585.6901906) < 1e-6);
        in.anchorSurface = 1;
        in.anchorBond = 2;
        in.anchorHook = 2;
        r = D::anchorageByBond(in, 100.0e3);
        QVERIFY(std::abs(r.fbd - 0.89773737) < 1e-6);
        QVERIFY(std::abs(r.lb - 1513.4667382) < 1e-6);
        QVERIFY(std::abs(r.lbMin - 454.0400215) < 1e-6);
        QVERIFY(std::abs(r.lbNec - 992.7933370) < 1e-6);
        QVERIFY(std::abs(D::anchorageByBond(in, 0.0).lbNec - 454.0400215) < 1e-6);
        // dados ausentes: nada e presumido, cada item faltante e nomeado
        D::BasePlateInput empty;
        empty.fck = 25.0;
        const auto missing = D::anchorageByBond(empty, 0.0);
        QVERIFY(!missing.complete && missing.missing.size() >= 4);
        const auto missingCheck = D::anchorageBondCheck(empty, 0.0);
        QVERIFY(missingCheck.status == D::CheckStatus::Unverifiable);
        QVERIFY(QString::fromStdString(missingCheck.reason).contains(QStringLiteral("comprimento embutido")));

        // no servico: base antiga (sem os campos) => aderencia NAO VERIFICAVEL por dados ausentes, depois do limite do metodo; a causa continua LIMITE DO METODO
        NodeConnection c = ConnectionService::makeDefault(4, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        ConnectionService::Forces f;
        f.shear = 20.0e3;
        f.axial = -200.0e3;
        f.compression = 200.0e3;
        f.moment = 20.0e6;
        ConnectionService::ForceCase fc;
        fc.name = QStringLiteral("ELU1");
        fc.shear = 20.0e3;
        fc.axial = -200.0e3;
        fc.moment = 20.0e6;
        f.cases = {fc};
        QVERIFY(ConnectionService::propose(c, f));
        auto indexOf = [](const ConnectionService::Evaluation &e, const char *name) {
            for (int i = 0; i < static_cast<int>(e.checks.size()); ++i) {
                if (e.checks[static_cast<size_t>(i)].name == name) {
                    return i;
                }
            }
            return -1;
        };
        const auto old = ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
        const int oldBond = indexOf(old, "Ancoragem dos chumbadores por aderência");
        const int oldOther = indexOf(old, "Ancoragem dos chumbadores no concreto");
        QVERIFY(oldBond >= 0 && oldOther >= 0 && oldOther < oldBond);
        QVERIFY(old.checks[static_cast<size_t>(oldBond)].status == D::CheckStatus::Unverifiable);
        QVERIFY(!old.approved());
        QVERIFY2(Structura::App::Services::ConnectionStateService::resistanceText(Structura::App::Services::ConnectionStateService::fromEvaluation(c, old)).contains(QStringLiteral("LIMITE DO MÉTODO")), "a causa da base antiga segue sendo o limite do método");
        // com os dados informados e embutimento suficiente: a aderencia e calculada (atende), mas o arrancamento/cone/ruptura do concreto seguem NAO VERIFICAVEIS: nunca "atende"
        c.values[QStringLiteral("anchorFy")] = 250.0;
        c.values[QStringLiteral("anchorSurface")] = 2.0;
        c.values[QStringLiteral("anchorEmbed")] = 700.0;
        c.values[QStringLiteral("anchorHook")] = 1.0;
        c.values[QStringLiteral("anchorBond")] = 1.0;
        const auto full = ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
        const int fullBond = indexOf(full, "Ancoragem dos chumbadores por aderência");
        QVERIFY(fullBond >= 0 && full.checks[static_cast<size_t>(fullBond)].status == D::CheckStatus::Evaluated);
        QVERIFY(full.checks[static_cast<size_t>(fullBond)].ok());
        const int fullOther = indexOf(full, "Ancoragem dos chumbadores no concreto");
        QVERIFY(fullOther >= 0 && full.checks[static_cast<size_t>(fullOther)].status == D::CheckStatus::Unverifiable);
        QVERIFY(QString::fromStdString(full.checks[static_cast<size_t>(fullOther)].reason).contains(QStringLiteral("breakout")));
        QCOMPARE(QString::fromStdString(full.checks[static_cast<size_t>(fullOther)].statusLabel()), QStringLiteral("NÃO VERIFICÁVEL — LIMITE DO MÉTODO"));
        QVERIFY(!full.approved());
        // embutimento curto: reprova pela aderencia (lb,nec = lb,min = 250 mm > 200 mm)
        c.values[QStringLiteral("anchorEmbed")] = 200.0;
        const auto shortEmbed = ConnectionService::evaluate(c, f, ConnectionService::withoutModel());
        QVERIFY(shortEmbed.summary().failed > 0);
        const int shortBond = indexOf(shortEmbed, "Ancoragem dos chumbadores por aderência");
        QVERIFY(shortBond >= 0 && !shortEmbed.checks[static_cast<size_t>(shortBond)].ok());
    }

    // IM-6: grafico M-teta com eixos graduados em mrad e kN.m, limites rotulados, 2/3 Mj,Rd, legenda e os dois sentidos no 1o quadrante, sem corte
    void im6_curveHasAxesLimitsLegendAndBothDirectionsInTheFirstQuadrant()
    {
        using Chart = Structura::UI::MechanicalCurveWidget;
        Chart::Series pos;
        pos.available = true;
        pos.sIni = 10000.0;
        pos.mjRd = 40.0;
        pos.points = {{0.0, 0.0}, {0.002667, 26.67}, {0.006, 35.0}, {0.012, 40.0}};
        Chart::Series neg = pos;
        neg.mjRd = 38.0;
        neg.points = {{0.0, 0.0}, {0.002533, 25.33}, {0.006, 33.0}, {0.011, 38.0}};
        Chart chart;
        chart.setMinimumHeight(140);   // como na ficha
        chart.setDual(pos, neg);
        chart.setStiffnessLimits(640.0, 32000.0);
        for (const QSize size : {QSize(900, 380), QSize(560, 180)}) {
            chart.resize(size);
            chart.grab();
            QStringList all;
            for (const auto &text : chart.drawnTexts()) {
                all << text.text;
                QVERIFY2(QRectF(0, 0, size.width(), size.height()).contains(text.rect),
                         qPrintable(QStringLiteral("cortado em %1x%2: %3 [%4 %5 %6 %7]").arg(size.width()).arg(size.height()).arg(text.text).arg(text.rect.x()).arg(text.rect.y()).arg(text.rect.width()).arg(text.rect.height())));
            }
            const QString joined = all.join(QLatin1Char('|'));
            for (const char *expected : {"Rotação θ (mrad)", "|M| (kN·m)", "limite rígida", "limite rotulada", "2/3 Mj,Rd", "Mj,Rd", "Positivo", "Negativo"}) {
                QVERIFY2(joined.contains(QString::fromUtf8(expected)), qPrintable(QStringLiteral("%1 ausente: %2").arg(QString::fromUtf8(expected), joined)));
            }
            QVERIFY2(all.contains(QStringLiteral("0")) && all.size() >= 12, qPrintable(joined));   // marcas graduadas
            for (const bool positive : {true, false}) {
                const QPointF end = chart.curveEndPixel(positive);
                QVERIFY2(end.x() > chart.plotRect().left() && end.x() <= chart.plotRect().right() && end.y() >= chart.plotRect().top() && end.y() < chart.plotRect().bottom(), "1o quadrante");
                QVERIFY2(end.x() > chart.plotRect().center().x(), "origem no canto inferior esquerdo: a curva vai ate a direita");
            }
        }
    }

    // IM-6: na altura normal do painel o grafico aparece inteiro, sem rolar
    void im6_chartIsNotCutInTheNormalPanelHeight()
    {
        Model m;
        m.stored = endPlate();
        auto callbacks = m.callbacks();
        ConnectionSheet sheet(callbacks);
        sheet.showConnection(m.stored);
        auto *tabs = sheet.findChild<QTabWidget *>();
        QVERIFY(tabs);
        for (const QSize size : {QSize(1600, 389), QSize(1366, 420), QSize(1500, 900)}) {
            sheet.resize(size);
            sheet.show();
            tabs->setCurrentIndex(2);
            QTest::qWait(80);
            auto *chart = sheet.findChild<QWidget *>(QStringLiteral("mechanicalChart"));
            QVERIFY(chart);
            const QRect visible = chart->visibleRegion().boundingRect();
            QVERIFY2(visible.height() >= chart->height() - 1 && chart->height() >= 140,
                     qPrintable(QStringLiteral("%1x%2: visivel %3 de %4").arg(size.width()).arg(size.height()).arg(visible.height()).arg(chart->height())));
        }
    }

    // na altura normal da janela a ficha mostra o grafico inteiro E as primeiras linhas da tabela de componentes, sem rolar
    void mechanicalTabShowsChartAndComponentRowsAtTheDefaultPanelHeight()
    {
        QVERIFY(ConnectionSheet::preferredTopHeight(640) >= 480);       // janela 900 px: a ficha recebe mais altura...
        QVERIFY(640 - ConnectionSheet::preferredTopHeight(640) >= 120); // ...e o modelo 3D continua visivel
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        auto *tabs = sheet.findChild<QTabWidget *>();
        QVERIFY(tabs);
        for (const QSize size : {QSize(1600, 520), QSize(1366, 560)}) {
            sheet.resize(size);
            sheet.show();
            tabs->setCurrentIndex(2);
            QTest::qWait(80);
            auto *chart = sheet.findChild<QWidget *>(QStringLiteral("mechanicalChart"));
            auto *table = sheet.findChild<QTableWidget *>(QStringLiteral("componentsTable"));
            QVERIFY(chart && table && table->rowCount() > 0);
            QVERIFY(chart->visibleRegion().boundingRect().height() >= chart->height() - 1 && chart->height() >= 140);
            const int rowsVisible = table->viewport()->visibleRegion().boundingRect().height() / std::max(1, table->rowHeight(0));
            QVERIFY2(rowsVisible >= 2, qPrintable(QStringLiteral("%1x%2: %3 linhas de componentes visiveis (grafico %4 px)").arg(size.width()).arg(size.height()).arg(rowsVisible).arg(chart->height())));
        }
    }

    void sheetFitsCommonResolutions()
    {
        Model m;
        m.stored = endPlate();
        for (const QSize size : {QSize(1366, 768), QSize(1600, 900)}) {
            ConnectionSheet sheet(m.callbacks());
            sheet.showConnection(m.stored);
            sheet.beginEdit();
            sheet.resize(std::min(900, static_cast<int>(size.width() * 0.7)), std::min(700, static_cast<int>(size.height() * 0.85)));
            sheet.show();
            QApplication::processEvents();
            QVERIFY2(sheet.minimumSizeHint().width() <= size.width() && sheet.minimumSizeHint().height() <= size.height(), qPrintable(QStringLiteral("a ficha deve caber na tela: minimo %1x%2 em %3x%4").arg(sheet.minimumSizeHint().width()).arg(sheet.minimumSizeHint().height()).arg(size.width()).arg(size.height())));
        }
    }

    // X3(g): abrir em edicao sem alterar nada nao diz "rascunho nao aplicado"; depois de alterar, diz.
    void x3g_draftBannerOnlyAfterARealEdit()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();
        auto *banner = sheet.findChild<QLabel *>(QStringLiteral("draftBanner"));
        QVERIFY(banner);
        QVERIFY2(!banner->text().contains(QStringLiteral("rascunho não aplicado")), qPrintable(banner->text()));
        QVERIFY(banner->text().contains(QStringLiteral("nada foi alterado")));
        auto *box = sheet.findChild<QDoubleSpinBox *>();
        QVERIFY(box);
        box->setValue(box->value() + 1.0);
        QVERIFY(sheet.hasUnsavedDraft());
        QVERIFY2(banner->text().contains(QStringLiteral("rascunho não aplicado")), qPrintable(banner->text()));
    }

    // X3(j): o resumo exibido e uma tabela; o simbolo de indeterminado (que aparecia como "??") nao aparece cru e ganha legenda.
    void x3j_overviewIsATableAndSpellsIndeterminate()
    {
        Model m;
        m.stored = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        m.stored.id = 1;
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        const QString html = sheet.overviewHtml();
        QVERIFY2(html.startsWith(QStringLiteral("<table")) && html.contains(QStringLiteral("<b>Resistência</b>")), qPrintable(html.left(400)));
        QVERIFY(!html.contains(QChar(0x2047)));
        if (sheet.overviewText().contains(QChar(0x2047))) {
            QVERIFY(html.contains(QStringLiteral("Legenda — indeterminado")));
        }
    }

    // Y2(b): a pre-visualizacao rotula o pilar de dimensoes fixas da flangeada fora do no, em 3D e na elevacao.
    void y2b_previewLabelsTheIllustrativeColumn()
    {
        Structura::UI::ConnectionPreview p;
        p.resize(520, 360);
        const auto outside = ConnectionService::makeDefault(147, ipe300(), 250.0, 400.0);
        for (const bool flat : {false, true}) {
            p.setDimensioned2D(flat);
            p.setConnection(outside);
            (void)p.grab();
            QVERIFY(p.property("illustrativeNote").toString().contains(QStringLiteral("ilustrativo")));
        }
        p.setConnection(ConnectionService::makeDefault(135, ipe300(), 250.0, 400.0));
        (void)p.grab();
        QVERIFY(p.property("illustrativeNote").toString().isEmpty());
    }

    // Y3(b): o aviso de conflito aparece NA FICHA quando o requisito calculado do no e "Rigida", e so nesse caso.
    void y3b_sheetWarnsFlexibleTypeAgainstComputedRigidRequirement()
    {
        namespace JE = Structura::Design::JointEngine;
        using Structura::App::Services::ConnectionMechanicalBoth;
        for (const auto required : {JE::RequiredKind::Rigid, JE::RequiredKind::Pinned}) {
            Model m;
            m.stored = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
            m.stored.id = 3;
            m.stored.nodeId = 10;
            m.stored.memberId = 14;
            auto cb = m.callbacks();
            cb.stateInputs = [orig = cb.stateInputs, required](const NodeConnection &c) {
                StateInputs in = orig(c);
                in.youngMPa = 200000.0;
                in.requirement = [required](const ConnectionMechanicalBoth &) {
                    JE::DirectionalComparison dc;
                    dc.positive.required = required;
                    dc.negative = dc.positive;
                    return std::optional<JE::DirectionalComparison>(dc);
                };
                return in;
            };
            ConnectionSheet sheet(cb);
            sheet.showConnection(m.stored);
            const QString warning = ConnectionService::flexibleAgainstRigidWarning(NodeConnection::kShearTab);
            QVERIFY(!warning.isEmpty());
            QCOMPARE(sheet.overviewText().contains(warning), required == JE::RequiredKind::Rigid);
        }
    }

    // Y3(b): o seletor reabre com a ultima tipologia marcada, mesmo que tenha sido fechado sem aplicar.
    void y3b_selectorReopensWithTheLastTypeSelected()
    {
        using Structura::UI::TypologySelectionDialog;
        int remembered = -1;
        int seen = -2;
        const int chosen = NodeConnection::kDoubleAngle;
        auto answer = [&](bool select) {
            QTimer::singleShot(0, qApp, [&, select]() {
                auto *dialog = dynamic_cast<TypologySelectionDialog *>(QApplication::activeModalWidget());
                if (!dialog) {
                    return;
                }
                seen = dialog->selectedType();
                if (select) {
                    dialog->selectType(chosen);
                }
                dialog->reject();
            });
        };
        answer(true);
        QCOMPARE(TypologySelectionDialog::pickConnectionType(nullptr, {}, {}, &remembered), -1);
        QCOMPARE(remembered, chosen);
        seen = -2;
        answer(false);
        (void)TypologySelectionDialog::pickConnectionType(nullptr, {}, {}, &remembered);
        QCOMPARE(seen, chosen);
        QCOMPARE(remembered, chosen);
    }

    // Y3(c): linha selecionada da tabela de verificacoes: texto claro sobre azul, contraste minimo 4,5 (WCAG AA), em todas as colunas e nos dois temas.
    void y3c_selectedCheckRowIsLegibleInBothThemes()
    {
        namespace D = Structura::Design::Connections;
        using Structura::UI::ConnectionChecksTable;
        auto luminance = [](QRgb c) {
            auto channel = [](int v) {
                const double x = v / 255.0;
                return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * channel(qRed(c)) + 0.7152 * channel(qGreen(c)) + 0.0722 * channel(qBlue(c));
        };
        D::Check information = D::informationCheck("Premissa da alma na linha de furos", "6.5.1", {"texto"});
        D::Check failing;
        failing.name = "Chapa: rasgamento";
        failing.clause = "6.5.6";
        failing.demand = 200.0e3;
        failing.resistance = 100.0e3;
        failing.unit = "kN";
        for (const auto mode : {Structura::UI::Theme::Mode::Light, Structura::UI::Theme::Mode::Dark}) {
            Structura::UI::Theme::apply(mode, false);
            ConnectionChecksTable table;
            table.resize(1100, 300);
            table.setChecks({information, failing});
            table.show();
            QTest::qWait(30);
            for (int row = 0; row < table.topLevelItemCount(); ++row) {
                auto *item = table.topLevelItem(row);
                table.setCurrentItem(item);
                item->setExpanded(true);
                QTest::qWait(30);
                const QImage image = table.viewport()->grab().toImage();
                for (int column = 0; column < table.columnCount(); ++column) {
                    if (item->text(column).isEmpty()) {
                        continue;
                    }
                    const QRect cell(table.columnViewportPosition(column), table.visualItemRect(item).top(), table.columnWidth(column), table.visualItemRect(item).height());
                    QRect area = cell.adjusted(3, 3, -3, -3).intersected(image.rect());
                    if (column == ConnectionChecksTable::kRatio) {
                        area.setWidth(std::min(area.width(), QFontMetrics(table.font()).horizontalAdvance(QStringLiteral("0,000"))));   // so o numero: a barra fica a direita
                    }
                    QHash<QRgb, int> histogram;
                    for (int y = area.top(); y <= area.bottom(); ++y) {
                        for (int x = area.left(); x <= area.right(); ++x) {
                            ++histogram[image.pixel(x, y)];
                        }
                    }
                    QRgb background = 0;
                    int most = 0;
                    for (auto it = histogram.constBegin(); it != histogram.constEnd(); ++it) {
                        if (it.value() > most) {
                            most = it.value();
                            background = it.key();
                        }
                    }
                    double lightest = 0.0;
                    for (auto it = histogram.constBegin(); it != histogram.constEnd(); ++it) {
                        lightest = std::max(lightest, luminance(it.key()));
                    }
                    const double contrast = (lightest + 0.05) / (luminance(background) + 0.05);
                    const QString where = QStringLiteral("tema %1, linha %2, coluna %3, fundo %4, contraste %5")
                                              .arg(int(mode)).arg(row).arg(column).arg(QColor(background).name()).arg(contrast, 0, 'f', 2);
                    QVERIFY2(qBlue(background) > qRed(background) + 40, qPrintable(QStringLiteral("fundo nao e azul: ") + where));
                    QVERIFY2(contrast >= 4.5, qPrintable(where));
                }
            }
        }
        Structura::UI::Theme::apply(Structura::UI::Theme::Mode::Light, false);
    }

    // X3(b): orientacao do divisor. 1366 px fica empilhado; janela larga fica lado a lado com a ficha nunca abaixo do minimo; recolher o 3D e lembrado.
    void x3b_splitterIsSideBySideOnlyWhenTheSheetKeepsItsMinimumWidth()
    {
        using Structura::UI::WorkSplitter;
        QCOMPARE(WorkSplitter::orientationFor(1366), Qt::Vertical);
        QCOMPARE(WorkSplitter::orientationFor(1920), Qt::Horizontal);
        QCOMPARE(WorkSplitter::orientationFor(1920, 1200), Qt::Vertical);   // pagina que pede mais largura do que 55 % empilha
        QCoreApplication::setOrganizationName(QStringLiteral("StructuraTests"));   // QSettings precisa de um nome proprio (nao toca nas preferencias do programa)
        QCoreApplication::setApplicationName(QStringLiteral("TestConnectionSheet"));
        QSettings().remove(QStringLiteral("workSplitter"));
        QWidget host;
        auto *split = new WorkSplitter(&host);
        auto *top = new QWidget(split);
        auto *model = new QWidget(split);
        split->addWidget(top);
        split->addWidget(model);
        host.resize(1920, 1000);
        split->resize(1920, 1000);
        host.show();
        split->setPage(QStringLiteral("sheet"), 0, 0.8);
        QTest::qWait(30);
        QCOMPARE(split->orientation(), Qt::Horizontal);
        QVERIFY2(top->width() >= WorkSplitter::kMinSheetWidth, qPrintable(QString::number(top->width())));
        QVERIFY(std::abs(top->width() - 1056) <= 6);   // 55 %
        split->resize(1366, 700);
        QTest::qWait(30);
        QCOMPARE(split->orientation(), Qt::Vertical);
        QVERIFY(top->width() >= 1360 && top->height() > model->height());
        split->setModelCollapsed(true);
        QVERIFY(model->isHidden() && split->modelCollapsed());
        top->hide();
        split->applyModelVisibility();
        QVERIFY2(!model->isHidden(), "sem a area de trabalho o modelo sempre volta");
        top->show();
        split->setModelCollapsed(false);
        QVERIFY(!model->isHidden());
        QSettings().remove(QStringLiteral("workSplitter"));
    }

    // X3(b): na largura minima da ficha (lado a lado) nenhuma aba pede rolagem horizontal, nenhum widget passa da borda e nenhum rotulo/botao de uma linha fica cortado.
    void x3b_noTabNeedsHorizontalScrollOrClipsAtTheMinimumSheetWidth_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("lado a lado (largura minima)") << static_cast<int>(Structura::UI::WorkSplitter::kMinSheetWidth);
        QTest::newRow("empilhada (notebook 1366)") << 1366;
    }
    void x3b_noTabNeedsHorizontalScrollOrClipsAtTheMinimumSheetWidth()
    {
        QFETCH(int, width);
        QStringList problems;
        for (const int type : {static_cast<int>(NodeConnection::kEndPlate), static_cast<int>(NodeConnection::kShearTab), static_cast<int>(NodeConnection::kGusset)}) {
            Model m;
            m.stored = type == NodeConnection::kEndPlate ? endPlate() : ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            m.stored.id = 1;
            ConnectionSheet sheet(m.callbacks());
            sheet.resize(width, 900);
            sheet.showConnection(m.stored);
            sheet.beginEdit();
            sheet.show();
            QTest::qWait(60);
            if (sheet.width() > width) {
                problems << QStringLiteral("tipo %1: a ficha nao encolhe para %2 px (ficou %3)").arg(type).arg(width).arg(sheet.width());
            }
            auto *tabs = sheet.findChild<QTabWidget *>();
            QVERIFY(tabs);
            for (int i = 0; i < tabs->count(); ++i) {
                if (!tabs->isTabEnabled(i)) {
                    continue;
                }
                tabs->setCurrentIndex(i);
                QTest::qWait(60);
                const QString where = QStringLiteral("tipo %1, aba %2").arg(type).arg(tabs->tabText(i));
                for (auto *area : sheet.findChildren<QAbstractScrollArea *>()) {
                    if (area->isVisible() && area->horizontalScrollBar()->maximum() > 0) {
                        problems << QStringLiteral("%1: rolagem horizontal em %2 '%3' (+%4 px)").arg(where, QString::fromLatin1(area->metaObject()->className()), area->objectName()).arg(area->horizontalScrollBar()->maximum());
                    }
                }
                for (auto *w : sheet.findChildren<QWidget *>()) {
                    if (!w->isVisible()) {
                        continue;
                    }
                    const auto *label = qobject_cast<QLabel *>(w);
                    const auto *button = qobject_cast<QAbstractButton *>(w);
                    const bool field = label || button || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QComboBox *>(w);
                    if (!field) {
                        continue;
                    }
                    const int right = w->mapTo(&sheet, QPoint(w->width(), 0)).x();
                    if (right > sheet.width() + 1) {
                        problems << QStringLiteral("%1: %2 '%3' passa da borda (%4 px)").arg(where, QString::fromLatin1(w->metaObject()->className()), label ? label->text().left(50) : w->objectName()).arg(right - sheet.width());
                    }
                    if (label && !label->wordWrap() && !label->text().isEmpty() && label->width() + 1 < label->sizeHint().width()) {
                        problems << QStringLiteral("%1: rotulo cortado '%2' (%3 de %4 px)").arg(where, label->text().left(60)).arg(label->width()).arg(label->sizeHint().width());
                    }
                    if (button && !button->text().isEmpty() && button->width() + 1 < button->minimumSizeHint().width()) {
                        problems << QStringLiteral("%1: botao cortado '%2'").arg(where, button->text());
                    }
                }
            }
        }
        problems.removeDuplicates();
        QVERIFY2(problems.isEmpty(), qPrintable(problems.mid(0, 25).join(QStringLiteral(" | "))));
    }

    // Bloco 1, item 2 (revisto em X3b): campos da Geometria com largura limitada (~140-220 px), valor ao lado do rotulo, UMA coluna.
    void b1_2_geometryFieldsHaveBoundedWidthBesideLabelInOneColumn()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.resize(1366, 700);
        sheet.showConnection(m.stored);
        sheet.show();
        for (auto *tabs : sheet.findChildren<QTabWidget *>()) {
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->tabText(i) == QStringLiteral("Geometria")) {
                    tabs->setCurrentIndex(i);
                }
            }
        }
        QTest::qWait(80);

        QList<QDoubleSpinBox *> visibleSpins;
        for (auto *spin : sheet.findChildren<QDoubleSpinBox *>()) {
            if (spin->isVisible()) {
                visibleSpins.append(spin);
                QVERIFY2(spin->width() >= 120 && spin->width() <= 220,
                         qPrintable(QStringLiteral("campo com largura fora de [120; 220] px: %1 px").arg(spin->width())));
            }
        }
        QVERIFY(visibleSpins.size() >= 6);
        for (auto *combo : sheet.findChildren<QComboBox *>()) {
            if (combo->isVisible()) {
                QVERIFY2(combo->width() <= 220,
                         qPrintable(QStringLiteral("combo esticado demais: %1 px").arg(combo->width())));
            }
        }
        // X3(b) (substitui a regra anterior de duas colunas): uma coluna de campos (nenhum par lado a lado) e o rotulo perto do valor (<= 40 px de vao)
        int sideBySidePairs = 0;
        for (int i = 0; i < visibleSpins.size(); ++i) {
            const QPoint pi = visibleSpins.at(i)->mapTo(&sheet, QPoint(0, 0));
            for (int j = i + 1; j < visibleSpins.size(); ++j) {
                const QPoint pj = visibleSpins.at(j)->mapTo(&sheet, QPoint(0, 0));
                if (std::abs(pi.y() - pj.y()) <= 6 && std::abs(pi.x() - pj.x()) >= 180) {
                    ++sideBySidePairs;
                }
            }
        }
        QCOMPARE(sideBySidePairs, 0);
        int measured = 0;
        for (auto *spin : visibleSpins) {
            for (auto *label : spin->parentWidget()->findChildren<QLabel *>(QString(), Qt::FindDirectChildrenOnly)) {
                if (std::abs(label->geometry().center().y() - spin->geometry().center().y()) <= 4 && label->x() < spin->x()) {
                    ++measured;
                    QVERIFY2(spin->x() - label->geometry().right() <= 40, qPrintable(QStringLiteral("valor longe do rotulo: %1 px").arg(spin->x() - label->geometry().right())));
                }
            }
        }
        QVERIFY(measured >= 4);
    }

    // U3 (Fase 3, Bloco 2): aba Classificacao / Visao geral (mockup 06_classificacao.html):
    // dois cartoes de veredito, regua logaritmica Rotulada–Semirrigida–Rigida com limites calculados e Si,
    // caixa "Por que nao atende", tabela direcional e secoes desabilitadas da Fase 4.
    void u3_classificationTabShowsVerdictCardsLogRulerDirectionalTableAndPhase4Placeholders()
    {
        namespace JE = Structura::Design::JointEngine;
        namespace JC = Structura::Design::JointClass;
        Model m;
        m.stored = endPlate();
        auto cb = m.callbacks();
        cb.stateInputs = [orig = cb.stateInputs](const NodeConnection &c) {
            StateInputs in = orig(c);
            in.youngMPa = 200000.0;
            in.requirement = [](const ConnectionMechanicalBoth &) {
                JE::DirectionalComparison dc;
                dc.overall = JE::ComparisonOutcome::DoesNotMeet;
                dc.status = JE::ValidityStatus::ValidWithCaveats;
                dc.summary = "Não atende: nenhum dos dois sentidos atende ao requerido.";

                auto makeDir = [](const std::string &dir, double sjIni, double si, double eta) {
                    JE::ConnectionRequirementComparison r;
                    r.outcome = JE::ComparisonOutcome::DoesNotMeet;
                    r.directionLabel = dir;
                    r.required = JE::RequiredKind::Rigid;
                    r.real.available = true;
                    r.real.applicable = true;
                    r.real.initialStiffnessKnm = sjIni;
                    r.real.stiffnessKnm = si;
                    r.real.eta = eta;
                    r.real.classLabel = "semirrígida";
                    r.real.limits.referenceStiffness = 2831.6;
                    r.real.limits.sMin = 1415.8;
                    r.real.limits.sMax = 70790.0;
                    r.summary = "Rigidez abaixo do limite rígido de 25·EIv/Lv.";
                    r.reasons = {"Si = 14.200 kN·m/rad < 70.790 kN·m/rad (25·EIv/Lv)."};
                    return r;
                };
                dc.positive = makeDir("Momento positivo (+)", 16500.0, 14200.0, 5.01);
                dc.negative = makeDir("Momento negativo (−)", 15800.0, 13600.0, 4.80);
                return std::optional<JE::DirectionalComparison>(dc);
            };
            return in;
        };
        ConnectionSheet sheet(cb);
        sheet.resize(1200, 740);
        sheet.showConnection(m.stored);
        sheet.show();
        QTest::qWait(50);

        auto *resCard = sheet.findChild<QWidget *>(QStringLiteral("verdictCardResistance"));
        auto *reqCard = sheet.findChild<QWidget *>(QStringLiteral("verdictCardRequirement"));
        auto *ruler = sheet.findChild<QWidget *>(QStringLiteral("stiffnessRuler"));
        auto *dirTable = sheet.findChild<QTableWidget *>(QStringLiteral("directionalTable"));
        auto *whyBox = sheet.findChild<QLabel *>(QStringLiteral("whyNotMeetingBox"));
        auto *verComp = sheet.findChild<QWidget *>(QStringLiteral("versionComparisonSection"));

        QVERIFY2(resCard != nullptr, "Deve existir o cartao de veredito de Resistencia (06_classificacao)");
        QVERIFY2(reqCard != nullptr, "Deve existir o cartao de veredito de Comportamento requerido (06_classificacao)");
        QVERIFY2(ruler != nullptr, "Deve existir a regua logaritmica Rotulada-Semirrigida-Rigida (06_classificacao)");
        QVERIFY2(dirTable != nullptr, "Deve existir a tabela direcional na aba Classificacao (06_classificacao)");
        QCOMPARE(dirTable->rowCount(), 2);
        QCOMPARE(dirTable->columnCount(), 7);
        QVERIFY2(dirTable->item(0, 6) && dirTable->item(0, 6)->text().contains(QStringLiteral("✖")),
                 qPrintable(QStringLiteral("Coluna Comparacao deve exibir simbolo + veredito; obtido: %1").arg(dirTable->item(0, 6) ? dirTable->item(0, 6)->text() : QString())));
        // A4 + B1: cabecalho alinhado a esquerda, sem stretchLastSection e coluna 0 por conteudo (sem vao grande no meio)
        QVERIFY2(!dirTable->horizontalHeader()->stretchLastSection(), "stretchLastSection desloca o cabecalho 'Comparacao' para a direita");
        QVERIFY2(dirTable->horizontalHeader()->defaultAlignment() & Qt::AlignLeft, "Cabecalhos da tabela direcional devem alinhar a esquerda");
        QCOMPARE(dirTable->horizontalHeader()->sectionResizeMode(0), QHeaderView::ResizeToContents);
        // B2: selo do cartao "Comportamento requerido" nao corta "✖ não atende ao requerido"
        auto *reqBadge = reqCard->findChild<QLabel *>(QStringLiteral("verdictReqBadge"));
        QVERIFY2(reqBadge != nullptr && !reqBadge->wordWrap(), "Selo de comportamento requerido nao deve quebrar/cortar o texto");
        QVERIFY2(reqBadge->text().contains(QStringLiteral("não atende ao requerido")), qPrintable(reqBadge->text()));
        QVERIFY2(whyBox != nullptr && whyBox->text().contains(QStringLiteral("Por que não atende")), "Deve mostrar a explicacao 'Por que nao atende'");
        QVERIFY2(verComp != nullptr && !verComp->isEnabled(), "Secao 'Comparacao entre versoes' deve existir e estar desabilitada para a Fase 4");
        QVERIFY(!sheet.historyTabEnabled());
    }

    // DE-2 (mockup 06): os vereditos, a regua, o "por que" e a tabela direcional ficam na Visao geral; o "por que nao atende" e UMA frase com o % da meta
    void de2_overviewShowsTheVerdictAndOneSentenceWithThePercentageOfTheTarget()
    {
        namespace JE = Structura::Design::JointEngine;
        Model m;
        m.stored = endPlate();
        auto cb = m.callbacks();
        cb.stateInputs = [orig = cb.stateInputs](const NodeConnection &c) {
            StateInputs in = orig(c);
            in.youngMPa = 200000.0;
            in.requirement = [](const ConnectionMechanicalBoth &) {
                JE::DirectionalComparison dc;
                dc.overall = JE::ComparisonOutcome::DoesNotMeet;
                dc.status = JE::ValidityStatus::ValidWithCaveats;
                dc.summary = "Não atende: nenhum dos dois sentidos atende ao requerido.";
                auto makeDir = [](double si) {
                    JE::ConnectionRequirementComparison r;
                    r.outcome = JE::ComparisonOutcome::DoesNotMeet;
                    r.required = JE::RequiredKind::Rigid;
                    r.real.available = true;
                    r.real.applicable = true;
                    r.real.stiffnessKnm = si;
                    r.real.initialStiffnessKnm = si;
                    r.real.classLabel = "semirrígida";
                    r.real.limits.sMin = 1415.8;
                    r.real.limits.sMax = 70790.0;
                    r.reasons = {"Si = 14200 kN·m/rad (η = Si/(EIv/Lv) = 5.01) está entre os limites: ligação SEMIRRÍGIDA; o modelo considera o nó rígido."};
                    return r;
                };
                dc.positive = makeDir(14200.0);
                dc.negative = makeDir(13600.0);
                return std::optional<JE::DirectionalComparison>(dc);
            };
            return in;
        };
        ConnectionSheet sheet(cb);
        sheet.resize(1200, 760);
        sheet.showConnection(m.stored);
        sheet.show();
        QTest::qWait(50);
        auto *tabs = sheet.findChild<QTabWidget *>();
        QVERIFY(tabs);
        for (const char *name : {"verdictCardResistance", "verdictCardRequirement", "stiffnessRuler", "whyNotMeetingBox", "directionalTable"}) {
            auto *widget = sheet.findChild<QWidget *>(QString::fromLatin1(name));
            QVERIFY2(widget && tabs->widget(0)->isAncestorOf(widget), name);
        }
        const QString why = sheet.findChild<QLabel *>(QStringLiteral("whyNotMeetingBox"))->text();
        QCOMPARE(why, QStringLiteral("Por que não atende: semirrígida nos dois sentidos; o nó requer rígida. Rigidez atual: 19 % da meta."));
        const QString card = sheet.findChild<QLabel *>(QStringLiteral("verdictReqDetail"))->text();
        QVERIFY2(card.contains(QStringLiteral("real semirrígida")) && card.contains(QStringLiteral("70790")), qPrintable(card));
        // a aba Classificacao mostra a justificativa completa em texto
        auto *classText = qobject_cast<QTextEdit *>(tabs->widget(4));
        const bool fullText = classText && !classText->toPlainText().isEmpty() && classText->toPlainText() == sheet.classificationText();
        QVERIFY2(fullText, "aba Classificacao sem o texto completo");
    }

    // U4 (Fase 3, Bloco 2): desenho 2D cotado sobre o desenho (04_configuracao.html) para tipologias 147, 7, 0 e 1,
    // acompanhando o rascunho ao vivo; demais tipologias mantem o desenho 3D + legenda.
    void u4_dimensioned2DPreviewDrawsLiveCalloutsForPriorityTypologiesAndFallsBackForOthers()
    {
        Model m;
        m.stored = endPlate();
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(m.stored);
        sheet.beginEdit();

        auto *geoPreview = sheet.findChild<Structura::UI::ConnectionPreview *>(QStringLiteral("geometryPreview"));
        QVERIFY2(geoPreview != nullptr, "Preview da aba Geometria deve existir com objectName 'geometryPreview'");
        QVERIFY2(geoPreview->isDimensioned2D(), "Preview da Geometria deve ativar o modo 2D cotado");
        QVERIFY2(geoPreview->supportsDimensioned2D(), "Tipo 7 (chapa de extremidade) deve suportar desenho 2D cotado");
        const QStringList beforeCallouts = geoPreview->dimensionCallouts();
        QVERIFY2(beforeCallouts.size() >= 5, qPrintable(QStringLiteral("Esperadas >= 5 cotas sobre o desenho para tipo 7; obtido %1").arg(beforeCallouts.size())));

        // Alterar tp (plateT) no rascunho deve atualizar as cotas no desenho ao vivo
        const double newTp = sheet.draft().values.value(QStringLiteral("plateT"), 16.0) + 4.0;
        sheet.setDraftValue(QStringLiteral("plateT"), newTp);
        const QStringList afterCallouts = geoPreview->dimensionCallouts();
        QVERIFY2(afterCallouts != beforeCallouts, "Cotas sobre o desenho devem acompanhar o rascunho ao vivo");
        QVERIFY(afterCallouts.join(QLatin1Char(' ')).contains(QString::number(newTp, 'f', 0)));

        // Confere tambem 0 (chapa de cisalhamento), 1 (cantoneira dupla), 147 (flangeada fora do no) e fallback (2 = gusset)
        Structura::UI::ConnectionPreview p;
        p.setDimensioned2D(true);
        for (const int t : {static_cast<int>(NodeConnection::kShearTab), static_cast<int>(NodeConnection::kDoubleAngle), static_cast<int>(NodeConnection::kEndPlate), 147}) {
            NodeConnection c = ConnectionService::makeDefault(t, ipe300(), 250.0, 400.0);
            p.setConnection(c);
            p.resize(420, 260);
            QVERIFY2(p.supportsDimensioned2D(), qPrintable(QStringLiteral("Tipo %1 deve suportar desenho 2D cotado").arg(t)));
            QVERIFY2(!p.dimensionCallouts().isEmpty(), qPrintable(QStringLiteral("Tipo %1 deve gerar cotas sobre o desenho").arg(t)));
            // Confirma por imagem renderizada que as linhas de cota azul (#0a6a9b) foram efetivamente desenhadas
            QImage img(420, 260, QImage::Format_ARGB32);
            img.fill(Qt::white);
            p.render(&img);
            int blueDimPixels = 0;
            for (int y = 0; y < img.height(); ++y) {
                for (int x = 0; x < img.width(); ++x) {
                    const QColor px = img.pixelColor(x, y);
                    if (std::abs(px.red() - 0x0a) <= 20 && std::abs(px.green() - 0x6a) <= 20 && std::abs(px.blue() - 0x9b) <= 20) {
                        ++blueDimPixels;
                    }
                }
            }
            QVERIFY2(blueDimPixels >= 40, qPrintable(QStringLiteral("Tipo %1 deve renderizar linhas de cota 2D em azul; pixels=%2").arg(t).arg(blueDimPixels)));
        }
        NodeConnection gusset = ConnectionService::makeDefault(NodeConnection::kGusset, ipe300(), 250.0, 400.0);
        p.setConnection(gusset);
        QVERIFY2(!p.supportsDimensioned2D(), "Demais tipologias (ex. gusset) devem manter o 3D esquematico + legenda");
    }

    // U5 (Fase 3, Bloco 2): aba Resposta mecanica (05_resultados.html / A5):
    // 4 cartoes KPI (Sj,ini, Mj,Rd, Meta rigida, Componente que limita), grafico M-teta com retas-limite e sobreposicao
    // de outra ligacao do mesmo no, desenho com o componente limitante destacado e tabela agrupada de componentes.
    void u5_mechanicalTabShowsKpiCardsLimitsOverlayHighlightedPreviewAndComponentsTable()
    {
        namespace JE = Structura::Design::JointEngine;
        Model m;
        m.stored = endPlate();
        m.stored.id = 101;
        NodeConnection sibling = endPlate();
        sibling.id = 102;
        sibling.memberId = 30;
        sibling.values[QStringLiteral("plateT")] = 22.0;
        m.sameNode = {sibling};

        auto cb = m.callbacks();
        cb.stateInputs = [orig = cb.stateInputs](const NodeConnection &c) {
            StateInputs in = orig(c);
            in.youngMPa = 200000.0;
            in.requirement = [](const ConnectionMechanicalBoth &) {
                JE::DirectionalComparison dc;
                dc.overall = JE::ComparisonOutcome::DoesNotMeet;
                dc.positive.required = JE::RequiredKind::Rigid;
                dc.positive.real.available = true;
                dc.positive.real.limits.sMin = 1415.8;
                dc.positive.real.limits.sMax = 70790.0;
                dc.negative = dc.positive;
                return std::optional<JE::DirectionalComparison>(dc);
            };
            return in;
        };

        ConnectionSheet sheet(cb);
        sheet.resize(1200, 740);
        sheet.showConnection(m.stored);
        sheet.show();
        QTest::qWait(50);

        auto *kpiSj = sheet.findChild<QLabel *>(QStringLiteral("kpiSjIniValue"));
        auto *kpiMj = sheet.findChild<QLabel *>(QStringLiteral("kpiMjRdValue"));
        auto *kpiTarget = sheet.findChild<QLabel *>(QStringLiteral("kpiRigidTargetValue"));
        auto *kpiLimiting = sheet.findChild<QLabel *>(QStringLiteral("kpiLimitingValue"));
        auto *compTable = sheet.findChild<QTableWidget *>(QStringLiteral("componentsTable"));
        auto *mechPreview = sheet.findChild<Structura::UI::ConnectionPreview *>(QStringLiteral("mechanicalPreview"));
        auto *overlayBtn = sheet.findChild<QPushButton *>(QStringLiteral("overlayConn_102"));

        QVERIFY2(kpiSj != nullptr && !kpiSj->text().isEmpty() && kpiSj->text() != QStringLiteral("—"), "Cartao KPI Sj,ini deve mostrar o valor calculado");
        QVERIFY2(kpiMj != nullptr && !kpiMj->text().isEmpty() && kpiMj->text() != QStringLiteral("—"), "Cartao KPI Mj,Rd deve mostrar o valor calculado");
        QVERIFY2(kpiTarget != nullptr && kpiTarget->text().contains(QStringLiteral("70")), "Cartao KPI Meta rigida deve mostrar o limite calculado");
        QVERIFY2(kpiLimiting != nullptr && !kpiLimiting->text().isEmpty() && kpiLimiting->text() != QStringLiteral("—"), "Cartao KPI Componente que limita deve estar preenchido");
        QVERIFY2(compTable != nullptr && compTable->rowCount() >= 3 && compTable->columnCount() == 5, "Tabela agrupada de componentes deve ter 5 colunas e linhas dos componentes");
        QVERIFY2(compTable->minimumHeight() >= 260, qPrintable(QStringLiteral("Tabela de componentes deve ter altura util >= 260 px (caber >= 8 linhas); obtido %1").arg(compTable->minimumHeight())));
        // A3: os 4 indicadores devem ser QFrame reais (com borda/fundo desenhados) e tooltip do limitante completo
        auto *kpiCard = sheet.findChild<QFrame *>(QStringLiteral("kpiSjIniValue_card"));
        QVERIFY2(kpiCard != nullptr, "Indicadores KPI devem ser QFrame (com borda e fundo visiveis no Qt)");
        QVERIFY2(mechPreview != nullptr && !mechPreview->highlightedComponent().isEmpty(), "Desenho ao lado do grafico deve destacar o componente que limita");
        QVERIFY2(mechPreview->toolTip().contains(mechPreview->highlightedComponent()), "Tooltip do desenho deve exibir o nome completo do componente limitante sem corte");
        QVERIFY2(overlayBtn != nullptr, "Chip 'Sobrepor com outra ligacao' deve existir para a ligacao 102 do mesmo no");
        overlayBtn->click();
        QVERIFY2(overlayBtn->isChecked(), "Clicar no chip de sobreposicao deve ativar a sobreposicao da ligacao 102");
    }

    // P12 (Fase 3B): rotulo do campo divergente na aba Geometria mostra "modelo: X mm" e se atualiza ao corrigir.
    void p12_divergentFieldLabelShowsModelDimensionValue()
    {
        Model other;
        other.stored = endPlate();
        other.stored.values[QStringLiteral("beamD")] = 280.0;   // modelo tem 300 mm
        ConnectionSheet sheet(other.callbacks());
        sheet.showConnection(other.stored);
        bool foundModelLabel = false;
        for (const auto *lbl : sheet.findChildren<QLabel *>()) {
            if (lbl->text().contains(QStringLiteral("modelo: 300")) && lbl->text().contains(QStringLiteral("mm"))) {
                foundModelLabel = true;
                break;
            }
        }
        QVERIFY2(foundModelLabel, "Rotulo do campo divergente beamD deve mostrar 'modelo: 300 mm'");
    }

    // Fase 4 (A1-A5): aba Historico habilitada, Aplicar cria v2 visivel, Restaurar cria v3 com clique real,
    // comparacao com rotulos legiveis (sem chave crua) e curva sobreposta, Ctrl+Z/Ctrl+Y, projeto modificado (dirty)
    // e versao incompativel -> ⊘ "não verificável — versão incompatível com o modelo atual".
    void f4_historyTabVersionComparisonRestoreUndoDirtyAndIncompatibleModel()
    {
        Model m;
        m.stored = endPlate();
        m.stored.id = 1;

        Structura::App::ProjectData::ProjectExtras extras;
        extras.connections.append(m.stored);
        // Estado inicial limpo (arquivo sem historico -> deve mostrar v1 implicita sem gravar nada)
        QUndoStack undoStack;
        QVERIFY(undoStack.isClean());

        struct ExtrasCmd final : public QUndoCommand {
            Structura::App::ProjectData::ProjectExtras before;
            Structura::App::ProjectData::ProjectExtras after;
            std::function<void(const Structura::App::ProjectData::ProjectExtras &)> applyFn;
            bool first {true};
            ExtrasCmd(const QString &t, const Structura::App::ProjectData::ProjectExtras &b, const Structura::App::ProjectData::ProjectExtras &a,
                      std::function<void(const Structura::App::ProjectData::ProjectExtras &)> fn)
                : QUndoCommand(t), before(b), after(a), applyFn(std::move(fn)) {}
            void undo() override { applyFn(before); }
            void redo() override
            {
                if (first) {
                    first = false;
                    return;
                }
                applyFn(after);
            }
        };

        ConnectionSheet *sheetPtr = nullptr;
        auto applyProjectState = [&](const Structura::App::ProjectData::ProjectExtras &st) {
            extras = st;
            if (!extras.connections.isEmpty()) {
                m.stored = extras.connections.first();
                if (sheetPtr) {
                    sheetPtr->showConnection(m.stored);
                }
            }
        };

        bool modelMemberRemoved = false;
        auto cb = m.callbacks();
        const int beamId = m.stored.memberId;
        cb.modelMember = [orig = cb.modelMember, &modelMemberRemoved, beamId](int id) -> std::optional<ConnectionService::BeamInfo> {
            if (modelMemberRemoved && id == beamId) {
                return std::nullopt;
            }
            return orig(id);
        };
        cb.stateInputs = [origIn = cb.stateInputs, memberFn = cb.modelMember](const NodeConnection &c) {
            StateInputs in = origIn(c);
            in.context.lookup = memberFn;
            return in;
        };
        cb.apply = [&](const NodeConnection &updated) {
            const auto before = extras;
            const NodeConnection prev = extras.connections[0];
            extras.connections[0] = updated;
            m.stored = updated;
            ConnectionHistoryService::recordVersion(extras, updated, ConnectionHistoryService::originEdit(), {}, {}, 1733001000, prev);
            undoStack.push(new ExtrasCmd(QStringLiteral("Editar ligação"), before, extras, applyProjectState));
        };
        cb.versions = [&](int connId) {
            for (const auto &c : extras.connections) {
                if (c.id == connId) {
                    return ConnectionHistoryService::versionsOf(extras, c);
                }
            }
            return QVector<Structura::App::ProjectData::ConnectionVersion> {};
        };
        cb.restoreVersion = [&](int connId, int targetVer) -> std::optional<NodeConnection> {
            const auto before = extras;
            const auto newVer = ConnectionHistoryService::restoreVersion(extras, connId, targetVer, {}, 1733002000);
            if (!newVer) {
                return std::nullopt;
            }
            m.stored = extras.connections[0];
            undoStack.push(new ExtrasCmd(QStringLiteral("Restaurar versão"), before, extras, applyProjectState));
            return m.stored;
        };
        cb.setVersionNote = [&](int connId, int verNum, const QString &note) {
            const auto before = extras;
            auto *h = ConnectionHistoryService::findHistory(extras, connId);
            if (!h) {
                return false;
            }
            for (auto &v : h->versions) {
                if (v.versionNumber == verNum) {
                    v.note = note;
                    undoStack.push(new ExtrasCmd(QStringLiteral("Editar observação"), before, extras, applyProjectState));
                    return true;
                }
            }
            return false;
        };
        cb.setVersionPinned = [&](int connId, int verNum, bool pinned) {
            const auto before = extras;
            auto *h = ConnectionHistoryService::findHistory(extras, connId);
            if (!h) {
                return false;
            }
            for (auto &v : h->versions) {
                if (v.versionNumber == verNum) {
                    v.pinned = pinned;
                    undoStack.push(new ExtrasCmd(QStringLiteral("Fixar marco"), before, extras, applyProjectState));
                    return true;
                }
            }
            return false;
        };
        cb.confirm = [](const QString &) { return true; };
        cb.editNotePrompt = [](const QString &) { return std::optional<QString>(QStringLiteral("Marco estrutural aprovado")); };

        ConnectionSheet sheet(cb);
        sheetPtr = &sheet;
        sheet.resize(1200, 760);
        sheet.showConnection(m.stored);
        sheet.show();
        QTest::qWait(50);

        // 1. A1/A3: aba Historico habilitada, v1 implicita sem gravar nada em extras, cabecalho e memorial mostram "L-001 · v1"
        QVERIFY2(sheet.historyTabEnabled(), "Aba Historico deve estar habilitada na Fase 4");
        QVERIFY2(extras.connectionHistories.isEmpty(), "Arquivo sem historico nao deve gravar nada ao abrir");
        QVERIFY2(sheet.titleText().contains(QStringLiteral("L-001 · v1")), qPrintable(sheet.titleText()));
        QVERIFY2(sheet.verificationsText().contains(QStringLiteral("L-001 · v1")), "Memorial deve mostrar L-001 · v1");

        auto *tabs = sheet.findChild<QTabWidget *>();
        QVERIFY(tabs != nullptr);
        auto *histTable = sheet.findChild<QTableWidget *>(QStringLiteral("historyTable"));
        QVERIFY2(histTable != nullptr, "Tabela historyTable deve existir na aba Historico");
        QCOMPARE(histTable->rowCount(), 1);
        QCOMPARE(histTable->columnCount(), 7);
        QVERIFY(histTable->item(0, 0)->text().contains(QStringLiteral("v1 (atual)")));

        // 2. Rascunho indica alteracao nao aplicada na barra de titulo e NAO cria versao
        QVERIFY(sheet.editField(QStringLiteral("plateT"), 22.0));
        QVERIFY(sheet.hasUnsavedDraft());
        QVERIFY2(sheet.windowTitle().contains(QStringLiteral("rascunho")), qPrintable(sheet.windowTitle()));
        QCOMPARE(histTable->rowCount(), 1);
        QVERIFY(undoStack.isClean());

        // 3. Aplicar cria v2 visivel na aba Historico (mais recente no topo), marca projeto modificado (dirty)
        QVERIFY(sheet.applyEdit());
        QVERIFY2(!undoStack.isClean(), "A4: criar versao por Aplicar deve marcar projeto como modificado");
        QCOMPARE(histTable->rowCount(), 2);
        QVERIFY(histTable->item(0, 0)->text().contains(QStringLiteral("v2 (atual)")));
        QVERIFY(histTable->item(1, 0)->text().contains(QStringLiteral("v1")));
        QVERIFY2(sheet.titleText().contains(QStringLiteral("L-001 · v2")), qPrintable(sheet.titleText()));

        // 4. Ctrl+Z depois de Aplicar remove v2 da aba e Ctrl+Y devolve v2
        undoStack.undo();
        QApplication::processEvents();
        QCOMPARE(histTable->rowCount(), 1);
        QVERIFY(histTable->item(0, 0)->text().contains(QStringLiteral("v1 (atual)")));
        undoStack.redo();
        QApplication::processEvents();
        QCOMPARE(histTable->rowCount(), 2);
        QVERIFY(histTable->item(0, 0)->text().contains(QStringLiteral("v2 (atual)")));

        // 5. Selecionar v1 (linha 1) com clique REAL de mouse no viewport e clicar em "Restaurar como nova versão…" -> cria v3
        tabs->setCurrentIndex(tabs->count() - 1);
        QApplication::processEvents();
        const QRect v1Rect = histTable->visualRect(histTable->model()->index(1, 0));
        QVERIFY(!v1Rect.isEmpty());
        QTest::mouseClick(histTable->viewport(), Qt::LeftButton, Qt::NoModifier, v1Rect.center());
        QApplication::processEvents();

        auto *restoreBtn = sheet.findChild<QPushButton *>(QStringLiteral("historyRestoreButton"));
        QVERIFY(restoreBtn != nullptr && restoreBtn->isEnabled());
        QTest::mouseClick(restoreBtn, Qt::LeftButton);
        QApplication::processEvents();
        QCOMPARE(histTable->rowCount(), 3);
        QVERIFY(histTable->item(0, 0)->text().contains(QStringLiteral("v3 (atual)")));
        QVERIFY(histTable->item(0, 2)->text().contains(QStringLiteral("Restauração de v1")));

        // 6. A2: Comparacao entre versoes na aba Classificacao (v2 vs v3): apenas parametro alterado com rotulo legivel (nunca chave crua "tp")
        auto *verComp = sheet.findChild<QWidget *>(QStringLiteral("versionComparisonSection"));
        QVERIFY2(verComp != nullptr && verComp->isEnabled(), "Bloco Comparacao entre versoes deve estar habilitado na Fase 4");
        auto *paramsTable = sheet.findChild<QTableWidget *>(QStringLiteral("versionCompareParamsTable"));
        QVERIFY(paramsTable != nullptr);
        QCOMPARE(paramsTable->rowCount(), 1);
        const QString paramLabel = paramsTable->item(0, 0)->text();
        QVERIFY2(paramLabel != QStringLiteral("plateT") && paramLabel.contains(QStringLiteral("mm")),
                 qPrintable(QStringLiteral("Parametro alterado deve usar rotulo legivel com unidade, nunca chave crua: %1").arg(paramLabel)));

        // 7. Versao incompativel com o modelo atual (barra 21 removida) -> ⊘ "não verificável — versão incompatível com o modelo atual"
        modelMemberRemoved = true;
        sheet.showConnection(m.stored);
        QApplication::processEvents();
        auto *incompatLbl = sheet.findChild<QLabel *>(QStringLiteral("versionCompareIncompatibleLabel"));
        QVERIFY2(incompatLbl != nullptr && !incompatLbl->isHidden()
                 && incompatLbl->text().contains(QStringLiteral("⊘ não verificável — versão incompatível com o modelo atual")),
                 qPrintable(incompatLbl ? incompatLbl->text() : QStringLiteral("<null>")));
    }

    // Parte 1 (conferencia de 01/12 18:26): A1 (Sj,ini/Mj,Rd reais na epoca e sem aviso falso "modelo mudou"),
    // A2 (v1 implicita = "— sem registro"; Restaurar grava resumo real), B2 (quadro sem rolagem interna), B5 (sem "( mm)").
    void p1_conferenceFixesEraSummaryNoFalseModelChangedLayoutAndLabels()
    {
        Model m;
        m.stored = endPlate();
        m.stored.id = 1;

        Structura::App::ProjectData::ProjectExtras extras;
        extras.connections.append(m.stored);

        auto cb = m.callbacks();
        auto computeEra = [&](const NodeConnection &c) {
            StateInputs in = cb.stateInputs(c);
            in.forces = cb.forces(c);
            in.withMechanical = true;
            const ConnectionState st = ConnectionStateService::compute(c, in);
            ConnectionMechanicalBoth mech;
            if (in.youngMPa > 0.0) {
                mech = ConnectionMechanicalResponseService::evaluateBoth(c, in.youngMPa, 40);
            }
            return ConnectionHistoryService::eraFromState(&st, &mech, in.context.analysisFingerprint);
        };
        cb.apply = [&](const NodeConnection &updated) {
            const NodeConnection prev = extras.connections[0];
            extras.connections[0] = updated;
            m.stored = updated;
            ConnectionHistoryService::recordVersion(extras, updated, ConnectionHistoryService::originEdit(), computeEra(updated), {}, 1733001000, prev);
        };
        cb.versions = [&](int connId) {
            for (const auto &c : extras.connections) {
                if (c.id == connId) {
                    return ConnectionHistoryService::versionsOf(extras, c);
                }
            }
            return QVector<Structura::App::ProjectData::ConnectionVersion> {};
        };
        cb.restoreVersion = [&](int connId, int targetVer) -> std::optional<NodeConnection> {
            const auto *h = ConnectionHistoryService::findHistory(extras, connId);
            if (!h) {
                return std::nullopt;
            }
            NodeConnection targetSnap;
            for (const auto &v : h->versions) {
                if (v.versionNumber == targetVer) {
                    targetSnap = v.snapshot;
                    break;
                }
            }
            const auto newVer = ConnectionHistoryService::restoreVersion(extras, connId, targetVer, computeEra(targetSnap), 1733002000);
            if (!newVer) {
                return std::nullopt;
            }
            m.stored = extras.connections[0];
            return m.stored;
        };
        cb.confirm = [](const QString &) { return true; };

        ConnectionSheet sheet(cb);
        sheet.resize(1200, 760);
        sheet.showConnection(m.stored);
        sheet.show();
        QTest::qWait(40);

        // A2: v1 implicita sem registro deve mostrar "— sem registro" (nunca "nao calculado")
        auto *histTable = sheet.findChild<QTableWidget *>(QStringLiteral("historyTable"));
        QVERIFY(histTable != nullptr && histTable->rowCount() == 1);
        QCOMPARE(histTable->item(0, 4)->text(), QStringLiteral("— sem registro"));
        QCOMPARE(histTable->item(0, 5)->text(), QStringLiteral("— sem registro"));

        // A1(a) e A1(b): Aplicar cria v2 com Sj,ini/Mj,Rd reais e SEM aviso falso "O modelo mudou"
        QVERIFY(sheet.editField(QStringLiteral("pitch"), 80.0));
        QVERIFY(sheet.applyEdit());
        QApplication::processEvents();

        const auto *hist = ConnectionHistoryService::findHistory(extras, 1);
        QVERIFY(hist != nullptr && hist->versions.size() == 2);
        QVERIFY2(hist->versions.last().era.sjIniPos > 0.0 && hist->versions.last().era.mjRdPos > 0.0,
                 "A1(a): resumo da epoca deve gravar Sj,ini e Mj,Rd reais");

        auto *eraNotice = sheet.findChild<QLabel *>(QStringLiteral("versionCompareEraNotice"));
        QVERIFY2(eraNotice != nullptr && eraNotice->isHidden(),
                 qPrintable(QStringLiteral("A1(b): nao pode mostrar aviso 'O modelo mudou' logo apos Aplicar sem mudar o modelo: %1").arg(eraNotice ? eraNotice->text() : QString())));

        // B5: rotulo do parametro alterado nao pode ter espaco sobrando "( mm)"
        auto *paramsTable = sheet.findChild<QTableWidget *>(QStringLiteral("versionCompareParamsTable"));
        QVERIFY(paramsTable != nullptr && paramsTable->rowCount() == 1);
        QVERIFY2(!paramsTable->item(0, 0)->text().contains(QStringLiteral("( ")),
                 qPrintable(QStringLiteral("B5: rotulo com espaco sobrando: %1").arg(paramsTable->item(0, 0)->text())));

        // B2: quadro de indicadores sem rolagem interna (todas as 7 linhas visiveis)
        auto *resTable = sheet.findChild<QTableWidget *>(QStringLiteral("versionCompareResultsTable"));
        QVERIFY(resTable != nullptr && resTable->rowCount() == 7);
        QCOMPARE(resTable->verticalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
    }

    // Parte A (decisao tipo 7): chapa de extremidade com 2+ fileiras explica claramente que o limite e escolha do programa
    // ("alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite")
    // e oferece o botao "Usar 1 fileira tracionada" com aviso de reducao da capacidade dos parafusos tracionados.
    void a_endPlateMultiRowShowsClearProgramChoiceCauseAndOneRowAction()
    {
        Model m;
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 14;
        c.values[QStringLiteral("tRows")] = 2.0;
        c.values[QStringLiteral("supConfirmed")] = 1.0;
        c.values[QStringLiteral("supD")] = 260.0;
        c.values[QStringLiteral("supBf")] = 146.0;
        c.values[QStringLiteral("supTf")] = 12.7;
        c.values[QStringLiteral("supTw")] = 7.6;
        c.values[QStringLiteral("supR")] = 10.0;
        c.values[QStringLiteral("supFy")] = 250.0;
        c.values[QStringLiteral("supFu")] = 400.0;
        m.stored = c;
        ConnectionSheet sheet(m.callbacks());
        sheet.showConnection(c);
        sheet.show();
        QApplication::processEvents();

        QVERIFY2(sheet.state().cause.contains(QStringLiteral("alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite")),
                 qPrintable(QStringLiteral("Causa nao explica escolha do programa: '%1'").arg(sheet.state().cause)));
        QVERIFY2(sheet.oneRowNotice().contains(QStringLiteral("alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite")),
                 qPrintable(QStringLiteral("Aviso da ficha nao explica escolha do programa: '%1'").arg(sheet.oneRowNotice())));
        QVERIFY2(sheet.oneRowNotice().contains(QStringLiteral("capacidade dos parafusos tracionados")),
                 qPrintable(QStringLiteral("Aviso nao menciona reducao da capacidade dos parafusos tracionados: '%1'").arg(sheet.oneRowNotice())));

        QPushButton *oneRowBtn = nullptr;
        for (auto *b : sheet.findChildren<QPushButton *>()) {
            if (b->text() == QStringLiteral("Usar 1 fileira tracionada")) {
                oneRowBtn = b;
                break;
            }
        }
        QVERIFY2(oneRowBtn != nullptr, "Botao 'Usar 1 fileira tracionada' nao encontrado na ficha");
        QTest::mouseClick(oneRowBtn, Qt::LeftButton);
        QApplication::processEvents();
        QCOMPARE(sheet.draft().values.value(QStringLiteral("tRows")), 1.0);
    }

    // R7: categoria "sem modelo mecanico validado". Funcao derivada: verdadeira so para 7, 135, 144-147 e as bases 4, 172, 173; falsa para todas as demais.
    void r7_validatedFunctionClassifiesEveryTypology()
    {
        const std::set<int> validated {7, 135, 144, 145, 146, 147, 4, 172, 173};
        const auto rows = TypologyCapabilityService::list();
        QVERIFY(rows.size() > 20);
        for (const auto &r : rows) {
            QCOMPARE(TypologyCapabilityService::mechanicalModelValidated(r.type), validated.count(r.type) > 0);
            QCOMPARE(r.mechanicalValidated, validated.count(r.type) > 0);
        }
        for (const int id : {143, 0, 1, 101, 116, 152, 3, 131, 136, 148, 132, 133, 134, 137, 161, 167, 181, 186, 2, 5, 6, 121, 125, 191, 192}) {
            QVERIFY2(!TypologyCapabilityService::mechanicalModelValidated(id), qPrintable(QString::number(id)));
        }
    }

    // T2: registro derivado. Ligar a flag mecanica de uma familia move TODAS as suas tipologias para a categoria validada, sem outra mudanca de codigo; desligar volta.
    void r7_familyFlagMovesTypologiesBetweenCategories()
    {
        auto &flags = TypologyCapabilityService::mechanicalFamilyFlags();
        QCOMPARE(TypologyCapabilityService::familyOf(101), std::string("cisalhamento"));
        QCOMPARE(TypologyCapabilityService::familyOf(152), std::string("cisalhamento"));
        QVERIFY(!TypologyCapabilityService::mechanicalModelValidated(101));
        flags["cisalhamento"] = true;
        QVERIFY(TypologyCapabilityService::mechanicalModelValidated(101));
        QVERIFY(TypologyCapabilityService::mechanicalModelValidated(116));
        QVERIFY(TypologyCapabilityService::row(101).mechanicalValidated);
        QVERIFY(!TypologyCapabilityService::mechanicalModelValidated(143));   // outra familia: nao muda
        flags["cisalhamento"] = false;
        QVERIFY(!TypologyCapabilityService::mechanicalModelValidated(101));
        // liberar so a RESISTENCIA dos tubulares nao muda a categoria mecanica; bases com tracao tambem nao alteram as bases
        QVERIFY(!TypologyCapabilityService::mechanicalModelValidated(181));
        QVERIFY(TypologyCapabilityService::mechanicalModelValidated(4));
    }

    void r7_selectorPutsUnvalidatedInTheirOwnGroup()
    {
        using Structura::UI::TypologySelectionDialog;
        TypologySelectionDialog dlg;
        const QString title = QStringLiteral("Verificação de resistência — sem modelo mecânico validado");
        int header = -1;
        QStringList before, after;   // nomes antes e depois do cabecalho do novo grupo
        for (int r = 0; r < dlg.table()->rowCount(); ++r) {
            const auto *it = dlg.table()->item(r, 0);
            QVERIFY(it);
            if (!(it->flags() & Qt::ItemIsSelectable)) {
                if (it->text() == title) {
                    header = r;
                }
                continue;
            }
            const int type = it->data(Qt::UserRole).toInt();
            const bool validated = TypologyCapabilityService::mechanicalModelValidated(type);
            QCOMPARE(header >= 0, !validated);   // o cabecalho do novo grupo vem antes de todas as nao validadas e depois de todas as validadas
        }
        QVERIFY(header >= 0);
        // todas continuam selecionaveis (nenhuma removida)
        int selectable = 0;
        for (int r = 0; r < dlg.table()->rowCount(); ++r) {
            selectable += (dlg.table()->item(r, 0)->flags() & Qt::ItemIsSelectable) ? 1 : 0;
        }
        QCOMPARE(selectable, static_cast<int>(TypologyCapabilityService::list().size()));
    }

    void r7_sheetOfUnvalidatedTypologyShowsNoMechanicalElements()
    {
        auto tabVisible = [](ConnectionSheet &sheet, const QString &name) {
            auto *tabs = sheet.findChild<QTabWidget *>();
            for (int i = 0; tabs && i < tabs->count(); ++i) {
                if (tabs->tabText(i) == name) {
                    return tabs->isTabVisible(i);
                }
            }
            return false;
        };
        Model unvalidated;
        unvalidated.stored = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        unvalidated.stored.id = 7; unvalidated.stored.nodeId = 10; unvalidated.stored.memberId = 14;
        ConnectionSheet a(unvalidated.callbacks());
        a.showConnection(unvalidated.stored);
        QVERIFY(!tabVisible(a, QStringLiteral("Resposta mecânica")));
        QVERIFY(!tabVisible(a, QStringLiteral("Classificação")));
        auto *line = a.findChild<QLabel *>(QStringLiteral("noMechanicalModelLine"));
        QVERIFY(line && !line->isHidden());
        QVERIFY(line->text().contains(QStringLiteral("não disponível para esta ligação")));
        QVERIFY(a.findChild<QWidget *>(QStringLiteral("directionalTable"))->isHidden());
        QVERIFY(a.findChild<QWidget *>(QStringLiteral("verdictCardRequirement"))->isHidden());
        QVERIFY(a.findChild<QWidget *>(QStringLiteral("verdictCardResistance")) && !a.findChild<QWidget *>(QStringLiteral("verdictCardResistance"))->isHidden());

        Model validated;
        validated.stored = endPlate();
        ConnectionSheet b(validated.callbacks());
        b.showConnection(validated.stored);
        QVERIFY(tabVisible(b, QStringLiteral("Resposta mecânica")));
        QVERIFY(tabVisible(b, QStringLiteral("Classificação")));
        auto *noLine = b.findChild<QLabel *>(QStringLiteral("noMechanicalModelLine"));
        QVERIFY(!noLine || noLine->isHidden());
        QVERIFY(!b.findChild<QWidget *>(QStringLiteral("directionalTable"))->isHidden());
    }

    // U2: aviso de epoca da comparacao de versoes ("O modelo mudou desde vN"): tipologia sem modelo mecanico validado mostra so Resistencia e eta, SEM Sj,ini, Mj,Rd,
    // Requerido; a validada continua mostrando tudo. A tabela de resultados da comparacao tambem perde Sj,ini, classe e "ao requerido".
    void u2_eraNoticeAndComparisonTableOfUnvalidatedTypologyHaveNoStiffness()
    {
        auto build = [](Model &m, const NodeConnection &c, QString &notice, QStringList &labels) {
            m.stored = c;
            QVector<Structura::App::ProjectData::ConnectionVersion> versions;
            for (int n = 1; n <= 2; ++n) {
                Structura::App::ProjectData::ConnectionVersion v;
                v.versionNumber = n;
                v.snapshot = c;
                v.snapshot.values["plateT"] = 10.0 + n;
                v.era.modelFingerprint = QStringLiteral("modelo-antigo");
                v.era.resistanceVerdict = QStringLiteral("Atende");
                v.era.requirementVerdict = QStringLiteral("Atende ao requerido");
                v.era.etaMax = 0.5;
                v.era.sjIniPos = 12345.0;
                v.era.mjRdPos = 678.0;
                versions.append(v);
            }
            auto cb = m.callbacks();
            const auto base = cb.stateInputs;
            cb.stateInputs = [base](const NodeConnection &x) {
                StateInputs in = base(x);
                in.context.analysisFingerprint = QStringLiteral("modelo-atual");
                return in;
            };
            cb.versions = [versions](int) { return versions; };
            ConnectionSheet sheet(cb);
            sheet.showConnection(c);
            sheet.show();
            QApplication::processEvents();
            auto *era = sheet.findChild<QLabel *>(QStringLiteral("versionCompareEraNotice"));
            QVERIFY(era && !era->isHidden());
            notice = era->text();
            auto *table = sheet.findChild<QTableWidget *>(QStringLiteral("versionCompareResultsTable"));
            QVERIFY(table);
            for (int r = 0; r < table->rowCount(); ++r) {
                labels << (table->item(r, 0) ? table->item(r, 0)->text() : QString());
            }
        };
        QString noticeU, noticeV;
        QStringList labelsU, labelsV;
        Model u;
        NodeConnection shear = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        shear.id = 7; shear.nodeId = 10; shear.memberId = 14;
        build(u, shear, noticeU, labelsU);
        QVERIFY(!QTest::currentTestFailed());
        Model v;
        build(v, endPlate(), noticeV, labelsV);
        QVERIFY(!QTest::currentTestFailed());
        QVERIFY2(noticeU.contains(QStringLiteral("Resistência")), qPrintable(noticeU));
        for (const QString &bad : {QStringLiteral("Sj,ini"), QStringLiteral("Mj,Rd"), QStringLiteral("Requerido")}) {
            QVERIFY2(!noticeU.contains(bad), qPrintable(noticeU));
        }
        QVERIFY2(noticeV.contains(QStringLiteral("Sj,ini")) && noticeV.contains(QStringLiteral("Requerido")), qPrintable(noticeV));
        const auto has = [](const QStringList &l, const QString &what) {
            for (const QString &s : l) {
                if (s.contains(what)) {
                    return true;
                }
            }
            return false;
        };
        QVERIFY2(!has(labelsU, QStringLiteral("Sj,ini")) && !has(labelsU, QStringLiteral("Classe")) && !has(labelsU, QStringLiteral("requerido")), qPrintable(labelsU.join('|')));
        QVERIFY2(has(labelsV, QStringLiteral("Sj,ini")), qPrintable(labelsV.join('|')));
    }

    // U1(b): liberar a RESISTENCIA do T/Y circular (NBR 16239) nao muda a categoria mecanica dos tubulares
    void u1_releasingTubularTYResistanceDoesNotChangeMechanicalCategory()
    {
        const bool saved = Structura::Design::TubularNbr16239::releasedTY;
        Structura::Design::TubularNbr16239::releasedTY = true;
        for (int type : {181, 182, 183, 184, 185, 186}) {
            QVERIFY2(!TypologyCapabilityService::mechanicalModelValidated(type), qPrintable(QString::number(type)));
        }
        Structura::Design::TubularNbr16239::releasedTY = saved;
    }
};

QTEST_MAIN(TestConnectionSheet)
#include "TestConnectionSheet.moc"
