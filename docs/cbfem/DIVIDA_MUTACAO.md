# CBFEM — dívida de mutação (Adendo 11-C)

Mutação = trocar um operador no código e exigir que algum teste falhe. "Sobrevivente" = mutante que nenhum teste derrubou. A rodada dos Adendos 10/11 foi interrompida por custo em 12/12/2026. Este arquivo diz o que ela provou e o que falta. Paga-se primeiro o selo e a classificação, dentro do teto do 11-C (25 por arquivo, 120 por rodada, 4 h).

## O que a rodada interrompida provou

| Arquivo (commit) | Executados (compilam) | Mortos | Sobreviventes | Não compilaram | Reconfirmados depois | Falta reconfirmar |
|---|---|---|---|---|---|---|
| `reference.cpp` (`ea00643`) | 39 de 40 previstos | 12 | 27 | 2 | 0 | **27** (selo) |
| `rigidity.cpp` (`3bf5052`) | 18 de 40 previstos | 9 | 9 | 0 | 4 mortos | 4 reais + 1 equivalente declarado |
| `weld.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `plate_mesh.cpp` (`c26cbc9`) | 0 | — | — | — | — | não iniciado |
| `mesher.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `joint_analysis.cpp` (`45deeff`) | 0 | — | — | — | — | não iniciado |
| `elements.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `joint_model.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `templates/connection_templates.cpp` (base, `ea00643`) | 0 | — | — | — | — | não iniciado |

Soma conferida: 12 + 27 = 39; 9 + 9 = 18.

## `rigidity.cpp`, sobrevivente a sobrevivente

| Linha | Mutante | Situação |
|---|---|---|
| 16 | `: 1.0` → `: 2` | reconfirmado morto (`rigidez-curva`) |
| 35 | `designMoment >= 0.0` → `>= 1` | reconfirmado morto |
| 64 | `<=` → `<` em `medReached` | reconfirmado morto |
| 149 | `*eta > 0.0` → `>= 0.0` | reconfirmado morto |
| 35 | `\|\|` → `&&` | real; teste escrito, não reconfirmado |
| 48 | `p.moment > 0.0` → `>= 0.0` | real; teste escrito, não reconfirmado |
| 65 | `1e-12` → `1e-13` | real; teste escrito, não reconfirmado |
| 145 | `*eta > 0.0` → `>= 0.0` | real; teste escrito, não reconfirmado |
| 133 | remove `c.kind = SemiRigid` | **equivalente**: é o valor inicial do campo |

## `reference.cpp` (selo)

Os 27 sobreviventes são anteriores ao grupo de teste `referencia-selo-assinatura`; nenhum foi reexecutado. Os testes novos deste grupo, mais os dois de fronteira da folga de 1e-9 (linhas 278 e 282), foram escritos para eles. Candidatos a equivalente, a confirmar na reexecução: L202 `>` → `>=` (o `normalized()` do Eigen devolve o vetor nulo quando a norma é zero) e L298 `i = 0` → `i = 1` (a primeira característica é constante dentro de cada tipologia, então não muda o caso mais próximo).

**Enquanto esta dívida do selo não for paga, o 11-C manda o selo mostrar INDICATIVO.**

Registros brutos (fora do repositório, pasta temporária da sessão): `mut_a10_reference.log`, `mut_a10_rigidity.log`, `reconf_rigidity.log`.
