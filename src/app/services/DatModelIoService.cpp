#include "DatModelIoService.h"
#include "app/BarFrame.h"

#include <QUrl>

#include "app/services/IdGeneratorService.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>

#include <algorithm>

namespace Structura::App::Services {

namespace {

/// Pares chave=valor adicionais das linhas DEFAULTS e de barra de dimensionamento (itens da NBR 8800:2024 acrescentados depois do formato posicional).
QString extraTokens(const Structura::App::ProjectData::DesignMemberParams &p)
{
    const Structura::App::ProjectData::DesignMemberParams def;
    QString out;
    auto num = [&](const char *key, double value, double fallback) {
        if (value != fallback) {
            out += QString::asprintf(" %s=%g", key, value);
        }
    };
    num("thr", p.threadedEnds ? 1 : 0, 0);
    num("wwl", p.webWeldLeg, def.webWeldLeg);
    num("wfw", p.webWeldFw, def.webWeldFw);
    num("wll", p.flangeLineLoad, def.flangeLineLoad);
    num("cvb", p.coverB, def.coverB);
    num("cvt", p.coverT, def.coverT);
    num("cvs", p.coverStart, def.coverStart);
    num("cve", p.coverEnd, def.coverEnd);
    num("cvn", p.coverFlanges, def.coverFlanges);
    num("cvl", p.coverWeldLeg, def.coverWeldLeg);
    num("cvw", p.coverEndWeld ? 1 : 0, def.coverEndWeld ? 1 : 0);
    num("pla", p.plasticAnalysis ? 1 : 0, 0);
    num("mxt", p.mixType, def.mixType);
    num("mxm", p.mixModel, def.mixModel);
    num("mxh", p.mixHc, def.mixHc);
    num("mxb", p.mixBc, def.mixBc);
    num("mxf", p.mixFck, def.mixFck);
    num("mxs", p.mixFsk, def.mixFsk);
    num("mxa", p.mixBarArea, def.mixBarArea);
    num("mxn", p.mixBarsH, def.mixBarsH);
    num("mxv", p.mixBarsV, def.mixBarsV);
    num("mxc", p.mixCover, def.mixCover);
    num("mxe", p.mixAlphaE, def.mixAlphaE);
    num("stn", p.stiffSides, def.stiffSides);
    num("stw", p.stiffWidth, def.stiffWidth);
    num("stt", p.stiffThickness, def.stiffThickness);
    num("stc", p.stiffCut, def.stiffCut);
    num("stf", p.stiffFitted ? 1 : 0, def.stiffFitted ? 1 : 0);
    num("stl", p.stiffWeldLeg, def.stiffWeldLeg);
    num("stb", p.stiffBearing, def.stiffBearing);
    num("stp", p.stiffForce, def.stiffForce);
    num("ltn", p.latType, def.latType);
    num("ltp", p.latPanel, def.latPanel);
    num("ltb", p.latDiagB, def.latDiagB);
    num("ltt", p.latDiagT, def.latDiagT);
    num("ltd", p.latBattenDepth, def.latBattenDepth);
    num("lte", p.latBattenThickness, def.latBattenThickness);
    num("fpr", p.fireProtection, def.fireProtection);
    num("fpt", p.fireThickness, def.fireThickness);
    num("fpl", p.fireConductivity, def.fireConductivity);
    num("fpd", p.fireDensity, def.fireDensity);
    num("fpc", p.fireSpecificHeat, def.fireSpecificHeat);
    num("fex", p.fireExposure, def.fireExposure);
    return out;
}

void applyExtraTokens(Structura::App::ProjectData::DesignMemberParams &p, const QStringList &parts, int first)
{
    for (int i = first; i < parts.size(); ++i) {
        const int eq = parts[i].indexOf(QLatin1Char('='));
        if (eq <= 0) {
            continue;
        }
        const QString key = parts[i].left(eq);
        bool good = false;
        const double v = parts[i].mid(eq + 1).toDouble(&good);
        if (!good) {
            continue;
        }
        if (key == QLatin1String("thr")) p.threadedEnds = v != 0.0;
        else if (key == QLatin1String("wwl")) p.webWeldLeg = v;
        else if (key == QLatin1String("wfw")) p.webWeldFw = v;
        else if (key == QLatin1String("wll")) p.flangeLineLoad = v;
        else if (key == QLatin1String("cvb")) p.coverB = v;
        else if (key == QLatin1String("cvt")) p.coverT = v;
        else if (key == QLatin1String("cvs")) p.coverStart = v;
        else if (key == QLatin1String("cve")) p.coverEnd = v;
        else if (key == QLatin1String("cvn")) p.coverFlanges = static_cast<int>(v);
        else if (key == QLatin1String("cvl")) p.coverWeldLeg = v;
        else if (key == QLatin1String("cvw")) p.coverEndWeld = v != 0.0;
        else if (key == QLatin1String("pla")) p.plasticAnalysis = v != 0.0;
        else if (key == QLatin1String("mxt")) p.mixType = static_cast<int>(v);
        else if (key == QLatin1String("mxm")) p.mixModel = static_cast<int>(v);
        else if (key == QLatin1String("mxh")) p.mixHc = v;
        else if (key == QLatin1String("mxb")) p.mixBc = v;
        else if (key == QLatin1String("mxf")) p.mixFck = v;
        else if (key == QLatin1String("mxs")) p.mixFsk = v;
        else if (key == QLatin1String("mxa")) p.mixBarArea = v;
        else if (key == QLatin1String("mxn")) p.mixBarsH = static_cast<int>(v);
        else if (key == QLatin1String("mxv")) p.mixBarsV = static_cast<int>(v);
        else if (key == QLatin1String("mxc")) p.mixCover = v;
        else if (key == QLatin1String("mxe")) p.mixAlphaE = v;
        else if (key == QLatin1String("stn")) p.stiffSides = static_cast<int>(v);
        else if (key == QLatin1String("stw")) p.stiffWidth = v;
        else if (key == QLatin1String("stt")) p.stiffThickness = v;
        else if (key == QLatin1String("stc")) p.stiffCut = v;
        else if (key == QLatin1String("stf")) p.stiffFitted = v != 0.0;
        else if (key == QLatin1String("stl")) p.stiffWeldLeg = v;
        else if (key == QLatin1String("stb")) p.stiffBearing = v;
        else if (key == QLatin1String("stp")) p.stiffForce = v;
        else if (key == QLatin1String("ltn")) p.latType = static_cast<int>(v);
        else if (key == QLatin1String("ltp")) p.latPanel = v;
        else if (key == QLatin1String("ltb")) p.latDiagB = v;
        else if (key == QLatin1String("ltt")) p.latDiagT = v;
        else if (key == QLatin1String("ltd")) p.latBattenDepth = v;
        else if (key == QLatin1String("lte")) p.latBattenThickness = v;
        else if (key == QLatin1String("fpr")) p.fireProtection = static_cast<int>(v);
        else if (key == QLatin1String("fpt")) p.fireThickness = v;
        else if (key == QLatin1String("fpl")) p.fireConductivity = v;
        else if (key == QLatin1String("fpd")) p.fireDensity = v;
        else if (key == QLatin1String("fpc")) p.fireSpecificHeat = v;
        else if (key == QLatin1String("fex")) p.fireExposure = static_cast<int>(v);
    }
}

/// Serializador unico de NodeConnection usado tanto em [CONNECTIONS] quanto em [CONNECTION_HISTORY] (Fase 4 / C6).
QString serializeConnectionLine(const Structura::App::ProjectData::NodeConnection &c)
{
    QString line;
    QTextStream s(&line);
    s.setLocale(QLocale::c());
    s << c.id << ' ' << c.type << ' ' << c.nodeId << ' ' << c.memberId << ' ' << (c.atEnd ? 1 : 0) << ' ' << QString::number(c.eta, 'g', 8) << ' '
      << (c.verified ? 1 : 0) << ' ' << QString::fromLatin1(QUrl::toPercentEncoding(c.grade.isEmpty() ? QStringLiteral("-") : c.grade)) << ' '
      << (c.governing.isEmpty() ? QStringLiteral("-") : QString::fromLatin1(QUrl::toPercentEncoding(c.governing)));
    for (auto it = c.values.constBegin(); it != c.values.constEnd(); ++it) {
        s << ' ' << it.key() << '=' << QString::number(it.value(), 'g', 10);
    }
    return line;
}

/// Desserializador unico de NodeConnection usado tanto em [CONNECTIONS] quanto em [CONNECTION_HISTORY] (Fase 4 / C6).
bool parseConnectionTokens(const QStringList &parts, int first, Structura::App::ProjectData::NodeConnection &out)
{
    if (parts.size() - first < 9) {
        return false;
    }
    bool ok = false;
    auto toIntLocal = [](const QString &tok, bool *okOut) { return QLocale::c().toInt(tok, okOut); };
    auto toDoubleLocal = [](const QString &tok, bool *okOut) { return QLocale::c().toDouble(tok, okOut); };
    auto decodeLocal = [](const QString &tok) { return QUrl::fromPercentEncoding(tok.toUtf8()); };

    Structura::App::ProjectData::NodeConnection c;
    c.id = toIntLocal(parts[first + 0], &ok);
    if (!ok) {
        return false;
    }
    c.type = toIntLocal(parts[first + 1], &ok);
    c.nodeId = toIntLocal(parts[first + 2], &ok);
    c.memberId = toIntLocal(parts[first + 3], &ok);
    c.atEnd = toIntLocal(parts[first + 4], &ok) != 0;
    c.eta = toDoubleLocal(parts[first + 5], &ok);
    c.verified = toIntLocal(parts[first + 6], &ok) != 0;
    c.grade = decodeLocal(parts[first + 7]);
    c.governing = parts[first + 8] == QLatin1String("-") ? QString() : decodeLocal(parts[first + 8]);
    for (int i = first + 9; i < parts.size(); ++i) {
        const int eq = parts[i].indexOf(QLatin1Char('='));
        if (eq > 0) {
            c.values.insert(parts[i].left(eq), toDoubleLocal(parts[i].mid(eq + 1), &ok));
        }
    }
    out = std::move(c);
    return true;
}

} // namespace


bool DatModelIoService::load(const QString &filePath,
                             Structura::App::ISceneModelGateway *sceneController,
                             QVector<MaterialInfo> &materials,
                             QVector<SectionInfo> &sections,
                             QVector<NodeSupport> &supports,
                             QVector<NodalLoad> &nodalLoads,
                             QVector<MemberLoad> &memberLoads,
                             ProjectExtras &extras,
                             QUuid &lastMaterialId,
                             QUuid &lastSectionId,
                             QString *errorMessage,
                             QStringList *warnings) const
{
    Structura::App::BarFrame::setLegacy(true);   // sem o bloco [FRAME] o arquivo e antigo: base do solver nas barras (resultados iguais aos de antes)
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Nao foi possivel abrir %1").arg(QDir::toNativeSeparators(filePath));
        }
        return false;
    }

    QTextStream stream(&file);
    stream.setLocale(QLocale::c());

    enum class Section { None, Materials, MaterialProps, Sections, Nodes, Members, NodalLoads, MemberLoads, MemberMoments, MemberActions, MaterialThermal, Diaphragms, RigidLinks, InclinedSupports, LinearConstraints, MemberConnections, Links, Nonlinear, Placements, Axes, ViewOptions, LoadCases, Combinations, SectionGeometry, DesignSettings, MemberDesign, Groups, AreaLoads, AnalysisResults, DesignResults, BucklingResults, ModalResults, Connections, ConnectionHistory, TitleBlock, Views3D, SheetLayouts, CompositeFloor, ShellModel, Dimensions, Stairs, Preserved };
    Section current = Section::None;

    // Preservacao: o que esta edicao nao interpreta volta ao arquivo intacto (ver ProjectExtras::preserved).
    QVector<Structura::App::ProjectData::PreservedBlock> preservedTmp;
    auto startPreserved = [&](const QString &header, bool derived) {
        Structura::App::ProjectData::PreservedBlock block;
        block.header = header;
        block.wholeSection = true;
        block.derived = derived;
        preservedTmp.append(block);
    };
    auto keepLine = [&](const QString &header, const QString &text) {
        for (auto &block : preservedTmp) {
            if (!block.wholeSection && block.header.compare(header, Qt::CaseInsensitive) == 0) {
                block.lines.append(text);
                return;
            }
        }
        Structura::App::ProjectData::PreservedBlock block;
        block.header = header;
        block.lines.append(text);
        preservedTmp.append(block);
    };
    auto isDesignOnly = [](Section section) {
        return section == Section::MemberDesign || section == Section::DesignResults || section == Section::BucklingResults
            || section == Section::ModalResults || section == Section::Connections || section == Section::ConnectionHistory
            || section == Section::CompositeFloor || section == Section::SheetLayouts;
    };
    auto isDerivedResult = [](Section section) {
        return section == Section::DesignResults || section == Section::BucklingResults || section == Section::ModalResults;
    };
    // chaves de [DESIGN_SETTINGS] que sao opcoes da analise estrutural (as demais pertencem ao dimensionamento)
    static const QSet<QString> analysisSettingKeys {
        QStringLiteral("DEFAULT_STEEL"), QStringLiteral("RECT_TUBE_STANDARD"), QStringLiteral("SECOND_ORDER"), QStringLiteral("STABILITY_FUNCTIONS"),
        QStringLiteral("SHEAR_DEFORMATION"), QStringLiteral("WARPING_TORSION"), QStringLiteral("GEOMETRIC_IMPERFECTION"), QStringLiteral("IMPERFECTION_RATIO"),
        QStringLiteral("RIGID_ZONE_FACTOR"), QStringLiteral("LOAD_STEPS"), QStringLiteral("STIFFNESS_REDUCTION"), QStringLiteral("NOTIONAL_LOADS"),
        QStringLiteral("NOTIONAL_FACTOR")};
    auto designSettingKnown = [](const QString &key) {
        static const QSet<QString> known {
            QStringLiteral("AMPLIFY_B1"), QStringLiteral("SLENDERNESS"), QStringLiteral("VON_MISES"), QStringLiteral("FIRE_CHECK"), QStringLiteral("FIRE_TRRF"),
            QStringLiteral("AUTO_B2"), QStringLiteral("RS"), QStringLiteral("SINGLE_STOREY"), QStringLiteral("GROUP_BY_FAMILY"), QStringLiteral("TARGET_ETA"),
            QStringLiteral("COMBINATION")};
        return known.contains(key) || analysisSettingKeys.contains(key);
    };

    QVector<MaterialInfo> materialsTmp;
    QVector<SectionInfo> sectionsTmp;
    struct LoadedNode {
        int id;
        double x;
        double y;
        double z;
        std::array<int, 6> restraints;
    };
    QVector<LoadedNode> nodesTmp;
    struct LoadedMember {
        int id;
        int nodeI;
        int nodeJ;
        int materialId;
        int sectionId;
    };
    QVector<LoadedMember> membersTmp;
    QVector<NodeSupport> supportsTmp;
    QVector<NodalLoad> nodalLoadsTmp;
    QVector<MemberLoad> memberLoadsTmp;
    QVector<Structura::App::ProjectData::MemberMoment> memberMomentsTmp;
    QVector<Structura::App::ProjectData::MemberAction> memberActionsTmp;
    QVector<Structura::App::ProjectData::RigidDiaphragm> diaphragmsTmp;
    QVector<Structura::App::ProjectData::RigidLink> rigidLinksTmp;
    QVector<Structura::App::ProjectData::InclinedSupport> inclinedTmp;
    QVector<Structura::App::ProjectData::LinearConstraint> constraintsTmp;
    QVector<Structura::App::ProjectData::MemberConnectionSpec> connectionSpecsTmp;
    QVector<Structura::App::ProjectData::LinkElement> linksTmp;
    Structura::App::ProjectData::NonlinearSettings nonlinearTmp;
    QHash<int, double> thermalByMaterial;
    QVector<Structura::App::ProjectData::MemberPlacement> placementsTmp;
    QHash<int, double> unitWeightByMaterial;
    struct MaterialExtra {
        QString name, library;
        double fy {0.0}, fu {0.0};
    };
    QHash<int, MaterialExtra> materialExtras;
    Structura::App::ProjectData::ReferenceAxes axesTmp;
    QMap<QString, double> viewOptionsTmp;
    Structura::App::ProjectData::DesignSettings designTmp;
    QVector<Structura::App::ProjectData::BarGroup> groupsTmp;
    QVector<Structura::App::ProjectData::StairObject> stairsTmp;
    QVector<Structura::App::ProjectData::AreaLoadPanel> areaLoadsTmp;
    Structura::App::ProjectData::StoredResults resultsTmp;
    QVector<Structura::App::ProjectData::NodeConnection> connectionsTmp;
    QVector<Structura::App::ProjectData::ConnectionHistory> connectionHistoriesTmp;
    int nextConnectionIdTmp {0};
    Structura::App::ProjectData::TitleBlockSettings titleBlockTmp;
    QVector<Structura::App::ProjectData::SavedView3D> views3dTmp;
    QVector<Structura::App::ProjectData::SheetLayoutDef> sheetLayoutsTmp;
    QVector<Structura::App::ProjectData::SheetGroupEdit> sheetEditsTmp;
    QMap<int, QMap<QString, double>> compositeBeamsTmp;
    QMap<QString, double> deckSlabTmp;
    Structura::Shell::Model shellTmp;
    QVector<Structura::App::ProjectData::DimensionLine> dimensionsTmp;
    shellTmp.materials.clear();
    auto decodeName = [](const QString &token) { return QUrl::fromPercentEncoding(token.toLatin1()); };
    struct SectionGeometryRecord {
        QString family;
        bool mirrored {false};
        QMap<QString, double> parameters;
    };
    QHash<int, SectionGeometryRecord> sectionGeometryTmp;
    QVector<Structura::App::ProjectData::LoadCase> loadCasesTmp;
    QVector<Structura::App::ProjectData::LoadCombination> combinationsTmp;

    int lineNumber = 0;
    QRegularExpression whitespace(QStringLiteral("\\s+"));

    auto toInt = [](const QString &token, bool *ok = nullptr) {
        bool localOk = false;
        const int value = token.toInt(&localOk);
        if (ok) {
            *ok = localOk;
        }
        return value;
    };

    auto toDouble = [](const QString &token, bool *ok = nullptr) {
        bool localOk = false;
        const double value = token.toDouble(&localOk);
        if (ok) {
            *ok = localOk;
        }
        return value;
    };

    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        ++lineNumber;
        const QString trimmed = line.trimmed();

        if (current == Section::Preserved && !trimmed.startsWith(QLatin1Char('['))) {
            preservedTmp.last().lines.append(line);
            continue;
        }

        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))) {
            continue;
        }

        if (trimmed.startsWith(QLatin1Char('['))) {
            if (trimmed.compare(QStringLiteral("[MATERIALS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Materials;
            } else if (trimmed.compare(QStringLiteral("[MATERIAL_PROPS]"), Qt::CaseInsensitive) == 0) {
                current = Section::MaterialProps;
            } else if (trimmed.compare(QStringLiteral("[SECTION_GEOMETRY]"), Qt::CaseInsensitive) == 0) {
                current = Section::SectionGeometry;
            } else if (trimmed.compare(QStringLiteral("[LOAD_CASES]"), Qt::CaseInsensitive) == 0) {
                current = Section::LoadCases;
            } else if (trimmed.compare(QStringLiteral("[COMBINATIONS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Combinations;
            } else if (trimmed.compare(QStringLiteral("[FRAME]"), Qt::CaseInsensitive) == 0) {
                Structura::App::BarFrame::setLegacy(false);   // arquivo gravado com o referencial atual das barras (pilares com y = +X)
                current = Section::None;
            } else if (trimmed.compare(QStringLiteral("[AXES]"), Qt::CaseInsensitive) == 0) {
                current = Section::Axes;
            } else if (trimmed.compare(QStringLiteral("[VIEW_OPTIONS]"), Qt::CaseInsensitive) == 0) {
                current = Section::ViewOptions;
            } else if (trimmed.compare(QStringLiteral("[MEMBER_MOMENTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::MemberMoments;
            } else if (trimmed.compare(QStringLiteral("[MEMBER_ACTIONS]"), Qt::CaseInsensitive) == 0) {
                current = Section::MemberActions;
            } else if (trimmed.compare(QStringLiteral("[MATERIAL_THERMAL]"), Qt::CaseInsensitive) == 0) {
                current = Section::MaterialThermal;
            } else if (trimmed.compare(QStringLiteral("[DIAPHRAGMS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Diaphragms;
            } else if (trimmed.compare(QStringLiteral("[RIGID_LINKS]"), Qt::CaseInsensitive) == 0) {
                current = Section::RigidLinks;
            } else if (trimmed.compare(QStringLiteral("[INCLINED_SUPPORTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::InclinedSupports;
            } else if (trimmed.compare(QStringLiteral("[LINEAR_CONSTRAINTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::LinearConstraints;
            } else if (trimmed.compare(QStringLiteral("[MEMBER_CONNECTIONS]"), Qt::CaseInsensitive) == 0) {
                current = Section::MemberConnections;
            } else if (trimmed.compare(QStringLiteral("[LINKS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Links;
            } else if (trimmed.compare(QStringLiteral("[NONLINEAR]"), Qt::CaseInsensitive) == 0) {
                current = Section::Nonlinear;
            } else if (trimmed.compare(QStringLiteral("[AREA_LOADS]"), Qt::CaseInsensitive) == 0) {
                current = Section::AreaLoads;
            } else if (trimmed.compare(QStringLiteral("[VIEWS_3D]"), Qt::CaseInsensitive) == 0) {
                current = Section::Views3D;
            } else if (trimmed.compare(QStringLiteral("[DIMENSIONS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Dimensions;
            } else if (trimmed.compare(QStringLiteral("[SHELL_MODEL]"), Qt::CaseInsensitive) == 0) {
                current = Section::ShellModel;
            } else if (trimmed.compare(QStringLiteral("[COMPOSITE_FLOOR]"), Qt::CaseInsensitive) == 0) {
                current = Section::CompositeFloor;
            } else if (trimmed.compare(QStringLiteral("[SHEET_LAYOUTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::SheetLayouts;
            } else if (trimmed.compare(QStringLiteral("[TITLE_BLOCK]"), Qt::CaseInsensitive) == 0) {
                current = Section::TitleBlock;
            } else if (trimmed.compare(QStringLiteral("[CONNECTIONS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Connections;
            } else if (trimmed.compare(QStringLiteral("[CONNECTION_HISTORY]"), Qt::CaseInsensitive) == 0) {
                current = Section::ConnectionHistory;
            } else if (trimmed.compare(QStringLiteral("[ANALYSIS_RESULTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::AnalysisResults;
            } else if (trimmed.compare(QStringLiteral("[DESIGN_RESULTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::DesignResults;
            } else if (trimmed.compare(QStringLiteral("[BUCKLING_RESULTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::BucklingResults;
            } else if (trimmed.compare(QStringLiteral("[MODAL_RESULTS]"), Qt::CaseInsensitive) == 0) {
                current = Section::ModalResults;
            } else if (trimmed.compare(QStringLiteral("[GROUPS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Groups;
            } else if (trimmed.compare(QStringLiteral("[STAIRS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Stairs;
            } else if (trimmed.compare(QStringLiteral("[DESIGN_SETTINGS]"), Qt::CaseInsensitive) == 0) {
                current = Section::DesignSettings;
            } else if (trimmed.compare(QStringLiteral("[MEMBER_DESIGN]"), Qt::CaseInsensitive) == 0) {
                current = Section::MemberDesign;
            } else if (trimmed.compare(QStringLiteral("[MEMBER_PLACEMENT]"), Qt::CaseInsensitive) == 0) {
                current = Section::Placements;
            } else if (trimmed.compare(QStringLiteral("[SECTIONS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Sections;
            } else if (trimmed.compare(QStringLiteral("[NODES]"), Qt::CaseInsensitive) == 0) {
                current = Section::Nodes;
            } else if (trimmed.compare(QStringLiteral("[MEMBERS]"), Qt::CaseInsensitive) == 0) {
                current = Section::Members;
            } else if (trimmed.compare(QStringLiteral("[NODAL_LOADS]"), Qt::CaseInsensitive) == 0) {
                current = Section::NodalLoads;
            } else if (trimmed.compare(QStringLiteral("[MEMBER_LOADS]"), Qt::CaseInsensitive) == 0) {
                current = Section::MemberLoads;
            } else {
                startPreserved(trimmed, false);   // secao desconhecida (de outra versao ou edicao): preservada
                current = Section::Preserved;
            }
            if (!m_designSections && isDesignOnly(current)) {
                startPreserved(trimmed, isDerivedResult(current));
                current = Section::Preserved;
            }
            continue;
        }

        const QStringList parts = trimmed.split(whitespace, Qt::SkipEmptyParts);
        if (parts.isEmpty()) {
            continue;
        }

        bool ok = false;
        switch (current) {
        case Section::Materials: {
            if (parts.size() < 3) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Linha de material invalida (%1)").arg(lineNumber);
                }
                return false;
            }
            MaterialInfo mat;
            mat.uuid = QUuid::createUuid();
            mat.externalId = toInt(parts[0], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("ID de material invalido na linha %1").arg(lineNumber);
                }
                return false;
            }
            mat.name = QStringLiteral("Material %1").arg(mat.externalId);
            mat.youngModulus = toDouble(parts[1], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Valor de E invalido na linha %1").arg(lineNumber);
                }
                return false;
            }
            mat.shearModulus = toDouble(parts[2], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Valor de G invalido na linha %1").arg(lineNumber);
                }
                return false;
            }
            materialsTmp.append(mat);
            break;
        }
        case Section::MaterialProps: {
            if (parts.size() < 2) {
                break;
            }
            const int materialId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            const double unitWeight = toDouble(parts[1], &ok);
            if (ok) {
                unitWeightByMaterial.insert(materialId, unitWeight);
            }
            if (parts.size() >= 3) {
                MaterialExtra extra;
                extra.name = parts[2] == QLatin1String("-") ? QString() : QString(parts[2]).replace(QLatin1Char('_'), QLatin1Char(' '));
                if (parts.size() >= 4) {
                    extra.library = parts[3] == QLatin1String("-") ? QString() : QString(parts[3]).replace(QLatin1Char('_'), QLatin1Char(' '));
                }
                if (parts.size() >= 6) {
                    extra.fy = toDouble(parts[4], &ok);
                    extra.fu = toDouble(parts[5], &ok);
                }
                materialExtras.insert(materialId, extra);
            }
            break;
        }
        case Section::SectionGeometry: {
            if (parts.size() < 3) {
                break;
            }
            const int sectionId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            SectionGeometryRecord record;
            record.family = parts[1];
            record.family.replace(QLatin1Char('_'), QLatin1Char(' '));
            record.mirrored = parts[2].toInt() != 0;
            for (int i = 3; i < parts.size(); ++i) {
                const int separator = parts[i].indexOf(QLatin1Char('='));
                if (separator <= 0) {
                    continue;
                }
                bool valueOk = false;
                const double value = parts[i].mid(separator + 1).toDouble(&valueOk);
                if (valueOk) {
                    record.parameters.insert(parts[i].left(separator), value);
                }
            }
            sectionGeometryTmp.insert(sectionId, record);
            break;
        }
        case Section::LoadCases: {
            Structura::App::ProjectData::LoadCase loadCase;
            loadCase.name = parts[0];
            loadCase.abbreviation = parts.size() > 1 ? parts[1] : parts[0];
            loadCase.selfWeight = parts.size() > 2 && parts[2].toInt() != 0;
            loadCasesTmp.append(loadCase);
            break;
        }
        case Section::Combinations: {
            Structura::App::ProjectData::LoadCombination combination;
            combination.name = parts[0];
            for (int i = 1; i < parts.size(); ++i) {
                const int separator = parts[i].lastIndexOf(QLatin1Char('='));
                if (separator <= 0) {
                    continue;
                }
                bool factorOk = false;
                const double factor = parts[i].mid(separator + 1).toDouble(&factorOk);
                if (factorOk) {
                    combination.factors.append({parts[i].left(separator), factor});
                }
            }
            combinationsTmp.append(combination);
            break;
        }
        case Section::Axes: {
            if (parts.size() < 3) {
                break;
            }
            const QString direction = parts[0].toUpper();
            const double value = toDouble(parts[2], &ok);
            if (!ok) {
                break;
            }
            auto currentLevel = [&axesTmp]() -> Structura::App::ProjectData::AxisLevel & {
                if (axesTmp.levels.isEmpty()) {
                    axesTmp.levels.append({QStringLiteral("N0"), 0.0, {}, {}});
                }
                return axesTmp.levels.last();
            };
            // nomes e rotulos vem codificados (%20 = espaco, acentos etc.; "-" = vazio); arquivos antigos, em texto simples, continuam validos
            const QString label = parts[1] == QLatin1String("-") ? QString() : decodeName(parts[1]);
            if (direction == QLatin1String("LEVEL")) {
                // LEVEL nome elevacao: abre um novo plano de eixos.
                axesTmp.levels.append({label, value, {}, {}});
            } else if (direction == QLatin1String("X")) {
                currentLevel().x.append({label.toUpper(), value});
            } else if (direction == QLatin1String("Y")) {
                currentLevel().y.append({label.toUpper(), value});
            } else if (direction == QLatin1String("Z")) {
                // Formato antigo: eixo Z = nivel sem eixos proprios.
                if (!axesTmp.levelAt(value)) {
                    axesTmp.levels.append({label.toUpper(), value, {}, {}});
                }
            }
            break;
        }
        case Section::ViewOptions: {
            if (parts.size() < 2) {
                break;
            }
            const double value = toDouble(parts[1], &ok);
            if (ok) {
                viewOptionsTmp.insert(parts[0], value);
            }
            break;
        }
        case Section::AreaLoads: {
            // id caso tipo pressao dx dy dz nPontos x y z ... nBarras b1 b2 ... descricao
            if (parts.size() < 9) {
                break;
            }
            Structura::App::ProjectData::AreaLoadPanel panel;
            panel.id = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            panel.loadCase = QString(parts[1]).replace(QLatin1Char('_'), QLatin1Char(' '));
            panel.kind = parts[2];
            panel.pressure = toDouble(parts[3], &ok);
            panel.direction = {toDouble(parts[4], &ok), toDouble(parts[5], &ok), toDouble(parts[6], &ok)};
            int cursor = 7;
            const int pointCount = toInt(parts[cursor++], &ok);
            for (int i = 0; i < pointCount && cursor + 2 < parts.size(); ++i, cursor += 3) {
                panel.polygon.append({toDouble(parts[cursor], &ok), toDouble(parts[cursor + 1], &ok), toDouble(parts[cursor + 2], &ok)});
            }
            if (cursor < parts.size()) {
                const int memberCount = toInt(parts[cursor++], &ok);
                for (int i = 0; i < memberCount && cursor < parts.size(); ++i, ++cursor) {
                    panel.members.append(toInt(parts[cursor], &ok));
                }
            }
            areaLoadsTmp.append(panel);
            break;
        }
        case Section::AnalysisResults: {
            const QString key = parts[0].toUpper();
            if (key == QLatin1String("FINGERPRINT") && parts.size() >= 2) {
                resultsTmp.fingerprint = parts[1];
            } else if (key == QLatin1String("RUN") && parts.size() >= 2) {
                Structura::App::ProjectData::StoredRun run;
                run.name = decodeName(parts[1]);
                resultsTmp.runs.append(run);
            } else if (key == QLatin1String("N") && parts.size() >= 14 && !resultsTmp.runs.isEmpty()) {
                Structura::App::ProjectData::StoredNodeResult node;
                node.nodeId = toInt(parts[1], &ok);
                for (int i = 0; i < 6; ++i) {
                    node.displacements[static_cast<std::size_t>(i)] = toDouble(parts[2 + i], &ok);
                    node.reactions[static_cast<std::size_t>(i)] = toDouble(parts[8 + i], &ok);
                }
                resultsTmp.runs.last().nodes.append(node);
            } else if (key == QLatin1String("M") && parts.size() >= 17 && !resultsTmp.runs.isEmpty()) {
                Structura::App::ProjectData::StoredMemberResult member;
                member.memberId = toInt(parts[1], &ok);
                for (int i = 0; i < 12; ++i) {
                    member.forces[static_cast<std::size_t>(i)] = toDouble(parts[2 + i], &ok);
                }
                for (int i = 0; i < 3; ++i) {
                    member.auxK[static_cast<std::size_t>(i)] = toDouble(parts[14 + i], &ok);
                }
                if (parts.size() >= 22 && toInt(parts[17], &ok) != 0) {
                    member.hasWarping = true;
                    for (int i = 0; i < 2; ++i) {
                        member.warpingRate[static_cast<std::size_t>(i)] = toDouble(parts[18 + i], &ok);
                        member.warpingForce[static_cast<std::size_t>(i)] = toDouble(parts[20 + i], &ok);
                    }
                }
                resultsTmp.runs.last().members.append(member);
            } else if (key == QLatin1String("SN") && parts.size() >= 14 && !resultsTmp.runs.isEmpty()) {
                Structura::App::ProjectData::StoredNodeResult node;
                node.nodeId = toInt(parts[1], &ok);
                for (int i = 0; i < 6; ++i) {
                    node.displacements[static_cast<std::size_t>(i)] = toDouble(parts[2 + i], &ok);
                    node.reactions[static_cast<std::size_t>(i)] = toDouble(parts[8 + i], &ok);
                }
                resultsTmp.runs.last().shellNodes.append(node);
            } else if (key == QLatin1String("SE") && parts.size() >= 52 && !resultsTmp.runs.isEmpty()) {
                Structura::App::ProjectData::StoredShellResult element;
                element.shellId = toInt(parts[1], &ok);
                for (int i = 0; i < 40; ++i) {
                    element.values[static_cast<std::size_t>(i)] = toDouble(parts[2 + i], &ok);
                }
                for (int i = 0; i < 9; ++i) {
                    element.axes[static_cast<std::size_t>(i)] = toDouble(parts[42 + i], &ok);
                }
                resultsTmp.runs.last().shellElements.append(element);
            } else if (key != QLatin1String("FINGERPRINT") && key != QLatin1String("RUN") && key != QLatin1String("N") && key != QLatin1String("M")
                       && key != QLatin1String("SN") && key != QLatin1String("SE")) {
                keepLine(QStringLiteral("[ANALYSIS_RESULTS]"), line);
            }
            break;
        }
        case Section::Views3D: {
            if (parts.size() < 14) {
                break;
            }
            Structura::App::ProjectData::SavedView3D v;
            v.name = parts[0] == QLatin1String("-") ? QString() : decodeName(parts[0]);
            v.perspective = toInt(parts[1], &ok) != 0;
            v.azimuthDeg = toDouble(parts[2], &ok);
            v.elevationDeg = toDouble(parts[3], &ok);
            v.fovDeg = toDouble(parts[4], &ok);
            v.explicitCamera = toInt(parts[5], &ok) != 0;
            for (int i = 0; i < 3; ++i) {
                v.position[static_cast<std::size_t>(i)] = toDouble(parts[6 + i], &ok);
            }
            for (int i = 0; i < 3; ++i) {
                v.target[static_cast<std::size_t>(i)] = toDouble(parts[9 + i], &ok);
            }
            if (parts.size() >= 15) {
                for (int i = 0; i < 3; ++i) {
                    v.up[static_cast<std::size_t>(i)] = toDouble(parts[12 + i], &ok);
                }
            }
            views3dTmp.append(v);
            break;
        }
        case Section::Dimensions: {
            if (parts.size() < 9) {
                break;
            }
            Structura::App::ProjectData::DimensionLine d;
            bool allOk = true;
            for (int i = 0; i < 3; ++i) {
                d.a[static_cast<std::size_t>(i)] = toDouble(parts[i], &ok);
                allOk = allOk && ok;
                d.b[static_cast<std::size_t>(i)] = toDouble(parts[3 + i], &ok);
                allOk = allOk && ok;
                d.offset[static_cast<std::size_t>(i)] = toDouble(parts[6 + i], &ok);
                allOk = allOk && ok;
            }
            if (allOk) {
                dimensionsTmp.append(d);
            }
            break;
        }
        case Section::ShellModel: {
            const QString key = parts[0].toUpper();
            auto objectById = [&](int id) -> Structura::Shell::Object * {
                for (auto &o : shellTmp.objects) {
                    if (o.id == id) {
                        return &o;
                    }
                }
                return nullptr;
            };
            if (key == QLatin1String("TRIBUTARY") && parts.size() >= 2) {
                shellTmp.tributary = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("MONOLITHIC") && parts.size() >= 2) {
                shellTmp.monolithic = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("COUPLED") && parts.size() >= 2) {
                shellTmp.coupled = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("MAT") && parts.size() >= 10) {
                Structura::Shell::Material m;
                m.name = decodeName(parts[2]).toStdString();
                m.concrete = toInt(parts[3], &ok) != 0;
                m.E = toDouble(parts[4], &ok);
                m.nu = toDouble(parts[5], &ok);
                m.unitWeight = toDouble(parts[6], &ok);
                m.alpha = toDouble(parts[7], &ok);
                m.fy = toDouble(parts[8], &ok);
                m.fu = toDouble(parts[9], &ok);
                shellTmp.materials.push_back(m);
            } else if (key == QLatin1String("ORTHO") && parts.size() >= 10) {
                const int index = toInt(parts[1], &ok);
                if (ok && index >= 0 && index < static_cast<int>(shellTmp.materials.size())) {
                    auto &m = shellTmp.materials[static_cast<std::size_t>(index)];
                    m.orthotropic = true;
                    m.E2 = toDouble(parts[2], &ok);
                    m.nu12 = toDouble(parts[3], &ok);
                    m.G12 = toDouble(parts[4], &ok);
                    m.bend1 = toDouble(parts[5], &ok);
                    m.bend2 = toDouble(parts[6], &ok);
                    m.axis = {toDouble(parts[7], &ok), toDouble(parts[8], &ok), toDouble(parts[9], &ok)};
                }
            } else if (key == QLatin1String("OBJ") && parts.size() >= 7) {
                Structura::Shell::Object o;
                o.id = toInt(parts[1], &ok);
                o.name = decodeName(parts[2]).toStdString();
                o.kind = static_cast<Structura::Shell::Kind>(toInt(parts[3], &ok));
                o.material = toInt(parts[4], &ok);
                o.meshSize = toDouble(parts[5], &ok);
                o.visible = toInt(parts[6], &ok) != 0;
                shellTmp.objects.push_back(o);
            } else if (key == QLatin1String("PARAM") && parts.size() >= 4) {
                if (auto *o = objectById(toInt(parts[1], &ok))) {
                    o->p[parts[2].toStdString()] = toDouble(parts[3], &ok);
                }
            } else if (key == QLatin1String("POLY") && parts.size() >= 5) {
                if (auto *o = objectById(toInt(parts[1], &ok))) {
                    o->polygon.push_back({toDouble(parts[2], &ok), toDouble(parts[3], &ok), toDouble(parts[4], &ok)});
                }
            } else if (key == QLatin1String("PATHPT") && parts.size() >= 5) {
                if (auto *o = objectById(toInt(parts[1], &ok))) {
                    o->path.push_back({toDouble(parts[2], &ok), toDouble(parts[3], &ok), toDouble(parts[4], &ok)});
                }
            } else if (key == QLatin1String("LOAD") && parts.size() >= 8) {
                Structura::Shell::Load l;
                l.caseName = decodeName(parts[1]).toStdString();
                l.object = toInt(parts[2], &ok);
                l.type = static_cast<Structura::Shell::Load::Type>(toInt(parts[3], &ok));
                for (int i = 0; i < 4; ++i) {
                    l.v[static_cast<std::size_t>(i)] = toDouble(parts[4 + i], &ok);
                }
                shellTmp.loads.push_back(l);
            } else if (key == QLatin1String("LOADNODE") && parts.size() >= 4 && !shellTmp.loads.empty()) {
                // ponto (m) de uma carga por nos: pertence ao ultimo LOAD lido
                shellTmp.loads.back().points.push_back({toDouble(parts[1], &ok), toDouble(parts[2], &ok), toDouble(parts[3], &ok)});
            } else if (key == QLatin1String("SUPPORT") && parts.size() >= 24) {
                Structura::Shell::Support s;
                s.object = toInt(parts[1], &ok);
                s.selector = static_cast<Structura::Shell::Support::Selector>(toInt(parts[2], &ok));
                s.axis = toInt(parts[3], &ok);
                s.value = toDouble(parts[4], &ok);
                s.value2 = toDouble(parts[5], &ok);
                s.value3 = toDouble(parts[6], &ok);
                s.tol = toDouble(parts[7], &ok);
                s.legs = toInt(parts[8], &ok);
                s.legStart = toDouble(parts[9], &ok);
                s.limitAxis = toInt(parts[10], &ok);
                s.limitValue = toDouble(parts[11], &ok);
                s.limitBelow = toInt(parts[12], &ok) != 0;
                for (int i = 0; i < 6; ++i) {
                    s.fixed[static_cast<std::size_t>(i)] = toInt(parts[13 + i], &ok);
                }
                s.springPerArea = toDouble(parts[19], &ok);
                s.compressionOnly = toInt(parts[20], &ok) != 0;
                for (int i = 0; i < 3; ++i) {
                    s.springNormal[static_cast<std::size_t>(i)] = toDouble(parts[21 + i], &ok);
                }
                shellTmp.supports.push_back(s);
            } else if (key == QLatin1String("SUPPORTNODE") && parts.size() >= 4 && !shellTmp.supports.empty()) {
                // ponto (m) de um apoio por nos: pertence ao ultimo SUPPORT lido
                shellTmp.supports.back().points.push_back({toDouble(parts[1], &ok), toDouble(parts[2], &ok), toDouble(parts[3], &ok)});
            } else if (key != QLatin1String("TRIBUTARY") && key != QLatin1String("MONOLITHIC") && key != QLatin1String("COUPLED") && key != QLatin1String("MAT")
                       && key != QLatin1String("ORTHO") && key != QLatin1String("OBJ") && key != QLatin1String("PARAM") && key != QLatin1String("POLY")
                       && key != QLatin1String("LOAD") && key != QLatin1String("SUPPORT") && key != QLatin1String("SUPPORTNODE") && key != QLatin1String("LOADNODE")) {
                keepLine(QStringLiteral("[SHELL_MODEL]"), line);
            }
            break;
        }
        case Section::CompositeFloor: {
            const QString key = parts[0].toUpper();
            if (key == QLatin1String("BEAM") && parts.size() >= 4) {
                compositeBeamsTmp[toInt(parts[1], &ok)].insert(parts[2], toDouble(parts[3], &ok));
            } else if (key == QLatin1String("DECK") && parts.size() >= 3) {
                deckSlabTmp.insert(parts[1], toDouble(parts[2], &ok));
            }
            break;
        }
        case Section::SheetLayouts: {
            const QString key = parts[0].toUpper();
            if (key == QLatin1String("LAYOUT")) {
                Structura::App::ProjectData::SheetLayoutDef layout;
                layout.name = parts.size() > 1 && parts[1] != QLatin1String("-") ? decodeName(parts[1]) : QString();
                sheetLayoutsTmp.append(layout);
            } else if (key == QLatin1String("EDIT") && parts.size() >= 6) {
                Structura::App::ProjectData::SheetGroupEdit edit;
                edit.sheet = decodeName(parts[1]);
                edit.key = decodeName(parts[2]);
                edit.dx = toDouble(parts[3], &ok);
                edit.dy = toDouble(parts[4], &ok);
                edit.deleted = toInt(parts[5], &ok) != 0;
                sheetEditsTmp.append(edit);
            } else if (key == QLatin1String("VIEW") && parts.size() >= 8 && !sheetLayoutsTmp.isEmpty()) {
                Structura::App::ProjectData::SheetLayoutDef::Placement p;
                p.viewId = decodeName(parts[1]);
                p.scale = toDouble(parts[2], &ok);
                p.manual = toInt(parts[3], &ok) != 0;
                p.x = toDouble(parts[4], &ok);
                p.y = toDouble(parts[5], &ok);
                p.w = toDouble(parts[6], &ok);
                p.h = toDouble(parts[7], &ok);
                sheetLayoutsTmp.last().views.append(p);
            }
            break;
        }
        case Section::TitleBlock: {
            const QString key = parts[0].toUpper();
            auto text = [&](int index) { return parts.size() > index && parts[index] != QLatin1String("-") ? decodeName(parts[index]) : QString(); };
            auto &tb = titleBlockTmp;
            if (key == QLatin1String("COMPANY")) tb.company = text(1);
            else if (key == QLatin1String("CLIENT")) tb.client = text(1);
            else if (key == QLatin1String("SITE")) tb.site = text(1);
            else if (key == QLatin1String("PROJECT")) tb.project = text(1);
            else if (key == QLatin1String("AUTHOR")) tb.author = text(1);
            else if (key == QLatin1String("REGISTRATION")) tb.registration = text(1);
            else if (key == QLatin1String("DRAFTER")) tb.drafter = text(1);
            else if (key == QLatin1String("CHECKER")) tb.checker = text(1);
            else if (key == QLatin1String("DATE")) tb.date = text(1);
            else if (key == QLatin1String("REVISION")) tb.revision = text(1);
            else if (key == QLatin1String("PREFIX")) tb.drawingPrefix = text(1);
            else if (key == QLatin1String("NOTES")) tb.notes = text(1);
            else if (key == QLatin1String("REV") && parts.size() >= 5) tb.revisions.append({text(1), text(2), text(3), text(4)});
            else if (key == QLatin1String("SHEET") && parts.size() >= 3) tb.sheetTitles.insert(text(1), text(2));
            break;
        }
        case Section::Connections: {
            if (parts.size() == 2 && parts[0] == QLatin1String("NEXT_ID")) {
                nextConnectionIdTmp = toInt(parts[1], &ok);   // C1: contador de ids (versoes anteriores ignoram a linha: menos de 9 campos)
                break;
            }
            Structura::App::ProjectData::NodeConnection c;
            if (parseConnectionTokens(parts, 0, c)) {
                connectionsTmp.append(std::move(c));
            }
            break;
        }
        case Section::ConnectionHistory: {
            // Formato: V <connId> <ver> <epoch> <pinned> <origin_pct> <note_pct> <resVerdict_pct> <reqVerdict_pct> <etaMax> <sjPos> <sjNeg> <mjPos> <mjNeg> <modelFp_pct> | <linha_CONNECTIONS>
            if (parts.size() < 17 || parts[0] != QLatin1String("V")) {
                break;
            }
            const int sep = parts.indexOf(QStringLiteral("|"), 15);
            if (sep < 15) {
                break;
            }
            const int connId = toInt(parts[1], &ok);
            if (!ok || connId <= 0) {
                break;
            }
            Structura::App::ProjectData::ConnectionVersion ver;
            ver.versionNumber = toInt(parts[2], &ok);
            if (!ok || ver.versionNumber <= 0) {
                break;
            }
            ver.timestampEpoch = QLocale::c().toLongLong(parts[3], &ok);
            ver.pinned = toInt(parts[4], &ok) != 0;
            auto decodeOpt = [&](const QString &tok) { return tok == QLatin1String("-") ? QString() : decodeName(tok); };
            ver.origin = decodeOpt(parts[5]);
            ver.note = decodeOpt(parts[6]);
            ver.era.resistanceVerdict = decodeOpt(parts[7]);
            ver.era.requirementVerdict = decodeOpt(parts[8]);
            ver.era.etaMax = toDouble(parts[9], &ok);
            ver.era.sjIniPos = toDouble(parts[10], &ok);
            ver.era.sjIniNeg = toDouble(parts[11], &ok);
            ver.era.mjRdPos = toDouble(parts[12], &ok);
            ver.era.mjRdNeg = toDouble(parts[13], &ok);
            ver.era.modelFingerprint = decodeOpt(parts[14]);
            if (!parseConnectionTokens(parts, sep + 1, ver.snapshot)) {
                break;
            }
            Structura::App::ProjectData::ConnectionHistory *hist = nullptr;
            for (auto &h : connectionHistoriesTmp) {
                if (h.connectionId == connId) {
                    hist = &h;
                    break;
                }
            }
            if (!hist) {
                Structura::App::ProjectData::ConnectionHistory fresh;
                fresh.connectionId = connId;
                fresh.nextVersionNumber = 1;
                connectionHistoriesTmp.append(fresh);
                hist = &connectionHistoriesTmp.last();
            }
            hist->versions.append(std::move(ver));
            hist->nextVersionNumber = std::max(hist->nextVersionNumber, hist->versions.last().versionNumber + 1);
            break;
        }
        case Section::DesignResults: {
            if (parts.size() < 6) {
                break;
            }
            Structura::App::ProjectData::StoredDesignResult d;
            d.memberId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            d.section = decodeName(parts[1]);
            d.eta = toDouble(parts[2], &ok);
            d.check = decodeName(parts[3]);
            d.combination = decodeName(parts[4]);
            d.lengthM = toDouble(parts[5], &ok);
            resultsTmp.design.append(d);
            break;
        }
        case Section::BucklingResults: {
            const QString key = parts[0].toUpper();
            if (key == QLatin1String("COMBINATION") && parts.size() >= 2) {
                resultsTmp.bucklingCombination = decodeName(parts[1]);
            } else if (key == QLatin1String("FACTOR") && parts.size() >= 2) {
                resultsTmp.bucklingFactors.append(toDouble(parts[1], &ok));
            }
            break;
        }
        case Section::ModalResults: {
            const QString key = parts[0].toUpper();
            if (key == QLatin1String("SOURCE") && parts.size() >= 2) {
                resultsTmp.modalSource = decodeName(parts[1]);
            } else if (key == QLatin1String("MODE") && parts.size() >= 5) {
                resultsTmp.modalOmega.append(toDouble(parts[1], &ok));
                resultsTmp.modalMassRatio.append({toDouble(parts[2], &ok), toDouble(parts[3], &ok), toDouble(parts[4], &ok)});
            }
            break;
        }
        case Section::Groups: {
            if (parts.size() < 3) {
                break;
            }
            Structura::App::ProjectData::BarGroup group;
            group.id = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            group.name = parts[1] == QLatin1String("-") ? QString() : QString(parts[1]).replace(QLatin1Char('_'), QLatin1Char(' '));
            for (int i = 2; i < parts.size(); ++i) {
                const int member = toInt(parts[i], &ok);
                if (ok) {
                    group.members.append(member);
                }
            }
            groupsTmp.append(group);
            break;
        }
        case Section::Stairs: {
            using SG = Structura::App::Services::StairGenerator;
            auto untoken = [](const QString &t) { return t == QLatin1String("-") ? QString() : QString(t).replace(QLatin1Char('_'), QLatin1Char(' ')); };
            const QString key = parts[0].toUpper();
            if (key == QLatin1String("STAIR")) {
                if (parts.size() < 2) {
                    break;
                }
                Structura::App::ProjectData::StairObject stair;
                stair.id = toInt(parts[1], &ok);
                if (!ok) {
                    break;
                }
                stair.name = parts.size() > 2 ? untoken(parts[2]) : QString();
                stairsTmp.append(stair);
                break;
            }
            if (stairsTmp.isEmpty()) {
                break;
            }
            auto &stair = stairsTmp.last();
            auto &p = stair.params;
            if (key == QLatin1String("P") && parts.size() >= 3) {
                const QString name = parts[1].toUpper();
                const double v = toDouble(parts[2], &ok);
                if (!ok) {
                    break;
                }
                if (name == QLatin1String("TYPE")) {
                    p.type = static_cast<SG::Type>(std::clamp(static_cast<int>(v), 0, 3));
                } else if (name == QLatin1String("LAYOUT")) {
                    p.layout = static_cast<SG::Layout>(std::clamp(static_cast<int>(v), 0, 2));
                } else if (name == QLatin1String("BASEZ")) {
                    p.baseZ = v;
                } else if (name == QLatin1String("TOPZ")) {
                    p.topZ = v;
                } else if (name == QLatin1String("RISER")) {
                    p.riser = v;
                } else if (name == QLatin1String("TREAD")) {
                    p.tread = v;
                } else if (name == QLatin1String("WIDTH")) {
                    p.width = v;
                } else if (name == QLatin1String("X0")) {
                    p.x0 = v;
                } else if (name == QLatin1String("Y0")) {
                    p.y0 = v;
                } else if (name == QLatin1String("AZIMUTH")) {
                    p.azimuthDeg = v;
                } else if (name == QLatin1String("LEFT")) {
                    p.turnLeft = v != 0.0;
                } else if (name == QLatin1String("ENDBYPOINT")) {
                    p.endByPoint = v != 0.0;
                } else if (name == QLatin1String("X1")) {
                    p.x1 = v;
                } else if (name == QLatin1String("Y1")) {
                    p.y1 = v;
                } else if (name == QLatin1String("FIRSTSTEPS")) {
                    p.firstFlightSteps = static_cast<int>(v);
                } else if (name == QLatin1String("LANDING")) {
                    p.landingLength = v;
                } else if (name == QLatin1String("GAP")) {
                    p.gap = v;
                } else if (name == QLatin1String("RO")) {
                    p.outerRadius = v;
                } else if (name == QLatin1String("RI")) {
                    p.innerRadius = v;
                } else if (name == QLatin1String("ANGLE")) {
                    p.totalAngleDeg = v;
                } else if (name == QLatin1String("BASESUP")) {
                    p.baseSupport = static_cast<SG::SupportKind>(std::clamp(static_cast<int>(v), 0, 2));
                } else if (name == QLatin1String("TOPSUP")) {
                    p.topSupport = static_cast<SG::SupportKind>(std::clamp(static_cast<int>(v), 0, 2));
                }
            } else if (key == QLatin1String("S") && parts.size() >= 5) {
                stair.stringerSection = untoken(parts[1]);
                stair.treadSection = untoken(parts[2]);
                stair.landingSection = untoken(parts[3]);
                stair.material = untoken(parts[4]);
            } else if (key == QLatin1String("LOAD") && parts.size() >= 4) {
                SG::Load load;
                load.kind = static_cast<SG::LoadKind>(std::clamp(toInt(parts[1], &ok), 0, 3));
                load.value = toDouble(parts[2], &ok);
                load.loadCase = untoken(parts[3]).toStdString();
                p.loads.push_back(load);
            } else if (key == QLatin1String("NODES")) {
                for (int i = 1; i < parts.size(); ++i) {
                    const int id = toInt(parts[i], &ok);
                    if (ok) {
                        stair.nodes.append(id);
                    }
                }
            } else if (key == QLatin1String("BARS")) {
                for (int i = 1; i < parts.size(); ++i) {
                    const int id = toInt(parts[i], &ok);
                    if (ok) {
                        stair.bars.append(id);
                    }
                }
            } else if (key == QLatin1String("GROUP") && parts.size() >= 2) {
                stair.groupId = toInt(parts[1], &ok);
            }
            break;
        }
        case Section::DesignSettings: {
            if (parts.size() < 2) {
                break;
            }
            const QString key = parts[0].toUpper();
            if (!m_designSections && !analysisSettingKeys.contains(key)) {
                keepLine(QStringLiteral("[DESIGN_SETTINGS]"), line);   // dimensionamento: a Demonstrativa nao interpreta, so preserva
                break;
            }
            const QString text = QStringList(parts.mid(1)).join(QLatin1Char(' '));
            auto name = [&]() { return QString(text).replace(QLatin1Char('_'), QLatin1Char(' ')); };
            if (key == QLatin1String("DEFAULT_STEEL")) {
                designTmp.defaultSteel = name();
                designTmp.defaultSteelDeclared = true;
            } else if (key == QLatin1String("RECT_TUBE_STANDARD")) {
                designTmp.rectTubeStandard = text.toUpper();
            } else if (key == QLatin1String("AMPLIFY_B1")) {
                designTmp.amplifyB1 = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("SLENDERNESS")) {
                designTmp.slendernessGoverns = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("SECOND_ORDER")) {
                designTmp.secondOrder = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("STABILITY_FUNCTIONS")) {
                designTmp.stabilityFunctions = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("SHEAR_DEFORMATION")) {
                designTmp.shearDeformation = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("WARPING_TORSION")) {
                designTmp.warpingTorsion = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("VON_MISES")) {
                designTmp.vonMises = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("FIRE_CHECK")) {
                designTmp.fireCheck = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("FIRE_TRRF")) {
                designTmp.fireTrrf = toDouble(parts[1], &ok);
            } else if (key == QLatin1String("GEOMETRIC_IMPERFECTION")) {
                designTmp.geometricImperfection = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("IMPERFECTION_RATIO")) {
                designTmp.imperfectionRatio = toDouble(parts[1], &ok);
            } else if (key == QLatin1String("RIGID_ZONE_FACTOR")) {
                designTmp.rigidZoneFactor = toDouble(parts[1], &ok);
            } else if (key == QLatin1String("LOAD_STEPS")) {
                designTmp.loadSteps = toInt(parts[1], &ok);
            } else if (key == QLatin1String("STIFFNESS_REDUCTION")) {
                designTmp.stiffnessReduction = toDouble(parts[1], &ok);
            } else if (key == QLatin1String("AUTO_B2")) {
                designTmp.autoB2 = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("RS")) {
                designTmp.rs = toDouble(parts[1], &ok);
            } else if (key == QLatin1String("SINGLE_STOREY")) {
                designTmp.singleStorey = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("STRUCTURAL_SYSTEM")) {
                designTmp.structuralSystem = std::clamp(toInt(parts[1], &ok), 0, 4);
            } else if (key == QLatin1String("BRACING_CONDITION")) {
                designTmp.bracingCondition = std::clamp(toInt(parts[1], &ok), 0, 2);
            } else if (key == QLatin1String("NOTIONAL_LOADS")) {
                designTmp.notionalLoads = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("NOTIONAL_FACTOR")) {
                designTmp.notionalFactor = toDouble(parts[1], &ok);
            } else if (key == QLatin1String("GROUP_BY_FAMILY")) {
                designTmp.groupByFamily = toInt(parts[1], &ok) != 0;
            } else if (key == QLatin1String("TARGET_ETA")) {
                designTmp.targetEta = toDouble(parts[1], &ok);
            } else if (key == QLatin1String("COMBINATION")) {
                designTmp.combinations.append(name());
            } else if (key == QLatin1String("DEFAULTS") && parts.size() >= 10) {
                auto &d = designTmp.defaults;
                d.kx = toDouble(parts[1], &ok);
                d.ky = toDouble(parts[2], &ok);
                d.kz = toDouble(parts[3], &ok);
                d.segments = std::max(1, toInt(parts[4], &ok));
                d.lb = toDouble(parts[5], &ok);
                d.braced = toInt(parts[6], &ok) != 0;
                d.cbOne = toInt(parts[7], &ok) != 0;
                d.b2 = toDouble(parts[8], &ok);
                d.netAreaRatio = toDouble(parts[9], &ok);
                if (parts.size() >= 13) {
                    d.lx = toDouble(parts[10], &ok);
                    d.ly = toDouble(parts[11], &ok);
                    d.lz = toDouble(parts[12], &ok);
                }
                if (parts.size() >= 14) {
                    d.stiffenerSpacing = toDouble(parts[13], &ok);
                }
                if (parts.size() >= 15) {
                    d.panelTensionFlange = toInt(parts[14], &ok);
                }
                if (parts.size() >= 16) {
                    d.coldWork = toInt(parts[15], &ok) != 0;
                }
                if (parts.size() >= 17) {
                    d.bearingLength = toDouble(parts[16], &ok);
                }
                if (parts.size() >= 24) {
                    d.fatigueCategory = toInt(parts[17], &ok);
                    d.fatigueCycles = toDouble(parts[18], &ok);
                    d.openingDiameter = toDouble(parts[19], &ok);
                    d.openingPosition = toDouble(parts[20], &ok);
                    d.openingOffset = toDouble(parts[21], &ok);
                    d.openingNeighbourD = toDouble(parts[22], &ok);
                    d.openingSpacing = toDouble(parts[23], &ok);
                }
                if (parts.size() >= 26) {
                    d.oneFlangeBraced = toInt(parts[24], &ok);
                    d.forceAwayFromFreeFlange = toInt(parts[25], &ok) != 0;
                }
                if (parts.size() >= 36) {
                    d.ctMode = toInt(parts[26], &ok);
                    d.ctEccentricity = toDouble(parts[27], &ok);
                    d.ctLength = toDouble(parts[28], &ok);
                    d.ctConnectedAreaRatio = toDouble(parts[29], &ok);
                    d.holeBoltDiameter = toDouble(parts[30], &ok);
                    d.holesInChain = toInt(parts[31], &ok);
                    d.holeThickness = toDouble(parts[32], &ok);
                    d.staggerPitch = toDouble(parts[33], &ok);
                    d.staggerGauge = toDouble(parts[34], &ok);
                    d.staggerLinks = toInt(parts[35], &ok);
                }
                if (parts.size() >= 38) {
                    d.compositeSpacing = toDouble(parts[36], &ok);
                    d.compositeWelded = toInt(parts[37], &ok) != 0;
                }
                applyExtraTokens(d, parts, 38);
            } else if (key != QLatin1String("DEFAULTS") && !designSettingKnown(key)) {
                keepLine(QStringLiteral("[DESIGN_SETTINGS]"), line);   // chave desconhecida
            }
            break;
        }
        case Section::MemberDesign: {
            if (parts.size() < 11) {
                break;
            }
            Structura::App::ProjectData::DesignMemberParams p;
            p.memberId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            p.steel = parts[1] == QLatin1String("-") ? QString() : QString(parts[1]).replace(QLatin1Char('_'), QLatin1Char(' '));
            p.kx = toDouble(parts[2], &ok);
            p.ky = toDouble(parts[3], &ok);
            p.kz = toDouble(parts[4], &ok);
            p.segments = std::max(1, toInt(parts[5], &ok));
            p.lb = toDouble(parts[6], &ok);
            p.braced = toInt(parts[7], &ok) != 0;
            p.cbOne = toInt(parts[8], &ok) != 0;
            p.b2 = toDouble(parts[9], &ok);
            p.netAreaRatio = toDouble(parts[10], &ok);
            if (parts.size() >= 12) {
                p.deflDenominator = toInt(parts[11], &ok);
            }
            if (parts.size() >= 15) {
                p.lx = toDouble(parts[12], &ok);
                p.ly = toDouble(parts[13], &ok);
                p.lz = toDouble(parts[14], &ok);
            }
            if (parts.size() >= 16) {
                p.stiffenerSpacing = toDouble(parts[15], &ok);
            }
            if (parts.size() >= 17) {
                p.panelTensionFlange = toInt(parts[16], &ok);
            }
            if (parts.size() >= 18) {
                p.coldWork = toInt(parts[17], &ok) != 0;
            }
            if (parts.size() >= 19) {
                p.bearingLength = toDouble(parts[18], &ok);
            }
            if (parts.size() >= 26) {
                p.fatigueCategory = toInt(parts[19], &ok);
                p.fatigueCycles = toDouble(parts[20], &ok);
                p.openingDiameter = toDouble(parts[21], &ok);
                p.openingPosition = toDouble(parts[22], &ok);
                p.openingOffset = toDouble(parts[23], &ok);
                p.openingNeighbourD = toDouble(parts[24], &ok);
                p.openingSpacing = toDouble(parts[25], &ok);
            }
            if (parts.size() >= 28) {
                p.oneFlangeBraced = toInt(parts[26], &ok);
                p.forceAwayFromFreeFlange = toInt(parts[27], &ok) != 0;
            }
            if (parts.size() >= 38) {
                p.ctMode = toInt(parts[28], &ok);
                p.ctEccentricity = toDouble(parts[29], &ok);
                p.ctLength = toDouble(parts[30], &ok);
                p.ctConnectedAreaRatio = toDouble(parts[31], &ok);
                p.holeBoltDiameter = toDouble(parts[32], &ok);
                p.holesInChain = toInt(parts[33], &ok);
                p.holeThickness = toDouble(parts[34], &ok);
                p.staggerPitch = toDouble(parts[35], &ok);
                p.staggerGauge = toDouble(parts[36], &ok);
                p.staggerLinks = toInt(parts[37], &ok);
            }
            if (parts.size() >= 40) {
                p.compositeSpacing = toDouble(parts[38], &ok);
                p.compositeWelded = toInt(parts[39], &ok) != 0;
            }
            applyExtraTokens(p, parts, 40);
            designTmp.members.append(p);
            break;
        }
        case Section::Placements: {
            if (parts.size() < 5) {
                break;
            }
            Structura::App::ProjectData::MemberPlacement placement;
            placement.memberId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            placement.rotationDeg = toDouble(parts[1], &ok);
            placement.reference = std::clamp(toInt(parts[2], &ok), 0, 8);
            placement.offsetA = toDouble(parts[3], &ok);
            placement.offsetB = toDouble(parts[4], &ok);
            if (parts.size() >= 8) {
                placement.endDiffers = toInt(parts[5], &ok) != 0;
                placement.offsetA2 = toDouble(parts[6], &ok);
                placement.offsetB2 = toDouble(parts[7], &ok);
            }
            if (parts.size() >= 9) {
                placement.releaseMask = std::clamp(toInt(parts[8], &ok), 0, 4095);
            }
            if (parts.size() >= 10) {
                placement.memberType = std::clamp(toInt(parts[9], &ok), 0, 2);
            }
            if (!placement.isDefault()) {
                placementsTmp.append(placement);
            }
            break;
        }
        case Section::MemberMoments: {
            if (parts.size() < 5) {
                break;
            }
            Structura::App::ProjectData::MemberMoment moment;
            moment.memberId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            moment.system = parts[1].toUpper();
            moment.mx = toDouble(parts[2], &ok);
            moment.my = toDouble(parts[3], &ok);
            moment.mz = toDouble(parts[4], &ok);
            if (parts.size() > 5) {
                moment.loadCase = parts[5];
            }
            memberMomentsTmp.append(moment);
            break;
        }
        case Section::MemberActions: {
            if (parts.size() < 12) {
                break;
            }
            Structura::App::ProjectData::MemberAction action;
            action.memberId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            action.kind = toInt(parts[1], &ok);
            action.system = parts[2].toUpper();
            action.a = toDouble(parts[3], &ok);
            action.b = toDouble(parts[4], &ok);
            for (int i = 0; i < 3; ++i) {
                action.v1[static_cast<std::size_t>(i)] = toDouble(parts[5 + i], &ok);
                action.v2[static_cast<std::size_t>(i)] = toDouble(parts[8 + i], &ok);
            }
            action.loadCase = parts[11] == QLatin1String("-") ? QString() : QString(parts[11]).replace(QLatin1Char('_'), QLatin1Char(' '));
            if (action.kind >= 0 && action.kind <= 4) {
                memberActionsTmp.append(action);
            }
            break;
        }
        case Section::Diaphragms: {
            if (parts.size() < 4) {
                break;
            }
            Structura::App::ProjectData::RigidDiaphragm d;
            d.name = parts[0] == QLatin1String("-") ? QString() : QString(parts[0]).replace(QLatin1Char('_'), QLatin1Char(' '));
            d.masterNode = toInt(parts[1], &ok);
            d.normalAxis = std::clamp(toInt(parts[2], &ok), 0, 2);
            const int count = toInt(parts[3], &ok);
            for (int i = 0; i < count && 4 + i < parts.size(); ++i) {
                d.slaveNodes.append(toInt(parts[4 + i], &ok));
            }
            diaphragmsTmp.append(d);
            break;
        }
        case Section::RigidLinks: {
            if (parts.size() < 4) {
                break;
            }
            Structura::App::ProjectData::RigidLink l;
            l.masterNode = toInt(parts[0], &ok);
            l.slaveNode = toInt(parts[1], &ok);
            l.kind = std::clamp(toInt(parts[2], &ok), 0, 3);
            l.dof = std::clamp(toInt(parts[3], &ok), 0, 5);
            rigidLinksTmp.append(l);
            break;
        }
        case Section::InclinedSupports: {
            if (parts.size() < 11) {
                break;
            }
            Structura::App::ProjectData::InclinedSupport s;
            s.nodeId = toInt(parts[0], &ok);
            s.mask = toInt(parts[1], &ok) & 63;
            for (int i = 0; i < 9; ++i) {
                s.axes[static_cast<std::size_t>(i)] = toDouble(parts[2 + i], &ok);
            }
            inclinedTmp.append(s);
            break;
        }
        case Section::LinearConstraints: {
            if (parts.size() < 2) {
                break;
            }
            Structura::App::ProjectData::LinearConstraint c;
            c.reportReaction = toInt(parts[0], &ok) != 0;
            const int count = toInt(parts[1], &ok);
            for (int i = 0; i < count && 4 + i * 3 < parts.size(); ++i) {
                c.nodes.append(toInt(parts[2 + i * 3], &ok));
                c.dofs.append(std::clamp(toInt(parts[3 + i * 3], &ok), 0, 5));
                c.coefs.append(toDouble(parts[4 + i * 3], &ok));
            }
            constraintsTmp.append(c);
            break;
        }
        case Section::MemberConnections: {
            if (parts.size() < 14) {
                break;
            }
            Structura::App::ProjectData::MemberConnectionSpec spec;
            spec.memberId = toInt(parts[0], &ok);
            for (int i = 0; i < 12; ++i) {
                spec.springK[static_cast<std::size_t>(i)] = toDouble(parts[1 + i], &ok);
            }
            const int count = toInt(parts[13], &ok);
            for (int i = 0; i < count && 14 + i * 6 + 5 < parts.size(); ++i) {
                Structura::App::ProjectData::PlasticHingeSpec h;
                h.dof = std::clamp(toInt(parts[14 + i * 6], &ok), 0, 11);
                h.kElastic = toDouble(parts[15 + i * 6], &ok);
                h.yieldMoment = toDouble(parts[16 + i * 6], &ok);
                h.hardeningRatio = toDouble(parts[17 + i * 6], &ok);
                h.axialYield = toDouble(parts[18 + i * 6], &ok);
                h.exponent = toDouble(parts[19 + i * 6], &ok);
                spec.hinges.append(h);
            }
            connectionSpecsTmp.append(spec);
            break;
        }
        case Section::Links: {
            // id nome noI noJ ex ey ez(9 valores) e 6 leis: tipo k p1 p2 nPontos (def forca)*
            if (parts.size() < 13) {
                break;
            }
            Structura::App::ProjectData::LinkElement link;
            link.id = toInt(parts[0], &ok);
            link.name = parts[1] == QLatin1String("-") ? QString() : QString(parts[1]).replace(QLatin1Char('_'), QLatin1Char(' '));
            link.nodeI = toInt(parts[2], &ok);
            link.nodeJ = toInt(parts[3], &ok);
            for (int i = 0; i < 9; ++i) {
                link.axes[static_cast<std::size_t>(i)] = toDouble(parts[4 + i], &ok);
            }
            int cursor = 13;
            for (std::size_t d = 0; d < 6 && cursor + 4 < parts.size(); ++d) {
                auto &law = link.laws[d];
                law.kind = std::clamp(toInt(parts[cursor], &ok), 0, 7);
                law.k = toDouble(parts[cursor + 1], &ok);
                law.p1 = toDouble(parts[cursor + 2], &ok);
                law.p2 = toDouble(parts[cursor + 3], &ok);
                const int points = toInt(parts[cursor + 4], &ok);
                cursor += 5;
                for (int p = 0; p < points && cursor + 1 < parts.size(); ++p) {
                    law.table.append({toDouble(parts[cursor], &ok), toDouble(parts[cursor + 1], &ok)});
                    cursor += 2;
                }
            }
            linksTmp.append(link);
            break;
        }
        case Section::Nonlinear: {
            // chave=valor ...
            QStringList unknownTokens;
            for (const QString &token : parts) {
                const int eq = token.indexOf(QLatin1Char('='));
                if (eq <= 0) {
                    continue;
                }
                const QString key = token.left(eq).toLower();
                const QString value = token.mid(eq + 1);
                auto &n = nonlinearTmp;
                if (key == QLatin1String("force")) n.force = value.toInt() != 0;
                else if (key == QLatin1String("steps")) n.steps = std::max(1, value.toInt());
                else if (key == QLatin1String("maxiter")) n.maxIterations = std::max(2, value.toInt());
                else if (key == QLatin1String("tol")) n.tolerance = value.toDouble();
                else if (key == QLatin1String("criteria")) n.criteria = value.toInt();
                else if (key == QLatin1String("cutbacks")) n.maxCutbacks = std::max(0, value.toInt());
                else if (key == QLatin1String("control")) n.controlMode = value.toInt();
                else if (key == QLatin1String("node")) n.controlNode = value.toInt();
                else if (key == QLatin1String("dof")) n.controlDof = std::clamp(value.toInt(), 0, 5);
                else if (key == QLatin1String("target")) n.controlTarget = value.toDouble();
                else if (key == QLatin1String("lambda")) n.loadFactorMax = value.toDouble();
                else unknownTokens.append(token);
            }
            if (!unknownTokens.isEmpty()) {
                keepLine(QStringLiteral("[NONLINEAR]"), unknownTokens.join(QLatin1Char(' ')));
            }
            break;
        }
        case Section::MaterialThermal: {
            if (parts.size() < 2) {
                break;
            }
            const int materialId = toInt(parts[0], &ok);
            const double alpha = toDouble(parts[1], &ok);
            if (ok && alpha > 0.0) {
                thermalByMaterial.insert(materialId, alpha);
            }
            break;
        }
        case Section::Sections: {
            if (parts.size() < 5) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Linha de secao invalida (%1)").arg(lineNumber);
                }
                return false;
            }
            SectionInfo sec;
            sec.uuid = QUuid::createUuid();
            sec.externalId = toInt(parts[0], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("ID de secao invalido na linha %1").arg(lineNumber);
                }
                return false;
            }
            sec.name = QStringLiteral("Secao %1").arg(sec.externalId);
            sec.area = toDouble(parts[1], &ok);
            sec.iz = toDouble(parts[2], &ok);
            sec.iy = toDouble(parts[3], &ok);
            sec.j = toDouble(parts[4], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Valores da secao invalidos na linha %1").arg(lineNumber);
                }
                return false;
            }
            sectionsTmp.append(sec);
            break;
        }
        case Section::Nodes: {
            if (parts.size() < 10) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Linha de no invalida (%1)").arg(lineNumber);
                }
                return false;
            }
            LoadedNode node{};
            node.id = toInt(parts[0], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("ID de no invalido na linha %1").arg(lineNumber);
                }
                return false;
            }
            node.x = toDouble(parts[1], &ok);
            node.y = toDouble(parts[2], &ok);
            node.z = toDouble(parts[3], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Coordenadas invalidas na linha %1").arg(lineNumber);
                }
                return false;
            }
            for (int i = 0; i < 6; ++i) {
                node.restraints[static_cast<std::size_t>(i)] = (i + 4 < parts.size()) ? toInt(parts[4 + i], &ok) : 0;
                if (!ok) {
                    node.restraints[static_cast<std::size_t>(i)] = 0;
                }
            }
            nodesTmp.append(node);
            break;
        }
        case Section::Members: {
            if (parts.size() < 5) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Linha de barra invalida (%1)").arg(lineNumber);
                }
                return false;
            }
            LoadedMember member{};
            member.id = toInt(parts[0], &ok);
            member.nodeI = toInt(parts[1], &ok);
            member.nodeJ = toInt(parts[2], &ok);
            member.materialId = toInt(parts[3], &ok);
            member.sectionId = toInt(parts[4], &ok);
            if (!ok) {
                if (errorMessage) {
                    *errorMessage = QStringLiteral("Linha de barra invalida (%1)").arg(lineNumber);
                }
                return false;
            }
            membersTmp.append(member);
            break;
        }
        case Section::NodalLoads: {
            if (parts.size() < 7) {
                break;
            }
            NodalLoad load;
            load.nodeId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            load.fx = toDouble(parts[1], &ok);
            load.fy = toDouble(parts[2], &ok);
            load.fz = toDouble(parts[3], &ok);
            load.mx = toDouble(parts[4], &ok);
            load.my = toDouble(parts[5], &ok);
            load.mz = toDouble(parts[6], &ok);
            if (parts.size() > 7) {
                load.loadCase = parts[7];
            }
            nodalLoadsTmp.append(load);
            break;
        }
        case Section::MemberLoads: {
            if (parts.size() < 5) {
                break;
            }
            MemberLoad load;
            load.memberId = toInt(parts[0], &ok);
            if (!ok) {
                break;
            }
            load.system = parts[1].toUpper();
            load.qx = toDouble(parts[2], &ok);
            load.qy = toDouble(parts[3], &ok);
            load.qz = toDouble(parts[4], &ok);
            if (parts.size() > 5) {
                load.loadCase = parts[5];
            }
            load.fromArea = parts.size() > 6 && parts[6].compare(QLatin1String("AREA"), Qt::CaseInsensitive) == 0;
            memberLoadsTmp.append(load);
            break;
        }
        case Section::None:
        default:
            break;
        }
    }

    file.close();

    supportsTmp.clear();
    for (const auto &node : nodesTmp) {
        NodeSupport support;
        support.nodeId = node.id;
        for (int i = 0; i < 6; ++i) {
            support.restraints[i] = node.restraints[static_cast<std::size_t>(i)] != 0;
        }
        supportsTmp.append(support);
    }

    materials = materialsTmp;
    sections = sectionsTmp;
    for (SectionInfo &sec : sections) {
        const auto record = sectionGeometryTmp.constFind(sec.externalId);
        if (record != sectionGeometryTmp.constEnd()) {
            sec.family = record->family;
            sec.mirrored = record->mirrored;
            sec.geometry = record->parameters;
        }
    }
    supports = supportsTmp;
    nodalLoads = nodalLoadsTmp;
    memberLoads = memberLoadsTmp;
    extras.memberMoments = memberMomentsTmp;
    extras.memberActions = memberActionsTmp;
    extras.diaphragms = diaphragmsTmp;
    extras.rigidLinks = rigidLinksTmp;
    extras.inclinedSupports = inclinedTmp;
    extras.constraints = constraintsTmp;
    extras.memberConnections = connectionSpecsTmp;
    extras.links = linksTmp;
    extras.nonlinear = nonlinearTmp;
    extras.placements = placementsTmp;
    std::sort(axesTmp.levels.begin(), axesTmp.levels.end(),
              [](const Structura::App::ProjectData::AxisLevel &a, const Structura::App::ProjectData::AxisLevel &b) {
                  return a.elevation < b.elevation;
              });
    extras.axes = axesTmp;
    extras.viewOptions = viewOptionsTmp;
    extras.design = designTmp;
    extras.groups = groupsTmp;
    extras.stairs = stairsTmp;
    extras.areaLoads = areaLoadsTmp;
    extras.results = resultsTmp;
    extras.connections = connectionsTmp;
    extras.connectionHistories = connectionHistoriesTmp;
    {
        // C1: contador = max(NEXT_ID gravado, maior id + 1); arquivo sem a linha: maior id + 1 (0 se nao ha ligacoes)
        int next = nextConnectionIdTmp;
        for (const auto &c : extras.connections) {
            next = std::max(next, c.id + 1);
        }
        extras.nextConnectionId = next;
    }
    extras.titleBlock = titleBlockTmp;
    extras.views3d = views3dTmp;
    extras.sheetLayouts = sheetLayoutsTmp;
    extras.sheetEdits = sheetEditsTmp;
    extras.compositeBeams = compositeBeamsTmp;
    extras.deckSlab = deckSlabTmp;
    if (shellTmp.materials.empty()) {
        shellTmp.materials.push_back(Structura::Shell::Material {});
    }
    extras.shell = shellTmp;
    extras.dimensions = dimensionsTmp;
    extras.preserved = preservedTmp;
    extras.loadedFingerprint = resultsTmp.fingerprint;

    // Projetos antigos nao tem casos: cria o caso padrao e atribui as cargas a ele.
    extras.loadCases = loadCasesTmp;
    extras.combinations = combinationsTmp;
    if (extras.loadCases.isEmpty()) {
        extras.loadCases.append({Structura::App::ProjectData::defaultLoadCaseName(),
                                 Structura::App::ProjectData::defaultLoadCaseName(), false});
    }
    const QString fallbackCase = extras.loadCases.first().name;
    for (auto &load : nodalLoads) {
        if (load.loadCase.isEmpty()) {
            load.loadCase = fallbackCase;
        }
    }
    for (auto &load : memberLoads) {
        if (load.loadCase.isEmpty()) {
            load.loadCase = fallbackCase;
        }
    }
    for (auto &moment : extras.memberMoments) {
        if (moment.loadCase.isEmpty()) {
            moment.loadCase = fallbackCase;
        }
    }
    for (auto &action : extras.memberActions) {
        if (action.loadCase.isEmpty()) {
            action.loadCase = fallbackCase;
        }
    }

    for (MaterialInfo &mat : materials) {
        mat.unitWeight = unitWeightByMaterial.value(mat.externalId, 0.0);
        mat.thermalExpansion = thermalByMaterial.value(mat.externalId, 1.2e-5);
        const auto extraIt = materialExtras.constFind(mat.externalId);
        if (extraIt != materialExtras.constEnd()) {
            if (!extraIt->name.isEmpty()) {
                mat.name = extraIt->name;
            }
            mat.library = extraIt->library;
            mat.fy = extraIt->fy;
            mat.fu = extraIt->fu;
        }
    }

    if (!materials.isEmpty()) {
        lastMaterialId = materials.first().uuid;
    }
    if (!sections.isEmpty()) {
        lastSectionId = sections.first().uuid;
    }

    QHash<int, QUuid> materialMap;
    for (MaterialInfo &mat : materials) {
        materialMap.insert(mat.externalId, mat.uuid);
        if (mat.name.trimmed().isEmpty()) {
            mat.name = QStringLiteral("Material %1").arg(mat.externalId);
        }
    }
    QHash<int, QUuid> sectionMap;
    for (SectionInfo &sec : sections) {
        sectionMap.insert(sec.externalId, sec.uuid);
        if (sec.name.trimmed().isEmpty()) {
            sec.name = QStringLiteral("Secao %1").arg(sec.externalId);
        }
    }

    QHash<int, QUuid> nodeUuidMap;
    for (const auto &node : nodesTmp) {
        const QUuid uuid = sceneController->addPointWithId(node.x, node.y, node.z, node.id);
        nodeUuidMap.insert(node.id, uuid);

        Structura::Model::Node *sceneNode = sceneController->findNode(uuid);
        if (sceneNode) {
            for (int i = 0; i < 6; ++i) {
                sceneNode->setRestraint(i, node.restraints[static_cast<std::size_t>(i)] != 0);
            }
        }
    }

    for (const auto &member : membersTmp) {
        const QUuid startId = nodeUuidMap.value(member.nodeI);
        const QUuid endId = nodeUuidMap.value(member.nodeJ);
        if (startId.isNull() || endId.isNull()) {
            if (warnings) {
                warnings->append(QStringLiteral("Barra %1 referencia nos inexistentes").arg(member.id));
            }
            continue;
        }
        const QUuid materialUuid = materialMap.value(member.materialId);
        const QUuid sectionUuid = sectionMap.value(member.sectionId);
        const QUuid barId = sceneController->addBar(startId, endId, materialUuid, sectionUuid);
        if (!barId.isNull()) {
            sceneController->setBarExternalId(barId, member.id);
        }
    }

    return true;
}

bool DatModelIoService::save(const QString &filePath,
                             Structura::App::ISceneModelGateway *sceneController,
                             QVector<MaterialInfo> &materials,
                             QVector<SectionInfo> &sections,
                             const QVector<NodeSupport> &supports,
                             const QVector<NodalLoad> &nodalLoads,
                             const QVector<MemberLoad> &memberLoads,
                             const ProjectExtras &extras,
                             QString *errorMessage) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Nao foi possivel salvar em %1").arg(QDir::toNativeSeparators(filePath));
        }
        return false;
    }

    QTextStream stream(&file);
    stream.setLocale(QLocale::c());

    IdGeneratorService::ensureBarExternalIds(sceneController);
    auto bars = sceneController->bars();

    auto materialsSorted = materials;
    std::sort(materialsSorted.begin(), materialsSorted.end(), [](const MaterialInfo &a, const MaterialInfo &b) {
        return a.externalId < b.externalId;
    });
    IdGeneratorService::ensureMaterialExternalIds(materialsSorted);

    auto sectionsSorted = sections;
    std::sort(sectionsSorted.begin(), sectionsSorted.end(), [](const SectionInfo &a, const SectionInfo &b) {
        return a.externalId < b.externalId;
    });
    IdGeneratorService::ensureSectionExternalIds(sectionsSorted);

    for (const auto &mat : materialsSorted) {
        for (MaterialInfo &orig : materials) {
            if (orig.uuid == mat.uuid) {
                orig.externalId = mat.externalId;
                break;
            }
        }
    }
    for (const auto &sec : sectionsSorted) {
        for (SectionInfo &orig : sections) {
            if (orig.uuid == sec.uuid) {
                orig.externalId = sec.externalId;
                break;
            }
        }
    }

    QHash<QUuid, int> materialExternalById;
    for (const auto &mat : materials) {
        materialExternalById.insert(mat.uuid, mat.externalId);
    }
    QHash<QUuid, int> sectionExternalById;
    for (const auto &sec : sections) {
        sectionExternalById.insert(sec.uuid, sec.externalId);
    }

    const auto nodes = sceneController->nodeInfos();
    QHash<QUuid, Structura::App::SceneNodeInfo> nodeInfoMap;
    for (const auto &node : nodes) {
        nodeInfoMap.insert(node.id, node);
    }

    auto sortedNodes = nodes;
    std::sort(sortedNodes.begin(), sortedNodes.end(), [](const Structura::App::SceneNodeInfo &a, const Structura::App::SceneNodeInfo &b) {
        return a.externalId < b.externalId;
    });

    QVector<NodeSupport> supportsCopy = supports;
    for (const auto &node : sortedNodes) {
        bool found = false;
        for (const auto &sup : supportsCopy) {
            if (sup.nodeId == node.externalId) {
                found = true;
                break;
            }
        }
        if (!found) {
            NodeSupport sup{};
            sup.nodeId = node.externalId;
            for (bool &restraint : sup.restraints) {
                restraint = false;
            }
            supportsCopy.append(sup);
        }
    }

    auto members = bars;
    std::sort(members.begin(), members.end(), [](const Structura::App::SceneBarInfo &a, const Structura::App::SceneBarInfo &b) {
        return a.externalId < b.externalId;
    });

    // Preservacao: linhas que esta edicao nao interpreta (ver ProjectExtras::preserved).
    QSet<QString> preservedEmitted;
    auto emitLeftover = [&](const QString &header) {   // linhas soltas de uma secao conhecida, logo apos o que a edicao gravou nela
        for (const auto &block : extras.preserved) {
            if (!block.wholeSection && block.header.compare(header, Qt::CaseInsensitive) == 0) {
                for (const QString &text : block.lines) {
                    stream << text << "\n";
                }
                preservedEmitted.insert(block.header.toUpper());
            }
        }
    };
    auto hasLeftover = [&](const QString &header) {
        for (const auto &block : extras.preserved) {
            if (!block.wholeSection && block.header.compare(header, Qt::CaseInsensitive) == 0 && !block.lines.isEmpty()) {
                return true;
            }
        }
        return false;
    };

    if (!Structura::App::BarFrame::legacy()) {
        stream << "[FRAME]\nVERSION " << Structura::App::BarFrame::kFileVersion << "\n\n";
    }
    stream << "[MATERIALS]\n";
    stream << "# ID    E (Pa)          G (Pa)\n";
    for (const auto &mat : materialsSorted) {
        stream << QString::asprintf("%-8d %14.6e %14.6e\n", mat.externalId, mat.youngModulus, mat.shearModulus);
    }
    stream << "\n";

    bool anyUnitWeight = false;
    for (const auto &mat : materialsSorted) {
        anyUnitWeight = anyUnitWeight || mat.unitWeight != 0.0 || !mat.library.isEmpty() || mat.fy != 0.0;
    }
    if (anyUnitWeight) {
        stream << "[MATERIAL_PROPS]\n";
        stream << "# ID    UnitWeight (kN/m^3)  Nome  Biblioteca  fy(MPa)  fu(MPa)   ('-' = vazio, '_' = espaco)\n";
        auto token = [](QString text) { return text.isEmpty() ? QStringLiteral("-") : text.replace(QLatin1Char(' '), QLatin1Char('_')); };
        for (const auto &mat : materialsSorted) {
            stream << QString::asprintf("%-8d %14.6e ", mat.externalId, mat.unitWeight) << token(mat.name) << " " << token(mat.library)
                   << QString::asprintf(" %g %g\n", mat.fy, mat.fu);
        }
        stream << "\n";
    }

    stream << "[SECTIONS]\n";
    stream << "# ID    A (m^2)     Iz (m^4)      Iy (m^4)      J (m^4)\n";
    for (const auto &sec : sectionsSorted) {
        stream << QString::asprintf("%-8d %14.6e %14.6e %14.6e %14.6e\n", sec.externalId, sec.area, sec.iz, sec.iy, sec.j);
    }
    stream << "\n";

    bool anySectionGeometry = false;
    for (const auto &sec : sectionsSorted) {
        anySectionGeometry = anySectionGeometry || !sec.family.isEmpty();
    }
    if (anySectionGeometry) {
        stream << "[SECTION_GEOMETRY]\n";
        stream << "# ID    Familia(_ no lugar de espaco)  Espelhada(0/1)  parametro=valor (mm) ...\n";
        for (const auto &sec : sectionsSorted) {
            if (sec.family.isEmpty()) {
                continue;
            }
            QString family = sec.family;
            family.replace(QLatin1Char(' '), QLatin1Char('_'));
            stream << QString::asprintf("%-8d %s %d", sec.externalId, family.toUtf8().constData(), sec.mirrored ? 1 : 0);
            for (auto it = sec.geometry.constBegin(); it != sec.geometry.constEnd(); ++it) {
                stream << ' ' << it.key() << QString::asprintf("=%g", it.value());
            }
            stream << "\n";
        }
        stream << "\n";
    }

    stream << "[NODES]\n";
    stream << "# ID    X (m)    Y (m)    Z (m)    UX  UY  UZ  RX  RY  RZ\n";
    for (const auto &node : sortedNodes) {
        int restraints[6] = {0, 0, 0, 0, 0, 0};
        for (const auto &sup : supportsCopy) {
            if (sup.nodeId == node.externalId) {
                for (int i = 0; i < 6; ++i) {
                    restraints[i] = sup.restraints[i] ? 1 : 0;
                }
                break;
            }
        }
        stream << QString::asprintf("%-8d %10.6f %10.6f %10.6f    %d   %d   %d   %d   %d   %d\n",
                                    node.externalId,
                                    node.x,
                                    node.y,
                                    node.z,
                                    restraints[0], restraints[1], restraints[2], restraints[3], restraints[4], restraints[5]);
    }
    stream << "\n";

    stream << "[MEMBERS]\n";
    stream << "# ID    Node_i   Node_j   Material_ID   Section_ID\n";
    for (const auto &bar : members) {
        const auto startIt = nodeInfoMap.constFind(bar.startNodeId);
        const auto endIt = nodeInfoMap.constFind(bar.endNodeId);
        const int startExternalId = (startIt != nodeInfoMap.constEnd()) ? startIt.value().externalId : 0;
        const int endExternalId = (endIt != nodeInfoMap.constEnd()) ? endIt.value().externalId : 0;
        const int materialId = materialExternalById.value(bar.materialId, 0);
        const int sectionId = sectionExternalById.value(bar.sectionId, 0);

        stream << QString::asprintf("%-8d %8d %8d %10d %12d\n",
                                    bar.externalId,
                                    startExternalId,
                                    endExternalId,
                                    materialId,
                                    sectionId);
    }
    stream << "\n";

    const QString defaultCase = extras.loadCases.isEmpty() ? Structura::App::ProjectData::defaultLoadCaseName()
                                                           : extras.loadCases.first().name;
    auto caseToken = [&defaultCase](const QString &name) {
        return (name.isEmpty() ? defaultCase : name).toLatin1();
    };

    if (!extras.loadCases.isEmpty()) {
        stream << "[LOAD_CASES]\n";
        stream << "# Nome  Sigla  PesoProprio(0/1)\n";
        for (const auto &loadCase : extras.loadCases) {
            stream << QString::asprintf("%-16s %-8s %d\n",
                                        loadCase.name.toLatin1().constData(),
                                        (loadCase.abbreviation.isEmpty() ? loadCase.name : loadCase.abbreviation).toLatin1().constData(),
                                        loadCase.selfWeight ? 1 : 0);
        }
        stream << "\n";
    }
    if (!extras.combinations.isEmpty()) {
        stream << "[COMBINATIONS]\n";
        stream << "# Nome  caso=fator ...\n";
        for (const auto &combination : extras.combinations) {
            stream << combination.name;
            for (const auto &term : combination.factors) {
                stream << ' ' << term.first << QString::asprintf("=%g", term.second);
            }
            stream << "\n";
        }
        stream << "\n";
    }

    stream << "[NODAL_LOADS]\n";
    stream << "# Node_ID   Fx (N)    Fy (N)   Fz (N)   Mx (Nm)   My (Nm)   Mz (Nm)   Caso\n";
    for (const auto &load : nodalLoads) {
        stream << QString::asprintf("%-8d %10.6f %10.6f %10.6f %10.6f %10.6f %10.6f %s\n",
                                    load.nodeId, load.fx, load.fy, load.fz, load.mx, load.my, load.mz,
                                    caseToken(load.loadCase).constData());
    }
    stream << "\n";

    stream << "[MEMBER_LOADS]\n";
    stream << "# Formato: Member_ID  Sistema(Local/Global)  qx (N/m)  qy (N/m)  qz (N/m)  Caso  [AREA = gerada por carga de area]\n";
    stream << "# Sistemas aceitos: LOCAL, GLOBAL (ou L/G)\n";
    for (const auto &load : memberLoads) {
        const QByteArray systemBytes = load.system.isEmpty() ? QByteArray("LOCAL") : load.system.toUpper().toLatin1();
        stream << QString::asprintf("%-12d %-10s %12.6f %12.6f %12.6f %s%s\n",
                                    load.memberId,
                                    systemBytes.constData(),
                                    load.qx, load.qy, load.qz,
                                    caseToken(load.loadCase).constData(),
                                    load.fromArea ? " AREA" : "");
    }

    if (!extras.memberMoments.isEmpty()) {
        stream << "\n[MEMBER_MOMENTS]\n";
        stream << "# Member_ID  Sistema(Local/Global)  mx (N*m/m)  my (N*m/m)  mz (N*m/m)  Caso\n";
        for (const auto &moment : extras.memberMoments) {
            const QByteArray systemBytes = moment.system.isEmpty() ? QByteArray("LOCAL") : moment.system.toUpper().toLatin1();
            stream << QString::asprintf("%-12d %-10s %12.6f %12.6f %12.6f %s\n",
                                        moment.memberId, systemBytes.constData(),
                                        moment.mx, moment.my, moment.mz,
                                        caseToken(moment.loadCase).constData());
        }
    }

    if (!extras.memberActions.isEmpty()) {
        stream << "\n[MEMBER_ACTIONS]\n";
        stream << "# Member_ID  Tipo(0=trapezoidal,1=forca pontual,2=momento pontual,3=temperatura,4=retracao)  Sistema(LOCAL/GLOBAL)  a(m)  b(m)  v1x v1y v1z  v2x v2y v2z  Caso('_'=espaco)\n";
        stream << "# Trapezoidal: v1/v2 = q (forca/comprimento) em a e em b. Pontual: v1 = F ou M. Temperatura: v1 = dT, grad_y, grad_z (degC, degC/m). Retracao: v1x = deformacao.\n";
        for (const auto &action : extras.memberActions) {
            const QByteArray systemBytes = action.system.isEmpty() ? QByteArray("LOCAL") : action.system.toUpper().toLatin1();
            stream << QString::asprintf("%-8d %d %-7s %12.6f %12.6f %14.8g %14.8g %14.8g %14.8g %14.8g %14.8g %s\n",
                                        action.memberId, action.kind, systemBytes.constData(), action.a, action.b,
                                        action.v1[0], action.v1[1], action.v1[2], action.v2[0], action.v2[1], action.v2[2],
                                        caseToken(action.loadCase).constData());
        }
    }

    auto nameToken = [](QString text) { return text.isEmpty() ? QStringLiteral("-") : text.replace(QLatin1Char(' '), QLatin1Char('_')); };
    if (!extras.diaphragms.isEmpty()) {
        stream << "\n[DIAPHRAGMS]\n";
        stream << "# Nome('_'=espaco)  No_mestre  Eixo_normal(0=X,1=Y,2=Z)  N_escravos  nos_escravos...\n";
        for (const auto &d : extras.diaphragms) {
            stream << nameToken(d.name) << " " << d.masterNode << " " << d.normalAxis << " " << d.slaveNodes.size();
            for (const int slave : d.slaveNodes) {
                stream << " " << slave;
            }
            stream << "\n";
        }
    }
    if (!extras.rigidLinks.isEmpty()) {
        stream << "\n[RIGID_LINKS]\n";
        stream << "# No_mestre  No_escravo  Tipo(0=corpo rigido 6 gdl,1=3 translacoes,2=3 rotacoes,3=1 gdl)  gdl(0-5, tipo 3)\n";
        for (const auto &l : extras.rigidLinks) {
            stream << l.masterNode << " " << l.slaveNode << " " << l.kind << " " << l.dof << "\n";
        }
    }
    if (!extras.inclinedSupports.isEmpty()) {
        stream << "\n[INCLINED_SUPPORTS]\n";
        stream << "# No  Mascara(bits 0-2 deslocamentos, 3-5 rotacoes segundo e1,e2,e3)  e1x e1y e1z e2x e2y e2z e3x e3y e3z\n";
        for (const auto &s : extras.inclinedSupports) {
            stream << s.nodeId << " " << s.mask;
            for (const double a : s.axes) {
                stream << QString::asprintf(" %.12g", a);
            }
            stream << "\n";
        }
    }
    if (!extras.constraints.isEmpty()) {
        stream << "\n[LINEAR_CONSTRAINTS]\n";
        stream << "# Reacao(0/1)  N_termos  (no gdl coeficiente)...   soma(coef x u) = 0\n";
        for (const auto &c : extras.constraints) {
            stream << (c.reportReaction ? 1 : 0) << " " << c.nodes.size();
            for (int i = 0; i < c.nodes.size(); ++i) {
                stream << QString::asprintf(" %d %d %.9g", c.nodes[i], c.dofs.value(i), c.coefs.value(i));
            }
            stream << "\n";
        }
    }
    {
        bool any = false;
        for (const auto &spec : extras.memberConnections) {
            any = any || !spec.isDefault();
        }
        if (any) {
            stream << "\n[MEMBER_CONNECTIONS]\n";
            stream << "# Barra  k[12] (ux uy uz rx ry rz em I e em J; <0 = rigido, 0 = articulado, kN/m ou kN.m/rad)  N_rotulas  (gdl kEl Mp razao Ny expoente)...\n";
            for (const auto &spec : extras.memberConnections) {
                if (spec.isDefault()) {
                    continue;
                }
                stream << spec.memberId;
                for (const double k : spec.springK) {
                    stream << QString::asprintf(" %.9g", k);
                }
                stream << " " << spec.hinges.size();
                for (const auto &h : spec.hinges) {
                    stream << QString::asprintf(" %d %.9g %.9g %.9g %.9g %.9g", h.dof, h.kElastic, h.yieldMoment, h.hardeningRatio, h.axialYield, h.exponent);
                }
                stream << "\n";
            }
        }
    }
    if (!extras.links.isEmpty()) {
        stream << "\n[LINKS]\n";
        stream << "# Id  Nome  No_I  No_J  eixos locais x,y,z (9; nulos = direcao I->J)  e 6 leis (ux uy uz rx ry rz): tipo k p1 p2 N_pontos (def forca)...\n";
        stream << "# Tipos: 0 linear, 1 so tracao, 2 so compressao, 3 folga de tracao, 4 folga de compressao, 5 elastoplastica (p1 = escoamento, p2 = enrijecimento), 6 multilinear, 7 rigida\n";
        for (const auto &link : extras.links) {
            stream << link.id << " " << nameToken(link.name) << " " << link.nodeI << " " << link.nodeJ;
            for (const double a : link.axes) {
                stream << QString::asprintf(" %.9g", a);
            }
            for (const auto &law : link.laws) {
                stream << QString::asprintf(" %d %.9g %.9g %.9g %d", law.kind, law.k, law.p1, law.p2, static_cast<int>(law.table.size()));
                for (const auto &point : law.table) {
                    stream << QString::asprintf(" %.9g %.9g", point.first, point.second);
                }
            }
            stream << "\n";
        }
    }
    {
        const auto &n = extras.nonlinear;
        const Structura::App::ProjectData::NonlinearSettings defaults;
        if (n.force || n.steps != defaults.steps || n.controlMode != 0 || n.tolerance != defaults.tolerance || n.maxIterations != defaults.maxIterations
            || n.criteria != defaults.criteria || n.maxCutbacks != defaults.maxCutbacks || n.loadFactorMax != defaults.loadFactorMax
            || hasLeftover(QStringLiteral("[NONLINEAR]"))) {
            stream << "\n[NONLINEAR]\n";
            stream << "# Analise nao linear incremental: criterio = soma de 1 (forcas), 2 (deslocamentos), 4 (energia); control 0 = carga, 1 = deslocamento\n";
            stream << QString::asprintf("force=%d steps=%d maxiter=%d tol=%.9g criteria=%d cutbacks=%d control=%d node=%d dof=%d target=%.9g lambda=%.9g\n",
                                        n.force ? 1 : 0, n.steps, n.maxIterations, n.tolerance, n.criteria, n.maxCutbacks, n.controlMode, n.controlNode, n.controlDof,
                                        n.controlTarget, n.loadFactorMax);
            emitLeftover(QStringLiteral("[NONLINEAR]"));
        }
    }

    {
        bool anyThermal = false;
        for (const auto &mat : materialsSorted) {
            anyThermal = anyThermal || std::abs(mat.thermalExpansion - 1.2e-5) > 1e-12;
        }
        if (anyThermal) {
            stream << "\n[MATERIAL_THERMAL]\n";
            stream << "# ID  Coeficiente de dilatacao termica (1/degC)\n";
            for (const auto &mat : materialsSorted) {
                stream << QString::asprintf("%-8d %12.6e\n", mat.externalId, mat.thermalExpansion);
            }
        }
    }

    if (!extras.placements.isEmpty()) {
        stream << "\n[MEMBER_PLACEMENT]\n";
        stream << "# Member_ID  Giro(graus)  Ponto_ref(0-8)  Desloc_z_I(m)  Desloc_y_I(m)  J_diferente(0/1)  Desloc_z_J(m)  Desloc_y_J(m)  Liberacoes(mascara: bit0-5 ux..rz em I, bit6-11 em J)  Tipo(0=normal,1=trelica,2=tirante)\n";
        for (const auto &placement : extras.placements) {
            if (placement.isDefault()) {
                continue;
            }
            stream << QString::asprintf("%-12d %12.6f %6d %14.6f %14.6f %4d %14.6f %14.6f %6d %3d\n",
                                        placement.memberId, placement.rotationDeg, placement.reference,
                                        placement.offsetA, placement.offsetB, placement.endDiffers ? 1 : 0,
                                        placement.offsetA2, placement.offsetB2, placement.releaseMask, placement.memberType);
        }
    }

    if (!extras.axes.isEmpty()) {
        stream << "\n[AXES]\n";
        stream << "# LEVEL nome elevacao (m): abre um plano de eixos; X/Y rotulo coordenada (m) pertencem ao ultimo LEVEL\n";
        // nomes e rotulos codificados: espacos e acentos ("Terreo 1", "Nivel") quebravam a leitura da linha
        auto axisToken = [](const QString &text) {
            return text.isEmpty() ? QStringLiteral("-") : QString::fromLatin1(QUrl::toPercentEncoding(text));
        };
        for (const auto &level : extras.axes.levels) {
            stream << "LEVEL " << axisToken(level.name) << QString::asprintf(" %12.3f\n", level.elevation);
            for (const auto &entry : level.x) {
                stream << "X " << axisToken(entry.label) << QString::asprintf(" %12.3f\n", entry.value);
            }
            for (const auto &entry : level.y) {
                stream << "Y " << axisToken(entry.label) << QString::asprintf(" %12.3f\n", entry.value);
            }
        }
    }

    if (!extras.dimensions.isEmpty()) {
        stream << "\n[DIMENSIONS]\n";
        stream << "# ax ay az bx by bz ox oy oz (m): pontos medidos e afastamento da linha de cota\n";
        for (const auto &d : extras.dimensions) {
            stream << QString::asprintf("%.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n", d.a[0], d.a[1], d.a[2], d.b[0], d.b[1], d.b[2], d.offset[0], d.offset[1], d.offset[2]);
        }
    }

    if (!extras.areaLoads.isEmpty()) {
        stream << "\n[AREA_LOADS]\n";
        stream << "# ID Caso('_'=espaco) Tipo(AREA/WIND) Pressao(kN/m2) dirX dirY dirZ nPontos x y z ... nBarras barras...\n";
        for (const auto &panel : extras.areaLoads) {
            stream << QString::asprintf("%-4d ", panel.id) << (panel.loadCase.isEmpty() ? QStringLiteral("-") : QString(panel.loadCase).replace(QLatin1Char(' '), QLatin1Char('_')))
                   << ' ' << panel.kind
                   << QString::asprintf(" %.6g %.6g %.6g %.6g %d", panel.pressure, panel.direction[0], panel.direction[1], panel.direction[2], static_cast<int>(panel.polygon.size()));
            for (const auto &p : panel.polygon) {
                stream << QString::asprintf(" %.6f %.6f %.6f", p[0], p[1], p[2]);
            }
            stream << ' ' << panel.members.size();
            for (const int member : panel.members) {
                stream << ' ' << member;
            }
            stream << "\n";
        }
    }

    if (!extras.groups.isEmpty()) {
        stream << "\n[GROUPS]\n";
        stream << "# ID  Nome('-'=vazio, '_'=espaco)  barras...\n";
        for (const auto &group : extras.groups) {
            stream << QString::asprintf("%-6d ", group.id)
                   << (group.name.isEmpty() ? QStringLiteral("-") : QString(group.name).replace(QLatin1Char(' '), QLatin1Char('_')));
            for (const int member : group.members) {
                stream << ' ' << member;
            }
            stream << "\n";
        }
    }

    if (!extras.stairs.isEmpty()) {
        auto token = [](QString text) { return text.isEmpty() ? QStringLiteral("-") : text.replace(QLatin1Char(' '), QLatin1Char('_')); };
        stream << "\n[STAIRS]\n";
        stream << "# STAIR id nome | P chave valor | S longarina degrau patamar material | LOAD tipo valor caso | NODES ids | BARS ids | GROUP id\n";
        for (const auto &stair : extras.stairs) {
            const auto &p = stair.params;
            stream << "STAIR " << stair.id << ' ' << token(stair.name) << "\n";
            auto param = [&stream](const char *name, double value) { stream << "P " << name << ' ' << QString::number(value, 'g', 12) << "\n"; };
            param("TYPE", static_cast<int>(p.type));
            param("LAYOUT", static_cast<int>(p.layout));
            param("BASEZ", p.baseZ);
            param("TOPZ", p.topZ);
            param("RISER", p.riser);
            param("TREAD", p.tread);
            param("WIDTH", p.width);
            param("X0", p.x0);
            param("Y0", p.y0);
            param("AZIMUTH", p.azimuthDeg);
            param("LEFT", p.turnLeft ? 1 : 0);
            param("ENDBYPOINT", p.endByPoint ? 1 : 0);
            param("X1", p.x1);
            param("Y1", p.y1);
            param("FIRSTSTEPS", p.firstFlightSteps);
            param("LANDING", p.landingLength);
            param("GAP", p.gap);
            param("RO", p.outerRadius);
            param("RI", p.innerRadius);
            param("ANGLE", p.totalAngleDeg);
            param("BASESUP", static_cast<int>(p.baseSupport));
            param("TOPSUP", static_cast<int>(p.topSupport));
            stream << "S " << token(stair.stringerSection) << ' ' << token(stair.treadSection) << ' ' << token(stair.landingSection) << ' ' << token(stair.material) << "\n";
            for (const auto &load : p.loads) {
                stream << "LOAD " << static_cast<int>(load.kind) << ' ' << QString::number(load.value, 'g', 12) << ' ' << token(QString::fromStdString(load.loadCase)) << "\n";
            }
            stream << "NODES";
            for (const int id : stair.nodes) {
                stream << ' ' << id;
            }
            stream << "\nBARS";
            for (const int id : stair.bars) {
                stream << ' ' << id;
            }
            stream << "\n";
            if (stair.groupId > 0) {
                stream << "GROUP " << stair.groupId << "\n";
            }
        }
    }

    if (!extras.design.isDefault() || hasLeftover(QStringLiteral("[DESIGN_SETTINGS]"))) {
        const auto &ds = extras.design;
        auto token = [](QString text) { return text.isEmpty() ? QStringLiteral("-") : text.replace(QLatin1Char(' '), QLatin1Char('_')); };
        stream << "\n[DESIGN_SETTINGS]\n";
        stream << "# DEFAULT_STEEL nome | RECT_TUBE_STANDARD NBR14762/NBR8800 | AMPLIFY_B1 0/1 | SLENDERNESS 0/1 | COMBINATION nome\n";
        stream << "# DEFAULTS kx ky kz trechos Lb(m) mesa_contida Cb=1 B2 An/Ag Lx Ly Lz (m; 0 = usa K.L)\n";
        stream << "DEFAULT_STEEL " << token(ds.defaultSteel) << "\n";
        stream << "RECT_TUBE_STANDARD " << ds.rectTubeStandard << "\n";
        if (m_designSections) {
            stream << "AMPLIFY_B1 " << (ds.amplifyB1 ? 1 : 0) << "\n";
            stream << "SLENDERNESS " << (ds.slendernessGoverns ? 1 : 0) << "\n";
        }
        stream << "SECOND_ORDER " << (ds.secondOrder ? 1 : 0) << "\n";
        if (ds.stabilityFunctions) {
            stream << "STABILITY_FUNCTIONS 1\n";
        }
        if (ds.shearDeformation) {
            stream << "SHEAR_DEFORMATION 1\n";
        }
        if (ds.warpingTorsion) {
            stream << "WARPING_TORSION 1\n";
        }
        if (m_designSections && ds.vonMises) {
            stream << "VON_MISES 1\n";
        }
        if (m_designSections && ds.fireCheck) {
            stream << "FIRE_CHECK 1\n";
        }
        if (m_designSections && ds.fireTrrf != 60.0) {
            stream << "FIRE_TRRF " << ds.fireTrrf << "\n";
        }
        if (ds.geometricImperfection) {
            stream << "GEOMETRIC_IMPERFECTION 1\n";
        }
        if (ds.imperfectionRatio != 1.0 / 333.0) {
            stream << "IMPERFECTION_RATIO " << ds.imperfectionRatio << "\n";
        }
        if (ds.rigidZoneFactor != 0.0) {
            stream << "RIGID_ZONE_FACTOR " << ds.rigidZoneFactor << "\n";
        }
        if (ds.loadSteps != 0) {
            stream << "LOAD_STEPS " << ds.loadSteps << "\n";
        }
        stream << "STIFFNESS_REDUCTION " << ds.stiffnessReduction << "\n";
        if (m_designSections) {
            stream << "AUTO_B2 " << (ds.autoB2 ? 1 : 0) << "\n";
            stream << "RS " << ds.rs << "\n";
            stream << "SINGLE_STOREY " << (ds.singleStorey ? 1 : 0) << "\n";
            if (ds.structuralSystem != 0) {
                stream << "STRUCTURAL_SYSTEM " << ds.structuralSystem << "\n";
            }
            if (ds.bracingCondition != 0) {
                stream << "BRACING_CONDITION " << ds.bracingCondition << "\n";
            }
        }
        stream << "NOTIONAL_LOADS " << (ds.notionalLoads ? 1 : 0) << "\n";
        stream << "NOTIONAL_FACTOR " << ds.notionalFactor << "\n";
        if (m_designSections) {
            stream << "GROUP_BY_FAMILY " << (ds.groupByFamily ? 1 : 0) << "\n";
            stream << "TARGET_ETA " << ds.targetEta << "\n";
            for (const QString &name : ds.combinations) {
                stream << "COMBINATION " << token(name) << "\n";
            }
        }
        if (m_designSections)
        stream << QString::asprintf("DEFAULTS %g %g %g %d %g %d %d %g %g %g %g %g %g %d %d %g %d %g %g %g %g %g %g %d %d %d %g %g %g %g %d %g %g %g %d %g %d", ds.defaults.kx, ds.defaults.ky, ds.defaults.kz,
                                    ds.defaults.segments, ds.defaults.lb, ds.defaults.braced ? 1 : 0, ds.defaults.cbOne ? 1 : 0,
                                    ds.defaults.b2, ds.defaults.netAreaRatio, ds.defaults.lx, ds.defaults.ly, ds.defaults.lz, ds.defaults.stiffenerSpacing,
                                    ds.defaults.panelTensionFlange, ds.defaults.coldWork ? 1 : 0, ds.defaults.bearingLength, ds.defaults.fatigueCategory, ds.defaults.fatigueCycles,
                                    ds.defaults.openingDiameter, ds.defaults.openingPosition, ds.defaults.openingOffset, ds.defaults.openingNeighbourD,
                                    ds.defaults.openingSpacing, ds.defaults.oneFlangeBraced, ds.defaults.forceAwayFromFreeFlange ? 1 : 0,
                                    ds.defaults.ctMode, ds.defaults.ctEccentricity, ds.defaults.ctLength, ds.defaults.ctConnectedAreaRatio, ds.defaults.holeBoltDiameter,
                                    ds.defaults.holesInChain, ds.defaults.holeThickness, ds.defaults.staggerPitch, ds.defaults.staggerGauge, ds.defaults.staggerLinks,
                                    ds.defaults.compositeSpacing, ds.defaults.compositeWelded ? 1 : 0)
               << extraTokens(ds.defaults) << "\n";
        emitLeftover(QStringLiteral("[DESIGN_SETTINGS]"));
        if (m_designSections && !ds.members.isEmpty()) {
            stream << "\n[MEMBER_DESIGN]\n";
            stream << "# Member_ID  Aco(-=padrao)  kx ky kz  trechos  Lb(m)  mesa_contida  Cb=1  B2  An/Ag  flecha_L/n(0=auto)  Lx Ly Lz (m; 0 = usa K.L)\n";
            for (const auto &p : ds.members) {
                stream << QString::asprintf("%-10d ", p.memberId) << token(p.steel)
                       << QString::asprintf(" %g %g %g %d %g %d %d %g %g %d %g %g %g %g %d %d %g %d %g %g %g %g %g %g %d %d %d %g %g %g %g %d %g %g %g %d %g %d", p.kx, p.ky, p.kz, p.segments, p.lb,
                                            p.braced ? 1 : 0, p.cbOne ? 1 : 0, p.b2, p.netAreaRatio, p.deflDenominator, p.lx, p.ly, p.lz, p.stiffenerSpacing, p.panelTensionFlange, p.coldWork ? 1 : 0, p.bearingLength, p.fatigueCategory, p.fatigueCycles, p.openingDiameter,
                                            p.openingPosition, p.openingOffset, p.openingNeighbourD, p.openingSpacing, p.oneFlangeBraced, p.forceAwayFromFreeFlange ? 1 : 0,
                                            p.ctMode, p.ctEccentricity, p.ctLength, p.ctConnectedAreaRatio, p.holeBoltDiameter, p.holesInChain, p.holeThickness, p.staggerPitch,
                                            p.staggerGauge, p.staggerLinks, p.compositeSpacing, p.compositeWelded ? 1 : 0)
                       << extraTokens(p) << "\n";
            }
        }
    }

    if (!extras.views3d.isEmpty()) {
        stream << "\n[VIEWS_3D]\n";
        stream << "# nome perspectiva(0/1) azimute elevacao fov camera_explicita(0/1) pos(x y z, m) alvo(x y z) cima(x y z)\n";
        for (const auto &v : extras.views3d) {
            stream << QString::fromLatin1(QUrl::toPercentEncoding(v.name.isEmpty() ? QStringLiteral("-") : v.name)) << ' ' << (v.perspective ? 1 : 0) << ' ' << QString::number(v.azimuthDeg, 'g', 8)
                   << ' ' << QString::number(v.elevationDeg, 'g', 8) << ' ' << QString::number(v.fovDeg, 'g', 8) << ' ' << (v.explicitCamera ? 1 : 0);
            for (const auto &arr : {v.position, v.target, v.up}) {
                for (const double c : arr) {
                    stream << ' ' << QString::number(c, 'g', 10);
                }
            }
            stream << "\n";
        }
    }
    if (!extras.shell.objects.empty()) {
        auto enc = [](const std::string &s) { return QString::fromLatin1(QUrl::toPercentEncoding(s.empty() ? QStringLiteral("-") : QString::fromStdString(s))); };
        auto num = [](double v) { return QString::number(v, 'g', 12); };
        const auto &sm = extras.shell;
        stream << "\n[SHELL_MODEL]\n";
        stream << "# MAT idx nome concreto E nu pesoEsp alfa fy fu | OBJ id nome tipo material malha visivel | PARAM id chave valor | POLY id x y z\n";
        if (sm.coupled) {
            stream << "COUPLED 1\n";
        }
        if (sm.monolithic) {
            stream << "MONOLITHIC 1\n";
        }
        if (!sm.tributary) {
            stream << "TRIBUTARY 0\n";
        }
        stream << "# LOAD caso objeto tipo v0 v1 v2 v3 | SUPPORT objeto seletor eixo v v2 v3 tol pernas inicio limEixo limValor limAbaixo f1..f6 mola so_compressao nx ny nz\n";
        for (std::size_t i = 0; i < sm.materials.size(); ++i) {
            const auto &m = sm.materials[i];
            stream << "MAT " << i << ' ' << enc(m.name) << ' ' << (m.concrete ? 1 : 0) << ' ' << num(m.E) << ' ' << num(m.nu) << ' ' << num(m.unitWeight) << ' ' << num(m.alpha)
                   << ' ' << num(m.fy) << ' ' << num(m.fu) << "\n";
            if (m.orthotropic) {
                stream << "ORTHO " << i << ' ' << num(m.E2) << ' ' << num(m.nu12) << ' ' << num(m.G12) << ' ' << num(m.bend1) << ' ' << num(m.bend2) << ' ' << num(m.axis[0])
                       << ' ' << num(m.axis[1]) << ' ' << num(m.axis[2]) << "\n";
            }
        }
        for (const auto &o : sm.objects) {
            stream << "OBJ " << o.id << ' ' << enc(o.name) << ' ' << static_cast<int>(o.kind) << ' ' << o.material << ' ' << num(o.meshSize) << ' ' << (o.visible ? 1 : 0) << "\n";
            for (const auto &[key, value] : o.p) {
                stream << "PARAM " << o.id << ' ' << QString::fromStdString(key) << ' ' << num(value) << "\n";
            }
            for (const auto &p : o.polygon) {
                stream << "POLY " << o.id << ' ' << num(p[0]) << ' ' << num(p[1]) << ' ' << num(p[2]) << "\n";
            }
            for (const auto &p : o.path) {
                stream << "PATHPT " << o.id << ' ' << num(p[0]) << ' ' << num(p[1]) << ' ' << num(p[2]) << "\n";
            }
        }
        for (const auto &l : sm.loads) {
            stream << "LOAD " << enc(l.caseName) << ' ' << l.object << ' ' << static_cast<int>(l.type) << ' ' << num(l.v[0]) << ' ' << num(l.v[1]) << ' ' << num(l.v[2]) << ' ' << num(l.v[3]) << "\n";
            for (const auto &p : l.points) {
                stream << "LOADNODE " << num(p[0]) << ' ' << num(p[1]) << ' ' << num(p[2]) << "\n";
            }
        }
        for (const auto &s : sm.supports) {
            stream << "SUPPORT " << s.object << ' ' << static_cast<int>(s.selector) << ' ' << s.axis << ' ' << num(s.value) << ' ' << num(s.value2) << ' ' << num(s.value3) << ' ' << num(s.tol)
                   << ' ' << s.legs << ' ' << num(s.legStart) << ' ' << s.limitAxis << ' ' << num(s.limitValue) << ' ' << (s.limitBelow ? 1 : 0);
            for (const int f : s.fixed) {
                stream << ' ' << f;
            }
            stream << ' ' << num(s.springPerArea) << ' ' << (s.compressionOnly ? 1 : 0) << ' ' << num(s.springNormal[0]) << ' ' << num(s.springNormal[1]) << ' ' << num(s.springNormal[2]) << "\n";
            for (const auto &p : s.points) {
                stream << "SUPPORTNODE " << num(p[0]) << ' ' << num(p[1]) << ' ' << num(p[2]) << "\n";
            }
        }
        emitLeftover(QStringLiteral("[SHELL_MODEL]"));
    }
    if (!extras.compositeBeams.isEmpty() || !extras.deckSlab.isEmpty()) {
        stream << "\n[COMPOSITE_FLOOR]\n";
        stream << "# BEAM id_da_barra chave valor  |  DECK chave valor (entradas das verificacoes de viga mista e laje mista)\n";
        for (auto it = extras.compositeBeams.constBegin(); it != extras.compositeBeams.constEnd(); ++it) {
            for (auto v = it.value().constBegin(); v != it.value().constEnd(); ++v) {
                stream << "BEAM " << it.key() << ' ' << v.key() << ' ' << QString::number(v.value(), 'g', 10) << "\n";
            }
        }
        for (auto v = extras.deckSlab.constBegin(); v != extras.deckSlab.constEnd(); ++v) {
            stream << "DECK " << v.key() << ' ' << QString::number(v.value(), 'g', 10) << "\n";
        }
    }
    if (!extras.sheetLayouts.isEmpty() || !extras.sheetEdits.isEmpty()) {
        stream << "\n[SHEET_LAYOUTS]\n";
        stream << "# EDIT prancha chave dx dy excluida(0/1)  |  anotacao movida (mm do papel) ou excluida pelo usuario\n";
        for (const auto &e : extras.sheetEdits) {
            stream << "EDIT " << QString::fromLatin1(QUrl::toPercentEncoding(e.sheet)) << ' ' << QString::fromLatin1(QUrl::toPercentEncoding(e.key)) << ' ' << QString::number(e.dx, 'g', 8) << ' '
                   << QString::number(e.dy, 'g', 8) << ' ' << (e.deleted ? 1 : 0) << "\n";
        }
        stream << "# LAYOUT nome  |  VIEW id_da_vista escala(0=auto) manual(0/1) x y largura altura (fracoes da area util)\n";
        for (const auto &layout : extras.sheetLayouts) {
            stream << "LAYOUT " << QString::fromLatin1(QUrl::toPercentEncoding(layout.name.isEmpty() ? QStringLiteral("-") : layout.name)) << "\n";
            for (const auto &p : layout.views) {
                stream << "VIEW " << QString::fromLatin1(QUrl::toPercentEncoding(p.viewId)) << ' ' << QString::number(p.scale, 'g', 8) << ' ' << (p.manual ? 1 : 0) << ' '
                       << QString::number(p.x, 'g', 6) << ' ' << QString::number(p.y, 'g', 6) << ' ' << QString::number(p.w, 'g', 6) << ' ' << QString::number(p.h, 'g', 6) << "\n";
            }
        }
    }
    if (!extras.titleBlock.isDefault()) {
        const auto &tb = extras.titleBlock;
        auto enc = [](const QString &text) { return QString::fromLatin1(QUrl::toPercentEncoding(text.isEmpty() ? QStringLiteral("-") : text)); };
        stream << "\n[TITLE_BLOCK]\n";
        stream << "# carimbo das pranchas (valores codificados; - = vazio)\n";
        stream << "COMPANY " << enc(tb.company) << "\nCLIENT " << enc(tb.client) << "\nSITE " << enc(tb.site) << "\nPROJECT " << enc(tb.project) << "\n";
        stream << "AUTHOR " << enc(tb.author) << "\nREGISTRATION " << enc(tb.registration) << "\nDRAFTER " << enc(tb.drafter) << "\nCHECKER " << enc(tb.checker) << "\n";
        stream << "DATE " << enc(tb.date) << "\nREVISION " << enc(tb.revision) << "\nPREFIX " << enc(tb.drawingPrefix) << "\nNOTES " << enc(tb.notes) << "\n";
        for (const auto &r : tb.revisions) {
            stream << "REV " << enc(r.rev) << ' ' << enc(r.date) << ' ' << enc(r.description) << ' ' << enc(r.author) << "\n";
        }
        for (auto it = tb.sheetTitles.constBegin(); it != tb.sheetTitles.constEnd(); ++it) {
            stream << "SHEET " << enc(it.key()) << ' ' << enc(it.value()) << "\n";
        }
    }
    if (!extras.connections.isEmpty() || extras.nextConnectionId > 1) {
        int nextId = extras.nextConnectionId;
        for (const auto &c : extras.connections) {
            nextId = std::max(nextId, c.id + 1);
        }
        stream << "\n[CONNECTIONS]\n";
        stream << "# NEXT_ID n: contador de ids (um id excluido nunca e reutilizado). Versoes anteriores ignoram esta linha e, ao salvar, a descartam.\n";
        stream << "NEXT_ID " << nextId << "\n";
        stream << "# ID tipo(0=chapa de cisalhamento,1=cantoneira dupla) no viga extremidade_final(0/1) aproveitamento verificada(0/1) parafuso governante chave=valor...\n";
        for (const auto &c : extras.connections) {
            stream << serializeConnectionLine(c) << "\n";
        }
    }
    {
        bool anyHistory = false;
        for (const auto &h : extras.connectionHistories) {
            if (!h.versions.isEmpty()) {
                anyHistory = true;
                break;
            }
        }
        if (anyHistory) {
            auto enc = [](const QString &text) {
                return text.isEmpty() ? QStringLiteral("-") : QString::fromLatin1(QUrl::toPercentEncoding(text));
            };
            stream << "\n[CONNECTION_HISTORY]\n";
            stream << "# V connId ver epoch pinned origin note resVerdict reqVerdict etaMax sjPos sjNeg mjPos mjNeg modelFp | <linha_CONNECTIONS>\n";
            for (const auto &h : extras.connectionHistories) {
                for (const auto &v : h.versions) {
                    stream << "V " << h.connectionId << ' ' << v.versionNumber << ' ' << v.timestampEpoch << ' ' << (v.pinned ? 1 : 0) << ' '
                           << enc(v.origin) << ' ' << enc(v.note) << ' ' << enc(v.era.resistanceVerdict) << ' ' << enc(v.era.requirementVerdict) << ' '
                           << QString::number(v.era.etaMax, 'g', 10) << ' ' << QString::number(v.era.sjIniPos, 'g', 10) << ' '
                           << QString::number(v.era.sjIniNeg, 'g', 10) << ' ' << QString::number(v.era.mjRdPos, 'g', 10) << ' '
                           << QString::number(v.era.mjRdNeg, 'g', 10) << ' ' << enc(v.era.modelFingerprint) << " | "
                           << serializeConnectionLine(v.snapshot) << "\n";
                }
            }
        }
    }
    const auto &results = extras.results;
    auto encode = [](const QString &text) { return QString::fromLatin1(QUrl::toPercentEncoding(text.isEmpty() ? QStringLiteral("-") : text)); };
    if (!results.runs.isEmpty()) {
        stream << "\n[ANALYSIS_RESULTS]\n";
        stream << "# FINGERPRINT: impressao digital do modelo analisado (resultados so sao restaurados se o modelo nao mudou)\n";
        stream << "# RUN caso | N no ux uy uz rx ry rz Rux Ruy Ruz Rrx Rry Rrz | M barra f1..f12(locais I,J) k1 k2 k3\n";
        stream << "FINGERPRINT " << results.fingerprint << "\n";
        for (const auto &run : results.runs) {
            stream << "RUN " << encode(run.name) << "\n";
            for (const auto &n : run.nodes) {
                stream << "N " << n.nodeId;
                for (const double v : n.displacements) {
                    stream << ' ' << QString::number(v, 'g', 12);
                }
                for (const double v : n.reactions) {
                    stream << ' ' << QString::number(v, 'g', 12);
                }
                stream << "\n";
            }
            for (const auto &m : run.members) {
                stream << "M " << m.memberId;
                for (const double v : m.forces) {
                    stream << ' ' << QString::number(v, 'g', 12);
                }
                for (const double v : m.auxK) {
                    stream << ' ' << QString::number(v, 'g', 12);
                }
                if (m.hasWarping) {
                    stream << " 1";
                    for (const double v : m.warpingRate) {
                        stream << ' ' << QString::number(v, 'g', 12);
                    }
                    for (const double v : m.warpingForce) {
                        stream << ' ' << QString::number(v, 'g', 12);
                    }
                }
                stream << "\n";
            }
            for (const auto &n : run.shellNodes) {
                stream << "SN " << n.nodeId;
                for (const double v : n.displacements) {
                    stream << ' ' << QString::number(v, 'g', 10);
                }
                for (const double v : n.reactions) {
                    stream << ' ' << QString::number(v, 'g', 10);
                }
                stream << "\n";
            }
            for (const auto &e : run.shellElements) {
                stream << "SE " << e.shellId;
                for (const double v : e.values) {
                    stream << ' ' << QString::number(v, 'g', 10);
                }
                for (const double v : e.axes) {
                    stream << ' ' << QString::number(v, 'g', 9);
                }
                stream << "\n";
            }
        }
        emitLeftover(QStringLiteral("[ANALYSIS_RESULTS]"));
    }
    if (!results.design.isEmpty()) {
        stream << "\n[DESIGN_RESULTS]\n";
        stream << "# Member_ID  Perfil  aproveitamento  verificacao_governante  combinacao  comprimento(m)\n";
        for (const auto &d : results.design) {
            stream << QString::asprintf("%-8d ", d.memberId) << encode(d.section) << ' ' << QString::number(d.eta, 'g', 8) << ' ' << encode(d.check)
                   << ' ' << encode(d.combination) << ' ' << QString::number(d.lengthM, 'g', 8) << "\n";
        }
    }
    if (!results.bucklingFactors.isEmpty()) {
        stream << "\n[BUCKLING_RESULTS]\n";
        stream << "COMBINATION " << encode(results.bucklingCombination) << "\n";
        for (const double f : results.bucklingFactors) {
            stream << "FACTOR " << QString::number(f, 'g', 10) << "\n";
        }
    }
    if (!results.modalOmega.isEmpty()) {
        stream << "\n[MODAL_RESULTS]\n";
        stream << "# MODE omega(rad/s) massa_efetiva_X massa_efetiva_Y massa_efetiva_Z\n";
        stream << "SOURCE " << encode(results.modalSource) << "\n";
        for (int i = 0; i < results.modalOmega.size(); ++i) {
            stream << "MODE " << QString::number(results.modalOmega[i], 'g', 10) << ' ' << QString::number(results.modalMassRatio[i][0], 'g', 8) << ' '
                   << QString::number(results.modalMassRatio[i][1], 'g', 8) << ' ' << QString::number(results.modalMassRatio[i][2], 'g', 8) << "\n";
        }
    }

    if (!extras.viewOptions.isEmpty()) {
        stream << "\n[VIEW_OPTIONS]\n";
        stream << "# Chave  Valor (booleanos: 0/1)\n";
        for (auto it = extras.viewOptions.constBegin(); it != extras.viewOptions.constEnd(); ++it) {
            stream << QString::asprintf("%-28s %g\n", it.key().toLatin1().constData(), it.value());
        }
    }

    // Secoes que esta edicao nao interpreta (e linhas soltas de secoes que nao chegaram a ser gravadas): voltam ao arquivo como foram lidas.
    const bool analysisUnchanged = extras.loadedFingerprint.isEmpty() || extras.results.fingerprint == extras.loadedFingerprint;
    for (const auto &block : extras.preserved) {
        if (block.wholeSection) {
            if (block.derived && !analysisUnchanged) {
                continue;   // resultado derivado de uma analise que foi refeita: estaria desatualizado
            }
            stream << "\n" << block.header << "\n";
        } else {
            if (preservedEmitted.contains(block.header.toUpper())) {
                continue;
            }
            stream << "\n" << block.header << "\n";
        }
        for (const QString &text : block.lines) {
            stream << text << "\n";
        }
    }

    file.close();
    return true;
}

} // namespace Structura::App::Services
