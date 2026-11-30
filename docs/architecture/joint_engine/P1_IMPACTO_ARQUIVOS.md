# P1/P11 — impacto da regra LIGADA nos arquivos (StructuraDatAudit)

Medido com o executável `StructuraDatAudit` (V = 20 kN, M = 20 kN·m) com a regra **ligada no produto** (grupos 1 e 2; tubulares com a regra própria). "Antes" = medição da rodada 4 (regra desligada). Nenhum arquivo foi alterado pelo auditor.

| Projeto | Lig. | Tipo | Antes | Depois | Razão depois | Mudou? |
|---|---|---|---|---|---|---|
| `visual/inc3_anteriores/fluxo_projeto.dat` | 2 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/inc4_anteriores/inc4_declarado_1fileira_projeto.dat` | 1 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/inc4_anteriores/inc4_sem_declaracao_projeto.dat` | 2 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/inc5_anteriores/inc5_atende_projeto.dat` | 1 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/inc5_anteriores/inc5_basico_projeto.dat` | 2 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/inc5_anteriores/inc5_declara_e_nao_projeto.dat` | 1 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/inc5_anteriores/inc5_emenda_projeto.dat` | 1 | 135 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/inc6_t143_projeto.dat` | 1 | 143 | NÃO VERIFICÁVEL — FORA DO DOMÍNIO +2 | NÃO VERIFICÁVEL — FORA DO DOMÍNIO +2 | 1e+09 | NÃO |
| `visual/inc6_t147_projeto.dat` | 1 | 147 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | 1e+09 | NÃO |
| `visual/ref_perfis_W.dat` | 1 | 147 | APROVADA | APROVADA | 0.891892 | NÃO |
| `visual/ref_perfis_W.dat` | 2 | 0 | APROVADA | APROVADA | 0.857143 | NÃO |

**11 ligações auditadas; 0 mudaram de estado com a regra ligada.** Os 9 projetos de `visual/` (gravados pelo programa) não mudam; `ref_perfis_W.dat` continua com as razões 0,891892 e 0,857143 (agora com as chaves no arquivo).

## Arquivo sem as chaves

`visual/ref_perfis_W_sem_chaves_obrigatorias.dat` (a ligação 2 sem `fillers`, `skew` e `supLb`):

- ligação 1 (tipo 147): **APROVADA** — reprovadas 0, nao verificaveis 0, razao reportada 0.891892
- ligação 2 (tipo 0): **NÃO VERIFICÁVEL — DADOS INSUFICIENTES** — reprovadas 0, nao verificaveis 1, razao reportada 1e+09

A tela mostra, na ficha, a verificação "Dados ausentes" com a lista exata das chaves e o botão "Preencher com o valor padrão para eu revisar" (só na ficha, desfazível); o gerenciador mostra "⊘ NÃO VERIFICÁVEL — DADOS INSUFICIENTES".
