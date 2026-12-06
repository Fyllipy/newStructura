# Formulações e Marchas de Cálculo de Todas as Ligações do mCalcLIG 6.0
>
> Para o detalhamento exaustivo das placas de base e chumbadores (incluindo tabelas de interpolação, setores logísticos, equações cúbicas e cones de arrancamento), consulte também [MCALCLIG_PLACAS_DE_BASE_E_CHUMBADORES.md](./MCALCLIG_PLACAS_DE_BASE_E_CHUMBADORES.md).

---

## 1. Arquitetura Geral, Sistema de Unidades e Normas Adotadas

O **mCalcLIG 6.0** reúne **29 módulos de cálculo estrutural** (com mais de 45 sub-variantes geométricas e normativas), divididos em **3 Bases de Pilar**, **7 Emendas** e **19 Ligações** (sendo 25 presentes na DLL 64-bit `ST_mCalcLIG3D64.dll` e 4 exclusivos do executável 32-bit `mCalcLIG.exe`, além de 2 novos módulos AISC introduzidos na versão 6.0: `Tlfep` e `Tlext`).

### 1.1. Convenções Gerais do Motor de Cálculo
- **Unidades internas:** comprimentos em $\text{cm}$, forças em $\text{kgf}$, momentos em $\text{kgf}\cdot\text{cm}$, tensões em $\text{kgf/cm}^2$ ($1\text{ MPa} = 10\text{ kgf/cm}^2$, $1\text{ cm} = 10\text{ mm}$).
- **Módulo de elasticidade do aço:** $E = 2\,050\,000\text{ kgf/cm}^2$ ($205\,000\text{ MPa}$).
- **Coeficientes de ponderação típicos:**
  - **ABNT NBR 8800 (1986 / 2008 / 2024):** $\gamma_{a1} = 1{,}10$ (escoamento), $\gamma_{a2} = 1{,}35$ (ruptura, parafusos e metal de solda), $\gamma_c = 1{,}40$, $\gamma_n = 1{,}40$, $\gamma_s = 1{,}15$, atrito $\gamma = 1{,}20$ ou fator $1{,}13\,\mu\,T_b\,N_s$. Solicitação mínima de **$45\text{ kN}$** quando a opção NBR 8800:2024 está ativa.
  - **ABNT NBR 14762 (Perfis Formados a Frio):** $\gamma_{a1} = 1{,}10$, $\gamma_{a2} = 1{,}35$ (chapa), $\gamma_b = 1{,}55$ (alta resistência) ou $1{,}65$ (comuns/A307/4.6), $\gamma_w = 1{,}65$ ou $1{,}80$ (soldas em chapa fina).
  - **AISC/LRFD (DG4 / DG16):** $\phi = 0{,}75$ (parafusos, ruptura, soldas), $\phi_b = 0{,}90$ (flexão/escoamento de chapas), $\gamma_r = 1{,}25$.
  - **CIDECT / Eurocode 3-1-8 / ABNT NBR 16239:** ligações tubulares (CHS, SHS, RHS).
- **Folgas de furos padrão:**
  - NBR 8800: $d_f = d_b + 0{,}15\text{ cm}$ ($1{,}5\text{ mm}$) para pressão de contato/rasgamento; $d_f' = d_b + 0{,}35\text{ cm}$ ($3{,}5\text{ mm}$) em seção líquida de tração de perfis/talas.
  - NBR 14762: $d_f = d_b + 0{,}08\text{ cm}$ ($d_b < 12{,}5\text{ mm}$) ou $d_b + 0{,}15\text{ cm}$ ($d_b \ge 12{,}5\text{ mm}$).

### 1.2. Catálogo Completo dos 29 Módulos do mCalcLIG 6.0

| # | Grupo | Nome no mCalcLIG 6.0 | Classe / Unit | Normas | Binário |
|---|---|---|---|---|---|
| 1 | Bases | Base Flexível-Articulada | `TFrm_BaseFlexArtic` | NBR 8800 / NBR 6118 / AISC | 64 & 32 |
| 2 | Bases | Base Rígida com Chapas de Enrijecimento | `Tfbrig` | NBR 8800 / NBR 6118 / AISC | 64 & 32 |
| 3 | Bases | Base Engastada | `Tfbeng` | NBR 8800 / NBR 6118 / AISC DG1 | 64 & 32 |
| 4 | Emendas | Emenda Viga-Viga entre Perfis U | `Tfemuu` | NBR 8800 / NBR 14762 | 64 & 32 |
| 5 | Emendas | Emenda de Perfis à Tração | `Tfemt` | NBR 8800 / NBR 14762 | 64 & 32 |
| 6 | Emendas | Emenda entre Perfis I | `Tfemvv` | NBR 8800 | 64 & 32 |
| 7 | Emendas | Emenda de Cantoneiras | `TfemCC` | NBR 8800 / NBR 14762 | 64 & 32 |
| 8 | Emendas | Emenda Tubo-Chapa | `Tfemtc` | NBR 14762 | 64 & 32 |
| 9 | Emendas | Emenda Viga-Viga entre Perfis I com Chapa de Topo | `Tfemvvct` | NBR 8800 / Krishnamurthy | 64 & 32 |
| 10 | Emendas | Emenda de Pilares | `Tfemp` | NBR 8800 | 64 & 32 |
| 11 | Ligações | Ligação de Nós de Treliça Soldada | `Tflig11` | NBR 8800 / NBR 14762 | 64 & 32 |
| 12 | Ligações | Ligação Parafusada de Nós de Treliça | `Tflig41` | NBR 8800 / NBR 14762 | 64 & 32 |
| 13 | Ligações | Ligação Viga-Viga ou Viga-Pilar com Simples Tala de Alma | `Tflig3` | NBR 8800 | 64 & 32 |
| 14 | Ligações | Ligação Viga-Viga com Dupla Tala de Alma | `Tflig5vv` | NBR 8800 | 64 & 32 |
| 15 | Ligações | Ligação Viga-Pilar com Dupla Tala de Alma | `Tflig5` | NBR 8800 | 64 & 32 |
| 16 | Ligações | Ligação Viga-Pilar Flexível com Chapa de Extremidade | `Tlfce` | NBR 8800 | 64 & 32 |
| 17 | Ligações | Ligação Viga-Pilar ou Viga-Viga Flexível c/ Cantoneiras de Abas Iguais/Desiguais | `TfLigFlexCantDesiguais` | NBR 8800 | 64 & 32 |
| 18 | Ligações | Ligação Viga-Pilar com Chapa de Topo | `Tflig7` | NBR 8800 / Krishnamurthy | 64 & 32 |
| 19 | Ligações | Ligação Viga-Pilar Rígida com Chapa de Topo | `Tfvprig` | NBR 8800 / Krishnamurthy | 64 & 32 |
| 20 | Ligações | Ligação Viga-Pilar Soldada | `Tlvps` | NBR 8800:2008 | 64 & 32 |
| 21 | Ligações | Ligação Viga-Pilar Rígida com Simples Tala de Alma | `Tligvprst` | NBR 8800:2008 | 64 & 32 |
| 22 | Ligações | Ligação Viga-Pilar Rígida com Dupla Tala de Alma | `Tligvprdt` | NBR 8800:2008 | 64 & 32 |
| 23 | Ligações | Reticulada Tubular (6 tipos de nós) | `Tflignt` | CIDECT / EC3 / NBR 16239 | 64 & 32 |
| 24 | Ligações | Ligação End Plate - AISC (Flush) *(v6.0)* | `Tlfep` | AISC/LRFD DG16 | 64 & 32 |
| 25 | Ligações | Ligação End Plate Extended - AISC *(v6.0)* | `Tlext` | AISC/LRFD DG4 / DG16 | 64 & 32 |
| 26 | Ligações | Ligações Para Vigas Mistas (5 variantes + 4 conectores) | `F_ligt` | NBR 8800:2024 (Anexo O) | 32-bit |
| 27 | Ligações | Ligação Viga-Pilar Flangeada Fora do Nó | `F_ligvpemcht` | NBR 8800:2024 | 32-bit |
| 28 | Ligações | Ligação Viga-Pilar com Talas Fora do Nó | `F_ligvpemt` | NBR 8800:2024 | 32-bit |
| 29 | Ligações | Ligação Viga-Pilar Rígida com Perfis T e Cantoneiras | `F_lvpt` | NBR 8800:2024 | 32-bit |

---

## 2. Bases de Pilar (Módulos 1 a 3 — Resumo Estruturado)

> **Detalhamento completo em:** [MCALCLIG_PLACAS_DE_BASE_E_CHUMBADORES.md](./MCALCLIG_PLACAS_DE_BASE_E_CHUMBADORES.md).

### Módulo 1 — Base Flexível-Articulada (`TFrm_BaseFlexArtic`)
- **Escopo:** $N_{Sd}$ (compressão ou tração) + $V_{Sd}$, 2 chumbadores, perfis I/H, Caixa FF e Tubo Retangular; barra de cisalhamento opcional.
- **Marcha de cálculo:**
  1. Ancoragem dos chumbadores: NBR 6118 ($\ell_b = \frac{\phi f_{yd}}{4 f_{bd}}$) ou AISC-LRFD ($L_{c,\min}=12 d_{\text{ch}}$, cone isolado/sobreposto com $R_{\text{cone}} = 0{,}055 A_{\text{cone}} f_{ck}$).
  2. Barra de cisalhamento (se ativa): pressão no concreto ($P_d = \frac{V_{Sd}}{B(h-t_a)} \le \frac{0{,}70 f_{ck}}{1{,}40}\sqrt{A_2/A_1}$), corte ($F_v = \frac{V_{Sd}}{t_b B} \le \frac{0{,}60 f_y}{1{,}10}$), flexão ($M_d = V_{Sd}\frac{h+t_a}{2} \le \min(\frac{f_y B t_b^2/4}{1{,}10}, \frac{1{,}25 f_y B t_b^2/6}{1{,}10})$), soldas ($A_w = \frac{2 b_{wb} B}{\sqrt{2}}$, $Z = \frac{B b_{wb} t_b}{\sqrt{2}}$, $f_r \le \min(\frac{0{,}6 f_w}{1{,}35}, \frac{0{,}6 f_y\sqrt{2}}{1{,}10})$).
  3. Compressão: concreto $f_c = \frac{N_{Sd}}{HB} \le \min(\frac{0{,}70 f_{ck}}{1{,}96}\sqrt{A_2/A_1}, f_{ck})$; balanços $m = \frac{H-0{,}95 d}{2}$, $n = \frac{B-0{,}80 b_f}{2}$, $n' = \frac{\sqrt{d b_f}}{4}$, $z = \max(m,n,n')$; espessura $t_{p,\min} = 1{,}49 z\sqrt{f_c/f_y}$.
  4. Tração: $T_o = N_{Sd}/2$, $M_d = T_o K_m(c/a)$ (tabela interpolada $0{,}25\to 0{,}332$, $0{,}50\to 0{,}370$, $0{,}75\to 0{,}428$, $1{,}00\to 0{,}509$) $\le \min(Z_p, 1{,}25 W)f_y/1{,}10$.
  5. Chumbadores ($F_{Rd,s} = \frac{0{,}4 A_{\text{ch}} f_u}{1{,}35}$, $F_{Rd,t} = \frac{0{,}75 A_{\text{ch}} f_u}{1{,}35}$, interação $T_o \le \frac{A_{\text{ch}} f_u}{1{,}35} - 1{,}9 V_o$) e solda pilar–placa ($F_{Rd,w} \ge V_{Sd}$).

### Módulo 2 — Base Rígida com Chapas de Enrijecimento (`Tfbrig`)
- **Escopo:** $N_{Sd}$ (compressão/tração) + $M_{Sd}$ + $V_{Sd}$, 4/6/8/10 chumbadores (c/ ou s/ internos), placa estendida ou não estendida, perfis I/H, Caixa, Tubo Retangular e perfis duplos.
- **Marcha de cálculo:**
  1. Ancoragem (NBR 6118 ou AISC-LRFD) e esmagamento do concreto ($\sigma_{c,Rd} = \min(\frac{0{,}7 f_{ck}}{1{,}96}\sqrt{A_2/A_1}, f_{ck})$).
  2. Teoria elástica ($E_c = 1560\sqrt{f_{ck}/100}\cdot 100$, $n = 2\,050\,000/E_c$): $\rho = \frac{1}{m}(\frac{M_{Sd}}{N_{Sd}} \mp \frac{H}{2})$, equação cúbica $k^3 \pm 3\rho k^2 + 6 n \mu(1 \pm \rho)k - 6 n \mu(1 \pm \rho) = 0$, $\text{LN} = k m$, $f_{c1}$, $f_{c0}$, $T_o$.
  3. Placa de base: 4 setores logísticos ($\beta_1..\beta_4$, troca em $\alpha_i = 1{,}0$) para placa estendida, ou fator $C(r)$ para não estendida; $t_{p,\min 1} = \sqrt{\frac{16 M_o}{3 f_y}}$ e $t_{p,\min 2} = \sqrt{\frac{16 M_p}{3 L f_y}}$.
  4. Enrijecedores: esbeltez $\lambda_{\text{en}}$, $R_{\text{en}}, y_{\text{en}}$, tensões $f_{\text{en1}}, f_{\text{en2}}, f_v$ e soldas dos enrijecedores.
  5. Chumbadores e soldas coluna–placa ($f_r = \sqrt{f_b^2 + 3 f_v^2} \le \min(f_{MB}, f_{MS})$).

### Módulo 3 — Base Engastada (`Tfbeng`)
- **Escopo:** $N_{Sd}$ + $M_{Sd}$ + $V_{Sd}$, 4/6/8 chumbadores, placa retangular ou circular (para tubo circular).
- **Marcha de cálculo:**
  - **Perfis I/H e Caixa:** Método B (Teoria Elástica / Razão Modular idêntica a `Tfbrig`, $\sigma_{c,Rd} = \min(\frac{0{,}7 f_{ck}\sqrt{2}}{1{,}35}, 0{,}98 f_{ck})$, $M_o = \frac{(f_{c2}+2f_{c1})l_1^2}{6}$) + verificação local da mesa ($Q_s$) e alma com recorte $R$ ($k_v = 5{,}34$).
  - **Tubos Retangulares e Circulares:** Método A (Bloco Plástico AISC DG1 — 6 casos `C1, C2, C3, T1, T2, T3`, quadrado equivalente $0{,}9 D_a$ para placa circular, $t_{p,\min 1} = l_{\max}\sqrt{\frac{2\sigma_c}{f_{yd}}}$, $t_{p,\min 2} = \sqrt{\frac{2 n_b F_{t,Sd}(m-a)}{l_y f_{yd}}}$).
  - Chumbadores (ancoragem + tração/corte/interação) e solda pilar–placa ($f_r = \sqrt{f_b^2 + 3 f_v^2}$).

---

## 3. Emendas (Módulos 4 a 10)

### Módulo 4 — Emenda Viga-Viga entre Perfis U (`Tfemuu`)
- **Nome exato:** `EMENDA VIGA-VIGA EM PERFIL U`
- **Sub-variantes:** Perfis U **Laminados** (NBR 8800) ou **Formados a Frio** (NBR 14762); talas simples ou duplas nas mesas e/ou na alma; arranjos de `6, 8, 10, 12, 14` parafusos; rosca inclusa/exclusa; ligação por atrito opcional (laminado).
- **Entradas:** $N_{Sd}$; perfil U ($d, b_f, t_f, t_w, A_g, f_y, f_u$); parafusos ($d_{bm}, d_{bw}, n_b, n_w, f_{ub}$); talas ($t_{tm}, t_{tw}$, espaçamentos $e_m, e_{mv}, s_m, g_m, e_w, e_{wv}, s_w, s_{wv}, g_w$).
- **Marcha de cálculo:**
  1. Verificação de comprimento de aperto e **ligação longa** (se exceder o limite, majora $N_{Sd}^* = 1{,}25 N_{Sd}$).
  2. **Distribuição por rigidez axial:** $A_{tot} = A_{tm} + A_{tw} + A_g$; $F_{p,m} = \frac{(A_m + A_{tm})/A_{tot}}{n_b} N_{Sd}^*$ e $F_{p,w} = \frac{(A_w + A_{tw})/A_{tot}}{n_w} N_{Sd}^*$.
  3. **Ramo Laminado (NBR 8800)** (mesas e alma, $d_f = d_b + 0{,}15$):
     - Cisalhamento nos parafusos: $F_{v,Rd} = \frac{PC\cdot(0{,}4\text{ ou }0{,}5)A_b f_{ub}}{1{,}35} \ge F_p$.
     - Atrito (opcional): $R_n = 1{,}13\,\mu\,T_b\,PC \ge F_p/1{,}4$ e corte característico $PC\,A_b f_{vp} \ge F_p$.
     - Rasgamento / pressão de contato ($l_c = e - d_f/2$ e $s - d_f$): $PC\cdot\min(\frac{1{,}5 l_c t f_u}{1{,}35}, \frac{k d_b t f_u}{1{,}35}) \ge F_p$.
     - Cisalhamento nas talas: bruto $\le \frac{0{,}6 f_y}{1{,}10}$ e líquido ($A_{nt} = A_t - 2 d_f t_t$) $\le \frac{0{,}6 f_u}{1{,}35}$.
     - Tração nas talas ($C_t = 1$, $d_f' = d_b + 0{,}35$) e no perfil U ($C_t = 1 - e_c/l_c$, verificando linha reta e zigue-zague $+ s^2/(4g)$): $N_{t,Rd} = \min(\frac{A f_y}{1{,}10}, \frac{C_t A_n f_u}{1{,}35}) \ge N$.
  4. **Ramo Formado a Frio (NBR 14762):** rasgamento $\frac{PC\,t_t\,e\,f_u}{1{,}35} \ge F_p$; pressão de contato $\frac{PC\cdot 2{,}4 d_b t_t f_u}{1{,}35} \ge F_p$; corte no parafuso $\frac{PC\cdot(0{,}45\text{ ou }0{,}60)A_b f_{ub}}{1{,}55\text{ ou }1{,}65} \ge F_p$; tração nas talas e perfil com $C_t$ normativo da NBR 14762 ($0{,}5 \le C_t = 1 - 0{,}36 e_c/s_w \le 0{,}9$ no perfil) e $A_n = 0{,}9(A - \sum d_f t)$.

### Módulo 5 — Emenda de Perfis à Tração (`Tfemt`)
- **Nome exato:** `EMENDA DE PERFIS A TRAÇÃO`
- **Sub-variantes:** Chapas de topo soldadas ao perfil e parafusadas entre si à tração, com ou sem nervuras (`cbx_recorte`), para 18 tipos de perfis FF (NBR 14762) e Laminados/Soldados (NBR 8800).
- **Entradas:** $N_{Sd}$; perfil; chapa ($B, H, t_c, f_{yc}, f_{uc}$); parafusos ($d_b, n, f_{ub}$, rosca); solda de filete ($f_w$, perna); espaçamentos; nervuras ($b_n, t_n, R$).
- **Marcha de cálculo:**
  1. Tração no perfil ($C_t = 1{,}00$, $A_n = A_g$): $\min(\frac{A_g f_y}{1{,}10}, \frac{A_n f_u}{1{,}35}) \ge N_{Sd}$.
  2. Tubo retangular com nervura (`m_1560 = 7`): $M_o = \frac{0{,}4}{1 + 38{,}9 e^{-5{,}6 b_n/(e_v+e_h)}}\frac{N_{Sd}}{BH}(e_v+e_h)$, $t_{\min} = \sqrt{k M_o / f_{yc}}$.
  3. **Flexão da chapa e efeito alavanca:** $P = N_{Sd}/n$, $M_{ch} = \frac{L t_{ch}^2 f_{yc}}{5{,}33}$. Se $P b' \ge M_{ch}$: $\delta = \frac{L - (d_b+0{,}15)}{L}$, $\alpha = \frac{P b' - M_{ch}}{\delta M_{ch}} \le 1{,}0$, $t_{\min} = \sqrt{\frac{2{,}31 P b'}{L f_{yc}}}$ e $Q = \frac{P b' - M_{ch}}{a'}$ (senão $Q = 0$).
  4. **Parafusos à tração:** $F_b = N_{Sd}/n + Q \le \frac{0{,}75 A_p f_{ub}}{\gamma}$ ($\gamma = 1{,}35$ NBR 8800 ou $1{,}35/1{,}55$ NBR 14762).
  5. **Solda de filete no perímetro ($L_w$):** FF — metal base $\frac{L_w t_w f_u}{1{,}65}$ e garganta $\frac{0{,}75 t_{ef} L_w f_w}{1{,}65}$ ($t > 3{,}75\text{ mm}$); Laminado — $\frac{0{,}60 A_w f_w}{1{,}35} \ge N_{Sd}$; mais chapa à tração $\frac{t_c H f_{yc}}{1{,}10} \ge N_{Sd}$.

### Módulo 6 — Emenda entre Perfis I (`Tfemvv`)
- **Nome exato:** `EMENDA EM PERFIL I` / `EMENDA EM PERFIL I COM TALAS INTERNAS`
- **Sub-variantes:** Talas duplas na alma ($PC = 2$) + talas simples ($PC = 1$) ou duplas/internas ($PC = 2$) nas mesas; contato ou atrito; rosca inclusa/exclusa (NBR 8800).
- **Entradas:** $N_{Sd}, V_{Sd}, M_{Sd}$; perfil I; parafusos das mesas e da alma; talas das mesas e alma; espaçamentos.
- **Marcha de cálculo:**
  1. Propriedades brutas e líquidas ($A_g, A_n, I_x, I_{x,n}, W_x, W_{x,n}$) do perfil e das talas.
  2. Distribuição de esforços (máximo entre rigidez do perfil e das talas): $N_m, N_w, M_m, M_w, V_w = V_{Sd}$.
  3. **Parafusos da alma ($PC = 2$):** $M_{pw} = M_w + V_{Sd} e_x$, $I_p = \sum(x_i^2 + y_i^2)$, $F_{dw} = \sqrt{(\frac{N_w}{n_w} + \frac{M_{pw} y_{\max}}{I_p})^2 + (\frac{V_{Sd}}{n_w} + \frac{M_{pw} x_{\max}}{I_p})^2}$; verifica corte duplo, atrito opcional e rasgamento/contato ($t_c = \min(t_w, 2 t_{tw})$).
  4. **Parafusos das mesas ($PC = 1$ ou $2$):** $F_{tm} = \frac{N_m}{2} + \frac{M_m}{d - t_f}$ ($\times 1{,}25$ se ligação longa), $F_{dm} = F_{tm}/(n_{Lpm} n_{pm})$; verifica corte, atrito e rasgamento/contato.
  5. **Talas da alma:** cisalhamento bruto/líquido ($\frac{0{,}6 f_y}{1{,}10}$, $\frac{0{,}6 f_u}{1{,}35}$) e normal+flexão bruto/líquido ($\frac{f_y}{1{,}10}$, $\frac{f_u}{1{,}35}$).
  6. **Alma da viga:** cisalhamento bruto com flambagem da alma ($\lambda = h_w/t_w$, $\lambda_p = 1{,}08\sqrt{5{,}34 E/f_y}$, $\lambda_r = 1{,}40\sqrt{5{,}34 E/f_y}$, fator $1{,}28$ na faixa elástica), cisalhamento líquido, normal bruto e líquido.
  7. **Talas das mesas** ($\min(\frac{A_{tm1} f_y}{1{,}10}, \frac{A_{ntm1} f_u}{1{,}35}) \ge F_{tm}$) e **Mesas da viga** (seção bruta e líquida).

### Módulo 7 — Emenda de Cantoneiras (`TfemCC`)
- **Nome exato:** `EMENDA DE CANTONEIRAS`
- **Sub-variantes:** Cantoneiras simples, duplas ou opostas pelas abas (OA), **Formadas a Frio** (NBR 14762) ou **Laminadas** (NBR 8800); talas simples ou duplas; rosca inclusa/exclusa; atrito opcional (laminado).
- **Marcha de cálculo:**
  - **Ramo FF (NBR 14762):** rasgamento entre furos ($e = s - d_f/2$) e furo–borda; esmagamento $\frac{PC\cdot 2{,}4 d t_t f_u}{1{,}35}$; corte no parafuso $\frac{PC(0{,}45/0{,}60) A_p f_{ub}}{1{,}55\text{ ou }1{,}65}$; **rasgamento em bloco** ($f_u A_{nt} \ge 0{,}6 f_u A_{nv} \Rightarrow \frac{PC(0{,}6 f_y A_{gv} + f_u A_{nt})}{1{,}35}$, senão $\frac{PC(0{,}6 f_u A_{nv} + f_y A_{gt})}{1{,}35}$); tração nas talas e cantoneira ($C_t = 1 - 1{,}2 e_c/((n-1)s)$).
  - **Ramo Laminado (NBR 8800):** ligação longa ($\times 1{,}25$); corte nos parafusos; atrito opcional; contato/rasgamento ($1{,}5 l_c$ vs $3{,}0 d_b$); **rasgamento em bloco**; cisalhamento bruto/líquido nas talas; tração nas talas ($C_t = 1$) e cantoneiras ($C_t = 1 - \frac{b/3}{(n-1)s}$).

### Módulo 8 — Emenda Tubo-Chapa (`Tfemtc`)
- **Nome exato:** `EMENDA DE TUBO EM CHAPA`
- **Sub-variantes:** Tubo circular/estrutural amassado com chapa inserida e grade $n_{Ln} \times n_{Lp}$ de parafusos em corte duplo (NBR 14762).
- **Marcha de cálculo** ($N = \frac{N_{Sd}}{n_{Lp} n_{Ln}}$):
  1. Tração na chapa ($C_t$ da NBR 14762 conforme $n_{Ln}$, $A_n = 0{,}9\min(A - n_{Lp} d_f t_c, \text{zigue-zague})$): $\min(\frac{A f_y}{1{,}10}, \frac{C_t A_n f_u}{1{,}35}) \ge N$.
  2. Tração no tubo ($2$ paredes, $C_t = \min(1, 2{,}5 d/g)$ se $n_{Ln}=1$, senão $1{,}0$).
  3. Rasgamento furo–borda ($2\frac{t e_h f_u}{1{,}35}$), rasgamento entre furos ($2\frac{t(s-d_f/2)f_u}{1{,}35}$), pressão de contato ($2\frac{2{,}4 d t f_u}{1{,}35}$) e corte duplo nos parafusos ($2\frac{(0{,}45/0{,}60) A_p f_{ub}}{1{,}55\text{ ou }1{,}65}$).

### Módulo 9 — Emenda Viga-Viga entre Perfis I com Chapa de Topo (`Tfemvvct`)
- **Nome exato:** `EMENDA VIGA-VIGA COM CHAPA DE TOPO`
- **Sub-variantes:** 8, 10 ou 16 parafusos, com ou sem nervuras (`cbx_nerv`), rosca inclusa/exclusa (NBR 8800 + Krishnamurthy).
- **Marcha de cálculo:**
  1. Mesa da viga: $F_{\max} = \frac{M_{Sd}}{d - t_f} + \frac{N_{Sd}}{2}$ e flambagem local $Q_s$ ($\lambda_p = 0{,}55\sqrt{E/f_y}$, $\lambda_r = 1{,}02\sqrt{E/f_y}$).
  2. Solda mesas–chapa ($A_w = 2 b_f b_w/\sqrt{2}$), alma da viga ($A_{w,ef} = (d-2t_f-2R)t_w$, normal $\le f_u/1{,}35$ e corte $\le 0{,}6 f_u/1{,}35$) e solda alma–chapa ($f_r = \sqrt{\sigma_w^2 + \tau_w^2}$).
  3. **Chapa de topo (Krishnamurthy):** $p_e = |g - d_b/4 - b_{w,m}/\sqrt{2}|$, $\alpha_m = p_e\sqrt{b_f/b_{ch}}(b_f t_f/A_{w,ef})^{1/3}(p_e/d_b)^{1/4}$, $M_{sd,ch} = \frac{\alpha_m F_{\max} p_e}{n/2}$, $t_{ch} \ge 4\sqrt{\frac{M_{sd,ch}}{3 b_{ch} f_{y,ch}}}$.
  4. **Efeito alavanca:** $M_{ch} = 0{,}1875 p f_{y,ch} t_{ch}^2$, $\alpha = \frac{T b' - M_{ch}}{\delta M_{ch}} \le 1{,}0$, $Q = \frac{T b' - M_{ch}}{a'}$; cisalhamento na chapa ($\frac{0{,}6 f_{y,ch} b_{ch} t_{ch}}{1{,}10} \ge F_{\max}$) e contato ($1{,}5 l_c$ vs $k d_b$).
  5. **Parafusos:** tração $F_{tp} = \frac{F_{\max}}{n/2} + Q \le \frac{0{,}75 A_b f_{ub}}{1{,}35}$, corte $F_{vp} = V_{Sd}/n$, interação $F_{tp} \le \frac{A_b f_{ub}}{1{,}35} - (1{,}9\text{ ou }1{,}5) F_{vp}$.
  6. **Nervuras e suas soldas** (se `cbx_nerv`): $b_n \le (b_f - t_w)/2$, $t_n \ge t_f/2$, soldas $f_r \le f_{Rd}$.

### Módulo 10 — Emenda de Pilares (`Tfemp`)
- **Nome exato:** `EMENDA DE PILARES`
- **Sub-variantes:** Pilar superior + pilar inferior I/H com chapa de transição horizontal soldada; roteamento automático conforme $e = \frac{(d_i - t_{fi}) - (d_s - t_{fs})}{2}$ (NBR 8800).
- **Marcha de cálculo:**
  - **Mesma altura ($e \le 10^{-6}$):** espessura $t_{ch} \ge \max(t_{fs}, t_{ws}, t_{fi}, t_{wi})$; soldas (metal base) corte $\frac{0{,}60 f_y A_{mb}}{1{,}10} \ge V_{Sd}$ e normal $\frac{f_y A_{mb}}{1{,}10} \ge N_{Sd}$.
  - **Alturas diferentes ($e > 10^{-6}$):** forças nas mesas superiores $F_{s1,2} = (\frac{N_{Sd}}{A_s} \pm \frac{M_{Sd} z_s}{2 I_s}) b_{fs} t_{fs}$; reações no pilar inferior $R_1 = \frac{F_{s1}(z_s+e)+F_{s2}e}{z_s+2e}$, $R_2 = \frac{F_{s2}(z_s+e)+F_{s1}e}{z_s+2e}$, $R_{\max} = \max(|R_1|, |R_2|)$; chapa de transição ($b_{ef} = \min(b_{ch}, b_{fs} + 2e)$, $M_{ch,Sd} = R_{\max} e$):
    $$M_{ch,Rd} = \frac{b_{ef} t_{ch}^2 f_{y,ch}}{4{,}4}, \qquad V_{ch,Rd} = \frac{b_{ef} t_{ch} f_{y,ch}}{2{,}2}, \qquad \frac{M_{ch,Sd}}{M_{ch,Rd}} + \frac{R_{\max}}{V_{ch,Rd}} \le 1{,}0$$
    seguido das verificações de solda.

---

## 4. Ligações de Nós de Treliça e Ligações Flexíveis (Módulos 11 a 17)

### Módulo 11 — Ligação de Nós de Treliça Soldada (`Tflig11`)
- **Nome exato:** `LIGAÇÃO DE NÓS DE TRELIÇA SOLDADA`
- **Sub-variantes:** Banzo + Diagonal 1 + Diagonal 2 + Montante (PFF pela NBR 14762 ou Laminados pela NBR 8800); direto no banzo (`rb_nobanzo`), gousset + solda de entalhe (`rb_gentalhe`) ou gousset + 3 ou 4 filetes (`rb_gfilete`); filetes $L_1, L_2, L_3, L_4$ por barra.
- **Marcha de cálculo:**
  1. Centroide $x_g$ de cada barra (linha média com $r = 1{,}5 t$ em PFF) para distribuição de $N_i$ entre filetes $L_1$ e $L_2$ (descontando $L_3$ e somando projeção de $L_4$).
  2. **Filetes das barras:**
     - *PFF (NBR 14762):* $L_1$: $\frac{(1 - 0{,}01 L_1/t) t L_1 f_u}{1{,}65}$ ou $\frac{0{,}75 t L_1 f_u}{1{,}65\text{ ou }1{,}80}$; $L_2$: $\frac{0{,}75 t L_2 f_u}{1{,}80}$; $L_3$: $\frac{t L_3 f_u}{1{,}65\text{ ou }1{,}55}$; se $t > 2{,}5\text{ mm}$, limita à garganta $\frac{0{,}75(0{,}7 b_w) L_i f_w}{1{,}65}$.
     - *Laminado (NBR 8800):* $F_{Rd,i} = \min(\frac{0{,}6 b_w L_i f_y}{1{,}10}, \frac{0{,}6(b_w/\sqrt{2}) L_i f_w}{1{,}35})$.
  3. **Chapa de Gousset:** $F_R = \sqrt{(H/2)^2 + (V/2)^2}$, $M_d = |N_{1x}| e_y + |N_{1y}| e_{x1} + |N_{2x}| e_y + |N_{2y}| e_{x2}$; verifica esbeltez $H_g/t_g$ vs $0{,}55\sqrt{E/f_y}$, normal $M_d/W \le f_y/1{,}10$ e corte $F_R/A_g \le 0{,}6 f_y/1{,}10$.
  4. **Solda Gousset–Banzo:** entalhe ($f_r = \sqrt{(M_d/W_w)^2 + (F_R/A_w)^2}$) ou 3/4 filetes (soma vetorial elástica direta + torção via momento polar $J = I_x + I_y$) $\le \min(\frac{0{,}6\sqrt{2} f_y}{1{,}10}, \frac{0{,}6 f_w}{1{,}35})$.

### Módulo 12 — Ligação Parafusada de Nós de Treliça (`Tflig41`)
- **Nome exato:** `LIGAÇÃO EM NÓS DE TRELIÇA PARAFUSADA`
- **Sub-variantes:** NBR 8800 (laminados, contato ou atrito) ou NBR 14762 (PFF); gousset–banzo parafusada (`rb_parafusada`) ou solda de entalhe (`rb_soldada`).
- **Marcha de cálculo:**
  1. **Barras (D1, Montante, D2):** corte nos parafusos ($F_{v,Rd}$), deslizamento (se atrito: $n_s \frac{1{,}13\mu F_{Tb} C_h}{1{,}20} \ge F_{p,i}/1{,}40$), pressão de contato e rasgamento (NBR 8800: $1{,}5 l_f$ vs $3{,}0 d_p$; NBR 14762: $t e f_u/1{,}35$ e $2{,}4 d_p t f_u/1{,}35$).
  2. **Ligação Gousset–Banzo:** se parafusada, $F_R = \sqrt{H^2+V^2}/(n_c n_b)$, rasgamento em bloco no gousset + corte + atrito + contato/rasgamento; se soldada de topo, $\sqrt{(H/A_w)^2 + (V/A_w)^2} \le \min(f_y/1{,}10, 0{,}6 f_w/1{,}35)$.
  3. **Chapa de Gousset:** normal ($\le f_y/1{,}10$), corte ($\le 0{,}6 f_y/1{,}10$) e **FLT da chapa retangular $t_g \times L_g$** ($\lambda = H_g/t_g$, $\lambda_p = \frac{266\,500\sqrt{J A_g}}{M_{pl}}$, $\lambda_r = \frac{3\,997\,500\sqrt{J A_g}}{M_r}$, $M_{cr} = \frac{3\,997\,500\sqrt{J A_g}}{\lambda}$, $M_{Rd} \ge |M_d|$).

### Módulo 13 — Ligação Viga-Viga ou Viga-Pilar com Simples Tala de Alma (`Tflig3`)
- **Nome exato:** `LIGAÇÃO VIGA-VIGA / VIGA-PILAR COM UMA TALA DE ALMA SOLDADA / PARAFUSADA`
- **Sub-variantes:** Viga–Viga (1 ou 2 recortes) ou Viga–Pilar (mesa ou alma); tala na viga soldada (filete em U) ou parafusada (1 ou 2 linhas, contato ou atrito); tala no apoio sempre soldada (2 filetes verticais).
- **Marcha de cálculo:**
  1. Altura máxima $h_t \le h_{\max}$.
  2. **Ramo Soldada:** filete em U na alma da viga (soma vetorial elástica via $x_g, J$, $M = V_{Sd}(L_t - x_g)$), 2 filetes verticais no apoio ($M = V_{Sd} e$), tala (corte bruto e normal+flexão bruta), rasgamento na alma da viga ($f_{MB} = f_r\frac{b_w/\sqrt{2}}{t_w} \le 0{,}54 f_{yv}$) e alma recortada (VV).
  3. **Ramo Parafusada:** parafusos com excentricidade ($I_p = \sum(x_i^2+y_i^2)$, corte + atrito opcional), contato/rasgamento (entre furos e bordas vertical/horizontal), 2 filetes no apoio, tala em seção bruta e líquida ($I_n, W_n$, corte e flexão+normal), **rasgamento em bloco na tala** e (em VV recortada) **rasgamento em bloco na alma da viga apoiada**.

### Módulo 14 — Ligação Viga-Viga com Dupla Tala de Alma (`Tflig5vv`)
- **Nome exato:** `LIGAÇÃO VIGA-VIGA COM DUPLA TALA DE ALMA`
- **Sub-variantes:** Dupla cantoneira de abas iguais; soldada (filete em U) ou parafusada (corte duplo) na viga apoiada e parafusada na viga de apoio; 1 ou 2 recortes; excentricidade opcional (`cbx_exc`); contato ou atrito.
- **Marcha de cálculo:**
  1. Altura $h_c = 2e_2 + (n-1)s \le h_{\max}$.
  2. Solda em U na viga apoiada (se soldada) ou parafusos em corte duplo + atrito ($n_s = 2$) + contato/rasgamento (se parafusada).
  3. **Parafusos na viga de apoio:** se `cbx_exc`, inclui cisalhamento por torção ($M = V_{Sd}(2b_c+t_w-2e_1)/2$) e tração por momento fora do plano com linha neutra elástica $y_{LN}$ ($I_{LN} = \frac{b_c}{3}y_{LN}^3 + A_b\sum(y_i-y_{LN})^2$); verifica corte, tração ($0{,}75 A_b f_{ub}/1{,}35$), interação ($1{,}9/1{,}5$), atrito (inclusive com redução $0{,}28(F_{Tb}-F_{dn})$) e contato/rasgamento.
  4. **Cantoneiras:** seção bruta e líquida (corte e flexão+normal) e **rasgamento em bloco** ($n - 1{,}5$ furos em $A_{nv}$).
  5. **Alma da viga:** rasgamento sob solda ($\le 0{,}54 f_{yv}$) ou rasgamento em bloco da alma recortada (parafusada).

### Módulo 15 — Ligação Viga-Pilar com Dupla Tala de Alma (`Tflig5`)
- **Nome exato:** `VIGA CHEGANDO NA MESA / ALMA DO PILAR COM CANTONEIRAS SOLDADAS / PARAFUSADAS NA ALMA`
- **Sub-variantes e marcha de cálculo:** Mesma formulação de `Tflig5vv` aplicada a chegada na **mesa** ou **alma** do pilar (sem recortes nem rasgamento em bloco no apoio; na solda em U inclui verificação de perna mín./máx. e no cálculo de $F_{dn}$ usa $M_e = (V_{Sd}/2)(b_c - x_g)$).

### Módulo 16 — Ligação Viga-Pilar Flexível com Chapa de Extremidade (`Tlfce`)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR FLEXÍVEL COM CHAPA DE EXTREMIDADE`
- **Escopo:** Chapa de extremidade soldada à alma da viga (2 filetes verticais) e parafusada ao pilar (4, 6, 8, 10 ou 12 parafusos em 2 colunas; $N_{Sd}, V_{Sd}$; NBR 8800).
- **Marcha de cálculo:**
  1. Verifica $|h_{\text{chapa}} - (d - 2t_f)| \le 0{,}2\text{ cm}$.
  2. Parafusos: corte ($V_{Sd}/n \le \frac{(0{,}4/0{,}5)A_p f_{ub}}{1{,}35}$) e tração ($N_{Sd}/n \le \frac{0{,}75 A_p f_{ub}}{1{,}35}$).
  3. Contato/rasgamento na chapa ($l_f = s_{\min}$ e $e_{\text{vert}}$); cisalhamento da chapa em 2 planos verticais ($\min(\frac{1{,}2 f_{yp} h_w t_p}{1{,}10}, \frac{1{,}2 f_{up} t_p (h_w - 0{,}5 n d_f)}{1{,}35}) \ge V_{Sd}$); cisalhamento da alma ($\frac{0{,}6 f_{yv} h_w t_w}{1{,}10} \ge V_{Sd}$).
  4. Flexão da chapa ($N_{Sd}/2 \le \frac{4 t_p h_w^2 f_{yp}}{6 e \cdot 1{,}10}$, conforme binário) e solda na alma ($A_w = 2(h_w - 2d_b)t_w$, $f_r = \sqrt{\sigma_w^2 + \tau_w^2} \le f_{Rd}$).

### Módulo 17 — Ligação Viga-Pilar ou Viga-Viga Flexível com Cantoneiras de Abas Iguais/Desiguais (`TfLigFlexCantDesiguais`)
- **Nome exato:** `LIGAÇÃO VIGA-VIGA / VIGA-PILAR FLEXÍVEL COM CANTONEIRAS DE ABAS IGUAIS / DESIGUAIS`
- **Sub-variantes:** Dupla cantoneira totalmente parafusada (abas iguais ou desiguais), VV (1 ou 2 recortes) ou VP (mesa ou alma), com **1 ou 2 colunas de parafusos** independentemente na viga apoiada e no apoio (NBR 8800).
- **Marcha de cálculo:**
  1. Geometria: $h_{\text{cant}} \le h_w$ e (se na alma do pilar) $2 b_{c,\text{apoio}} + t_{wv} \le d_p - 2 t_{fp}$.
  2. **Ligação na viga apoiada (corte duplo):** excentricidade $e$ (1 ou 2 colunas), $M = V_{Sd} e / 2$, soma vetorial elástica $F_{dv}$; corte duplo ($\frac{(0{,}8/1{,}0) A_b f_{ub}}{1{,}35} \ge F_{dv}$); contato/rasgamento nas 2 abas ($\min(3{,}0 l_f, 6{,}0 d_b) t_c f_{uc}/1{,}35 \ge F_{dv}$); rasgamento em bloco das cantoneiras ($\gamma = 1{,}35$, $V_{Sd}/2$).
  3. **Ligação no apoio (corte simples):** soma vetorial elástica $F_{da}$; corte simples; tração ($N_p = N_{Sd}/n_{\text{tot}}$); interação ($1{,}9/1{,}5$); contato/rasgamento (1 plano) e rasgamento em bloco na aba do apoio.

---

## 5. Ligações Rígidas Viga-Pilar, Tubulares, AISC e Mistas (Módulos 18 a 29)

### Módulo 18 — Ligação Viga-Pilar com Chapa de Topo (`Tflig7`)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR COM CHAPA DE TOPO.`
- **Sub-variantes:** Nó completo com solicitações do pilar superior ($N_1, V_1, M_1$), viga ($N_2, V_2, M_2$) e pilar inferior ($N_3, V_3, M_3$); **8 ou 16 parafusos**; nervuras na chapa de topo (opcional); enrijecedores horizontais (opcional); chapa de reforço/enrijecedor diagonal na alma do pilar (opcional, $t_{sd}$); contra-chapa automática quando $t_{ch} > t_{fp}$ (NBR 8800 + Krishnamurthy).
- **Marcha de cálculo:**
  1. **Mesas da viga:** $F_{\max} = \frac{M_{Sd2}}{d_v - t_{fv}} + \frac{N_{Sd2}}{2}$; tração $f_{ndt} \le f_{yv}/1{,}10$; compressão com $Q_s$ ($\lambda_p = 0{,}55\sqrt{E/f_{yv}}$, $\lambda_r = 1{,}02\sqrt{E/f_{yv}}$, $Q_s = 1{,}42 - 0{,}76\lambda\sqrt{f_{yv}/E}$ ou $\frac{1\,373\,500}{f_{yv}\lambda^2}$).
  2. **Solda mesas–chapa ($b_{w6}$):** $A_w = 2 b_{fv}(b_{w6}/\sqrt{2})$, $\min(\frac{0{,}6\sqrt{2} f_{yv} A_w}{1{,}10}, \frac{0{,}6 f_w A_w}{1{,}35}) \ge F_{\max}$.
  3. **Alma da viga e solda alma–chapa ($b_{w2}$):** $A_{w,ef} = (d_v - 2t_{fv} - 2R)t_{wv}$; normal $\le f_{uv}/1{,}35$; corte $\le 0{,}6 f_{uv}/1{,}35$; solda $f_r = \sqrt{\sigma_w^2 + \tau_w^2} \le f_{Rd}$.
  4. **Chapa de topo:**
     - *Flexão (Krishnamurthy):* $p_e = g - d_b/4 - b_{w6}/\sqrt{2}$, $\alpha_m = p_e\sqrt{b_{fv}/b_{ch}}(b_{fv} t_{fv}/A_{w,ef})^{1/3}(p_e/d_b)^{1/4}$, $M_d = \frac{\alpha_m F_{\max} p_e}{n/2}$, $t_{ch,\min} = 4\sqrt{\frac{M_d}{3 b_{ch} f_{y,ch}}} \le t_{ch}$.
     - *Efeito alavanca (sem nervuras):* $M = 0{,}1875 s f_{y,ch} t_{ch}^2$, $T = F_{\max}/(n/2)$, $\alpha = \frac{T b' - M}{\delta M} \le 1{,}0$, $Q = \frac{T b' - M}{a'}$, $t_{\min} = 4\sqrt{\frac{T b'}{3 s f_{y,ch}}}$.
     - *Cisalhamento na chapa* ($\frac{2 b_{ch} t_{ch}\cdot 0{,}6 f_{y,ch}}{1{,}10} \ge F_{\max}$) e *pressão de contato* ($l_c = e_1 - d_b/2$, $1{,}5 l_c$ vs $3{,}0 d_b$).
  5. **Parafusos (8 ou 16):** tração $F_{tp} = \frac{F_{\max}}{n/2} + Q \le \frac{0{,}75 A_b f_{ub}}{1{,}35}$; corte $F_{vp} = V_{Sd2}/n$; interação $F_{tp} \le \frac{A_b f_{ub}}{1{,}35} - (1{,}9\text{ ou }1{,}5) F_{vp}$.
  6. **Enrijecedores horizontais do pilar:**
     - Comprimido: $B_r = \min\!\left(\frac{(t_{fv}+5 t_{fp})t_{wp} f_{yp}}{1{,}10},\; \frac{22 t_{wp}^3\sqrt{E f_{yp}}}{(d_p-2t_{fp})\cdot 1{,}10}\right)$; $B_d = F_{\max} - B_r$.
     - Tracionado: $T_r = \min\!\left(B_{r1},\; \frac{6 t_{fp}^2 f_{yp}}{1{,}10}\right)$; $T_d = F_{\max} - T_r$.
     - Dimensões ($b_s \le (b_{fp}-t_{wp})/2$, $t_s \ge t_{fv}/2$), esmagamento local, flambagem por flexão (seção cruciforme $A_s = 2 b_s t_s + 25 t_{wp}^2$), tração e soldas enrijecedor–mesa ($b_{w3}$) e enrijecedor–alma ($b_{w1}$).
  7. **Alma do pilar (zona do painel):** $t_{wp,\text{ef}} = t_{wp} + 2 t_{sd}$; tensão normal e tensão na direção da viga ($\le f_{yp}/1{,}10$); cisalhamento $V = \max(|F_{\max}-V_{Sd1}|, |F_{\max}-V_{Sd3}|)$ com $k_v(a/h)$ e 3 faixas de esbeltez ($\lambda_p = 1{,}08\sqrt{k_v E/f_{yp}}$, $\lambda_r = 1{,}40\sqrt{k_v E/f_{yp}}$, fator $1{,}28$ na faixa elástica).

### Módulo 19 — Ligação Viga-Pilar Rígida com Chapa de Topo (`Tfvprig`)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR RÍGIDA`
- **Sub-variantes:** Configuração fixa de **6 parafusos** (4 tracionados + 2 comprimidos), com ou sem enrijecedores horizontais no pilar (NBR 8800 + Krishnamurthy).
- **Marcha de cálculo:** Segue a mesma sequência de `Tflig7`, com solicitações de entrada apenas na viga ($N_{Sd}, V_{Sd}, M_{Sd}$), acrescentando verificação de flexão plástica da viga ($M_{Rd} = \min(Z_{xv}, 1{,}25 W_{xv})f_{yv}/1{,}10 \ge M_{Sd}$), fator de Krishnamurthy $1{,}45(b_{fv}/b_{ch})^{0{,}5}(A_f/A_w)^{1/3}(p_e/d_b)^{1/4}$, $F_{tp} = F_t/4 + Q$, $F_{vp} = V_{Sd}/6$, alma do pilar e enrijecedores horizontais com suas soldas.

### Módulo 20 — Ligação Viga-Pilar Soldada (`Tlvps`)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR SOLDADA.`
- **Sub-variantes:** Pilar + 1 ou 2 vigas I/H soldadas diretamente à mesa do pilar (com ângulo configurável), **com ou sem enrijecedores horizontais** (`CB_ENR`, NBR 8800:2008).
- **Marcha de cálculo:**
  1. **Cada viga (1 e 2):** mesas tracionada ($A_f f_{yv}/1{,}10$) e comprimida ($Q_s$ NBR 8800:2008: $\lambda_p = 0{,}56\sqrt{E/f_{yv}}$, $\lambda_r = 1{,}03\sqrt{E/f_{yv}}$, $Q_s = 1{,}415 - 0{,}74\lambda\sqrt{f_{yv}/E}$ ou $0{,}69 E/(f_{yv}\lambda^2)$); alma normal e cortante ($A_{wv} = (d_v - 2t_{fv} - 2R_w)t_{wv}$); soldas das mesas e da alma na mesa da coluna.
  2. **Com enrijecedores (`CB_ENR` ativo):** necessidade ($B_r, T_r$), esmagamento, flambagem por flexão em seção cruciforme (curva $\chi$ com $\alpha = 0{,}384$, $\lambda_0 > 0{,}20$), tração e soldas enrijecedor–mesa e enrijecedor–alma.
  3. **Sem enrijecedores (`CB_ENR` inativo — NBR 8800:2008 Seção 5.7):**
     - Escoamento local da alma: $R_{Rd} = \frac{1{,}1(5k + t_{fv}) f_{yp} t_{wp}}{1{,}10}$.
     - Enrugamento da alma: $R_{Rd} = \frac{0{,}66 t_{wp}^2}{1{,}10}[1 + 3(\frac{t_{fv}}{d_p})(\frac{t_{wp}}{t_{fp}})^{1{,}5}]\sqrt{\frac{f_{yp} E t_{fp}}{t_{wp}}}$.
     - Flambagem da alma por compressão: $R_{Rd} = \frac{24 t_{wp}^3\sqrt{E f_{yp}}}{1{,}10 h}$ ($\times 0{,}5$ na extremidade).
     - Flexão local da mesa da coluna: $R_{Rd} = \frac{6{,}25 t_{fp}^2 f_{yp}}{1{,}10}$ ($\times 0{,}5$ na extremidade).
  4. **Zona do painel (cisalhamento na alma da coluna):** $F_v = C_1$ (1 viga) ou $\max(C_1+T_2, T_1+C_2)$ / $\max(|C_1-C_2|, |T_1-T_2|)$ (2 vigas); $\lambda_p = 1{,}10\sqrt{k_v E/f_{yp}}$, $\lambda_r = 1{,}37\sqrt{k_v E/f_{yp}}$ ($k_v = 5$ ou $5 + 5/(a/h)^2$), $V_{Rd} \ge F_v$.

### Módulo 21 — Ligação Viga-Pilar Rígida com Simples Tala de Alma (`Tligvprst`)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR RÍGIDA COM SIMPLES TALA DE ALMA`
- **Sub-variantes:** 1 ou 2 vigas I/H; mesas soldadas à mesa do pilar + alma ligada por simples tala soldada no pilar e parafusada na viga (1 ou 2 linhas de parafusos); com ou sem enrijecedores (NBR 8800:2008).
- **Marcha de cálculo:** Para cada viga: esforços nas mesas ($F_{ft}, F_{fc}$); altura $h_t \le d_v - 2t_{fv}$; mesas tracionada/comprimida ($Q_s$); alma ao cisalhamento; solda das mesas no pilar; solda tala–pilar ($R_d \ge V_{Sd}$); parafusos da tala ao corte excêntrico ($M_e = e V_{Sd}$, $J_p = \sum(x_i^2+y_i^2)$, $F_{dv} \le F_{v,Rd}$); enrijecedores horizontais e suas soldas; zona do painel na alma da coluna ($V_{Rd} \ge |F_v|$ com fator $1{,}24(\lambda_p/\lambda)^2$ na faixa elástica).

### Módulo 22 — Ligação Viga-Pilar Rígida com Dupla Tala de Alma (`Tligvprdt`)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR RÍGIDA COM DUPLA TALA DE ALMA`
- **Sub-variantes:** 1 ou 2 vigas I/H; mesas soldadas à mesa do pilar + alma ligada por **dupla cantoneira**, parafusada (corte duplo) ou soldada em 3 lados (perfil U) na alma da viga e parafusada na mesa do pilar; com ou sem enrijecedores (NBR 8800:2008).
- **Marcha de cálculo:** Mesas da viga ($F_{ft}, F_{fc}, Q_s$), alma ao corte, solda das mesas no pilar; ligação cantoneiras–alma (corte duplo $\frac{(0{,}8/1{,}0) A_b f_{ub}}{1{,}35}$ ou solda em U com $x_G, I_x, I_y, f_{res}$); parafusos cantoneiras–pilar (corte simples excêntrico); pressão de contato e **rasgamento em bloco nas cantoneiras**; enrijecedores horizontais (flambagem com $L_{ef} = 0{,}75(d_p - 2t_{fp})$) e zona do painel na alma da coluna.

### Módulo 23 — Reticulada Tubular (`Tflignt`)
- **Nome exato:** `RETICULADA TUBULAR`
- **Sub-variantes:** Tubos **Circulares (CHS)** e **Quadrados/Retangulares (SHS/RHS)** (inclusive diagonais CHS em banzo RHS), em **6 topologias**: (1) Nó N (`rb_md`), (2) Nó K com Gap (`rb_ddg`), (3) Nó K com Overlap (`rb_ddo`), (4) Nó KT (`rb_dmd`), (5) Nó T/Y (`rb_db`), (6) Nó Joelho/Knee (`rb_dd`). Base: **CIDECT DG1 & DG3 / Eurocode 3-1-8 / ABNT NBR 16239**.
- **Marcha de cálculo:**
  1. **Faixas de validade geométrica:** $d_0/t_0 \le 50$, $0{,}20 \le d_i/d_0 \le 1{,}0$, $30^\circ \le \theta_i \le 90^\circ$ (CHS); $\beta_i \ge 0{,}35$ (Gap) ou $\ge 0{,}25$ (Overlap/T/Y/Knee), $b_i/t_i \le 1{,}25\sqrt{E/f_{yi}}$ (ou $1{,}10\sqrt{E/f_{yi}}$ em Overlap), $0{,}5 \le h/b \le 2{,}0$, $25\% \le O_v \le 100\%$, $-0{,}55 \le e/h_0 \le 0{,}25$.
  2. **Pré-tensão no banzo:** $n = f_{0p}/f_{y0}$; $k_p = 1 + 0{,}3 n - 0{,}3 n^2$ (CHS comprimido) ou $k_n = \min(1{,}0,\; 1{,}3 + 0{,}4 n/\beta_i)$ (SHS/RHS comprimido).
  3. **Resistência axial ($N_{Rd,i}$):**
     - *SHS/RHS Gap:* mínimo entre plastificação da face ($8{,}9 f_{y0} t_0^2 \beta\sqrt{\gamma} k_n/\sin\theta_i$), cisalhamento do banzo ($\frac{f_{y0} A_v}{\sqrt{3}\sin\theta_i}$) e largura efetiva da diagonal ($f_{yi} t_i(2h_i - 4t_i + b_i + b_{ei})$).
     - *SHS/RHS Overlap:* $f_{yi} t_i[\frac{O_v}{50}(2h_i-4t_i) + b_{ei} + b_{e,ov}]$ ($25\% \le O_v < 50\%$), substituindo $O_v/50$ por $1$ ($50\% \le O_v < 80\%$) e $b_{ei}$ por $b_i$ ($80\% \le O_v \le 100\%$).
     - *Punção / cisalhamento da face:* $\frac{f_{y0} t_0}{\sqrt{3}\sin\theta_i}(\frac{2h_i}{\sin\theta_i} + b_i + b_{ep,i})$.
  4. **Flexão no plano ($M_{ip,Rd}$)** e **Interação:** $\frac{N_{Sd,i}}{N_{Rd,i}} + \frac{M_{ip,Sd,i}}{M_{ip,Rd,i}} \le 1{,}0$ (com redução específica no nó Knee).
  5. **Eficiência da ligação** ($C_e = \frac{C_k f_{y0} t_0 k_n}{f_{yi} t_i \sin\theta_i}$, $C_k$ interpolado) e **Soldas** ($L_s = \pi d_i$ ou $\frac{2h_i}{\sin\theta_i}+2b_i$; ruptura da solda $\frac{0{,}75 t_{ef} L_s f_w}{1{,}65}$ e metal base normal/paralelo com $\gamma = 1{,}65 / 1{,}80$).

### Módulo 24 — Ligação End Plate - AISC (`Tlfep`) *(Novo na v6.0)*
- **Nome exato:** `Ligação End Plate` (Flush End-Plate — **AISC/LRFD Steel Design Guide 16**)
- **Sub-variantes (4):** 2-Bolt Unstiffened, 4-Bolt Unstiffened, 4-Bolt Stiffened (enrijecedor entre linhas) e 4-Bolt Stiffened (enrijecedor fora/abaixo das linhas); solda de filete ou penetração total.
- **Marcha de cálculo:**
  1. $s = 0{,}5\sqrt{b_p g}$, $p_f \leftarrow \min(p_f, s)$, $M_u = M_{Sd} + 0{,}5 N_{Sd}(d - t_f)$.
  2. **Diâmetro mínimo dos parafusos ($\phi = 0{,}75$):** $d_{b,\text{req}} = \sqrt{\frac{2 M_u}{0{,}75\,\pi F_t \sum d_i}} \le d_b$.
  3. **Linhas de plastificação ($Y$) e espessura da chapa ($\phi_b = 0{,}90$, $\gamma_r = 1{,}25$):**
     - *2-Bolt Unstiffened:* $Y = \frac{b_p}{2} h_1(\frac{1}{p_f}+\frac{1}{s}) + \frac{2}{g} h_1(p_f + s)$.
     - *4-Bolt Unstiffened:* $Y = \frac{b_p}{2}(\frac{h_1}{p_f}+\frac{h_2}{s}) + \frac{2}{g}[h_1(p_f+0{,}75 p_b) + h_2(s+0{,}25 p_b)] + \frac{g}{2}$.
     - *4-Bolt Stiffened (entre linhas):* $Y = \frac{b_p}{2}[h_1(\frac{1}{p_f}+\frac{1}{p_{s0}}) + h_2(\frac{1}{s}+\frac{1}{p_s})] + \frac{2}{g}[h_1(p_f+p_{s0}) + h_2(s+p_s)]$.
     - $\phi M_{np} = 1{,}5 P_t \sum d_i$; $\; t_{p,\text{req}} = \sqrt{\frac{1{,}3875\,(\phi M_{np})}{0{,}90 F_{py} Y}} \le t_p$.
  4. **Parafusos ao corte:** $\phi V_n = 0{,}75\, n_b F_v A_b \ge V_{Sd}$.
  5. **Soldas (filete ou penetração total):** mesas ($F_{fu} = \frac{M_u}{d-t_f}$, $\min(\frac{0{,}675 F_{EXX} L_w b_{wf}}{\sqrt{2}}, 0{,}60 F_{yv} L_w b_{wf}) \ge F_{fu}$), alma à tração ($\ge 0{,}60 F_{yv} t_w$) e alma ao cortante ($\ge V_{Sd}$).
  6. **Enrijecedores na alma do pilar:** $P_{dc} = \frac{N_{Sd}}{2} + \frac{M_{Sd}}{d-t_f}$; compara com $B_r$ (esmagamento/flambagem) e $T_r$ (flexão da mesa $5{,}4 t_{fp}^2 F_{yp}$).

### Módulo 25 — Ligação End Plate Extended - AISC (`Tlext`) *(Novo na v6.0)*
- **Nome exato:** `Ligação End Plate Extended-AISC` (**AISC/LRFD Steel Design Guide 4 / 16**)
- **Sub-variantes (5):** **4E**, **4ES**, **6-Bolt Extended Unstiffened**, **8-Bolt Extended Unstiffened** e **8ES**.
- **Marcha de cálculo:** Mesma estrutura de `Tlfep`, utilizando as expressões de $Y$ de chapa estendida (com $h_0, p_{fo}, p_{fi}, p_{ext}, d_e = p_{ext}-p_{fo}$), acrescentando a **verificação da porção estendida**:
  - *Não enrijecidas (4E, 6-bolt, 8-bolt):* cisalhamento bruto e líquido da chapa estendida $\min(0{,}54 F_{py} A_g,\; 0{,}45 F_{pu} A_n) \ge 0{,}5\frac{M_u}{d-t_f}$.
  - *Enrijecidas (4ES, 8ES):* espessura $t_s \ge t_w\frac{F_{yv}}{F_{ys}}$ e esbeltez $\frac{p_{ext}}{t_s} \le 0{,}56\sqrt{\frac{E}{F_{ys}}}$.

### Módulo 26 — Ligações Para Vigas Mistas (`F_ligt` — Exclusivo 32-bit)
- **Nome exato:** `Ligações Para Vigas Mistas` (**ABNT NBR 8800:2024 — Anexo O**, método dos componentes)
- **Sub-variantes (5):** `LIGT1` (pilar + chapa de extremidade altura total), `LIGT2` (pilar + cantoneiras alma e mesa inf.), `LIGT3` (pilar + cantoneira mesa inf.), `LIGT4` (viga + cantoneiras alma e mesa inf.), `LIGT5` (viga + cantoneira mesa inf.); 3 tipos de laje (maciça, steel deck, pré-moldada); 4 conectores (**Stud**, **Perfil U FF**, **Perfil U Lam**, **Perfobond**).
- **Marcha de cálculo:**
  1. Propriedades da seção mista ($\eta = \kappa E/E_c$, $y_{GM}, y_o$).
  2. **Armadura longitudinal ($A_{sl}$):** rigidez $k_s = \frac{A_{sl} E}{a + h_c/2}$, resistência $P_{s,Rd} = \frac{A_{sl} f_{ys}}{1{,}15}$, deformação $\Delta_{us} = L \varepsilon_{smu}$ (considerando fissuração $f_{ctm} = 0{,}3 f_{ck}^{2/3}$ e $L_t = \frac{\alpha_c \phi_b}{7{,}2 \rho}$).
  3. **Conectores de cisalhamento ($q_{rk}$):** Stud ($\min(\frac{1}{2} A_{cs}\sqrt{E_c f_{ck}}, A_{cs} f_{uc})$), U FF ($0{,}3(1{,}5 t) L_{cs}\sqrt{E_c f_{ck}}$), U Lam ($0{,}3(t_f+0{,}5 t_w) L_{cs}\sqrt{E_c f_{ck}}$), Perfobond ($4{,}5 h t f_{ck} + 3{,}31 n d_f^2\sqrt{f_{ck}} + 0{,}91 A_{tr} f_{yc}$); rigidez $k_{cs} = \frac{n_c k'}{\alpha}$, resistência $P_{c,Rd} = \frac{n_c q_{rk}}{1{,}25} \ge P_{s,Rd}$, deslizamento $S^{(B)}$.
  4. **Ligação metálica inferior:** `LIGT1` ($k_i = \infty$, $P_{i,Rd} = \frac{1{,}2 f_{yv} A_{fi}}{1{,}10}$, $\Delta_{ui} = 0$); `LIGT2..5` (rigidez dos parafusos/chapas $k_i = \frac{n_1}{1/k_{p1}+1/k_{p2}+1/k_b}$, resistência $P_{i,Rd} = n_1\min(R_{v,Rd}, R_{c,Rd}) \le \frac{1{,}2 f_{yv} A_{fi}}{1{,}10}$, $\Delta_{ui} = 0{,}4\text{ cm}$).
  5. **Propriedades globais e semicontinuidade:** rigidez rotacional $C = \frac{(d+y)^2}{1/k_s + 1/k_{cs} + 1/k_i}$; esbeltez da viga ($\lambda_f \le 0{,}38\sqrt{E/f_{yv}}$, $\lambda_w \le 3{,}76\sqrt{E/f_{yv}}$); momento resistente $M_{Rd,\text{LIG}} = \frac{f_{ys} A_{sl}(d+y)}{1{,}15} \ge M_{Sd}$; rotação $\theta_u = \frac{\Delta_{us}+\Delta_{ui}+S^{(B)}}{d+y} \ge \theta_{\text{nec}}$; critério de semicontinuidade $M_{Rd,\text{LIG}} \ge 0{,}30\,M_{Rd,VM}$.

### Módulo 27 — Ligação Viga-Pilar Flangeada Fora do Nó (`F_ligvpemcht` — Exclusivo 32-bit)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR FLANGEADA FORA DO NÓ` (NBR 8800:2024)
- **Sub-variantes:** 8, 10 ou 16 parafusos; com ou sem nervuras; com ou sem efeito alavanca.
- **Marcha de cálculo:** Mesma formulação da Emenda com Chapa de Topo (`Tfemvvct`, Módulo 9) aplicada fora do nó viga–pilar: mesas da viga (tração + compressão com $Q_s$), solda das mesas, alma da viga (normal e corte), solda da alma, chapa de topo ($t_{ch,\min} = 4\sqrt{\frac{M_{Sd}}{3 b_{ch} f_y}}$, efeito alavanca opcional, corte e contato), parafusos (tração, corte, interação $1{,}9/1{,}5$) e nervuras com suas soldas.

### Módulo 28 — Ligação Viga-Pilar com Talas Fora do Nó (`F_ligvpemt` — Exclusivo 32-bit)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR COM TALAS FORA DO NÓ` (NBR 8800:2024)
- **Sub-variantes:** Tala externa simples ($PC = 1$) ou dupla externa+interna ($PC = 2$) nas mesas; talas duplas na alma ($PC = 2$); parafusos por contato ou por atrito.
- **Marcha de cálculo:** Mesma formulação da Emenda entre Perfis I (`Tfemvv`, Módulo 6) aplicada fora do nó viga–pilar: parafusos da alma (corte duplo, atrito $2\cdot 1{,}13\cdot 0{,}33 T_b$, contato/rasgamento), parafusos das mesas ($PC = 1$ ou $2$, atrito, contato/rasgamento), talas da alma (bruto e líquido), alma da viga (corte com flambagem e fator $1{,}28$, líquido e normal), talas das mesas e mesas da viga (bruto e líquido).

### Módulo 29 — Ligação Viga-Pilar Rígida com Perfis T e Cantoneiras (`F_lvpt` — Exclusivo 32-bit)
- **Nome exato:** `LIGAÇÃO VIGA-PILAR RÍGIDA COM PERFIS T E CANTONEIRAS` (NBR 8800:2024)
- **Sub-variantes:** 4 ou 6 parafusos nos perfis T das mesas (`ligVPT4` / `ligVPT6`) + dupla cantoneira na alma (contato ou atrito).
- **Marcha de cálculo:**
  1. Altura das cantoneiras: $H_c = 2e_2 + (n-1)s \le d - b_T$.
  2. **Flexão da aba do perfil T (efeito alavanca):** $F_{\max} = \max(\frac{M_{Sd}}{d} \pm \frac{N_{Sd}}{2})$, $\delta = \frac{p - d'}{p}$, $M_a = \frac{p\, t_{fT}\, f_{yT}}{5{,}33}$ *(fiel ao bitmap `ligT_11.bmp`)*, $F_{RdT} = \frac{M_a(1+\delta)\,n}{b_1'} \ge F_{\max}$.
  3. **Alma do perfil T:** parafusos ao corte ($F_{Rdv}$), contato/rasgamento ($1{,}5 l_c$ vs $3 d_p$), escoamento à tração ($\frac{f_{yT} L_T t_{wT}}{1{,}10}$), ruptura à tração ($\frac{f_{uT}(L_T - 2 d_h) t_{wT}}{1{,}35}$) e **rasgamento em bloco** ($\min(\frac{0{,}6 f_{uT} A_{nv} + f_{uT} A_{nt}}{1{,}35}, \frac{0{,}6 f_{yT} A_{gv} + f_{uT} A_{nt}}{1{,}35}) \ge F_{\max}$).
  4. **Parafusos tracionados nos perfis T (com alavanca):** $F_{Rdt} = \frac{(0{,}75 A_p f_{up} a' + M_a)\,n}{1{,}35(a' + b')} \ge F_{\max}$.
  5. **Cantoneiras na alma:** parafusos (corte, atrito opcional, contato/rasgamento) e cisalhamento das cantoneiras (seção bruta $\le \frac{0{,}6 f_y}{1{,}10}$ e líquida $\le \frac{0{,}6 f_u}{1{,}35}$).
