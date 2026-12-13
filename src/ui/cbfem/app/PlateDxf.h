#pragma once
// DXF ASCII (R12), em milimetros, das chapas de um modelo .cbfem.json: contorno (ja com os recortes), furos e rotulo (Adendo 11, C2-b).
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace Structura::Cbfem {

/// Chapas lado a lado no plano XY, uma camada por chapa. Chapa sem largura ou altura fica de fora e entra em `skipped`.
/// Vazio se nenhuma chapa puder ser desenhada.
QString buildPlateDxf(const QJsonObject &model, QStringList *skipped = nullptr);

} // namespace Structura::Cbfem
