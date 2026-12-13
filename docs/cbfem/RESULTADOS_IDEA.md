# CBFEM — resultados do IDEA entregues pelo dono (Adendo 16)

Somente números, lidos pelo dono no IDEA 24.0, executado à mão. O relatório não está no repositório.

## T-stub tf20, análise de tensão e deformação com 100 kN (12/12/2026)

Configuração lida: EN, S 235, γM0 = 1,00, γM2 = 1,25, limite de deformação plástica 5 %, βw = 0,80. Malha (padrão): elemento mínimo 8 mm, máximo 50 mm; a nossa é de 4 mm.
A instalação do dono não oferece a análise de capacidade (DR).

| Grandeza | IDEA | Nosso, mesma carga | Observação |
|---|---|---|---|
| Tração por parafuso (kN) | 85,0 | 73,4 | −14 %; com área bruta (452 mm²) no nosso: 77,4 |
| Alavanca por parafuso, Ft − 50 (kN) | 35,0 | 23,4 | |
| Utilização do parafuso em tração (%) | 41,8 (Ft,Rd = 203,3 kN) | | |
| Tensão equivalente máxima nas mesas (MPa) | 235,0 | | escoamento atingido, εpl ≈ 0,0 % |
| Solda: garganta / comprimento (mm) | 10,0 / 99 | 10,0 / 100 | |
| Solda: σw,Ed (MPa) / utilização (%) | 94,0 / 26,1 | | |

**Carga limite do IDEA: ainda não medida** (falta a análise de capacidade, DR). O nosso limite é 173,5 kN; o livro dá 174,0 kN.

O "nosso" na mesma carga vem de parar a análise perto de 100 kN e dividir a força no parafuso pelo fator do último passo (73,4 kN nos dois passos conferidos).

## T-stub tf20 com 250 kN (12/12/2026): **não usar na comparação**

O relatório mostra a solda com garganta de **4 mm** (o caso é 10 mm). Análise 100 % aplicada mesmo com εpl = 76,2 % nas chapas, ou seja,
ela não para no limite de deformação. Parafusos 422,3 / 421,1 kN (207,7 %), soldas 135,1 %. Refazer com a solda de 10 mm.

## T-stub tf20 com 250 kN, solda de 10 mm (13/12/2026): acima da capacidade

| Grandeza | IDEA |
|---|---|
| Análise aplicada | 100 % |
| εpl máximo nas mesas / limite | 81,5 % / 5 % (**reprova**) |
| εpl nas chapas das barras | 4,0 % |
| σ máxima nas mesas / contato (MPa) | 406,4 / 521,4 |
| Ft,Ed por parafuso (kN) / utilização | 414,0 e 413,2 / 203,6 % (Ft,Rd = 203,3) |
| Solda: σw,Ed (MPa) / utilização | 355,2 / 98,7 % |

Serve só como limite superior: a capacidade do IDEA é **menor que 250 kN**. A tensão nos parafusos e na solda passado o limite de
deformação não é comparável. Para achar a carga em que εpl chega a 5 %: rodar 150, 170 e 190 kN e interpolar.

## Achado do nosso lado

A força nos parafusos que o `result.json` informa é a do **último passo calculado**, não a do fator de carga limite interpolado. No limite último deste caso a diferença é desprezível (passo 1,7357 e limite 1,7350); com parada em passo largo ela é grande. Não corrigido.
