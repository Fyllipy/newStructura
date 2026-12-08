// Detalhamento para fabricacao (IM-20): contagem de parafusos, furos, cordoes e pecas por tipologia (0, 1, 152, 7, 147).
#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionSolids.h"
#include "app/services/CutListService.h"
#include "app/services/DstvExporter.h"
#include "app/services/FabricationModel.h"
#include "app/services/SheetBuilderInternal.h"
#include "drawing/SheetPainter.h"

using namespace Structura::App::Services;
using NC = Structura::App::ProjectData::NodeConnection;

namespace {

ConnectionService::BeamInfo beam()
{
    ConnectionService::BeamInfo b;
    b.name = "W 310 x 38,7";
    b.family = "W Laminado";
    b.depth = 310.0;
    b.bf = 165.0;
    b.tf = 9.7;
    b.tw = 5.8;
    b.geometry = {{"d", 310.0}, {"bf", 165.0}, {"tw", 5.8}, {"tf", 9.7}, {"r", 10.0}};
    b.area = 4900.0;
    b.fy = 345.0;
    b.fu = 450.0;
    return b;
}

NC make(int type)
{
    NC c = ConnectionService::makeDefault(type, beam(), 250.0, 400.0);
    c.id = 1;
    if (type == NC::kShearTab || type == NC::kDoubleAngle || type == 152) {
        c.values["rows"] = 3.0;
        c.values["pitch"] = 70.0;
        c.values["edgeV"] = 35.0;
        c.values["db"] = 20.0;
    }
    return c;
}

int boltsOnAxis(const FabAssembly &f, int axis)
{
    int n = 0;
    for (const auto &b : f.bolts) {
        n += b.axis == axis ? b.quantity : 0;
    }
    return n;
}

QVector<FabPart> platesOnAxis(const FabAssembly &f, int axis)
{
    QVector<FabPart> out;
    for (const auto &p : f.plateInstances) {
        if (p.thicknessAxis == axis) {
            out.append(p);
        }
    }
    return out;
}

int boLines(const FabPart &p)
{
    const QString nc1 = DstvExporter::plateToNc1(p, "X", "A36", {});
    return nc1.count(QRegularExpression(QStringLiteral("\n  v [0-9.]+ [0-9.]+ 22\.00")));
}

int beads(const FabAssembly &f)
{
    int n = 0;
    for (const auto &w : f.welds) {
        n += w.quantity;
    }
    return n;
}

double weldLength(const FabAssembly &f)
{
    double s = 0.0;
    for (const auto &w : f.welds) {
        s += w.totalLength;
    }
    return s;
}

/// Cordoes de uma perna e um comprimento (mm; a lista arredonda a 0,1 mm).
int beadsOf(const FabAssembly &f, double leg, double length)
{
    int n = 0;
    for (const auto &w : f.welds) {
        n += std::abs(w.leg - leg) < 0.06 && std::abs(w.length - length) < 0.11 ? w.quantity : 0;
    }
    return n;
}

Structura::Drawing::Sheet detailSheet(const NC &c)
{
    SheetBuilder::ConnectionDetail detail;
    detail.connection = c;
    detail.beamSection = QStringLiteral("W 310");
    detail.beamDepthMm = 310.0;
    detail.beamFlangeMm = 9.7;
    Structura::Drawing::Sheet sheet;
    internal::drawConnectionDetail(sheet, detail, 25.0, 50.0, 405.0, 281.0, true, 0.0, true);
    return sheet;
}

/// Todos os textos da folha, na ordem, separados por espaco.
QString textOf(const Structura::Drawing::Sheet &sheet)
{
    QStringList out;
    for (const auto &entity : sheet.entities) {
        if (const auto *t = std::get_if<Structura::Drawing::Text>(&entity)) {
            out << QString::fromStdString(t->text);
        }
    }
    return out.join(QLatin1Char(' '));
}

QString detailText(const NC &c)
{
    return textOf(detailSheet(c));
}

Structura::Drawing::Sheet fabricationSheet(const NC &c)
{
    SheetBuilder::ConnectionDetail detail;
    detail.connection = c;
    Structura::Drawing::Sheet sheet;
    internal::drawFabricationSheet(sheet, detail, 25.0, 10.0, 405.0, 281.0);
    return sheet;
}

} // namespace

class TestDetailing : public QObject
{
    Q_OBJECT
private slots:
    // Y2(b): so a flangeada fora do no (147) desenha um pilar de dimensoes fixas, e o desenho o rotula; a emenda viga-viga (135) nao desenha perfil de apoio.
    void illustrativeColumnIsLabelledOnTheDrawing()
    {
        using Structura::App::Services::ConnectionSolids;
        Structura::App::Services::ConnectionService::BeamInfo b;
        b.family = QStringLiteral("W Laminado"); b.depth = 310.0; b.bf = 165.0; b.tf = 9.7; b.tw = 5.8; b.area = 4900.0; b.fy = 345.0; b.fu = 450.0;
        b.geometry = {{"d", 310.0}, {"bf", 165.0}, {"tw", 5.8}, {"tf", 9.7}, {"r", 10.0}};
        const auto outside = Structura::App::Services::ConnectionService::makeDefault(147, b, 250.0, 400.0);
        const auto splice = Structura::App::Services::ConnectionService::makeDefault(135, b, 250.0, 400.0);
        QVERIFY2(detailText(outside).contains(QStringLiteral("Pilar ilustrativo")), qPrintable(detailText(outside).left(600)));
        QVERIFY(!detailText(splice).contains(QStringLiteral("ilustrativo")));
        QVERIFY(ConnectionSolids::illustrativeNote(splice).isEmpty());
        for (const auto &p : ConnectionSolids::build(splice, true)) {
            QVERIFY2(p.role != ConnectionSolids::Role::Concrete, "a emenda viga-viga nao desenha perfil de apoio");
        }
    }

    void c1_doubleAngleHasTheSupportBolts_data()
    {
        QTest::addColumn<int>("type");
        QTest::newRow("cantoneira dupla (1)") << static_cast<int>(NC::kDoubleAngle);
        QTest::newRow("apelido 152") << 152;
    }

    void c1_doubleAngleHasTheSupportBolts()
    {
        QFETCH(int, type);
        const NC c = make(type);
        const auto fab = FabricationModel::fromConnection(c);
        QCOMPARE(boltsOnAxis(fab, 0), 6);   // 2 abas x 3 parafusos no apoio
        const auto support = platesOnAxis(fab, 0);
        QCOMPARE(support.size(), 2);
        const double gs = c.values.value("gaugeSupport"), se = c.values.value("supEdge");
        for (const auto &p : support) {
            QCOMPARE(p.holes.size(), size_t(3));
            QCOMPARE(boLines(p), 3);
            QVERIFY(std::abs(p.height - (gs + se)) < 1e-9);   // a aba vai do dorso da cantoneira ate a borda
            for (const auto &h : p.holes) {
                // linha de furos a gaugeSupport do dorso (e a supEdge da borda livre), nos dois lados
                QVERIFY2(std::abs(h.b - gs) < 1e-9 || std::abs(h.b - se) < 1e-9, qPrintable(QString::number(h.b)));
            }
        }
    }

    void c2_doubleAngleWebBoltsAreNotDuplicated_data() { c1_doubleAngleHasTheSupportBolts_data(); }

    void c2_doubleAngleWebBoltsAreNotDuplicated()
    {
        QFETCH(int, type);
        const auto fab = FabricationModel::fromConnection(make(type));
        QCOMPARE(boltsOnAxis(fab, 2), 3);   // um parafuso por fileira atravessa as duas cantoneiras e a alma
        const auto web = platesOnAxis(fab, 2);
        QCOMPARE(web.size(), 2);
        for (const auto &p : web) {
            QCOMPARE(p.holes.size(), size_t(3));
            QCOMPARE(boLines(p), 3);
        }
        int bolts = 0;
        for (const auto &b : fab.bolts) {
            bolts += b.quantity;
            for (std::size_t i = 0; i < b.positions.size(); ++i) {
                for (std::size_t j = i + 1; j < b.positions.size(); ++j) {
                    QVERIFY2(b.positions[i] != b.positions[j], "dois parafusos na mesma posicao");
                }
            }
        }
        QCOMPARE(bolts, 9);          // 3 na alma + 6 no apoio
        QCOMPARE(fab.plateCount(), 4);
    }

    void c3_shearTabHasWeldOnBothFaces()
    {
        const auto fab = FabricationModel::fromConnection(make(NC::kShearTab));
        const double H = 2 * 70.0 + 2 * 35.0;
        QCOMPARE(beads(fab), 2);
        QVERIFY(std::abs(weldLength(fab) - 2.0 * H) < 1e-9);
        const auto bom = FabricationModel::bom({make(NC::kShearTab)});
        QCOMPARE(bom.welds.size(), 1);
        QCOMPARE(bom.welds.first().beads, 2);
        QVERIFY(std::abs(bom.welds.first().totalLength - 2.0 * H) < 1e-9);
        int bolts = 0;
        for (const auto &b : fab.bolts) {
            bolts += b.quantity;
        }
        QCOMPARE(bolts, 3);
        QCOMPARE(fab.plateCount(), 1);
        QCOMPARE(fab.plateInstances.first().holes.size(), size_t(3));
    }

    void c4_endPlateListsFlangeBeadsOnBothFacesAndTheWebWeld()
    {
        NC c = make(NC::kEndPlate);
        c.values["beamD"] = 310.0;
        c.values["bfl"] = 165.0;
        c.values["tfl"] = 9.7;
        c.values["tw"] = 5.8;
        c.values["weldF"] = 8.0;
        c.values["weldW"] = 6.0;
        c.values["tRows"] = 1.0;
        c.values["sRows"] = 1.0;
        c.values["cont"] = 0.0;
        c.values["doubler"] = 0.0;
        const auto fab = FabricationModel::fromConnection(c);
        // por mesa: face externa (bf) e duas faces internas ((bf - tw)/2); alma: dois filetes (d - 2 tf)
        QCOMPARE(beadsOf(fab, 8.0, 165.0), 2);
        QCOMPARE(beadsOf(fab, 8.0, (165.0 - 5.8) / 2.0), 4);
        QCOMPARE(beadsOf(fab, 6.0, 310.0 - 2.0 * 9.7), 2);
        QCOMPARE(beads(fab), 8);
        QVERIFY(std::abs(weldLength(fab) - (2.0 * (2.0 * 165.0 - 5.8) + 2.0 * (310.0 - 2.0 * 9.7))) < 0.3);
        int bolts = 0;
        for (const auto &b : fab.bolts) {
            bolts += b.quantity;
        }
        QCOMPARE(bolts, 4);
        QCOMPARE(fab.plateCount(), 1);
        QCOMPARE(fab.plateInstances.first().holes.size(), size_t(4));
    }

    void c4_flushedSpliceListsTheSameWeldsOnBothPlates()
    {
        NC c = make(147);
        c.values["beamD"] = 310.0;
        c.values["bfl"] = 165.0;
        c.values["tfl"] = 9.7;
        c.values["tw"] = 5.8;
        c.values["weldF"] = 8.0;
        c.values["weldW"] = 6.0;
        c.values["supWeldLegW"] = 5.0;
        const auto fab = FabricationModel::fromConnection(c);
        QCOMPARE(beadsOf(fab, 8.0, 165.0), 4);                    // 2 chapas x 2 mesas
        QCOMPARE(beadsOf(fab, 8.0, (165.0 - 5.8) / 2.0), 8);
        QCOMPARE(beadsOf(fab, 6.0, 310.0 - 2.0 * 9.7), 4);        // alma, nas duas chapas
        QCOMPARE(fab.plateCount(), 2);
    }

    void c5_fullPenetrationIsNotListedAsFillet()
    {
        NC c = make(147);
        c.values["beamD"] = 310.0;
        c.values["bfl"] = 165.0;
        c.values["tfl"] = 9.7;
        c.values["tw"] = 5.8;
        c.values["weldF"] = 8.0;
        c.values["weldW"] = 6.0;
        c.values["supWeldKind"] = 0.0;
        c.values["supWeldLegW"] = 5.0;
        const auto fab = FabricationModel::fromConnection(c);
        // filetes: 2 chapas x (6 nas mesas + 2 na alma) + 2 da alma no apoio; as mesas no apoio sao penetracao total
        QCOMPARE(beads(fab), 18);
        QCOMPARE(fab.grooveWelds.size(), 1);
        QCOMPARE(fab.grooveWelds.first().quantity, 2);
        QVERIFY(std::abs(fab.grooveWelds.first().length - 165.0) < 0.11);
        const auto bom = FabricationModel::bom({c});
        int bomBeads = 0, grooves = 0;
        for (const auto &w : bom.welds) {
            bomBeads += w.beads;
        }
        for (const auto &w : bom.grooveWelds) {
            grooves += w.beads;
        }
        QCOMPARE(bomBeads, 18);
        QCOMPARE(grooves, 2);
        // com filete nas mesas do apoio: nenhum de penetracao, e a mesa do apoio tem os tres cordoes
        c.values["supWeldKind"] = 1.0;
        c.values["supWeldLegF"] = 7.0;
        const auto fillet = FabricationModel::fromConnection(c);
        QCOMPARE(fillet.grooveWelds.size(), 0);
        QCOMPARE(beadsOf(fillet, 7.0, 165.0), 2);
        QCOMPARE(beadsOf(fillet, 7.0, (165.0 - 5.8) / 2.0), 4);
        QCOMPARE(beads(fillet), 24);
    }

    void a2_longNotesAreWrappedNotCut()
    {
        NC c = make(147);
        c.values["supWeldKind"] = 0.0;
        c.values["supWeldLegW"] = 5.5;
        const QString text = detailText(c);
        QVERIFY2(text.contains(QStringLiteral("alma filete 5,5 mm")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("PARAFUSOS (porca e 2 arruelas)")), "a nota mais longa tirou a tabela da folha");
        QVERIFY2(!text.contains(QStringLiteral(", .")), qPrintable(text));
    }

    void a3_weldCalloutsNameEachWeld()
    {
        NC c = make(147);
        c.values["weldF"] = 8.0;
        c.values["weldW"] = 6.0;
        c.values["supWeldKind"] = 0.0;
        c.values["supWeldLegW"] = 5.0;
        const QString text = detailText(c);
        QVERIFY2(text.contains(QStringLiteral("Solda filete 8")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("Solda filete 6")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("Solda filete 5")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("Solda de penetração total")), qPrintable(text));
        // sem solda de 6 mm na ligacao, nenhuma chamada pode dizer 6
        c.values["weldW"] = 7.0;
        const QString other = detailText(c);
        QVERIFY2(!other.contains(QStringLiteral("Solda filete 6")), qPrintable(other));
        QVERIFY2(other.contains(QStringLiteral("Solda filete 7")), qPrintable(other));
    }

    void c6_webDoublerIsAFabricationPart()
    {
        NC c = make(NC::kEndPlate);
        c.values["tRows"] = 1.0;
        c.values["sRows"] = 1.0;
        c.values["cont"] = 0.0;
        c.values["supD"] = 260.0;
        c.values["supBf"] = 150.0;
        c.values["supTf"] = 12.0;
        c.values["supTw"] = 8.0;
        c.values["doubler"] = 0.0;
        QCOMPARE(FabricationModel::fromConnection(c).plateCount(), 1);
        c.values["doubler"] = 9.5;
        const auto fab = FabricationModel::fromConnection(c);
        QCOMPARE(fab.plateCount(), 2);
        const auto doubler = platesOnAxis(fab, 2);
        QCOMPARE(doubler.size(), 1);
        QVERIFY(std::abs(doubler.first().thickness - 9.5) < 1e-9);
        QVERIFY(std::abs(doubler.first().width - (260.0 - 24.0)) < 1e-9);   // as dimensoes da lista do memorial
        QVERIFY(std::abs(doubler.first().height - 150.0) < 1e-9);
        QCOMPARE(doubler.first().holes.size(), size_t(0));
        QCOMPARE(fab.pending.size(), 1);   // o aviso de dimensoes indicativas (c7)
        QCOMPARE(FabricationModel::bom({c}).plates.size(), 2);
        // sem as dimensoes do pilar nada e presumido: a peca nao sai e a folha avisa
        c.values["supD"] = 0.0;
        const auto missing = FabricationModel::fromConnection(c);
        QCOMPARE(missing.plateCount(), 1);
        QCOMPARE(missing.pending.size(), 1);
    }

    // C7 — reforco de alma: as dimensoes atuais nao atendem 5.7.7.2; aparece marcado como indicativo e nao sai para o CNC nem para o plano de corte
    void c7_webDoublerIsIndicativeAndNeverExported()
    {
        const QString note = QStringLiteral("DIMENSÕES INDICATIVAS — NÃO FABRICAR; definir pelo projetista (5.7.7.2)");
        NC c = make(NC::kEndPlate);
        c.values["tRows"] = 1.0;
        c.values["sRows"] = 1.0;
        c.values["cont"] = 0.0;
        c.values["supD"] = 260.0;
        c.values["supBf"] = 150.0;
        c.values["supTf"] = 12.0;
        c.values["supTw"] = 8.0;
        c.values["supR"] = 10.0;
        c.values["supFy"] = 345.0;
        c.values["supFu"] = 450.0;
        c.values["supConfirmed"] = 1.0;
        c.values["doubler"] = 9.5;
        // lista de pecas da ligacao e do projeto, e aviso da prancha
        const auto fab = FabricationModel::fromConnection(c);
        const auto doubler = platesOnAxis(fab, 2);
        QCOMPARE(doubler.size(), 1);
        QVERIFY2(doubler.first().name.contains(QStringLiteral("NÃO FABRICAR")), qPrintable(doubler.first().name));
        QVERIFY2(fab.pending.join('|').contains(note), qPrintable(fab.pending.join('|')));
        int flagged = 0;
        for (const auto &row : FabricationModel::bom({c}).plates) {
            flagged += row.name.contains(QStringLiteral("NÃO FABRICAR")) ? 1 : 0;
        }
        QCOMPARE(flagged, 1);
        // DSTV: so a chapa de extremidade
        QTemporaryDir directory;
        QString error;
        const QStringList files = DstvExporter::exportConnections({c}, directory.path(), {}, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(files.size(), 1);
        QVERIFY(!files.join('|').contains(doubler.first().mark + QStringLiteral(".nc1")));
        // plano de corte: so a chapa de extremidade e alocada
        const auto plan = CutListService::compute({}, FabricationModel::bom({c}), {});
        int pieces = 0;
        for (const auto &sheet : plan.sheets) {
            pieces += sheet.pieceCount;
        }
        QCOMPARE(pieces, 1);
        // 3D: cor propria, que nao muda com o estado da ligacao (nunca verde)
        auto colours = [](const NC &connection, double eta) {
            ConnectionSolids::Mesh mesh;
            ConnectionSolids::append(mesh, ConnectionSolids::build(connection), {}, eta);
            return std::count(mesh.colors.begin(), mesh.colors.end(), std::array<unsigned char, 3> {{220, 0, 220}});
        };
        QVERIFY(colours(c, 0.5) > 0);
        QCOMPARE(colours(c, 0.5), colours(c, -1.0));
        // memorial e ficha: lista de pecas e observacao nas verificacoes
        const auto e = ConnectionService::evaluateUngated(c, {});
        QString parts, checks;
        for (const auto &part : e.parts) {
            parts += QString::fromStdString(part.description) + '|';
        }
        for (const auto &check : e.checks) {
            for (const auto &line : check.lines) {
                checks += QString::fromStdString(line) + '|';
            }
        }
        QVERIFY2(parts.contains(note), qPrintable(parts));
        QVERIFY(checks.contains(note));
        // ligacao de momento: o reforco entra no calculo, nao ha peca desenhada, e a folha avisa
        NC m = make(145);
        m.values["doubler"] = 9.5;
        QVERIFY(FabricationModel::fromConnection(m).pending.join('|').contains(note));
        // sem reforco, nada muda
        c.values["doubler"] = 0.0;
        QVERIFY(FabricationModel::fromConnection(c).pending.isEmpty());
    }

    void a5_supportDrillingIsListedFromTheBeamAxis_data()
    {
        QTest::addColumn<int>("type");
        QTest::addColumn<int>("holes");
        QTest::newRow("chapa de cisalhamento (0): soldada") << static_cast<int>(NC::kShearTab) << 0;
        QTest::newRow("cantoneira dupla (1)") << static_cast<int>(NC::kDoubleAngle) << 6;
        QTest::newRow("apelido 152") << 152 << 6;
        QTest::newRow("chapa de extremidade (7)") << static_cast<int>(NC::kEndPlate) << 4;
        QTest::newRow("fora do no (147): soldada ao apoio") << 147 << 0;
    }

    void a5_supportDrillingIsListedFromTheBeamAxis()
    {
        QFETCH(int, type);
        QFETCH(int, holes);
        NC c = make(type);
        if (type == NC::kEndPlate) {
            c.values["tRows"] = 1.0;
            c.values["sRows"] = 1.0;
            c.values["beamD"] = 310.0;
            c.values["firstRow"] = 40.0;
            c.values["gauge"] = 99.0;
            c.values["supTf"] = 12.0;
            c.values["supBf"] = 150.0;
        }
        const auto fab = FabricationModel::fromConnection(c);
        QVector<FabPart> support;
        for (const auto &p : fab.parts) {
            if (p.kind == FabPart::Kind::SupportPlate) {
                support.append(p);
            }
        }
        QCOMPARE(support.size(), holes > 0 ? 1 : 0);
        if (holes == 0) {
            return;
        }
        QCOMPARE(support.first().holes.size(), static_cast<size_t>(holes));
        // a = vertical a partir do eixo da viga; b = horizontal a partir do plano da alma
        const double a = type == NC::kEndPlate ? 155.0 + 40.0 : 70.0;
        const double b = type == NC::kEndPlate ? 49.5 : c.values.value("webT") / 2.0 + c.values.value("gaugeSupport");
        double largestA = 0.0;
        for (const auto &h : support.first().holes) {
            largestA = std::max(largestA, std::abs(h.a));
            QVERIFY2(std::abs(std::abs(h.b) - b) < 1e-9, qPrintable(QString::number(h.b)));
        }
        QVERIFY(std::abs(largestA - a) < 1e-9);
        QVERIFY(textOf(fabricationSheet(c)).contains(QStringLiteral("apoio")));
    }

    void a1_connectionPartsSheetIsOffered()
    {
        SheetBuilder::Input in;
        in.nodes = {{1, 0, 0, 0}, {2, 0, 0, 4}, {3, 6, 0, 4}};
        SheetBuilder::Bar bar;
        bar.id = 1;
        bar.nodeI = 2;
        bar.nodeJ = 3;
        bar.section = QStringLiteral("W 310 x 38.7");
        in.bars.append(bar);
        SheetBuilder::ConnectionDetail detail;
        detail.connection = make(NC::kShearTab);
        detail.connection.id = 7;
        detail.connection.nodeId = 2;
        detail.connection.memberId = 1;
        in.connections.append(detail);
        QString id;
        for (const auto &v : SheetBuilder::availableViews(in)) {
            if (v.kind == SheetBuilder::ViewKind::Fabrication) {
                id = v.id;
                QCOMPARE(v.connectionIndex, 0);
                QVERIFY(!v.defaultOn);   // escolha do usuario: o conjunto padrao de folhas nao muda
            }
        }
        QCOMPARE(id, QStringLiteral("fab-7"));
        SheetBuilder::Options options;
        options.views = {id};
        const auto sheets = SheetBuilder::build(in, options);
        QCOMPARE(sheets.size(), size_t(1));
        QVERIFY(textOf(sheets.front()).contains(QStringLiteral("PEÇAS DA LIGAÇÃO")));
        // em folha composta tambem
        SheetBuilder::Options composed;
        composed.views = {QStringLiteral("nenhuma")};
        SheetBuilder::SheetLayout layout;
        layout.name = QStringLiteral("Composta");
        layout.views.append(SheetBuilder::SheetLayout::Placement {id});
        composed.customSheets.append(layout);
        const auto custom = SheetBuilder::build(in, composed);
        QCOMPARE(custom.size(), size_t(1));
        QVERIFY(textOf(custom.front()).contains(QStringLiteral("PEÇAS DA LIGAÇÃO")));
    }

    void m1_dxfKeepsDiameterDashAndEta()
    {
        Structura::Drawing::Sheet sheet;
        const int layer = sheet.addLayer("TEXTO", {0, 0, 0}, 0.18);
        sheet.text({10.0, 10.0}, "Ø22 — η = 0,85 ± 1° ≤ 5 × 2 m² ≥ α λ χ Ligação", 2.0, layer);
        const QString dxf = Structura::Drawing::sheetToDxf(sheet);
        QVERIFY2(dxf.contains(QStringLiteral("%%c22 - eta = 0,85 %%p 1%%d <= 5 x 2 m2 >= alfa lambda chi Ligacao")), qPrintable(dxf.mid(dxf.indexOf(QStringLiteral("TEXT\r\n")))));
        // nas pranchas reais da ligacao nenhum caractere vira "?"
        const NC c = make(147);
        for (const auto &real : {detailSheet(c), fabricationSheet(c), detailSheet(make(NC::kShearTab)), fabricationSheet(make(NC::kShearTab))}) {
            const QString text = Structura::Drawing::sheetToDxf(real);
            QVERIFY2(!text.contains(QLatin1Char('?')), qPrintable(text.mid(text.indexOf(QLatin1Char('?')) - 60, 120)));
        }
    }

    void m4_withoutAnalysisTheRatioIsNotCalculated()
    {
        for (const int type : {static_cast<int>(NC::kShearTab), static_cast<int>(NC::kEndPlate), 147, static_cast<int>(NC::kDoubleAngle)}) {
            const QString text = detailText(make(type));
            QVERIFY2(!text.contains(QStringLiteral("η = 0,00")), qPrintable(QString::number(type) + QLatin1Char(' ') + text));
            QVERIFY2(text.contains(QStringLiteral("não calculado")), qPrintable(QString::number(type) + QLatin1Char(' ') + text));
        }
        // com esforcos da analise o valor continua
        SheetBuilder::ConnectionDetail detail;
        detail.connection = make(NC::kShearTab);
        detail.hasForces = true;
        detail.eta = 0.43;
        Structura::Drawing::Sheet sheet;
        internal::drawConnectionDetail(sheet, detail, 25.0, 50.0, 405.0, 281.0, true, 0.0, true);
        QVERIFY(textOf(sheet).contains(QStringLiteral("η = 0,43")));
        QVERIFY(!textOf(sheet).contains(QStringLiteral("não calculado")));
    }

    // Vista 3D (`build`): os mesmos parafusos e cordoes das pecas de fabricacao nos tipos 0, 1 e 152, e o reforco de alma no tipo 7
    void view3dShowsTheSameBoltsAndWeldsAsTheFabrication()
    {
        auto primitives = [](const NC &c, ConnectionSolids::Role role) {
            int n = 0;
            for (const auto &p : ConnectionSolids::build(c, true)) {
                n += p.role == role ? 1 : 0;
            }
            return n;
        };
        // cada parafuso sao 3 cilindros (cabeca, haste, porca): 3 na alma e 2 x 3 no apoio
        QCOMPARE(primitives(make(NC::kDoubleAngle), ConnectionSolids::Role::Bolt), 3 * 9);
        QCOMPARE(primitives(make(152), ConnectionSolids::Role::Bolt), 3 * 9);
        QCOMPARE(primitives(make(NC::kShearTab), ConnectionSolids::Role::Weld), 2);   // filete nas duas faces da chapa
        NC c = make(NC::kEndPlate);
        c.values["supD"] = 260.0;
        c.values["supBf"] = 150.0;
        c.values["supTf"] = 12.0;
        c.values["supTw"] = 8.0;
        c.values["cont"] = 0.0;
        c.values["doubler"] = 0.0;
        const int plates = primitives(c, ConnectionSolids::Role::Plate);
        c.values["doubler"] = 9.5;
        QCOMPARE(primitives(c, ConnectionSolids::Role::Plate), plates + 1);
    }

    // Prancha de detalhe: tabela que nao cabe na celula e avisada, nao omitida em silencio
    void detailSheetSaysWhichTableDidNotFit()
    {
        const auto fab = FabricationModel::fromConnection(make(147));
        Structura::Drawing::Sheet roomy;
        internal::drawFabricationTables(roomy, fab, 0.0, 280.0, 130.0, 270.0);
        QVERIFY(textOf(roomy).contains(QStringLiteral("SOLDAS")));
        QVERIFY(!textOf(roomy).contains(QStringLiteral("não coube")));
        Structura::Drawing::Sheet tight;
        internal::drawFabricationTables(tight, fab, 0.0, 280.0, 130.0, 55.0);   // so cabem as primeiras
        const QString text = textOf(tight);
        QVERIFY2(text.contains(QStringLiteral("ATENÇÃO, não coube: ")) && text.contains(QStringLiteral("SOLDAS — ver a folha Peças da ligação")), qPrintable(text));
    }
};

QTEST_MAIN(TestDetailing)
#include "TestDetailing.moc"
