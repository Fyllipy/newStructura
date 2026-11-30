# P1/P11 — impacto da regra nos arquivos (StructuraDatAudit)

Medido com o executável `StructuraDatAudit` (esforços de referência V = 20 kN, M = 20 kN·m), sem a regra e com a regra (`STRUCTURA_REQUIRED_KEYS=1`, tipologias 0–4, 6 e 7). Nenhum arquivo foi alterado.

| Projeto | Ligação | Tipo | Estado sem a regra | Estado com a regra | |
|---|---|---|---|---|---|
| `docs/architecture/joint_engine/visual/inc3_anteriores/fluxo_projeto.dat` | 2 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc4_anteriores/inc4_declarado_1fileira_projeto.dat` | 1 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc4_anteriores/inc4_sem_declaracao_projeto.dat` | 2 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_atende_projeto.dat` | 1 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_basico_projeto.dat` | 2 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_declara_e_nao_projeto.dat` | 1 | 7 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_emenda_projeto.dat` | 1 | 135 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc6_t143_projeto.dat` | 1 | 143 | NÃO VERIFICÁVEL — FORA DO DOMÍNIO +2 | reprovadas 0, nao verificaveis 3, razao reportada 1e+09 | NÃO VERIFICÁVEL — FORA DO DOMÍNIO +2 | reprovadas 0, nao verificaveis 3, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/inc6_t147_projeto.dat` | 1 | 147 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | igual |
| `docs/architecture/joint_engine/visual/ref_perfis_W.dat` | 1 | 147 | APROVADA | reprovadas 0, nao verificaveis 0, razao reportada 0.891892 | APROVADA | reprovadas 0, nao verificaveis 0, razao reportada 0.891892 | igual |
| `docs/architecture/joint_engine/visual/ref_perfis_W.dat` | 2 | 0 | APROVADA | reprovadas 0, nao verificaveis 0, razao reportada 0.857143 | NÃO VERIFICÁVEL — DADOS INSUFICIENTES | reprovadas 0, nao verificaveis 1, razao reportada 1e+09 | MUDA |

**1 de 11 ligações mudariam de estado.** A amostra é pequena e foi gravada pelo próprio programa (traz todas as chaves).

## Caso de arquivo SEM as chaves (cópia de teste)

Cópia de `inc5_basico_projeto.dat` sem as chaves `bothSides, db, fillers, plateT, skew, supEnd, supLb, supType, weldF` na ligação. Fora do repositório (pasta temporária).

| Ligação | Sem a regra | Com a regra |
|---|---|---|
| 2 | NÃO VERIFICÁVEL — PERFIL INCOMPATÍVEL +4 | reprovadas 0, nao verificaveis 5, razao reportada 1e+09 | NÃO VERIFICÁVEL — DADOS INSUFICIENTES +5 | reprovadas 0, nao verificaveis 6, razao reportada 1e+09 |

Saída completa do auditor com a regra:

```
== C:\Users\JOO~1\AppData\Local\Temp\tmp9tpsani6\inc5_basico_sem_chaves.dat — 1 ligacao(oes)
-- ligacao 2 tipo 7 (Ligação rígida viga–pilar (chapa de extremidade)) no 10 viga 14 | gravado: eta=1e+09 verificada=1
   DIVERGE DO MODELO: Altura da barra 14 (viga): ligação grava 100 mm, o modelo tem 60 mm
   DIVERGE DO MODELO: Largura da mesa da barra 14 (viga): ligação grava 50 mm, o modelo tem 30 mm
   DIVERGE DO MODELO: Espessura da mesa da barra 14 (viga): ligação grava 4 mm, o modelo tem 3 mm
   CHAVES AUSENTES tipo 7 (8/45): db, plateT, weldF, bothSides, supType, supEnd, skew, supLb
   estado (V=20 kN, M=20 kN.m): NÃO VERIFICÁVEL — DADOS INSUFICIENTES +5 | reprovadas 0, nao verificaveis 6, razao reportada 1e+09
```
