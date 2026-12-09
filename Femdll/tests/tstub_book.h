// Parametros do T-stub do livro CBFEM 5.1 para os testes, no modo comparacao (EN).
#pragma once

#include "cbfem/templates/tstub_template.h"

/// Impressos no livro: tf, tw, bf, b, w, aw, M24 8.8, S235. NAO impressos (premissas dos testes): furo 26, altura da alma 100,
/// comprimento do parafuso 2 tf + 25, gamas 1,0 e 1,25, metal da solda fu 360 e beta 0,8.
inline cbfem::templates::TStubParameters bookTStub(double tf)
{
    cbfem::templates::TStubParameters p;
    p.flangeThickness = tf;
    p.webThickness = 20.0;
    p.flangeWidth = 300.0;
    p.length = 100.0;
    p.boltSpacing = 165.0;
    p.weldThroat = tf >= 25.0 ? 13.5 : 10.0;
    p.webHeight = 100.0;
    p.holeDiameter = 26.0;
    p.fy = 235.0;
    p.fu = 360.0;
    p.E = 210000.0;
    p.nu = 0.3;
    p.boltDiameter = 24.0;
    p.boltEffectiveArea = 353.0;
    p.boltUltimate = 800.0;
    p.boltGripLength = 2.0 * tf + 25.0;
    p.boltC1 = 0.030;
    p.boltC2 = 9.5;
    p.weldStrength = 360.0;
    p.mode = cbfem::DesignMode::Comparison;
    p.strainLimit = 0.05;
    p.gammaPlate = 1.0;
    p.gammaConnector = 1.25;
    p.gammaWeld = 1.25;
    p.betaWeld = 0.8;
    p.tension = 100000.0;
    return p;
}
