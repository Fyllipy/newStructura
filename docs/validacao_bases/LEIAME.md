# Rigidez inicial das bases de pilar (tipos 4, 172, 173): validação e portão

Data: 04/12/2026. **Resultado: o portão NÃO abriu.** As bases continuam sem Sj,ini, curva, classificação e comparação com o requerido (⁇).

## Critério de liberação (definido antes das contas)

1. Exemplo publicado (JRC 2.3.7) reproduzido com erro ≤ 5 %; **e**
2. três casos MEF com |erro| ≤ 20 % em Sj,ini; antes disso, o MEF precisa reproduzir o JRC 2.3.7 dentro de 20 %.

## Protocolo MEF (`mef_base.py`, CalculiX 2.21, sem interface)

`python mef_base.py <pasta de trabalho> [caso ...]` (nesta rodada: `build-dev/tmp/mef_bases/`). Resumo dos resultados em `resultados.json`.

- Meio modelo (simetria em y = 0); pilar I, placa e bloco em sólidos C3D8I elásticos (aço 210000 MPa, ν 0,3; concreto Ec, ν 0,2); base do bloco engastada; graute com o mesmo Ec.
- Contato unilateral sem atrito (μ = 0) placa–bloco, rigidez de penalidade 30000 N/mm³.
- Chumbadores: mola só de tração, k = E As / Lb, ligada à média dos nós sob a arruela (lado 2 db) e a um ponto fixo; sem protensão.
- Sem furos e sem solda. M e N proporcionais no topo de um trecho de pilar de altura 2h.
- θ = inclinação da seção do pilar a uma altura h acima da placa menos a rotação elástica do trecho (M h / EI); Sj = M / θ.
- Malha de 15 mm sob a placa, crescente fora dela.

**Premissa que não é independente:** a rigidez do chumbador usa o comprimento de alongamento Lb da EN (aderência não modelada). O MEF confere a placa, o concreto, a alavanca e a montagem; não confere Lb.

## Conta do programa (EN 1993-1-8)

k13, k15, k16 (Tabela 6.11), montagem da Tabela 6.12, leff pela Tabela 6.6 (fileira fora da mesa: m = a1 − 0,8 × perna da solda; e = ex = a1), c = 1,25 tp na zona comprimida, comprimento do T comprimido = menor entre bf + 2c e a largura da placa. Só cobre 4 chumbadores (2 por fileira): a Tabela 6.6 não trata 3 ou 4 parafusos por fileira.

## Resultados (Sj em kN·m/rad)

| Caso | Descrição | Referência | Programa | Erro | Critério | Passa |
|---|---|---|---|---|---|---|
| JRC 2.3.7, comprimentos do exemplo | HE 200 B, placa 420×420×30, 4 M22 | publicado 37902 | 37444 | −1,2 % | ≤ 5 % | sim |
| JRC 2.3.7, comprimento comprimido bf + 2c | idem | publicado 37902 | 39239 | +3,5 % | ≤ 5 % | sim |
| MEF no JRC 2.3.7 | prova do modelo MEF | publicado 37902 | MEF 32730 | −13,6 % | ≤ 20 % | sim |
| (a) compressão e momento, sem tração | pilar d 310 × bf 165, placa 25, 4 Ø25, N −500 kN, M 30 | MEF 153341 | 127490 | −16,9 % | ≤ 20 % | sim |
| (b) tração com alavanca | pilar d 258 × bf 146, placa 12,5, 4 Ø32, N −50 kN, M 40 | MEF 9335 | 16563 | **+77,4 %** | ≤ 20 % | **não** |
| (c) placa espessa, sem alavanca | pilar d 200 × bf 200, placa 37,5, 4 Ø32, N −300 kN, M 80 | MEF 39910 | 41775 | +4,7 % | ≤ 20 % | sim |

Convergência de malha: (a) 153341 → 152252 (−0,7 %); (b) 9335 → 9188 (−1,6 %); JRC 32464 (12 mm) → 32730 (15 mm). A reprovação do caso (b) não é de malha.

A conta do programa nos casos (a), (b) e (c) está fixada em `TestMechanicalDirections::baseStiffnessAgainstTheMefCasesKeepsTheGateClosed`.

## Causa da reprovação: não determinada

Observado: no caso (b) o modelo da EN é bem mais rígido que o MEF. Fatores que podem contribuir, **sem medição que os separe**:

- o MEF não tem solda (m = 65 mm contra 60,2 mm na EN); pelo cubo de m, isso vale no máximo cerca de 26 % na flexão da placa, não os 77 %;
- placa muito fina (12,5 mm) com alavanca na borda apoiada em concreto elástico, enquanto a EN representa o efeito só pelos fatores 0,85 e 1,6;
- leff limitado a meia largura da placa.

Nada foi ajustado depois de ver o resultado.

## O que faria o portão abrir

Uma referência independente para o caso com alavanca (ensaio publicado de base com placa fina, ou MEF com solda e chumbador aderente validado contra ensaio), ou a decisão de engenharia de liberar só o domínio sem alavanca, com um terceiro caso sem alavanca definido antes da conta. Essa decisão é do responsável técnico: não foi tomada aqui.

Os campos de entrada (graute, porca, arruela, Ec) **não** foram criados: sem rigidez liberada eles não teriam uso, e a mensagem "dados ausentes" daria a entender que preenchê-los libera o cálculo.
