# Perfis de malha (Adendo 14, S5) — proposta, a decidir pelo dono

Medido em 13/12/2026 com `cbfem_joint_tests perfis-malha` (`CBFEM_DIAG=1`), um caso por vez, neste computador, com Lobatto 5 e o critério padrão. **Erro** = diferença para a malha de referência (metade do tamanho e 2 divisões a mais por furo); não é erro contra a teoria. Nenhum valor vem de fonte externa.

| Perfil | Tamanho de elemento | Divisões no furo | Maior erro (T-stubs, chapa de extremidade, emenda) | Erro na base de pilar | Tempo relativo à média |
|---|---|---|---|---|---|
| Fina | 0,7 × o do modelo | +1 | 0,8 % | 2,9 % | 2,5 a 3,7 vezes |
| Média (padrão atual) | o do modelo | — | 0,7 % | 3,7 % | 1 |
| Grossa | 1,5 × | −1 | 2,4 % | 5,4 % | 0,3 a 0,4 vez |

A 2 × (muito grossa) chega a 4,2 % nos T-stubs e 5,8 % na base: não proposta. Em todos os casos a malha mais grossa dá resistência **maior** (lado inseguro).

## Medições

| Caso | Referência (kN / s) | Fina (erro / s) | Média | Grossa |
|---|---|---|---|---|
| T-stub tf10, 4 mm | 46,39 / 235 | +0,81 % / 95 | +0,72 % / 27 | +2,35 % / 8,6 |
| T-stub tf10, 3 mm | 46,38 / 575 | +0,13 % / 198 | +0,29 % / 63 | +1,61 % / 21 |
| T-stub tf20, 4 mm | 172,65 / 198 | +0,65 % / 84 | +0,49 % / 27 | +1,78 % / 7,8 |
| T-stub tf20, 3 mm | 172,75 / 474 | −0,06 % / 178 | +0,12 % / 58 | +1,13 % / 20 |
| T-stub tf30 | 316,14 / 131 | +0,08 % / 49 | +0,28 % / 15 | +0,54 % / 4,7 |
| Chapa de extremidade (1 linha) | 226,28 / 74 | +0,35 % / 27 | +0,64 % / 9,9 | +1,66 % / 3,0 |
| Emenda 2 × M16 | 119,52 / 15 | +0,01 % / 9 | +0,02 % / 3,7 | +0,05 % / 1,5 |
| Base de pilar tracionada tp30 | 245,20 / 151 | +2,87 % / 60 | +3,66 % / 23 | +5,40 % / 9,6 |

**Ressalva:** a base de pilar **não convergiu** na série (ainda cai 2,9 % entre a fina e a referência); o erro dela na tabela é um limite inferior. O selo e o dado de referência continuam na malha média.
