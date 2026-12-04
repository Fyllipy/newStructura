#pragma once

// Bytes de TODOS os parametros de projeto (DesignSettings), para o Desfazer e o "projeto modificado" (●) enxergarem qualquer mudanca.
// NAO entra na impressao digital da analise global: essa usa so o que muda a analise (ver MainWindowUndoState.cpp).
// Todo campo novo de DesignSettings / DesignMemberParams tem de ser acrescentado aqui: o teste a1_designStateBytes... muda campo a campo.

#include "app/ProjectDataTypes.h"

#include <QByteArray>

namespace Structura::App::ProjectData {

inline void designStateNumber(QByteArray &out, double value)
{
    out += QByteArray::number(value, 'g', 17);
    out += ';';
}

inline void designStateText(QByteArray &out, const QString &text)
{
    out += text.toUtf8();
    out += '\x1f';
}

inline void appendDesignMemberBytes(QByteArray &out, const DesignMemberParams &p)
{
    designStateNumber(out, static_cast<double>(p.memberId));
    designStateText(out, p.steel);
    designStateNumber(out, static_cast<double>(p.kx));
    designStateNumber(out, static_cast<double>(p.ky));
    designStateNumber(out, static_cast<double>(p.kz));
    designStateNumber(out, static_cast<double>(p.lx));
    designStateNumber(out, static_cast<double>(p.ly));
    designStateNumber(out, static_cast<double>(p.lz));
    designStateNumber(out, static_cast<double>(p.segments));
    designStateNumber(out, static_cast<double>(p.lb));
    designStateNumber(out, static_cast<double>(p.braced));
    designStateNumber(out, static_cast<double>(p.cbOne));
    designStateNumber(out, static_cast<double>(p.oneFlangeBraced));
    designStateNumber(out, static_cast<double>(p.forceAwayFromFreeFlange));
    designStateNumber(out, static_cast<double>(p.b2));
    designStateNumber(out, static_cast<double>(p.netAreaRatio));
    designStateNumber(out, static_cast<double>(p.deflDenominator));
    designStateNumber(out, static_cast<double>(p.stiffenerSpacing));
    designStateNumber(out, static_cast<double>(p.panelTensionFlange));
    designStateNumber(out, static_cast<double>(p.coldWork));
    designStateNumber(out, static_cast<double>(p.bearingLength));
    designStateNumber(out, static_cast<double>(p.fatigueCategory));
    designStateNumber(out, static_cast<double>(p.fatigueCycles));
    designStateNumber(out, static_cast<double>(p.openingDiameter));
    designStateNumber(out, static_cast<double>(p.openingPosition));
    designStateNumber(out, static_cast<double>(p.openingOffset));
    designStateNumber(out, static_cast<double>(p.openingNeighbourD));
    designStateNumber(out, static_cast<double>(p.openingSpacing));
    designStateNumber(out, static_cast<double>(p.ctMode));
    designStateNumber(out, static_cast<double>(p.ctEccentricity));
    designStateNumber(out, static_cast<double>(p.ctLength));
    designStateNumber(out, static_cast<double>(p.ctConnectedAreaRatio));
    designStateNumber(out, static_cast<double>(p.holeBoltDiameter));
    designStateNumber(out, static_cast<double>(p.holesInChain));
    designStateNumber(out, static_cast<double>(p.holeThickness));
    designStateNumber(out, static_cast<double>(p.staggerPitch));
    designStateNumber(out, static_cast<double>(p.staggerGauge));
    designStateNumber(out, static_cast<double>(p.staggerLinks));
    designStateNumber(out, static_cast<double>(p.compositeSpacing));
    designStateNumber(out, static_cast<double>(p.compositeWelded));
    designStateNumber(out, static_cast<double>(p.threadedEnds));
    designStateNumber(out, static_cast<double>(p.webWeldLeg));
    designStateNumber(out, static_cast<double>(p.webWeldFw));
    designStateNumber(out, static_cast<double>(p.flangeLineLoad));
    designStateNumber(out, static_cast<double>(p.coverB));
    designStateNumber(out, static_cast<double>(p.coverT));
    designStateNumber(out, static_cast<double>(p.coverStart));
    designStateNumber(out, static_cast<double>(p.coverEnd));
    designStateNumber(out, static_cast<double>(p.coverFlanges));
    designStateNumber(out, static_cast<double>(p.coverWeldLeg));
    designStateNumber(out, static_cast<double>(p.coverEndWeld));
    designStateNumber(out, static_cast<double>(p.plasticAnalysis));
    designStateNumber(out, static_cast<double>(p.stiffSides));
    designStateNumber(out, static_cast<double>(p.stiffWidth));
    designStateNumber(out, static_cast<double>(p.stiffThickness));
    designStateNumber(out, static_cast<double>(p.stiffCut));
    designStateNumber(out, static_cast<double>(p.stiffFitted));
    designStateNumber(out, static_cast<double>(p.stiffWeldLeg));
    designStateNumber(out, static_cast<double>(p.stiffBearing));
    designStateNumber(out, static_cast<double>(p.stiffForce));
    designStateNumber(out, static_cast<double>(p.latType));
    designStateNumber(out, static_cast<double>(p.latPanel));
    designStateNumber(out, static_cast<double>(p.latDiagB));
    designStateNumber(out, static_cast<double>(p.latDiagT));
    designStateNumber(out, static_cast<double>(p.latBattenDepth));
    designStateNumber(out, static_cast<double>(p.latBattenThickness));
    designStateNumber(out, static_cast<double>(p.mixType));
    designStateNumber(out, static_cast<double>(p.mixModel));
    designStateNumber(out, static_cast<double>(p.mixHc));
    designStateNumber(out, static_cast<double>(p.mixBc));
    designStateNumber(out, static_cast<double>(p.mixFck));
    designStateNumber(out, static_cast<double>(p.mixFsk));
    designStateNumber(out, static_cast<double>(p.mixBarArea));
    designStateNumber(out, static_cast<double>(p.mixBarsH));
    designStateNumber(out, static_cast<double>(p.mixBarsV));
    designStateNumber(out, static_cast<double>(p.mixCover));
    designStateNumber(out, static_cast<double>(p.mixAlphaE));
    designStateNumber(out, static_cast<double>(p.fireProtection));
    designStateNumber(out, static_cast<double>(p.fireThickness));
    designStateNumber(out, static_cast<double>(p.fireConductivity));
    designStateNumber(out, static_cast<double>(p.fireDensity));
    designStateNumber(out, static_cast<double>(p.fireSpecificHeat));
    designStateNumber(out, static_cast<double>(p.fireExposure));
}

inline QByteArray designStateBytes(const DesignSettings &s)
{
    QByteArray out;
    designStateText(out, s.defaultSteel);
    designStateNumber(out, static_cast<double>(s.defaultSteelDeclared));
    designStateText(out, s.rectTubeStandard);
    designStateNumber(out, static_cast<double>(s.amplifyB1));
    designStateNumber(out, static_cast<double>(s.slendernessGoverns));
    designStateNumber(out, static_cast<double>(s.secondOrder));
    designStateNumber(out, static_cast<double>(s.stabilityFunctions));
    designStateNumber(out, static_cast<double>(s.shearDeformation));
    designStateNumber(out, static_cast<double>(s.vonMises));
    designStateNumber(out, static_cast<double>(s.fireCheck));
    designStateNumber(out, static_cast<double>(s.fireTrrf));
    designStateNumber(out, static_cast<double>(s.warpingTorsion));
    designStateNumber(out, static_cast<double>(s.rigidZoneFactor));
    designStateNumber(out, static_cast<double>(s.loadSteps));
    designStateNumber(out, static_cast<double>(s.stiffnessReduction));
    designStateNumber(out, static_cast<double>(s.autoB2));
    designStateNumber(out, static_cast<double>(s.rs));
    designStateNumber(out, static_cast<double>(s.singleStorey));
    designStateNumber(out, static_cast<double>(s.structuralSystem));
    designStateNumber(out, static_cast<double>(s.bracingCondition));
    designStateNumber(out, static_cast<double>(s.geometricImperfection));
    designStateNumber(out, static_cast<double>(s.imperfectionRatio));
    designStateNumber(out, static_cast<double>(s.notionalLoads));
    designStateNumber(out, static_cast<double>(s.notionalFactor));
    designStateNumber(out, static_cast<double>(s.groupByFamily));
    designStateNumber(out, static_cast<double>(s.targetEta));
    designStateNumber(out, s.combinations.size());
    for (const QString &item : s.combinations) {
        designStateText(out, item);
    }
    appendDesignMemberBytes(out, s.defaults);
    designStateNumber(out, s.members.size());
    for (const auto &member : s.members) {
        appendDesignMemberBytes(out, member);
    }
    return out;
}

} // namespace Structura::App::ProjectData
