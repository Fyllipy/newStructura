# Roteiro de conferência — Fase 2, rodada 1 (itens 0, C0, C2 e C3)

Executável: `build-dev\Release\Structura.exe` (Release, ponta da branch `ligacoes-objeto`). Arquivos em `docs/architecture/joint_engine/visual/`.
Resoluções a conferir: 1600×900 e 1366×768 (o diálogo se ajusta a 95 % × 92 % da área útil da tela).

## Item 0 — pendências da Fase 1

| # | Cenário | Arquivo | O que deve aparecer |
|---|---|---|---|
| 0a | F9 (sem mudança de código): confirmar que o aço da ligação = aço do dimensionamento das barras | `ref_perfis_W.dat` | Ligações → "fy da viga" mostra **345** com "— do modelo (padrão do projeto: ASTM A572 Gr.50)". Documentado em `PENDENCIAS_POS_FASE1.md` (F9). |
| 0b | Origem do aço no campo | `ref_perfis_W.dat` | Rótulo "fy da viga — do modelo (padrão do projeto: …)". Ao mudar o aço de **uma barra** em Dimensionamento, o rótulo passa a "(aço da barra: X)". |
| 0b | Aviso ao abrir quando o projeto não declara o aço | `inc6_t147_projeto.dat` e `inc6_t143_projeto.dat` (sem `[DESIGN_SETTINGS]`) | Caixa informativa "Este projeto não declara o aço padrão… usam MR250 (valor inicial)". Não bloqueia nada. `ref_perfis_W.dat` **não** mostra o aviso (declara `DEFAULT_STEEL`). |
| 0c | `StructuraDatAudit` nos `.dat` com espaço no nome | `Conversor/saida/*.dat` (9 arquivos) | 0 ligações e 0 divergências em todos. |

## C0 — estado da ligação (sem interface própria)

Conferido por `TestConnectionState` (11 testes): 5 estados distintos, reprovada + não verificável, "DADOS INSUFICIENTES" só para dado ausente, "só resistência" ≠ "indisponível",
resistência × requerido nunca fundidos, impressão digital por tipo de entrada (27 entradas) e glifo × lista.
Visível na tela: abrir **Ligações**, editar um campo da ligação 1 de um nó com duas ligações → a outra linha passa a "⟳ desatualizada" até ser reverificada.

## C2 — estados nas janelas atuais

| Cenário | Arquivo | O que deve aparecer |
|---|---|---|
| Lista com **todos** os estados ao abrir (C2-3) | `ref_perfis_W.dat` | As 2 linhas já mostram "✔ atende" (0,892 e 0,857) **sem** selecionar a 2ª. |
| Colunas separadas | qualquer | Lista: Nó · Viga · Tipo · η · **Resistência** · **Requerido** · Causa. |
| Categoria real e causa visível | `inc6_t143_projeto.dat` | "▲ não verificável — FORA DO DOMÍNIO +N"; abaixo da tabela, quadro âmbar com cada causa escrita (sem passar o mouse). Perfil U (viga e apoio) e `rows = 1` entram como causas. |
| Perfil incompatível | `inc6_t147_projeto.dat` | "▲ não verificável — PERFIL INCOMPATÍVEL +N", aviso no lugar do desenho (não desenha viga I), "Propor mais leve" desabilitado. |
| Reprovada + não verificável | criar chapa de extremidade com 2 fileiras e esforço alto | "✖ reprova (+N não verificáveis)". |
| Atende a resistência, não o requerido | nó com requerido "rígido" e ligação semirrígida | Resistência "✔ atende", Requerido "✖ não atende ao requerido"; faixa de estado "▲ atende à resistência, não atende ao requerido"; 3D **âmbar** (nunca verde). |
| Cabeçalho de esforços (VE4) | chapa de extremidade | "V = … kN, N = … kN (…), M = … kN·m". |
| Limites máximos (VE3) | chapa de cisalhamento parafusada | "Espaçamento máximo entre parafusos": coluna "valor" = adotado; coluna "limite" = 24 t / 300 mm. |
| Só resistência (ES2) | Comportamento do nó numa emenda/perfil T | Gráfico: "SÓ RESISTÊNCIA — Mj,Rd = … kN·m (NBR 8800:2024, nível C). Sem rigidez e sem curva M–θ." (≠ "INDISPONÍVEL"). |
| Formulário legível (C2-2) | `inc6_t143_projeto.dat` | Sem rolagem horizontal; campo fora do domínio com "⚠ rótulo — fora do domínio [mín; máx]" em vermelho. |
| 3D (CO1) | qualquer com "Ligações" ligado | Verde = os dois eixos atendem; âmbar = atende à resistência e não ao requerido; vermelho = reprova; cinza = não verificável/não calculada/desatualizada. |

## C3 — Gerenciador de ligações

Ribbon → **Cálculo → Ligações e mistas → Gerenciador de ligações** (painel flutuante, não modal, somente leitura).

1. Abrir `ref_perfis_W.dat` → painel lista as 2 ligações como "○ não calculada" → **Verificar todas** → "✔ atende", η 0,89 e 0,86; rodapé mostra o tempo.
2. Filtros: estado (✔ ✖ ▲ ○ ⟳ "não atende ao requerido") e tipologia; contadores no rodapé.
3. **Ir para no modelo** seleciona a viga e enquadra; **Abrir ligação…** abre o diálogo de ligações.
4. **Usar as dimensões do modelo (todas)** (pede confirmação): grava dimensões e aço do modelo nas que divergem; os estados antigos ficam "⟳ desatualizada" até "Verificar todas".
5. Nada edita a ligação além do item 4.

## Limitações conhecidas desta rodada

- Seleção "vice-versa" (selecionar no modelo seleciona a linha do painel) **não** foi implementada.
- O 3D não tem símbolo textual (✔/✖/▲), só cor; o símbolo aparece na lista e no painel.
- Continuidade e inclinação do apoio entram na impressão digital pelo que a ligação grava (`supMember`, `skew`) e pela continuidade geométrica da barra no nó; barras do andar = barras que tocam o mesmo nível.
- "Verificar todas" com 1.000 ligações = 9,9 s (ver relatório); solução proposta, não aplicada.
