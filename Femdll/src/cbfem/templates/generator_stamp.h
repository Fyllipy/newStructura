#pragma once

#include "cbfem/reference.h"

namespace cbfem::templates {

/// Marca o modelo como vindo do gerador `typology` (Adendo 10, 1.2): a assinatura vale para o modelo como entregue.
inline void stampGenerated(JointModel &model, const char *typology)
{
    model.typology = typology;
    model.generatorSignature = modelFingerprint(model);
}

} // namespace cbfem::templates
