# Cálculo de Placas de Base e Chumbadores no mCalcLIG 6.0

---

## 1. Visão Geral e Arquitetura de Cálculo de Bases

O **mCalcLIG 6.0** (Stabile Engenharia) implementa **três módulos independentes** para o dimensionamento e verificação de placas de base de pilares metálicos e seus chumbadores:

| # | Módulo (Menu mCalcLIG) | Classe / Formulário | Solicitações Principais | Perfis de Pilar Suportados |
|---|---|---|---|---|
| 1 | **Base Flexível-Articulada** | `TFrm_BaseFlexArtic` (`F_baseflexartic`) | $N_{Sd}$ (compressão ou tração) + $V_{Sd}$ (opcional barra de cisalhamento) | Perfis I/H (laminados/soldados), Perfil Caixa FF (vertical/horizontal), Tubo Retangular / Box |
| 2 | **Base Rígida com Chapas de Enrijecimento** | `Tfbrig` (`F_brig`) | $N_{Sd}$ (compressão ou tração) + $M_{Sd}$ + $V_{Sd}$ | Perfis I/H, Caixa FF, Tubo Retangular, 2U/2L e perfis duplos com distância $D$; placa **estendida** ou **não estendida** |
| 3 | **Base Engastada** | `Tfbeng` (`F_beng`) | $N_{Sd}$ (compressão ou tração) + $M_{Sd}$ + $V_{Sd}$ | Perfis I/H, Caixa FF, Tubo Retangular, **Tubo Circular** (com placa **retangular** ou **circular**) |

### 1.1. Sistema Interno de Unidades e Constantes Normativas

Independentemente das unidades configuradas pelo usuário na interface (`mm`/`cm`, `kN`/`tf`/`kgf`, `MPa`/`kN/cm²`/`kgf/cm²`), o motor de cálculo converte internamente as entradas para o sistema técnico **CGS-engenharia**:
- **Comprimentos:** $\text{cm}$ ($1\text{ cm} = 10\text{ mm}$)
- **Forças:** $\text{kgf}$ (ou $\text{kN}$ em blocos convertidos por fator de unidade)
- **Momentos:** $\text{kgf}\cdot\text{cm}$
- **Tensões:** $\text{kgf/cm}^2$ ($1\text{ MPa} = 10\text{ kgf/cm}^2$)

**Coeficientes de ponderação das resistências adotados no mCalcLIG 6.0:**
- Escoamento do aço estrutural e chapas: $\gamma_{a1} = 1{,}10$
- Ruptura do aço estrutural, chumbadores e metal de solda: $\gamma_{a2} = 1{,}35$
- Aço de ancoragem na NBR 6118: $\gamma_s = 1{,}15$
- Concreto (compressão e tração): $\gamma_c = 1{,}40$
- Fator adicional de esmagamento do concreto sob placa de base (NBR 8800): $\gamma_n = 1{,}40$ ($\gamma_c \cdot \gamma_n = 1{,}96$)
- Módulo de elasticidade do aço: $E_s = 205\,000\text{ MPa}$ ($2\,050\,000\text{ kgf/cm}^2$ ou $20\,500\text{ kN/cm}^2$)
- Solicitação mínima (**NBR 8800:2024**): alerta de verificação mínima de **$45\text{ kN}$** quando a opção normativa de 2024 está habilitada.

### 1.2. Tabela Padrão de Aços de Chumbadores (`tab_chumbador.bmp`)

| Tipo de Aço | $f_{y,\text{ch}}$ (MPa) | $f_{u,\text{ch}}$ (MPa) | Espaçamento auxiliar AISC |
|---|---|---|---|
| **ASTM A36** | 250 | 400 | $5 \cdot d_{\text{ch}}$ |
| **SAE 1020** | 240 | 400 | $5 \cdot d_{\text{ch}}$ |
| **SAE 1045** | 430 | 650 | $7 \cdot d_{\text{ch}}$ |

---

## 2. Dimensionamento dos Chumbadores (Comum aos 3 Tipos de Base)

Todos os três módulos de base compartilham a mesma formulação para **comprimento mínimo de ancoragem** (NBR 6118:2003 ou AISC-LRFD), **resistência estrutural do fuste** e **regras geométricas/construtivas**.

### 2.1. Comprimento Mínimo de Ancoragem pela NBR 6118:2003 (Chumbador com Gancho)

Selecionado quando `RadioButton1` está ativo (`fig01_chu.bmp` a `fig10_chu.bmp`):

1. **Tensão de escoamento de cálculo do chumbador:**
   $$f_{yd} = \frac{f_{y,\text{ch}}}{1{,}15}$$
   *(Observação do memorial: o texto impresso alterna o rótulo entre "Resistência do chumbador ao esforço cortante" se $0{,}40\,f_{u,\text{ch}} > 0{,}33\,f_{y,\text{ch}}$ e "Resistência do chumbador à tração" caso contrário, mantendo o valor $f_{yd} = f_{y,\text{ch}}/1{,}15$.)*

2. **Resistência média e de cálculo à tração direta do concreto:**
   $$f_{ct,m} = 0{,}3 \cdot f_{ck}^{2/3} \quad (\text{MPa}) \qquad \Longrightarrow \qquad \text{no código: } f_{ct,m} = 10 \cdot 0{,}3 \cdot \left(\frac{f_{ck,\text{kgf/cm}^2}}{10}\right)^{2/3}$$
   $$f_{ct,d} = \frac{0{,}7 \cdot f_{ct,m}}{1{,}40}$$

3. **Coeficientes de aderência ($\eta_1, \eta_2, \eta_3$):**
   - $\eta_1 = 1{,}00$ (barras lisas — `fig02_chu.bmp`).
   - $\eta_2 = 1{,}00$ para **boa aderência** (`rb_adb`, `fig03_chu.bmp`) ou $\eta_2 = 0{,}70$ para **má aderência** (`rb_adm`, `fig04_chu.bmp`).
   - $\eta_3$:
     $$\eta_3 = \begin{cases} 1{,}00 & \text{se } \phi \le 32\text{ mm} \text{ (\texttt{fig05\_chu.bmp})} \\[4pt] \dfrac{132 - \phi_{\text{mm}}}{100} & \text{se } \phi > 32\text{ mm} \text{ (\texttt{fig06\_chu.bmp})} \end{cases}$$

4. **Resistência de aderência e comprimento básico (reto) de ancoragem:**
   $$f_{bd} = \eta_1 \cdot \eta_2 \cdot \eta_3 \cdot f_{ct,d}$$
   $$\ell_b = \frac{\phi}{4} \cdot \frac{f_{yd}}{f_{bd}}$$

5. **Verificação e recomendação construtiva:**
   - Emite alerta caso o comprimento informado pelo usuário ($\ell_{b,\text{usuário}}$) seja inferior a $\ell_b$.
   - Nota padrão do memorial: *"OBS.: recomenda-se um raio de dobra de $2\varnothing$ e um comprimento reto mínimo de $100\text{ mm}$ para o gancho."* (`chumbador_gancho.bmp`).

---

### 2.2. Comprimento Mínimo de Ancoragem pelo AISC-LRFD (Chumbador com Haste Reta)

Selecionado quando `RadioButton2` está ativo (`brig_lcmin.bmp`, `brig_lc.bmp`, `brig_rcone.bmp`, sub-rotinas `0x6ba20` em `BaseFlex`, `0x23ae10` em `BaseRigida` e `0x169f00` em `BaseEngastada`):

1. **Comprimento mínimo construtivo:**
   $$L_{c,\min} = 12 \cdot d_{\text{ch}}$$
   *(O código também avalia o parâmetro auxiliar de aço: $5 \cdot d_{\text{ch}}$ para `A36`/`SAE 1020` e $7 \cdot d_{\text{ch}}$ para `SAE 1045`.)*

2. **Cone de arrancamento isolado:**
   $$A_{\text{cone,iso}} = \frac{T_o}{0{,}055 \cdot f_{ck}}$$
   $$L_c = \sqrt{\frac{A_{\text{cone,iso}}}{\pi}}$$
   $$L_{c,\text{adotado}} = \max\!\left(L_{c,\min},\; L_c,\; \ell_{b,\text{usuário}}\right)$$
   - Se $L_c > L_{c,\text{adotado}}$ (quando o usuário força um comprimento menor que $L_c$), o módulo sinaliza falha (`brig_lc_maior_lc_adotado.bmp`).

3. **Cone de arrancamento com sobreposição** (quando a distância mínima entre chumbadores adjacentes $X$ satisfaz $X < 2\,L_{c,\text{adotado}}$):
   $$\alpha^\circ = \arccos\!\left(\frac{X}{2 \cdot L_{c,\text{adotado}}}\right) \quad (\text{em graus})$$
   $$A_{\text{cone,sob}} = \pi \cdot L_{c,\text{adotado}}^2 - \frac{\pi \cdot L_{c,\text{adotado}}^2 \cdot \alpha^\circ}{180^\circ} + \frac{X}{2}\sqrt{\left|L_{c,\text{adotado}}^2 - 0{,}25 \cdot X^2\right|}$$
   $$R_{\text{cone}} = 0{,}055 \cdot A_{\text{cone,sob}} \cdot f_{ck}$$
   - **Verificação:** $R_{\text{cone}} \ge T_o$ (`brig_rconeMaiorIgualT0.bmp` / `brig_rconeMenorT0.bmp`).

> **Nota de fidelidade ao binário:** Tanto os bitmaps (`brig_rcone.bmp`) quanto as instruções de máquina confirmam que o mCalcLIG 6.0 usa a expressão $R_{\text{cone}} = 0{,}055 \cdot A_{\text{cone}} \cdot f_{ck}$ (linear em $f_{ck}$), e não proporcional a $\sqrt{f_{ck}}$.

---

### 2.3. Resistência Estrutural dos Chumbadores (Tração, Cisalhamento e Interação)

Com a área bruta de um chumbador $A_{\text{ch}} = \dfrac{\pi \cdot d_{\text{ch}}^2}{4}$:

1. **Cisalhamento** (`fig7_base3.bmp`):
   $$V_o = \frac{V_{Sd}}{n_{\text{ch}}}, \qquad F_{Rd,s} = \frac{0{,}40 \cdot A_{\text{ch}} \cdot f_{u,\text{ch}}}{1{,}35} \ge V_o$$
   $$\text{Taxa de utilização: } \frac{V_o}{F_{Rd,s}}$$
   *(Na Base Flexível-Articulada, quando há barra de cisalhamento, a verificação de corte nos chumbadores é dispensada.)*

2. **Tração** (`beng_FRdt.bmp`):
   $$F_{Rd,t} = \frac{0{,}75 \cdot A_{\text{ch}} \cdot f_{u,\text{ch}}}{1{,}35} \ge T_o$$
   $$\text{Taxa de utilização: } \frac{T_o}{F_{Rd,t}}$$
   *(Nota do binário: os três módulos computam em variáveis auxiliares $\min\!\left(\frac{A_{\text{ch}} f_{y,\text{ch}}}{1{,}10},\; \frac{0{,}65 A_{\text{ch}} f_{u,\text{ch}}}{1{,}35}\right)$, resquício da NBR 8800:1986 (`fig12_base3.bmp`/`fig13_base3.bmp`), mas o critério de aprovação/reprovação e o memorial exibido usam $F_{Rd,t} = \dfrac{0{,}75 A_{\text{ch}} f_{u,\text{ch}}}{1{,}35}$.)*

3. **Interação Tração + Cisalhamento** (`fig17_base3.bmp`, `fig22_base1.bmp`):
   $$T_o \le \frac{A_{\text{ch}} \cdot f_{u,\text{ch}}}{1{,}35} - 1{,}90 \cdot V_o$$
   *(Quando $V_o > 0$ e $T_o > 0$, sem barra de cisalhamento.)*

---

### 2.4. Regras Construtivas, Espaçamentos e Autocompletar

- **Diâmetro máximo:** $d_{\text{ch}} \le 100\text{ mm}$.
- **Espaçamentos mínimos entre furos:** $g \ge 3\,d_{\text{ch}}$ e $s \ge 3\,d_{\text{ch}}$ (na Base Flexível, $s \ge 1{,}5\,d_{\text{ch}}$ entre o chumbador e a alma).
- **Compatibilidade de furação:** $s - d_{\text{ch}} + 1{,}5\text{ cm} \ge d_{\text{ch}}$ e $g - d_{\text{ch}} + 1{,}5\text{ cm} \ge d_{\text{ch}}$.
- **Distância mínima à borda:**
  - Borda cortada com serra ou tesoura (`cbx_cor`): fator $1{,}75$
  - Borda laminada ou lisa cortada a maçarico (`cbx_lam`): fator $1{,}25$
  - Acréscimo de folga conforme diâmetro: $+0{,}25\text{ cm}$ ($d_{\text{ch}} \le 16\text{ mm}$), $+0{,}15\text{ cm}$ ($16 < d_{\text{ch}} < 25{,}4\text{ mm}$), $0$ ($d_{\text{ch}} \ge 25{,}4\text{ mm}$).
- **Distância máxima à borda:** $\min(a, c) \le \min(12\,t_p,\; 150\text{ mm})$.
- **Autocompletar padrão do bloco de concreto:** $H_c = H + 200\text{ mm}$ e $B_c = B + 200\text{ mm}$.
- **Projeção padrão do chumbador acima da placa:** $8\,d_{\text{ch}}$ (configurável em `TFrm_Config`).

---

## 3. Tipo 1 — Base de Pilar Flexível-Articulada (`TFrm_BaseFlexArtic`)

### 3.1. Escopo e Variantes
- **Esforços:** $N_{Sd}$ (compressão `cbx_com` ou tração `cbx_tra`) + $V_{Sd}$. Sem momento fletor ($M_{Sd} = 0$).
- **Chumbadores:** sempre **$n_{\text{ch}} = 2$** chumbadores (um de cada lado da alma do perfil).
- **Perfis suportados (`m_1560`):**
  - Perfis **I / H** (laminados e soldados).
  - **Perfil Caixa FF (`m_1560 = 6`)**, com orientação vertical (`rb_p1`) ou horizontal (`rb_p2`), onde a espessura da mesa assume $t_w$ e as dimensões $d$ e $b_f$ são trocadas conforme a orientação.
  - **Tubo Retangular / Box (`m_1560 = 7`)**, com $t_f = t_w$.
- **Opcional:** **Barra de cisalhamento** (`cbx_recorte`) soldada na face inferior da placa de base, com altura $h$, espessura $t_b$, espaço de enchimento/graute $t_a$, aço próprio ($f_{y,b}$) e filete de solda de perna $b_{wb}$ ($f_w$).

### 3.2. Marcha de Cálculo — Apoio com Força Normal de Compressão (`cbx_com`)

#### Etapa 1 — Ancoragem dos Chumbadores
Executa NBR 6118:2003 (§2.1) ou AISC-LRFD (§2.2).

#### Etapa 2 — Barra de Cisalhamento (se `cbx_recorte` estiver marcado)
1. **Pressão da barra sobre o concreto** (`fig18_flex.bmp` a `fig21_flex.bmp`, `fig42_flex.bmp`):
   $$P_d = \frac{V_{Sd}}{B \cdot (h - t_a)}$$
   $$A_1 = H \cdot B, \qquad A_2 = H_c \cdot B_c$$
   $$\frac{R_{Rknc}}{\gamma} = \frac{0{,}70 \cdot f_{ck}}{1{,}40} \cdot \sqrt{\frac{A_2}{A_1}} \qquad \Longrightarrow \qquad \text{Verificar } P_d \le \frac{R_{Rknc}}{\gamma}$$
   *(Observação do binário: na barra de cisalhamento o denominador é $1{,}40$, diferente da placa de base que usa $1{,}40 \times 1{,}40 = 1{,}96$.)*

2. **Cisalhamento da barra** (`fig22_flex.bmp` a `fig25_flex.bmp`, `fig43_flex.bmp`):
   $$F_v = \frac{V_{Sd}}{t_b \cdot B}, \qquad \frac{R_{Rknv}}{\gamma} = \frac{0{,}60 \cdot f_{y,b}}{1{,}10} \qquad \Longrightarrow \qquad \text{Verificar } F_v \le \frac{R_{Rknv}}{\gamma}$$

3. **Flexão da barra** (`fig26_flex.bmp` a `fig31_flex.bmp`, `fig44_flex.bmp`):
   $$M_d = V_{Sd} \cdot \left(\frac{h + t_a}{2}\right)$$
   $$\frac{M_{Rknb1}}{\gamma} = \frac{f_{y,b} \cdot B \cdot t_b^2 / 4}{1{,}10}, \qquad \frac{M_{Rknb2}}{\gamma} = \frac{1{,}25 \cdot f_{y,b} \cdot B \cdot t_b^2 / 6}{1{,}10}$$
   $$\frac{M_{Rknb}}{\gamma} = \min\!\left(\frac{M_{Rknb1}}{\gamma},\; \frac{M_{Rknb2}}{\gamma}\right) \qquad \Longrightarrow \qquad \text{Verificar } M_d \le \frac{M_{Rknb}}{\gamma}$$

4. **Soldas da barra de cisalhamento à placa** (`fig32_flex.bmp` a `fig41_flex.bmp`, `fig45_flex.bmp`):
   $$A_w = \frac{2 \cdot b_{wb} \cdot B}{\sqrt{2}}, \qquad Z = \frac{B \cdot b_{wb} \cdot t_b}{\sqrt{2}}$$
   $$f_s = \frac{V_{Sd}}{A_w}, \qquad f_m = \frac{M_d}{Z}, \qquad f_r = \sqrt{f_s^2 + f_m^2}$$
   $$\frac{R_{Rkns1}}{\gamma} = \frac{0{,}60 \cdot f_w}{1{,}35}, \qquad \frac{R_{Rkns2}}{\gamma} = \frac{0{,}60 \cdot f_{y,b} \cdot \sqrt{2}}{1{,}10}$$
   $$\frac{R_{Rkns}}{\gamma} = \min\!\left(\frac{R_{Rkns1}}{\gamma},\; \frac{R_{Rkns2}}{\gamma}\right) \qquad \Longrightarrow \qquad \text{Verificar } f_r \le \frac{R_{Rkns}}{\gamma}$$

#### Etapa 3 — Esmagamento do Concreto sob a Placa de Base
`fig01_flex.bmp` a `fig04_flex.bmp`, `fig14_flex.bmp`:
$$A_1 = H \cdot B, \qquad A_2 = H_c \cdot B_c$$
$$\frac{R_{Rknc}}{\gamma} = \min\!\left(\frac{0{,}70 \cdot f_{ck}}{1{,}40 \cdot 1{,}40}\sqrt{\frac{A_2}{A_1}},\;\; f_{ck}\right)$$
$$f_c = \frac{N_{Sd}}{H \cdot B} \qquad \Longrightarrow \qquad \text{Verificar } f_c \le \frac{R_{Rknc}}{\gamma}$$

#### Etapa 4 — Cálculo dos Balanços e Espessura Mínima da Placa
`fig05_flex.bmp`, `fig06_flex.bmp`, `bflex_nlinha.bmp`, `bflex_tpmin.bmp`:
$$m = \frac{H - 0{,}95 \cdot d}{2}, \qquad n = \frac{B - 0{,}80 \cdot b_f}{2}, \qquad n' = \frac{\sqrt{d \cdot b_f}}{4}$$
$$z = \max(m,\; n,\; n')$$
$$t_{p,\min} = 1{,}49 \cdot z \cdot \sqrt{\frac{f_c}{f_{y,\text{pl}}}} \qquad \left(\text{pois } \sqrt{2 \cdot \gamma_{a1}} = \sqrt{2{,}20} \approx 1{,}483 \approx 1{,}49\right)$$
- **Verificação:** $t_p \ge t_{p,\min}$.
- Se $t_{p,\min} < 12\text{ mm}$ ($1{,}2\text{ cm}$), emite a recomendação construtiva: *"Recomenda-se utilizar uma placa de espessura 12mm"*.

#### Etapa 5 — Verificação dos Chumbadores (somente se NÃO houver barra de cisalhamento)
- Verifica cisalhamento $V_o = V_{Sd} / 2 \le F_{Rd,s}$ (§2.3).
- Se `RadioButton2` (AISC-LRFD), executa a sub-rotina de cone de arrancamento (§2.2).

#### Etapa 6 — Verificação da Solda Pilar–Placa de Base
`beng_frdwa.bmp`, `beng_frdwb.bmp`, `beng_VSdFRdw.bmp`:
- Calcula a área efetiva da garganta de solda $A_w$ ao longo do perímetro do pilar (usando pernas $b_{ww}$ na alma [`Edit64`] e $b_{wf}$ nas mesas [`Edit65`], divididas por $\sqrt{2}$).
- Resistência de cálculo:
  $$F_{Rd,w} = \min\!\left(\frac{0{,}60 \cdot A_w \cdot \sqrt{2} \cdot f_{y,\text{pilar}}}{1{,}10},\;\; \frac{0{,}60 \cdot A_w \cdot f_w}{1{,}35}\right) \ge V_{Sd}$$

---

### 3.3. Marcha de Cálculo — Apoio com Força Normal de Tração (`cbx_tra`)

Quando o pilar está tracionado ($N_{Sd}$ de tração), a placa de base trabalha à flexão por arrancamento nos 2 chumbadores (`fig01_bft.bmp` a `fig06_bft.bmp`):

1. **Momento resistente da placa de base por faixa unitária ($b = 1\text{ cm}$):**
   $$W = \frac{1 \cdot t_p^2}{6}, \qquad Z_p = \frac{1 \cdot t_p^2}{4}$$
   $$\frac{M_n}{\gamma} = \min\!\left(\frac{Z_p \cdot f_{y,\text{pl}}}{1{,}10},\;\; \frac{1{,}25 \cdot W \cdot f_{y,\text{pl}}}{1{,}10}\right)$$

2. **Momento fletor solicitante de cálculo (Tabela de fator $K_m$):**
   - Força de tração em cada chumbador: $T_o = \dfrac{N_{Sd}}{2}$.
   - Parâmetros geométricos: $a = d - 2 t_f$ (altura livre da alma) e $c = s$ (distância entre a alma e o centro do furo do chumbador).
   - O fator adimensional $K_m$ é obtido por **interpolação linear por trechos** em função de $c/a$:

   | $c / a$ | $0{,}00$ | $0{,}25$ | $0{,}50$ | $0{,}75$ | $1{,}00$ |
   |---|---|---|---|---|---|
   | **$K_m$** | $0{,}000$ | $0{,}332$ | $0{,}370$ | $0{,}428$ | $0{,}509$ |

   - Momento solicitante e verificação:
     $$M_d = T_o \cdot K_m \qquad \Longrightarrow \qquad \text{Verificar } \frac{M_n}{\gamma} \ge M_d$$

3. **Verificação dos chumbadores:**
   - Tração: $T_o \le F_{Rd,t}$ (§2.3).
   - Se não houver barra de cisalhamento: cisalhamento $V_o = V_{Sd}/2 \le F_{Rd,s}$ e interação $T_o \le \frac{A_{\text{ch}} f_{u,\text{ch}}}{1{,}35} - 1{,}90 V_o$ (§2.3).
   - Ancoragem (NBR 6118 ou AISC-LRFD com cone isolado/sobreposto).

4. **Solda pilar–placa de base:** idêntica à Etapa 6 acima.

---

## 4. Tipo 2 — Base de Pilar Rígida com Chapas de Enrijecimento (`Tfbrig`)

### 4.1. Escopo, Geometria e Variantes
- **Solicitações:** $N_{Sd}$ (compressão `rb_com` ou tração `rb_tra`), $M_{Sd}$ e $V_{Sd}$.
- **Tipo de placa:** **Estendida** (`cbx_aba = false`) ou **Não estendida** (`cbx_aba = true`, exclusiva para perfis I/H, com afastamentos $A_{f1}$ e $A_{f2}$).
- **Chumbadores:** $n_{\text{ch}} \in \{4, 6, 8, 10\}$, com opção de **chumbadores internos** (`cbx_ci`) para 8 e 10 chumbadores.
- **Perfis suportados (`m_1560`):**
  - Perfis **I / H** (`0x26`, `0x28`..`0x2d`) — análise da placa em **4 setores**.
  - **Perfil Caixa (`0x6`)**, **Tubo Retangular (`0x7`)**, **Perfis Duplos (`0x1`, `0xb`, `0x1b`)** — análise da placa em **3 setores** (sem Setor 4).
- **Chapas de enrijecimento:** altura $H_{\text{en}}$, espessura $t_{\text{en}}$, aço próprio ($f_{y,\text{en}}, f_{u,\text{en}}$) e soldas de perna $b_w$.

### 4.2. Marcha de Cálculo Completa

#### Etapa 1 — Ancoragem dos Chumbadores e Esmagamento Preliminar do Concreto
1. Comprimento mínimo de ancoragem pela NBR 6118:2003 (§2.1) ou AISC-LRFD (§2.2).
2. Resistência de cálculo do concreto ao esmagamento (`fig01_flex.bmp`):
   $$A_1 = H \cdot B, \qquad A_2 = H_c \cdot B_c$$
   $$\sigma_{c,Rd} = \min\!\left(\frac{0{,}70 \cdot f_{ck}}{1{,}96}\sqrt{\frac{A_2}{A_1}},\;\; f_{ck}\right)$$
3. Verificação preliminar sob compressão média: $\sigma_m = \dfrac{N_{Sd}}{B \cdot H} \le \sigma_{c,Rd}$.

#### Etapa 2 — Parâmetros Elásticos e Posição da Linha Neutra (Teoria da Razão Modular)
1. **Módulo de elasticidade do concreto e razão modular:**
   $$E_c = 1560 \cdot \sqrt{\frac{f_{ck,\text{kgf/cm}^2}}{100}} \cdot 100 \quad (\text{kgf/cm}^2), \qquad n = \frac{E_s}{E_c} = \frac{2\,050\,000}{E_c}$$
   *(Equivalente a $E_c \approx 4933\sqrt{f_{ck,\text{MPa}}}\text{ MPa}$ e $E_s = 205\,000\text{ MPa}$.)*

2. **Braço efetivo $m$ e posição do eixo da mesa comprimida $x_0$:**
   $$m = \begin{cases} H - a & \text{se placa estendida} \\ H - (a + t_f + 1{,}5\text{ cm}) & \text{se placa não estendida} \end{cases}, \qquad x_0 = a + b + \frac{t_f}{2}$$

3. **Regimes para Força Normal de Compressão (`rb_com`):**
   $$\rho = \frac{1}{m}\left(\frac{M_{Sd}}{N_{Sd}} - \frac{H}{2}\right)$$
   *(Se $\rho = 1{,}0$, aplica-se $\rho = 1{,}00001$ para evitar singularidade.)*

   - **Caso 2.C1 — Placa Totalmente Comprimida ($\rho \le -\tfrac{1}{3}$, `fig3_base2.bmp`):**
     $$A_p = B \cdot H, \qquad W_p = \frac{B \cdot H^2}{6}$$
     $$f_{c1} = \frac{N_{Sd}}{A_p} + \frac{M_{Sd}}{W_p} \le \sigma_{c,Rd}, \qquad f_{c0} = \frac{N_{Sd}}{A_p} + \frac{M_{Sd}}{W_p}\left(1 - \frac{2 x_0}{H}\right)$$
     $$T_o = 0, \qquad V_o = \frac{V_{Sd}}{n_{\text{ch}}}$$

   - **Caso 2.C2 — Placa Parcialmente Comprimida ($\rho > -\tfrac{1}{3}$, `fig2_base2.bmp`):**
     $$A_s = \frac{n_{\text{ch}}}{2}\cdot\frac{\pi d_{\text{ch}}^2}{4}, \qquad \mu = \frac{A_s}{B \cdot m}$$
     Resolve-se a **equação cúbica** (`fig7_base1.bmp`) para a raiz real $k \in (0, 1)$:
     $$k^3 + 3\rho\,k^2 + 6 n \mu (1 + \rho)\,k - 6 n \mu (1 + \rho) = 0$$
     $$\text{LN} = k \cdot m \quad (\text{exige } 0 < \text{LN} \le H)$$
     $$f_{c1} = \frac{6 \cdot N_{Sd} \cdot (\rho + 1)}{\text{LN} \cdot B \cdot (3 - k)} \le \sigma_{c,Rd}, \qquad f_{c0} = f_{c1}\left(1 - \frac{x_0}{\text{LN}}\right)$$
     $$T = N_{Sd} \cdot \frac{3\rho + k}{3 - k}, \qquad T_o = \frac{T}{n_{\text{ch}} / 2}, \qquad V_o = \frac{V_{Sd}}{n_{\text{ch}}}$$

4. **Regimes para Força Normal de Tração (`rb_tra`):**
   $$\rho = \frac{1}{m}\left(\frac{M_{Sd}}{N_{Sd}} + \frac{H}{2}\right), \qquad Z = \frac{M_{Sd}}{N_{Sd}} - \frac{H}{2} + b$$
   *(Nota do binário: o código soma $b$ [`Edit15`] na expressão de $Z$.)*

   - **Caso 2.T1 — Há Compressão no Concreto ($Z > 0$, `fig70_base1.bmp`):**
     Resolve-se a **equação cúbica** (`fig73_base1.bmp`):
     $$k^3 - 3\rho\,k^2 + 6 n \mu (1 - \rho)\,k - 6 n \mu (1 - \rho) = 0$$
     $$\text{LN} = k \cdot m, \qquad f_{c1} = \frac{6 \cdot N_{Sd} \cdot (\rho - 1)}{\text{LN} \cdot B \cdot (3 - k)} \le \sigma_{c,Rd}, \qquad f_{c0} = f_{c1}\left(1 - \frac{x_0}{\text{LN}}\right)$$
     $$T = N_{Sd} \cdot \frac{3\rho - k}{3 - k}, \qquad T_o = \frac{T}{n_{\text{ch}} / 2}, \qquad V_o = \frac{V_{Sd}}{n_{\text{ch}}}$$

   - **Caso 2.T2 — Não Há Compressão no Concreto ($Z \le 0$, `fig71_base1.bmp`):**
     $$T = \frac{N_{Sd}}{2} + \frac{M_{Sd}}{H - 2a}, \qquad T_o = \frac{T}{n_{\text{ch}} / 2}, \qquad V_o = \frac{V_{Sd}}{n_{\text{ch}}}$$

#### Etapa 3 — Verificação da Espessura da Placa de Base

##### A. Placa Estendida (`cbx_aba = false`) — Divisão em 4 Setores (`rig_chapa_set.bmp`, `placa_01.bmp` a `placa_29.bmp`)
A placa enrijecida é subdividida em até **4 painéis retangulares** com diferentes condições de contorno, cujos coeficientes de momento $\beta_i$ são obtidos por **curvas logísticas ajustadas** às tabelas de Timoshenko / Bellei, com troca de ramo em $\alpha_i = 1{,}0$. Sejam $z = \dfrac{B - b_f}{2}$ e $h_w = d - 2 t_f$:

1. **Setor 1 (painel de canto — 2 bordas engastadas, 2 livres):**
   $$\alpha_1 = \frac{a + b}{z}, \qquad \beta_1 = \begin{cases} \dfrac{0{,}38}{1 + 31{,}21\,e^{-5{,}43\,\alpha_1}} & \alpha_1 \le 1{,}0 \\[8pt] \dfrac{0{,}40}{1 + 38{,}90\,e^{-5{,}60\,\alpha_1}} & \alpha_1 > 1{,}0 \end{cases}, \qquad M_{01} = \beta_1 \cdot f_{c1} \cdot z^2$$

2. **Setor 2 (painel externo entre mesa e enrijecedores — 3 bordas engastadas, 1 livre):**
   $$\alpha_2 = \frac{a + b}{b_f}, \qquad \beta_2 = \begin{cases} \dfrac{0{,}093}{1 + 36{,}60\,e^{-10{,}22\,\alpha_2}} & \alpha_2 \le 1{,}0 \\[8pt] \dfrac{0{,}091}{1 - 0{,}25\,e^{-2{,}06\,\alpha_2}} & \alpha_2 > 1{,}0 \end{cases}, \qquad M_{02} = \beta_2 \cdot f_{c1} \cdot b_f^2$$

3. **Setor 3 (painel lateral entre mesas e alma — 3 bordas engastadas, 1 livre):**
   $$\alpha_3 = \frac{b_f - t_w}{2 \cdot h_w}$$
   - Se $\text{LN} > H$ (ou placa totalmente comprimida):
     - $\alpha_3 \le 1{,}0$: $\beta_3 = \max\!\left(\dfrac{0{,}06}{1 + 35{,}87\,e^{-5{,}14\,\alpha_3}},\;\; \dfrac{0{,}05}{1 + 24{,}06\,e^{-5{,}73\,\alpha_3}}\right)$
     - $\alpha_3 > 1{,}0$: $\beta_3 = \max\!\left(\dfrac{0{,}07}{1 + 15{,}15\,e^{-3{,}37\,\alpha_3}},\;\; \dfrac{0{,}05}{1 + 23{,}34\,e^{-5{,}42\,\alpha_3}}\right)$
   - Se $\text{LN} \le H$ (placa parcialmente comprimida):
     - $\alpha_3 \le 1{,}0$: $\beta_3 = \dfrac{0{,}04}{1 + 22{,}40\,e^{-5{,}48\,\alpha_3}}$
     - $\alpha_3 > 1{,}0$: $\beta_3 = \dfrac{0{,}05}{1 + 7{,}27\,e^{-3{,}15\,\alpha_3}}$
   $$M_{03} = \beta_3 \cdot |f_{c0}| \cdot h_w^2$$

4. **Setor 4 (painel interno entre mesas e alma — 4 bordas engastadas, apenas perfis I/H):**
   $$\alpha_4 = \frac{b_f - t_w}{2 \cdot h_w}, \qquad \beta_4 = \begin{cases} \dfrac{0{,}08}{1 + 39{,}46\,e^{-6{,}23\,\alpha_4}} & \alpha_4 \le 1{,}0 \\[8pt] \dfrac{0{,}10}{1 + 18{,}80\,e^{-3{,}36\,\alpha_4}} & \alpha_4 > 1{,}0 \end{cases}, \qquad M_{04} = \beta_4 \cdot |f_{c0}| \cdot h_w^2$$

5. **Espessura mínima na zona comprimida (`fig7_base2.bmp`):**
   $$M_o = \max(M_{01},\; M_{02},\; M_{03},\; M_{04}), \qquad t_{p,\min 1} = \sqrt{\frac{16 \cdot M_o}{3 \cdot f_{y,\text{pl}}}}$$
   *(Perfis não-I omitem o Setor 4 e utilizam a largura/altura efetiva do perfil em $M_{01}, M_{02}, M_{03}$.)*

6. **Espessura mínima na zona tracionada (`fig8_base2.bmp`, quando $T_o > 0$):**
   $$M_p = T_o \cdot \left(b + \frac{t_f}{2}\right) \quad \text{(perfis não-I: } b + \frac{t_w}{2}\text{)}$$
   $$L = \min\!\left(2b + d_{\text{ch}},\;\; c + b + \frac{d_{\text{ch}}}{2},\;\; c + \frac{s}{2},\;\; b + \frac{d_{\text{ch}}}{2} + \frac{s}{2},\;\; s\right)$$
   $$t_{p,\min 2} = \sqrt{\frac{16 \cdot M_p}{3 \cdot L \cdot f_{y,\text{pl}}}}, \qquad t_{p,\min} = \max(t_{p,\min 1},\; t_{p,\min 2}) \le t_p$$

##### B. Placa Não Estendida (`cbx_aba = true`, somente perfis I/H)
- **Parcialmente comprimida:**
  $$r = \frac{2(d - 2 t_f)}{b_f - t_w}, \qquad C = \begin{cases} 0{,}119 + 0{,}189\,r & r \le 2{,}0 \\ 0{,}50 & r > 2{,}0 \end{cases}$$
  $$t_{p,\min 1} = \frac{b_f - t_w}{2}\sqrt{\frac{C \cdot f_{c1}}{0{,}75 \cdot f_{y,\text{pl}}}}$$
  $$M_p = T_o \left(a + \frac{t_f}{2}\right), \qquad L = \min\!\left(2a + d_{\text{ch}},\; A_{f2} + a + \frac{d_{\text{ch}}}{2},\; A_{f2} + \frac{A_{f1}}{2},\; a + \frac{d_{\text{ch}}}{2} + \frac{A_{f2}}{2},\; A_{f2}\right)$$
  $$t_{p,\min 2} = \sqrt{\frac{16 \cdot M_p}{3 \cdot L \cdot f_{y,\text{pl}}}}, \qquad t_{p,\min} = \max(t_{p,\min 1},\; t_{p,\min 2}) \le t_p$$
- **Totalmente comprimida:** verifica apenas o **Setor 4** com $f_{c1}$: $M_o = \beta_4 \cdot f_{c1} \cdot (d - 2 t_f)^2$ e $t_{p,\min} = \sqrt{\frac{16 M_o}{3 f_{y,\text{pl}}}} \le t_p$.

#### Etapa 4 — Verificação das Chapas de Enrijecimento e suas Soldas
1. **Esbeltez do enrijecedor:**
   $$\lambda_{\text{en}} = \frac{H_{\text{en}}}{t_{\text{en}}} \le \frac{25}{\sqrt{f_{y,\text{en},\text{kgf/cm}^2}/1000}}$$
2. **Resultante $R_{\text{en}}$ e braço de alavanca $y_{\text{en}}$** (por enrijecedor, largura tributária $B/2$):
   - Placa estendida ($L_{\text{en}} = x_0$):
     $$R_{\text{en}} = \frac{f_{c1} + f_{c0}}{2} \cdot x_0 \cdot \frac{B}{2}, \qquad y_{\text{en}} = \frac{2 f_{c1} + f_{c0}}{3(f_{c1} + f_{c0})} \cdot x_0$$
   - Placa não estendida ($L_{\text{en}} = a$): $R_{\text{en}} = \dfrac{f_{c1} \cdot a \cdot B}{2}$, $y_{\text{en}} = \dfrac{2a}{3}$.
3. **Tensão normal na seção paralela à placa (`fig14_base2.bmp` a `fig16_base2.bmp`):**
   $$M_{\text{en1}} = R_{\text{en}}\left(y_{\text{en}} - \frac{L_{\text{en}}}{2}\right), \qquad f_{\text{en1}} = \left|\frac{R_{\text{en}}}{L_{\text{en}} \cdot t_{\text{en}}} + \frac{M_{\text{en1}}}{L_{\text{en}}^2 \cdot t_{\text{en}}}\right| \le \frac{f_{y,\text{en}}}{1{,}10}$$
   *(Achado literal do binário: o denominador do termo de flexão em `fen1` é $L_{\text{en}}^2 \cdot t_{\text{en}}$, sem o fator $6$ de $W = t_{\text{en}} L_{\text{en}}^2 / 6$.)*
4. **Tensão normal na seção perpendicular à placa (`fig17_base2.bmp` a `fig19_base2.bmp`, placa estendida):**
   $$M_{\text{en2}} = R_{\text{en}} \cdot y_{\text{en}}, \qquad W_{\text{en}} = \frac{t_{\text{en}} \cdot H_{\text{en}}^2}{6}, \qquad f_{\text{en2}} = \left|\frac{M_{\text{en2}}}{W_{\text{en}}}\right| \le \frac{f_{y,\text{en}}}{1{,}10}$$
5. **Tensão cisalhante no enrijecedor (`fig20_base2.bmp` a `fig23_base2.bmp`):**
   $$f_v = \left|\frac{1{,}5 \cdot R_{\text{en}}}{t_{\text{en}} \cdot H_{\text{en}}}\right| \le \frac{0{,}60 \cdot f_{y,\text{en}}}{1{,}10}$$
6. **Soldas dos enrijecedores** (2 filetes de altura $H_{\text{en}}$ e perna $b_w$, `fig24_base2.bmp` a `fig29_base2.bmp`):
   $$A_{w,\text{en}} = \frac{2 \cdot H_{\text{en}} \cdot b_w}{\sqrt{2}}, \qquad W_{w,\text{en}} = \frac{H_{\text{en}}^2}{3} \cdot \frac{b_w}{\sqrt{2}}$$
   $$f_r = \sqrt{\left(\frac{R_{\text{en}}}{A_{w,\text{en}}}\right)^2 + \left(\frac{M_{\text{en2}}}{W_{w,\text{en}}}\right)^2} \le \min\!\left(\frac{0{,}60 \cdot f_{y,\text{en}} \cdot \sqrt{2}}{1{,}10},\;\; \frac{0{,}60 \cdot f_w}{1{,}35}\right)$$

#### Etapa 5 — Verificação dos Chumbadores e Solda Coluna–Placa de Base
1. **Chumbadores:** tração ($T_o \le F_{Rd,t}$), cisalhamento ($V_o \le F_{Rd,s}$) e interação (§2.3), mais cone AISC-LRFD (§2.2) se selecionado.
2. **Solda coluna–placa de base:**
   - **Com flexão na solda (`fig01_ENG_SOLD.bmp` a `fig07_ENG_SOLD.bmp`, sub-rotina `0x241af0`):**
     Propriedades unitárias do contorno de solda $A$ ($\text{cm}^2/\text{cm}$) e $W$ ($\text{cm}^3/\text{cm}$) conforme o perfil (ex.: perfil I/H: $W = b_f(d - t_f) + (d - t_f)^2/3$; tubo retangular: $A = 2(b_f + d)$, $W = b_f d + d^2/3$):
     $$f_b = \frac{M_{Sd}}{W}, \qquad f_v = \frac{V_{Sd}}{A}, \qquad f_r = \sqrt{f_b^2 + 3 \cdot f_v^2}$$
     $$f_{MB} = \frac{0{,}60 \cdot b_{ww} \cdot f_{y,\text{col}}}{1{,}10}, \qquad f_{MS} = \frac{0{,}60 \cdot (b_{ww}/\sqrt{2}) \cdot f_w}{1{,}35}, \qquad f_{Rd} = \min(f_{MB},\; f_{MS}) \ge f_r$$
   - **Ramo totalmente comprimido (somente cisalhamento):**
     $$F_{Rd,w} = \min\!\left(\frac{0{,}60 \cdot A_w \cdot \sqrt{2} \cdot f_{y,\text{col}}}{1{,}10},\;\; \frac{0{,}60 \cdot A_w \cdot f_w}{1{,}35}\right) \ge V_{Sd}$$

---

## 5. Tipo 3 — Base de Pilar Engastada (`Tfbeng`)

### 5.1. Escopo e Seleção Automática do Método de Cálculo

A **Base Engastada** (`Tfbeng`) não possui chapas de enrijecimento, suporta $n_{\text{ch}} \in \{4, 6, 8\}$ chumbadores (com ou sem chumbadores internos `cbx_ci`), e **seleciona automaticamente o método de cálculo da placa de base conforme o tipo de perfil do pilar (`m_1560`)**:

| Tipo de Perfil do Pilar | Código `m_1560` | Geometria da Placa | Método de Cálculo Aplicado |
|---|---|---|---|
| **Perfis I / H** (W, PS, CS, VS, VSE, CVS) | Outros (`0x28..0x2d`) | Retangular ($H \times B$) | **Método B — Elástico / Razão Modular** (equação cúbica) + verificação local da coluna (mesa e alma com recorte $R$) |
| **Perfil Caixa** (2U) | `0x6` | Retangular ($H \times B$) | **Método B — Elástico / Razão Modular** (equação cúbica) |
| **Tubo Retangular / Quadrado** | `0x7` | Retangular ($H \times B$) | **Método A — Bloco Plástico / Uniforme** (6 casos `C1–C3`, `T1–T3`) |
| **Tubo Circular** | `0x12` (18) | **Circular ($D_a$)** ou **Retangular ($H \times B$)** | **Método A — Bloco Plástico / Uniforme** (6 casos `C1–C3`, `T1–T3`) + verificação circular de concreto (`fig01_BRED.bmp`..`fig05_BRED.bmp`) |

---

### 5.2. Método A — Bloco de Tensões Uniforme / Plástico (`m_1560 = 7` e `18`)

Baseado na metodologia do **AISC Design Guide 1 / NBR 8800** (`beng_*.bmp`):

#### 5.2.1. Resistência do Concreto ($\sigma_{c,Rd}$) e Balanços ($m, n, l_x, l_y$)
- **Tubo Retangular (`m_1560 = 7`):**
  $$A_1 = H \cdot B, \quad A_2 = H_c \cdot B_c, \qquad \sigma_{c,Rd} = \min\!\left(\frac{0{,}70 \cdot f_{ck}}{1{,}96}\sqrt{\frac{A_2}{A_1}},\;\; f_{ck}\right)$$
  *(Nota: em ramos internos de espessura da placa, o código avalia $\sigma_{c,Rd} = \min\!\left(\frac{0{,}70 f_{ck}}{1{,}40}\sqrt{A_2/A_1},\; 1{,}4 f_{ck}\right)$ ou teto $0{,}98 f_{ck}$.)*
  $$l_x = B, \qquad l_y = H, \qquad m = \frac{H - 0{,}95\,d}{2}, \qquad n = \frac{B - 0{,}95\,b_f}{2}$$

- **Tubo Circular (`m_1560 = 18`):**
  - Verificação preliminar circular (`fig01_BRED.bmp` a `fig05_BRED.bmp`):
    $$A_1 = \frac{\pi D_a^2}{4}, \quad A_2 = \frac{\pi D_c^2}{4}, \qquad \sigma_{Rdc} = \min\!\left(\frac{f_{ck}}{1{,}4 \cdot 1{,}4}\sqrt{\frac{A_2}{A_1}},\;\; f_{ck}\right) \ge f_c = \frac{N_{Sd}}{\pi D_a^2 / 4}$$
  - **Placa Circular (`RadioButton3`):** quadrado equivalente de lado $0{,}9\,D_a$:
    $$l_x = l_y = 0{,}9 \cdot D_a, \qquad m = n = \frac{0{,}9 \cdot D_a - 0{,}8 \cdot d}{2}, \qquad m_{\text{eq}} = \frac{D_a - 0{,}8 \cdot d}{2}$$
  - **Placa Retangular (`RadioButton4`):**
    $$l_x = B, \qquad l_y = H, \qquad m = \frac{H - 0{,}8 \cdot d}{2}, \qquad n = \frac{B - 0{,}8 \cdot d}{2}, \qquad m_{\text{eq}} = m$$

#### 5.2.2. Os 6 Regimes de Excentricidade ($e = M_{Sd}/N_{Sd}$)
Definem-se $x = \dfrac{H}{2} - a$ (ou $\frac{l_x}{2} - a$), $f_{yd} = \dfrac{f_{y,\text{pl}}}{1{,}10}$ e a excentricidade limite:
$$e_{\lim} = \frac{1}{2}\left(l_x - \frac{N_{Sd}}{\sigma_{c,Rd} \cdot l_y}\right)$$

| Caso | Regime | Comprimento Comprimido $l_c$ / Tensão $\sigma_{c,Sd}$ | Tração nos Chumbadores $F_{t,Sd}$ | Espessura Mínima da Placa $t_{p,\min}$ |
|---|---|---|---|---|
| **C1** | Compressão pura ($e \approx 0$) | $\sigma_{c,Sd} = \dfrac{N_{Sd}}{l_x \cdot l_y}$ | $0$ | $l_{\max} = \max(m, n)$; $\; t_{p,\min} = l_{\max}\sqrt{\dfrac{2 \sigma_{c,Sd}}{f_{yd}}}$ |
| **C2** | Compressão, pequena excentr. ($0 < e \le e_{\lim}$) | $l_c = l_x - 2e$; $\; \sigma_{c,Sd} = \dfrac{N_{Sd}}{l_y \cdot l_c}$ | $0$ | $p = \sqrt{l_c(2m - l_c)}$ (se $l_c < m$, senão $m$); $\; l_{\max} = \max(p, n)$; $\; t_{p,\min} = l_{\max}\sqrt{\dfrac{2 \sigma_{c,Sd}}{f_{yd}}}$ |
| **C3** | Compressão, grande excentr. ($e > e_{\lim}$) | $l_c = \left(x + \dfrac{l_x}{2}\right) - \sqrt{\left(x + \dfrac{l_x}{2}\right)^2 - \dfrac{2 N_{Sd}(e+x)}{\sigma_{c,Rd} \cdot l_y}}$ | $F_{t,Sd} = 2 \cdot \dfrac{\sigma_{c,Rd} \cdot l_c \cdot l_y - N_{Sd}}{n_b}$ | $t_{p,\min 1} = l_{\max}\sqrt{\dfrac{2 \sigma_{c,Rd}}{f_{yd}}}$; $\; t_{p,\min 2} = \sqrt{\dfrac{2 n_{b,\text{eq}} F_{t,Sd} (m_{\text{eq}} - a)}{l_{y,\text{eq}} \cdot f_{yd}}}$; $\; t_{p,\min} = \max(t_{p,\min 1}, t_{p,\min 2})$ |
| **T1** | Tração pura ($e \approx 0$) | — | $F_{t,Sd} = \dfrac{N_{Sd}}{n_b}$ | $t_{p,\min} = \sqrt{\dfrac{2 n_b F_{t,Sd} (m_{\text{eq}} - a)}{l_{y,\text{eq}} \cdot f_{yd}}}$ |
| **T2** | Tração, pequena excentr. ($0 < e \le x$) | — | $F_{t,Sd} = \dfrac{N_{Sd}}{n_b} + \dfrac{M_{Sd}}{x \cdot n_b}$ | $t_{p,\min} = \sqrt{\dfrac{2 n_b F_{t,Sd} (m - a)}{l_y \cdot f_{yd}}}$ |
| **T3** | Tração, grande excentr. ($e > x$) | $l_c = \left(x + \dfrac{l_x}{2}\right) - \sqrt{\left(x + \dfrac{l_x}{2}\right)^2 - \dfrac{2 N_{Sd}(e-x)}{\sigma_{c,Rd} \cdot l_y}}$ | $F_{t,Sd} = 2 \cdot \dfrac{\sigma_{c,Rd} \cdot l_c \cdot l_y + N_{Sd}}{n_b}$ | $t_{p,\min 1} = l_{\max}\sqrt{\dfrac{2 \sigma_{c,Rd}}{f_{yd}}}$; $\; t_{p,\min 2} = \sqrt{\dfrac{2 n_b F_{t,Sd} (m - a)}{l_y \cdot f_{yd}}}$; $\; t_{p,\min} = \max(t_{p,\min 1}, t_{p,\min 2})$ |

*(Em base circular com $n_{\text{ch}}$ chumbadores dispostos em anel, $n_{b,\text{eq}}$ e $l_{y,\text{eq}}$ ajustam a parcela de chumbadores efetivamente tracionados e a largura equivalente da placa circular.)*

---

### 5.3. Método B — Teoria Elástica / Razão Modular (`Perfis I/H` e `Caixa`)

1. **Parâmetros iniciais:**
   $$E_c = 1560 \sqrt{\frac{f_{ck,\text{kgf/cm}^2}}{100}} \cdot 100, \qquad n = \frac{2\,050\,000}{E_c}$$
   $$\sigma_{c,Rd} = \min\!\left(\frac{0{,}70 \cdot f_{ck} \cdot \sqrt{2}}{1{,}35},\;\; 0{,}70 \cdot 1{,}4 \cdot f_{ck}\right) \quad (\texttt{fig1\_base1.bmp})$$
   $$m = H - a, \qquad A_s = \frac{n_{\text{ch}}}{2} \cdot \frac{\pi d_{\text{ch}}^2}{4}, \qquad \mu = \frac{A_s}{B \cdot m}$$

2. **Compressão + Momento (`cbx_com`):** $\rho = \dfrac{1}{m}\left(\dfrac{M_{Sd}}{N_{Sd}} - \dfrac{H}{2}\right)$.
   - **$\rho \le -\tfrac{1}{3}$ (Totalmente Comprimida):**
     $$f_{c1} = \frac{N_{Sd}}{B H} + \frac{6 M_{Sd}}{B H^2} \le \sigma_{c,Rd}, \qquad l_1 = b + a + \frac{t_f}{2}$$
     $$f_{c2} = \frac{N_{Sd}}{B H} + \frac{6 M_{Sd}}{B H^2}\left(1 - \frac{2 l_1}{H}\right), \qquad M_o = \frac{(f_{c2} + 2 f_{c1}) \cdot l_1^2}{6}, \qquad t_{p,\min} = \sqrt{\frac{16 \cdot M_o}{3 \cdot f_{y,\text{pl}}}}$$
   - **$\rho > -\tfrac{1}{3}$ (Parcialmente Comprimida):**
     - Equação cúbica: $k^3 + 3\rho\,k^2 + 6 n \mu (1 + \rho)\,k - 6 n \mu (1 + \rho) = 0$; $\;\text{LN} = k \cdot m$.
     - $f_{c1} = \dfrac{6 N_{Sd}(1 + \rho)}{\text{LN} \cdot B \cdot (3 - k)} \le \sigma_{c,Rd}$, $\; T = N_{Sd}\dfrac{3\rho + k}{3 - k}$, $\; T_o = \dfrac{T}{n_{\text{ch}}/2}$.
     - Zona comprimida: $l_1 = b + a + \dfrac{t_f}{2}$, $\; f_{c2} = f_{c1}\left(1 - \dfrac{l_1}{\text{LN}}\right)$, $\; M_o = \dfrac{(f_{c2} + 2 f_{c1})\,l_1^2}{6}$, $\; t_{p,\min 1} = \sqrt{\dfrac{16 M_o}{3 f_{y,\text{pl}}}}$.
     - Zona tracionada: $M_p = T_o\left(b + \dfrac{t_f}{2}\right)$, $\; L = \min\!\left(2b + d_{\text{ch}},\; c + b + \frac{d_{\text{ch}}}{2},\; c + \frac{s}{2},\; b + \frac{d_{\text{ch}}}{2} + \frac{s}{2},\; s\right)$, $\; t_{p,\min 2} = \sqrt{\dfrac{16 M_p}{3 L f_{y,\text{pl}}}}$.
     - $t_{p,\min} = \max(t_{p,\min 1},\; t_{p,\min 2}) \le t_p$.

3. **Tração + Momento (`cbx_tra`):** $Z = \dfrac{M_{Sd}}{N_{Sd}} - \dfrac{H}{2} + b$.
   - **$Z > 0$ (Com compressão no concreto):** $\rho = \dfrac{1}{m}\left(\dfrac{M_{Sd}}{N_{Sd}} + \dfrac{H}{2}\right)$; cúbica $k^3 - 3\rho k^2 + 6 n \mu (1-\rho) k - 6 n \mu (1-\rho) = 0$; $f_{c1} = \dfrac{6 N_{Sd}(\rho - 1)}{\text{LN}\cdot B (3 - k)}$; $T = N_{Sd}\dfrac{3\rho - k}{3 - k}$; $t_{p,\min} = \max(t_{p,\min 1}, t_{p,\min 2})$.
   - **$Z \le 0$ (Sem compressão no concreto):** $T = \dfrac{N_{Sd}}{2} + \dfrac{M_{Sd}}{H - 2a}$; verifica apenas $t_{p,\min} = t_{p,\min 2}$.

---

### 5.4. Verificação Local do Pilar (Mesa, Alma com Recorte $R$) e Solda Pilar–Placa

1. **Verificação da mesa do pilar (Perfis I/H):**
   - Força na mesa: $F_f = \dfrac{M_{Sd}}{d - t_f} \pm \dfrac{N_{Sd}}{2}$; tensão $\sigma_f = \dfrac{|F_f|}{b_f t_f} \le \dfrac{Q_s \cdot f_{y,\text{pilar}}}{1{,}10}$, com fator de flambagem local $Q_s = 1{,}42 - 0{,}76\frac{b_f}{2t_f}\sqrt{f_y/E}$ para $\frac{b_f}{2t_f} > 0{,}55\sqrt{E/f_y}$ (e redução quadrática acima de $1{,}02\sqrt{E/f_y}$).
2. **Verificação da alma com recorte $R$ (`Edit40`):**
   $$h_w = (d - 2 t_f) - 2 R, \qquad A_w = h_w \cdot t_w, \qquad \tau_w = \frac{V_{Sd}}{A_w} \le \tau_{Rd}$$
   Com $k_v = 5{,}34$, $\lambda = \dfrac{d - 2t_f}{t_w}$, $\lambda_p = 1{,}08\sqrt{\dfrac{k_v E}{f_y}}$, $\lambda_r = 1{,}40\sqrt{\dfrac{k_v E}{f_y}}$:
   $$\tau_{Rd} = \begin{cases} \dfrac{0{,}60 f_y}{1{,}10} & \lambda \le \lambda_p \\[8pt] \dfrac{0{,}60 f_y}{1{,}10}\dfrac{\lambda_p}{\lambda} & \lambda_p < \lambda \le \lambda_r \\[8pt] \dfrac{0{,}60 \cdot 1{,}28 f_y}{1{,}10}\left(\dfrac{\lambda_p}{\lambda}\right)^2 & \lambda > \lambda_r \end{cases}$$
3. **Solda pilar–placa de base (`fig01_ENG_SOLD.bmp` a `fig07_ENG_SOLD.bmp`, sub-rotina `0x170600`):**
   - Propriedades unitárias $A$ e $W$:
     - Tubo Retangular (`0x7`): $A = 2(b_f + d)$, $W = b_f d + d^2/3$
     - Tubo Circular (`0x12`): $A = \pi d$, $W = \pi d^2 / 4$
     - Caixa (`0x6`): $A = 2(h_{\text{eff}} + b_{\text{eff}})$, $W = b_{\text{eff}} h_{\text{eff}} + h_{\text{eff}}^2/3$
     - Perfil I/H: $h_1 = d - t_f$; $A = 2 h_1 + 4 b_f$ (ou $2 h_1 + 2 b_f$), $W = b_f h_1 + h_1^2/3$ (ou $2 b_f h_1 + h_1^2/3$).
   - Tensões e critério de von Mises:
     $$f_b = \frac{M_{Sd}}{W}, \qquad f_v = \frac{V_{Sd}}{A}, \qquad f_r = \sqrt{f_b^2 + 3 f_v^2}$$
     $$f_{MB} = \frac{0{,}60 \cdot b_w \cdot f_{y,\text{MB}}}{1{,}10}, \qquad f_{MS} = \frac{0{,}60 \cdot (b_w/\sqrt{2}) \cdot f_w}{1{,}35}, \qquad f_r \le \min(f_{MB},\; f_{MS})$$

---

## 6. Quadro Comparativo Consolidado e Particularidades do Binário

| Aspecto | Base Flexível-Articulada | Base Rígida c/ Enrijecedores | Base Engastada |
|---|---|---|---|
| **Teoria de tensões no concreto** | Uniforme ($N_{Sd}/(H B)$) | Elástica / Razão modular (cúbica) | **Híbrida:** Elástica (I/H, Caixa) ou Bloco Plástico C1–C3/T1–T3 (Tubos Ret. e Circ.) |
| **$\sigma_{c,Rd}$ da placa** | $\frac{0{,}70 f_{ck}}{1{,}96}\sqrt{\frac{A_2}{A_1}} \le f_{ck}$ | $\frac{0{,}70 f_{ck}}{1{,}96}\sqrt{\frac{A_2}{A_1}} \le f_{ck}$ | $\frac{0{,}70 f_{ck}\sqrt{2}}{1{,}35} \le 0{,}98 f_{ck}$ (I/H); $\frac{f_{ck}}{1{,}96}\sqrt{\frac{A_2}{A_1}} \le f_{ck}$ (Circular) |
| **Flexão da placa (compressão)** | Balanços $m, n, n'$ ($t_{p,\min} = 1{,}49 z\sqrt{f_c/f_y}$) | 4 setores logísticos ($\beta_1..\beta_4$) ou fator $C(r)$ (não estendida); $\sqrt{16 M_o/(3 f_y)}$ | $\sqrt{16 M_o/(3 f_y)}$ (Elástico) ou $l_{\max}\sqrt{2\sigma_c/f_{yd}}$ (Plástico) |
| **Flexão da placa (tração)** | Tabela $K_m(c/a)$ com $M_d = T_o K_m$ | $\sqrt{16 M_p/(3 L f_y)}$ | $\sqrt{16 M_p/(3 L f_y)}$ (Elástico) ou $\sqrt{2 n_b F_{t,Sd}(m-a)/(l_y f_{yd})}$ (Plástico) |
| **Chumbadores** | 2 fixos; NBR 6118 ou AISC-LRFD | 4, 6, 8, 10 (c/ ou s/ internos) | 4, 6, 8 (c/ ou s/ internos) |
| **Barra de cisalhamento** | Sim (opcional) | Não | Não |
| **Enrijecedores** | Não | Sim ($f_{\text{en1}}, f_{\text{en2}}, f_v, \lambda_{\text{en}}$, soldas) | Não |
| **Solda pilar–placa** | Apenas cisalhamento ($F_{Rd,w} \ge V_{Sd}$) | Flexão + cortante ($\sqrt{f_b^2 + 3 f_v^2}$) ou cortante puro | Flexão + cortante ($\sqrt{f_b^2 + 3 f_v^2}$) |

### Particularidades de Implementação Observadas no Binário do mCalcLIG 6.0
1. **Cone de arrancamento AISC-LRFD:** A fórmula implementada em todos os três módulos é $R_{\text{cone}} = 0{,}055 \cdot A_{\text{cone}} \cdot f_{ck}$ (linear em $f_{ck}$).
2. **Tensão `fen1` na base do enrijecedor (`Tfbrig`):** O termo de flexão divide $M_{\text{en1}}$ por $L_{\text{en}}^2 t_{\text{en}}$ (sem o fator $6$ do módulo elástico $W = t_{\text{en}} L_{\text{en}}^2 / 6$).
3. **Parâmetro $Z$ na tração com momento (`Tfbrig` e `Tfbeng`):** Calcula $Z = M_{Sd}/N_{Sd} - H/2 + b$ (usando a distância chumbador–mesa $b$ em vez de $a$).
4. **Espessura de placa com $16/3$:** As fórmulas $t_{p,\min} = \sqrt{16 M_o / (3 f_y)}$ derivam do critério clássico de tensão admissível $0{,}75 f_y$ ($M = \frac{t^2}{4} \cdot 0{,}75 f_y \Rightarrow t = \sqrt{16 M / (3 f_y)}$), preservado nos módulos elásticos, enquanto os módulos plásticos (Base Flexível e Base Engastada Tubular) usam o critério de estados limites últimos com $\gamma_{a1} = 1{,}10$ ($1{,}49 = \sqrt{2 \cdot 1{,}10}$).
