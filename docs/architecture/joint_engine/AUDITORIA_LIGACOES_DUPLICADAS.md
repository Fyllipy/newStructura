# Auditoria de ligações iguais ou redundantes (projetos e amostras)

## O que é auditado

`ConnectionDuplicateService` (`src/app/services/ConnectionDuplicateService.cpp`) separa quatro situações:

1. **Duplicadas** — mesmo par de barras (em qualquer ordem), mesmo nó, mesma tipologia e dados que não se contradizem (os valores das chaves que ambas trazem são iguais; uma pode ter dados a mais). Única categoria que a ferramenta remove, e só depois de prévia e confirmação.
2. **Mesmo par, tipologias diferentes** — só informa.
3. **Mesma ligação física por nós diferentes** — só informa.
4. **Órfãs** — barra ou nó que não existe mais no modelo — só informa (nunca entram em grupo: não há o que preservar).

Em cada grupo de duplicadas a preservada é a mais completa, nesta ordem de desempate: mais campos preenchidos; resultado mais recente; com histórico; não é proposta; menor número. As removidas só entregam à preservada os dados que ela não tem (a prévia os lista por nome do campo) e o histórico delas é registrado como nota na versão nova da preservada.

## Resultado nos arquivos (somente leitura)

`StructuraDatAudit --duplicates` (modo novo da ferramenta, `src/tools/DatConnectionAudit.cpp`) leu **35 arquivos**: os `.dat` versionados no repositório (`Conversor/saida`, `Examples`, `docs/.../visual`, `docs/.../ux_audit`, `docs/validacao_mecway`) e os de `build-dev/tmp` (amostras de bases, lotes de 10 e 1000 ligações, cópias de referência).

| Resultado | Quantidade |
|---|---|
| Grupos de duplicadas | **0** |
| Mesmo par com outra tipologia | 0 |
| Mesma ligação por nós diferentes | 0 |
| Órfãs | 0 |

Os arquivos com ligações são pequenos (1 a 12 ligações; o lote de 1000 usa uma barra por ligação). Não houve nada a limpar neles; o relatório completo da execução está em `build-dev/tmp/dup/resultado.txt` (temporário, não versionado). Projetos de usuários não foram vistos: a ferramenta do gerenciador cobre esse caso.

## A ferramenta no programa

Gerenciador de ligações → **Ações em lote → Limpar ligações duplicadas…**

- Mostra, por grupo, qual cópia fica e por quê, quais saem e que dados serão trazidos para a preservada.
- Pede confirmação explícita; recusar não muda nada.
- Roda como **um só passo** de Desfazer (e "Desfazer exclusão" devolve o grupo com os mesmos números).
- Nunca apaga sozinha; nunca altera a preservada além de mesclar dados que ela não tinha (a ligação passa a "não verificada" quando recebe dados).
