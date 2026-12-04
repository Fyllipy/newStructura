# Relatório de Validação MEF — Alavanca na Mesa do Pilar (Fase 6)

> **Fonte única de números:** todos os valores deste relatório são lidos automaticamente de `summary.json` (gerado por `compara_alavanca.py` a partir das saídas `.dat` do CalculiX 2.21, `_mw_internal.csv` do Mecway 28 e `prog_dump.json` do executável C++ `lever_dump.exe` linkado diretamente contra `src/design/ColumnFlangeLever.cpp` e `src/design/TStub.cpp`). Nenhum código de produção ou arquivo golden foi alterado.

## 1. Ambiente e Ferramentas
- **Mecway CLI:** `C:\Program Files\Mecway\mecway.exe` (modo linha de comando `mecway <liml> script <py>`, sem interface interativa)
- **CalculiX integrado:** `C:\Program Files\Mecway\ccx\ccx.exe` (**`This is Version 2.21`**, solver direto SPOOLES integrado ao Mecway 28)
- **Utilitário do programa:** `docs/validacao_alavanca/lever_dump.cpp` → `build-dev/tmp/mef_fase6/lever_dump.exe` (chama `Structura::Design::Connections::nbrPryingRowResistance` e `Structura::Design::TStub::columnFlange`)

## 2. Premissas do Modelo MEF Sólido (`C3D20R`)
- **Elementos:** hexaédricos quadráticos isoparamétricos de 20 nós com integração reduzida (`C3D20R` / `hex20`), malha O-grid estruturada ao redor do furo circular real ($d_0$) e da coroa da arruela/cabeça ($d_w$), e geometria explícita da raiz alma–mesa ($r$ circular em laminados ou solda de filete $a_w$ a $45^\circ$ em soldados).
- **Simetria e corpos independentes:** 1/4 do espécime ($X \ge 0$ plano médio da alma com $u_x = 0$; $Y \ge 0$ plano transversal médio com $u_y = 0$), resultando em $F_{\text{total}} = 4 R_z$. O espécime (`SPECIMEN`), cada parafuso (`BOLT_i`) e a base rígida (`BASE`) possuem malhas e nós independentes, acoplados exclusivamente por contato unilateral. Nos ensaios costas-com-costas (`tstub_sym`), o plano $Z = 0$ representa o plano de simetria entre os dois T-stubs idênticos ($\Delta_{\text{total}} = 2 u_z$).
- **Contato unilateral e atrito:** par superfície-a-superfície (`PRESSURE-OVERCLOSURE=LINEAR`, $K_n = 200\,000\text{ MPa/mm}$, equivalente aos `200000 GPa/m` padrão do Mecway 28) entre a face inferior da mesa e o plano de apoio (permitindo abertura livre no centro e formação natural da força de alavanca $Q$ na borda externa), com estudo explícito de sensibilidade para $\mu \in \{0{,}00;\, 0{,}15;\, 0{,}30\}$, mais contato unilateral sob a coroa da cabeça/arruela do parafuso.
- **Parafuso 3D não linear:** haste cilíndrica equivalente de área resistente exata $A_s$ ($r_{\text{eq}} = \sqrt{A_s / \pi}$) + cabeça/arruela de diâmetro $d_w$, capturando simultaneamente alongamento axial elastoplástico e flexão secundária da cabeça conforme a rotação da mesa; sem pré-tensão inicial (*snug-tightened*, idêntico ao procedimento experimental de Girão Coelho et al., 2004, §2.1 p. 272).
- **Leis constitutivas:** plasticidade de von Mises com encruamento isotrópico em tensão verdadeira $\sigma_{\text{true}} = \sigma(1+\varepsilon)$ × deformação plástica logarítmica $\varepsilon_p = \ln(1+\varepsilon) - \sigma_{\text{true}}/E$, construída diretamente a partir de $E$, $f_y$, $f_u$, $\varepsilon_{st}$ e $\varepsilon_{\text{uni}}$ medidos nos cupons dos ensaios.

## 3. Etapa 0 — Verificação da Ferramenta (Caso Elástico Linear com Solução Analítica)
Placa/viga engastada $L = 200\text{ mm}$, $b = 40\text{ mm}$, $t = 10\text{ mm}$, $E = 200\,000\text{ MPa}$, $\nu = 0{,}30$, pressão transversal uniforme $q = 0{,}125\text{ MPa}$ ($Q_{\text{total}} = 1\,000\text{ N}$) na face superior (869 nós, 128 elementos `C3D20R`/`hex20`).

| Referência / Solver | Flecha na ponta $w$ (mm) | Erro vs. Timoshenko | Reação total $R_z$ (N) | Tempo (s) | Status |
|---|---:|---:|---:|---:|---|
| **Analítico (Timoshenko = EB + cortante)** | 1.5039 | — | 1000.00 | — | Exato |
| **Mecway 28 (solver interno, `.liml` CLI)** | 1.4837 | -1.35% | 1000.00 | 4.41 | OK |
| **CalculiX 2.21 (`ccx.exe`, `.inp` CLI)** | 1.4858 | -1.20% | 1000.00 | 0.14 | OK |

## 4. Etapa 1 — Calibração contra Ensaios Físicos Publicados (1 e 2 Fileiras, §3.0)

### 4.1. Fontes experimentais utilizadas (100% dados medidos publicados)
1. **Girão Coelho, A. M.; Bijlaard, F. S. K.; Gresnigt, N.; Simões da Silva, L. (2004)**, *"Experimental assessment of the behaviour of bolted T-stub connections made up of welded plates"*, *Journal of Constructional Steel Research*, Vol. 60, Issues 3–5, pp. 269–311 (`docs/references/Coelho2003_WeldedTStubs.pdf`):
   - **`WT7_M12` (1 fileira, 2 parafusos M12 8.8 ST, aço S355):** dimensões reais medidas na **Tabela 1 (p. 274)** ($b = 75{,}6\text{ mm}$, $w = 89{,}9\text{ mm}$, $n = 29{,}9\text{ mm}$, $t_f = t_w = 10{,}0\text{ mm}$, $a_w = 5{,}0\text{ mm}$, $\phi = 11{,}9\text{ mm}$); parafuso Grupo 2 medido na **Tabela 2 (p. 278)** ($E_b = 221\,886\text{ MPa}$, $f_{ub} = 919{,}91\text{ MPa}$, $\varepsilon_u = 0{,}13$); chapas S355 medidas na **Tabela 4 (p. 280)** (mesa: $E = 209\,856\text{ MPa}$, $f_y = 340{,}12\text{ MPa}$, $f_u = 480{,}49\text{ MPa}$, $\varepsilon_{st} = 0{,}015$, $\varepsilon_{\text{uni}} = 0{,}224$); resultado experimental nas **Tabelas 7 e 9 (p. 287, 291)**: **$F_{\max,\text{exp}} = 100{,}64\text{ kN}$**, $k_{e,0,\text{exp}} = 91{,}18\text{ kN/mm}$, **Modo 2** (*Type A: combined flange bending and tension bolt fracture*).
   - **`WT51a / WT51b` (2 fileiras, $p = 50{,}7\text{ mm}$, 4 parafusos M12 8.8 ST, aço S690):** dimensões reais medidas na **Tabela 1 (p. 274)** ($b = 90{,}0\text{ mm}$, $p = 50{,}7\text{ mm}$, $e = 19{,}6\text{ mm}$, $w = 90{,}1\text{ mm}$, $n = 30{,}2\text{ mm}$, $a_w = 5{,}0\text{ mm}$); chapas S690 medidas na **Tabela 4 (p. 280)** (mesa: $E = 204\,462\text{ MPa}$, $f_y = 698{,}55\text{ MPa}$, $f_u = 741{,}28\text{ MPa}$, $\varepsilon_{st} = 0{,}014$, $\varepsilon_{\text{uni}} = 0{,}075$); resultado experimental nas **Tabelas 7 e 9 (p. 287, 291)** e **Fig. 25–26 (p. 298–299)**: $F_{\max} = 193{,}71\text{ kN}$ (`WT51a`) e $194{,}59\text{ kN}$ (`WT51b`), média **$F_{\max,\text{exp}} = 194{,}15\text{ kN}$**, **Modo 2** (*Type A*).
   - **`WT4Aa / WT4Ab` (2 fileiras, $p = 89{,}6\text{ mm}$, 4 parafusos M12 8.8 ST, aço S355):** dimensões reais medidas na **Tabela 1 (p. 274)** ($b = 149{,}7\text{ mm}$, $p = 89{,}6\text{ mm}$, $e = 30{,}1\text{ mm}$, $w = 89{,}7\text{ mm}$, $n = 30{,}0\text{ mm}$, $a_w = 5{,}0\text{ mm}$); resultado experimental nas **Tabelas 7 e 9 (p. 287, 291)** e **Fig. 19–21 (p. 295–296)**: $F_{\max} = 216{,}40\text{ kN}$ (`WT4Aa`) e $206{,}51\text{ kN}$ (`WT4Ab`), média **$F_{\max,\text{exp}} = 211{,}46\text{ kN}$**, **Modo 2** (*Type A*).
   - **`WT1g / WT1h` (2 fileiras, $p = 49{,}8\text{ mm}$, aço S355, mesma geometria do WT51):** **Tabela 1 (p. 274)** ($b = 90{,}1$, $p = 49{,}8$, $e = 20{,}1$, $w = 89{,}7$, $n = 30{,}0$, $a_w = 5$, $\phi = 11{,}8$ mm); chapas S355 da **Tabela 4 (p. 280)**; eletrodo Kardo (**Tabela 6, p. 284**); $F_{\max} = 182{,}66$ e $184{,}99$ kN (**Tabela 9, p. 291**).

**Atrito adotado para todos os casos: $\mu = 0{,}30$** (superfícies laminadas sem tratamento, classe A), malha $n_t = 3$. A escolha é física e fixada uma vez; não foi feita para aprovar nenhum caso (para o WT51 é o valor menos favorável). As linhas com outro $\mu$ ou outra malha são estudos de sensibilidade.

### 4.2. Resultados da Etapa 1 (Calibração, Convergência de Malha e Sensibilidade de Atrito)

| Caso | Fileiras | $n_t$ | $\mu$ | Nós / Elem. | $R_{\text{MEF,ult}}$ (kN) | $F_{\text{exp}}$ (kN) | Dif. MEF vs. Ensaio | Modo MEF / Exp. | $R_{\varepsilon_p=5\%}$ (kN) | NBR $\gamma=1$ (kN) | EN $\gamma=1$ (kN) | Tempo CCX (s) | Critério $\pm 10\%$ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `E1_WT7_M12_NT2` | 1 | 2 | 0.15 | 1633 / 228 | **101.84** | 100.64 | **+1.19%** | 2 / 2 | 101.61 | 96.95 | 86.41 | 30.57 | ✔ ATENDE |
| `E1_WT7_M12_NT3` | 1 | 3 | 0.15 | 1946 / 290 | **102.05** | 100.64 | **+1.40%** | 2 / 2 | 100.92 | 96.95 | 86.41 | 38.53 | ✔ ATENDE |
| `E1_WT7_M12_NT4` | 1 | 4 | 0.15 | 2259 / 352 | **101.78** | 100.64 | **+1.13%** | 2 / 2 | 100.06 | 96.95 | 86.41 | 52.76 | ✔ ATENDE |
| `E1_WT7_M12_MU00` | 1 | 3 | 0.00 | 1946 / 290 | **101.11** | 100.64 | **+0.47%** | 2 / 2 | 100.24 | 96.95 | 86.41 | 41.63 | ✔ ATENDE |
| `E1_WT7_M12_MU30` **(adotado)** | 1 | 3 | 0.30 | 1946 / 290 | **103.10** | 100.64 | **+2.44%** | 2 / 2 | 101.51 | 96.95 | 86.41 | 40.58 | ✔ ATENDE |
| `E1_WT51_2R_NT2` | 2 | 2 | 0.15 | 2304 / 356 | **213.70** | 194.15 | **+10.07%** | 2 / 2 | — | 164.97 | 193.69 | 54.76 | ✖ FORA |
| `E1_WT51_2R_NT3` | 2 | 3 | 0.15 | 2765 / 454 | **214.47** | 194.15 | **+10.47%** | 2 / 2 | — | 164.97 | 193.69 | 74.13 | ✖ FORA |
| `E1_WT51_2R_NT4` | 2 | 4 | 0.15 | 3226 / 552 | **213.66** | 194.15 | **+10.05%** | 2 / 2 | — | 164.97 | 193.69 | 96.90 | ✖ FORA |
| `E1_WT51_2R_MU00` | 2 | 3 | 0.00 | 2765 / 454 | **212.96** | 194.15 | **+9.69%** | 2 / 2 | — | 164.97 | 193.69 | 76.44 | ✔ ATENDE |
| `E1_WT51_2R_MU30` **(adotado)** | 2 | 3 | 0.30 | 2765 / 454 | **216.23** | 194.15 | **+11.37%** | 2 / 2 | — | 164.97 | 193.69 | 77.41 | ✖ FORA |
| `E1_WT4A_2R_NT3` | 2 | 3 | 0.15 | 2765 / 454 | **205.89** | 211.46 | **-2.64%** | 2 / 2 | 201.66 | 192.05 | 171.62 | 79.45 | ✔ ATENDE |
| `E1_WT4A_2R_MU30` **(adotado)** | 2 | 3 | 0.30 | 2765 / 454 | **207.80** | 211.46 | **-1.73%** | 2 / 2 | 202.66 | 192.05 | 171.62 | 101.00 | ✔ ATENDE |
| `E1_WT1GH_2R_MU30` **(adotado)** | 2 | 3 | 0.30 | 2765 / 454 | **170.94** | 183.82 | **-7.01%** | 2 / 2 | 141.73 | 107.70 | 103.29 | 104.00 | ✔ ATENDE |

### 4.3. Convergência de malha ($\le 2\%$) e sensibilidade de atrito ($\mu \in \{0;\, 0{,}15;\, 0{,}30\}$)
- **`WT7_M12` (1 fileira):** variação de carga última entre $n_t = 2 \to 3$: **0.21%**; entre $n_t = 3 \to 4$: **0.27%** (critério $\le 2\%$ atendido).
- **`WT51` (2 fileiras):** variação de carga última entre $n_t = 2 \to 3$: **0.36%**; entre $n_t = 3 \to 4$: **0.38%** (critério $\le 2\%$ atendido).
- **Curvas geradas:** `curvas/E1_WT7_M12_malha.svg`, `curvas/E1_WT7_M12_atrito.svg`, `curvas/E1_WT51_2R_malha.svg`, `curvas/E1_WT51_2R_atrito.svg` `curvas/E1_WT4A_2R.svg` e `curvas/E1_WT1GH_2R.svg` (carga × deslocamento MEF, com o Fmax do ensaio; as curvas medidas só existem como figuras no artigo: Fig. 24–25, p. 298, e não foram digitalizadas).

Casos adotados (μ = 0,30, nt = 3): `E1_WT7_M12_MU30` +2.44%; `E1_WT51_2R_MU30` +11.37%; `E1_WT4A_2R_MU30` -1.73%; `E1_WT1GH_2R_MU30` -7.01%.
**Calibração de 2 fileiras NÃO atende ao critério de ±10%**: `E1_WT51_2R_MU30`.

### 4.4. Investigação do desvio do WT51 (S690)
- **(a) Definição do último:** a curva MEF tem pico próprio (216.23 kN em Δ = 5.35 mm) e cai depois; a ruptura do parafuso (εp = εu = 0,13) só ocorre em Δ = 6.26 mm. O ensaio atingiu Fmax em Δ médio de 3.96 mm (Tabela 9, p. 291). Nesse mesmo deslocamento o MEF já dá 212.49 kN (+9.45% sobre o ensaio): **a definição do último não explica o desvio**.
- **(b) Sem R(εp = 5%):** a deformação plástica máxima da mesa é 3.75% no pico; 5% só seria alcançado depois da ruptura do parafuso, por isso o valor é descartado (coluna “—”).
- **(c) Curva do S690:** usa os valores da Tabela 4 (p. 280): fy 698,55, fu 741,28 MPa, εst 0,014, εuni 0,075. Não foi achado erro de entrada.
- **(d) Solda (aw = 5 mm):** o gerador modela o filete na mesma malha e com o **material da chapa**. O artigo mediu o metal de solda abaixo da chapa no S690 (Conarc 70G, fy 600 / fu 655 MPa, Tabela 5, p. 283) e registra tensões residuais e alteração da microestrutura na zona termicamente afetada (p. 286), sem propriedades dela. É uma simplificação identificada, que afeta mais o S690 que o S355 (Kardo 396/453, próximo da chapa). Separar o material exige refazer a malha na solda e o **alongamento uniforme do metal de solda, que o artigo não dá**; a zona afetada não tem dado nenhum. **O modelo não foi alterado.**
- **(e) Parafuso:** a capacidade axial do modelo (Aₛ = 84,3 mm² × 919,91 = 77,5 kN) confere com o ensaio de tração (Fig. 5a, p. 277). O `fyb = 0,85·fub` do gerador é presumido (o artigo não mede o escoamento do parafuso).
- **(f) Controle pelo mesmo desenho em S355 (WT1g/h):** diferença -7.01%; com a mesma geometria em S690 (WT51): +11.37%. O Δ imposto pelo modelo vai até 13 mm; o ensaio WT1g/h atingiu Fmax em ~14 mm (Tabela 9), portanto o valor MEF deste caso pode estar limitado pelo curso.

## 5. Etapa 2 — Controle de 1 fileira (mesa de pilar laminado)
A calibração usou T-stubs **soldados**; aqui os perfis são **laminados** (raio de concordância r no lugar do filete, sem zona termicamente afetada) e os materiais são nominais, não medidos. Critério §3.3: R_prog,nom / R_MEF ≤ 1,05 (segurança); em Modo 2/3, erro do programa frente ao MEF entre −15% e +5%. R_MEF = menor entre pico, εp = 5% na mesa e ruptura do parafuso.

| Caso | Nós / Elem. | R_MEF (kN) | pico (kN) | εp 5% (kN) | rupt. paraf. (kN) | Modo MEF | Camada A γ=1 (kN) | A / MEF | EN γ=1 (kN) | Tempo CCX (s) | §3.3 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `E2_C1_W310x38_1R` | 2533 / 382 | **148.29** | 148.29 | — | 148.29 | 2 | 179.85 | **1.213** | 220.92 | 168 | ⊘ MEF NÃO CONFIÁVEL |
| `E2_C2_HEB200_1R` | 2533 / 382 | **159.65** | 159.65 | — | 159.65 | 3 | 328.65 | **2.059** | 307.51 | 104 | ⊘ MEF NÃO CONFIÁVEL |
| `E2_C3_W250x73_1R` | 2533 / 382 | **158.91** | 158.91 | — | 158.91 | 3 | 320.64 | **2.018** | 320.74 | 174 | ⊘ MEF NÃO CONFIÁVEL |
| `E2_C4_W310x117_1R` | 2533 / 382 | **170.54** | 173.92 | — | 170.54 | 3 | 381.56 | **2.237** | 404.25 | 109 | ⊘ MEF NÃO CONFIÁVEL |

**Etapa 2 NÃO atende: PARE.**

O modelo MEF de mesa de pilar (`column_plate`) **não é confiável**; as razões A/MEF da tabela **não** medem a segurança da norma e não podem ser usadas:
- `E2_C1_W310x38_1R`: força cai de 149 para 92 kN e volta a subir; CalculiX não terminou o passo (erro de convergência); pico antes da ruptura = 148.3 kN contra 404.2 kN dos parafusos sozinhos.
- `E2_C2_HEB200_1R`: força cai de 160 para 88 kN e volta a subir; pico antes da ruptura = 159.6 kN contra 404.2 kN dos parafusos sozinhos.
- `E2_C3_W250x73_1R`: força cai de 159 para 89 kN e volta a subir; CalculiX não terminou o passo (erro de convergência); pico antes da ruptura = 158.9 kN contra 404.2 kN dos parafusos sozinhos.
- `E2_C4_W310x117_1R`: força cai de 174 para 88 kN e volta a subir; pico antes da ruptura = 173.9 kN contra 404.2 kN dos parafusos sozinhos.
- A causa ainda não foi identificada (contato sob a porca/chapa de carga, flexão do parafuso e o critério de ruptura por deformação local são os candidatos). A calibração da Etapa 1 usa a geometria de T-stub simétrico e não cobre este tipo de modelo.

## 6. Estado das etapas
- **Etapa 3 (2 fileiras, 12 casos em `casos.csv`): BLOQUEADA**, não rodada, até a calibração de 2 fileiras atender ao critério: `E3_2R_01_W310x38_P60_G90`, `E3_2R_02_W310x38_P90_G90`, `E3_2R_03_W310x38_P60_G76`, `E3_2R_04_W310x38_P160_G90`, `E3_2R_05_HEB200_P60_G90`, `E3_2R_06_HEB200_P70_G90`, `E3_2R_07_HEB200_P80_G120`, `E3_2R_08_HEB200_P160_G90`, `E3_2R_09_W310x117_P60_G100`, `E3_2R_10_W310x117_P90_G140`, `E3_2R_11_W310x117_P70_G120_A490`, `E3_2R_12_W310x117_P200_G100`.
- **3 e 4 fileiras:** só após a análise de 2 fileiras (§6 de `PLANO_FASE6.md`).
- **Produto inalterado:** `src/design/ColumnFlangeLever.cpp`, o limite de 1 fileira tracionada e o golden não foram tocados.

## 7. Como regenerar
1. `python docs/validacao_alavanca/gen_mef_alavanca.py` (gera `.inp`/`.liml` em `build-dev/tmp/mef_fase6/<caso>/`);
2. em cada pasta de caso: `"C:\Program Files\Mecway\ccx\ccx.exe" -i <caso>`;
3. `python docs/validacao_alavanca/extrai_mef.py build-dev/tmp/mef_fase6`;
4. `python docs/validacao_alavanca/compara_alavanca.py` (gera `summary.json`, `curvas/` e este relatório).

