# Fase 5.1 — Inventário de Valores Presumidos Remanescentes (Risco 5)

> Levantamento somente leitura de todas as ocorrências remanescentes de valores presumidos em `makeDefault`, `connectionBeamInfo`, `makeTubular` e `value(c, chave, padrão)` fora da regra P1 já ativa.
>
> **Classificação:**
> - **Classe (i):** afeta cálculo → deve bloquear como `NÃO VERIFICÁVEL` com causa;
> - **Classe (ii):** só desenho / 3D → declarar `"presumido"` visivelmente, sem mudar o cálculo;
> - **Classe (iii):** neutro (não muda o resultado ou opção explícita desligada por padrão) → manter.

---

## 1. Resumo quantitativo

| Classe | Ocorrências | Implementadas | Pendentes |
|---|---:|---:|---:|
| **(i) Afeta cálculo** | **10** | **10** (`I-1..I-3` + `I-4..I-10` autorizadas; 0 impacto no golden e nas 3 amostras) | **0** |
| **(ii) Só desenho / 3D** | **2 grupos** (`ConnectionSolids.cpp` e `ConnectionDrawing.cpp`) | **2** (aviso explícito de dimensões presumidas na ficha/preview) | **0** |
| **(iii) Neutro** | **5 grupos** | **—** (mantidos conforme regra) | **0** |

---

## 2. Classe (i) — Afeta cálculo

### 2.1. Implementadas nesta rodada (0 impacto no golden `numerics.txt` e 0 impacto nas 3 amostras `StructuraDatAudit`)

| # | Arquivo e linha | Ocorrência atual | Correção aplicada | Impacto no golden / amostras |
|---|---|---|---|---|
| I-1 | `src/app/services/ConnectionService.cpp:1881` (`appendFatigue`, `Pin`) | `(value(c, "plateB", 120.0) - value(c, "holeD", 40.5)) * value(c, "plateT", 19.0)` quando `fatOn != 0` | Se `fatOn != 0` em ligação por pino e faltar `plateB`, `holeD` ou `plateT`, emite `CheckStatus::Unverifiable` (`"Fadiga (chapa ligada por pino): dados ausentes"`) em vez de presumir `120 / 40,5 / 19 mm`. | **0 linhas** no golden; **0 ligações** nas 3 amostras. |
| I-2 | `src/app/services/ConnectionService.cpp:1893` (`appendFatigue`, parafusos) | `in.db = value(c, "db", 20.0)` quando `fatOn != 0` | Se `fatOn != 0` com `range > 0` ou `fatPreload != 0` e `db` ausente/≤ 0, emite `CheckStatus::Unverifiable` (`"Fadiga (parafusos): diâmetro db ausente"`) em vez de presumir `20 mm`. | **0 linhas** no golden; **0 ligações** nas 3 amostras. |
| I-3 | `src/app/services/ConnectionService.cpp:2067` (`appendSlip`, atrito) | `in.db = value(c, "db", 20.0)` quando `slip != 0` | Se `slip != 0` e `db` ausente/≤ 0, emite `CheckStatus::Unverifiable` (`"Ligação por atrito: diâmetro db ausente"`) em vez de presumir `20 mm`. | **0 linhas** no golden; **0 ligações** nas 3 amostras. |

### 2.2. Implementadas após autorização do dono do projeto (B1 e B2 — 0 impacto no golden e nas 3 amostras)

| # | Arquivo e linha | Ocorrência atual | Efeito se removido / bloqueado |
|---|---|---|---|
| I-4 | `src/app/services/ConnectionService.cpp:982` (`makeDefaultRaw`, `kGusset`) | `legT = beam.geometry.value("t", beam.tf > 0 ? beam.tf : 6.35)` | Ao criar `kGusset` sobre perfil sem `t`/`tf`, `legT` ficaria ausente → ligação nasce como `NÃO VERIFICÁVEL (Dados ausentes)` até o usuário informar `legT`. Pode afetar testes que chamam `makeDefault(kGusset, BeamInfo{})` sem geometria. |
| I-5 | `src/app/services/ConnectionService.cpp:985` (`makeDefaultRaw`, `kGusset`) | `b = ... value("d", 60.0)` (para cálculo de `ec` em cantoneiras) | Cantoneira sem `b`/`bf`/`d` deixaria `ec` ausente (`NÃO VERIFICÁVEL`). |
| I-6 | `src/app/services/ConnectionService.cpp:995` (`makeDefaultRaw`, `kSplice`) | `flangeW = beam.bf > 0 ? beam.bf : 150.0` | Emenda criada sobre barra sem `bf` deixaria `bfl`/`opW` ausentes (`NÃO VERIFICÁVEL`). Pode afetar `TestBeamSplice` ou testes com `BeamInfo{}` vazio. |
| I-7 | `src/app/services/ConnectionService.cpp:1004` (`makeDefaultRaw`, `kEndPlate`) | `bf = beam.bf > 0 ? beam.bf : 150.0` | Chapa de extremidade criada sobre barra sem `bf` deixaria `bfl` ausente (`NÃO VERIFICÁVEL`). (`tfl` já foi corrigido na linha 1005 para `0`). |
| I-8 | `src/app/services/ConnectionService.cpp:1016` (`makeDefaultRaw`, `kColdFormed`) | `t = std::min(4.75, beam.geometry.value("t", beam.tw > 0 ? beam.tw : 2.0))` | Ligação em perfil formado a frio criada sem `t`/`tw` deixaria `t1` ausente (`NÃO VERIFICÁVEL`). |
| I-9 | `src/app/services/ConnectionService.cpp:1024` (`makeDefaultRaw`, `kBasePlate`) | `colBf = beam.bf > 0 ? beam.bf : 150.0` | Placa de base criada sobre pilar sem `bf` deixaria `colBf` ausente (`NÃO VERIFICÁVEL`). |
| I-10 | `src/app/services/ConnectionService.cpp:1876` (`appendFatigue`) | `cycles = value(c, "fatCycles", 2.0e6)` quando `fatOn != 0` | Se o usuário ligar fadiga sem preencher `fatCycles`, hoje assume `2×10^6` ciclos (pode ser conservador ou contra a segurança dependendo do espectro real). Bloquear como `NÃO VERIFICÁVEL` só se o usuário aprovar exigir `fatCycles` explícito. |

*(Observação sobre `MainWindowConnections.cpp:424–443` `connectionBeamInfo`: `tw` e `tf` já retornam `0.0` sem inventar `6`/`10 mm`; o uso de `m_extras.design.defaultSteel` já registra `beam.steelOrigin = "padrão do projeto: ..."` e a eventual troca para priorizar `MaterialInfo::fy/fu` já está rastreada como decisão `F9`.)*

---

## 3. Classe (ii) — Só desenho / 3D (implementadas nesta rodada)

| # | Arquivo e linha | Ocorrência atual | Ação aplicada nesta rodada |
|---|---|---|---|
| II-1 | `src/app/services/ConnectionSolids.cpp:20–28, 77–298` (`val(c, key, fallback)`) | Dimensões substitutas (`webT=6`, `plateT=9.5`, `beamD=300`, `bfl=150`, `tfl=10`, `colD=300`, `colBf=150`, `supBf=146`, `supTf=12.7`, etc.) usadas apenas na malha 3D quando a ligação tem chaves ausentes. | Adicionada detecção e declaração explícita na legenda/aviso do preview (`ConnectionSheet`: quando `!missingRequiredKeys().isEmpty()`, o desenho/3D exibe aviso claro `"Desenho/3D com dimensões presumidas (chaves ausentes: …)"`), sem alterar nenhum número de cálculo. |
| II-2 | `src/app/services/ConnectionDrawing.cpp:64–67` (`val(c, key, fallback)`) | Mesmo conjunto de fallbacks apenas para renderização do esquema 2D/3D da ficha quando há chaves ausentes. | Coberto pelo mesmo aviso explícito na ficha (`m_preview` e `m_geoPreview`), informando que a representação gráfica usa valores substitutos enquanto houver chaves ausentes. |

---

## 4. Classe (iii) — Neutro (mantidos)

| # | Arquivo e linha | Ocorrência | Justificativa |
|---|---|---|---|
| III-1 | `src/app/services/ConnectionService.cpp:1053–1085` (`makeTubular`) | `kindT`, `braceKind=0`, `overlap=50`, `hidden=0`, `ecc=0` | Já saneado: dimensões do banzo e das diagonais (`d0`, `t0`, `fy0`, `fu0`, `d1`, `t1`) nunca são inventadas; só entram opções neutras de formulário. |
| III-2 | `src/app/services/ConnectionService.cpp:1873` | `value(c, "fatOn", 0.0)` | Flag opcional de fadiga: `0` = desligado (neutro). |
| III-3 | `src/app/services/ConnectionService.cpp:1925, 1970` | `value(c, "skew", 0.0)` | Esconsidade opcional: `0°` = ortogonal (neutro). |
| III-4 | `src/app/services/ConnectionService.cpp:2063, 2068–2069` | `slip=0`, `slipClass=0`, `fillers=0` | Ligação por atrito opcional: `0` = desligado (neutro). |
| III-5 | `src/app/services/ConnectionService.cpp:53–104` | `value(c, ...)` nos builders legados precedidos pela porta P1 | A regra P1 (`missingRequiredKeys`) já bloqueia antes da avaliação qualquer chave obrigatória ausente; os fallbacks nos builders permanecem apenas como guarda defensiva inalcançável no fluxo normal. |
