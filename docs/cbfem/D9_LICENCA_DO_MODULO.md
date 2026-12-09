# CBFEM — D9: licença do módulo (proposta, só texto)

**Estado:** proposta para decisão do dono. **Nada foi alterado** no servidor, no instalador, no cliente de licenciamento ou na `mefs.dll`. Fontes: `M0_VIABILIDADE_E_DECISOES.md` (D9, D10, D12), `ARQUITETURA.md` (6.1, 8) e `docs/LICENCIAMENTO_E_SERVIDOR.md`.

## 1. Problema

O módulo é um produto vendido junto com o Structura, mas hoje **uma única chave de release** decifra `rds.enc` e `mefs.enc` para todo licenciado, então a posse do binário não separa quem comprou o CBFEM. É preciso um **direito por licença**, verificado de modo que um servidor falso ou um cliente adulterado não o forje. O princípio do sistema é *fail-closed*: qualquer falha bloqueia.

## 2. Proposta recomendada

### 2.1 Token de direito do módulo (Ed25519)

O servidor passa a emitir um **token de direito** assinado, separado do token de licença:

| Campo | Conteúdo |
|---|---|
| `typ` | `"cbfem-entitlement"` (um token de licença comum **não** vale como direito) |
| `lic`, `uid` | identificadores da licença e do usuário |
| `mod` | lista de módulos liberados, hoje `["analise_numerica"]` |
| `fp` | hash do *fingerprint* da máquina (o mesmo do cliente: CPUID, volume C:, MachineGuid) |
| `eng` | faixa de versões do motor aceitas |
| `iat`, `exp` | emissão e validade (**8 dias**, igual à licença; o *heartbeat* renova) |
| `nonce` | evita reaproveitar um token capturado |

Assinatura: a **mesma chave do servidor** (`kServerPubKey`) com `typ` distinto. Chave separada reduziria o raio de um vazamento, mas dobraria a rotação; como a rotação da chave já está pendente para o próximo release, recomendo **uma chave só** e revisar quando a rotação sair.

### 2.2 Onde é emitido

**Rota nova e aditiva**, sem tocar o contrato atual (o `LoginResponse` e o `HeartbeatResponse` não mudam, porque o cliente lê campos por nome e uma alteração quebraria o login em silêncio):

`POST /license/module-token` com `{module, fingerprint, engine_version}`; resposta `{entitlement_token, expires_at}`.

O servidor recusa se a licença não estiver ativa, não tiver o módulo, ou o dispositivo não for o registrado (`LICENSE_INACTIVE`, novo `MODULE_NOT_LICENSED`). Cada emissão vai para a **auditoria e a telemetria** já existentes.

### 2.3 Quem verifica

1. O **aplicativo** pede o token (com a sessão já aberta) antes de lançar o `cbfem_host`.
2. O token é entregue ao host **só por pipe anônimo no `stdin`**, junto da chave pública (nunca por linha de comando, arquivo ou variável de ambiente, como já previsto na arquitetura).
3. O **host verifica**: assinatura, `typ`, `exp`, `fp` igual ao da máquina, `mod`, faixa do motor. Qualquer falha encerra com **código 3** (reservado no contrato) e sem resultado.
4. A `mefs.dll` **não** é usada para o CBFEM nesta etapa: o host é processo separado e não liga à `mefs.dll` (a decisão D12). A verificação fica no host, com a mesma biblioteca de verificação do cliente (`StructuraClient`).

### 2.4 Revogação

Validade curta (8 dias) mais a recusa no *heartbeat*: licença suspensa deixa de receber token novo e o antigo vence. Não há revogação instantânea; é a mesma garantia do token de licença atual.

## 3. O que muda e onde

| Parte | Mudança | Natureza |
|---|---|---|
| Servidor | campo `modules` na licença (migração aditiva), rota `/license/module-token`, botão no painel admin para liberar o módulo, novo código de erro, testes de contrato | **alteração do servidor: pede aprovação do dono antes** |
| Biblioteca do cliente | função `RequestModuleToken` e verificação do `typ` e do `fp`, sem mexer nas existentes | aditiva |
| `cbfem_host` | leitura do `stdin`, verificação, código de saída 3 | código do módulo |
| Aplicativo | pedir o token, lançar o host com o pipe, tratar o código 3 e a mensagem ao usuário | interface (arquivos compartilhados) |
| Instalador (NSIS) | incluir `cbfem_host.exe` **só na Comercial**; o hash do host entra no **manifesto assinado** de integridade | **alteração do instalador: pede aprovação do dono antes** |
| Demo | **sem** o executável do host nem o código do módulo (D10 (a)) | mantém a regra atual |
| Empacotamento | proteção e ofuscação do host só no pacote final, como nas DLLs | como hoje |

## 4. Ameaças e limites

- **Token compartilhado:** amarrado ao *fingerprint*; vale só na máquina registrada.
- **Relógio atrasado:** o host não tem relógio confiável; mitigação: o app compara com a hora do servidor na emissão e o `exp` é curto. Não elimina o ataque offline; é o limite do esquema atual de licença.
- **Host adulterado para ignorar o código 3:** o app trata ausência do resultado assinado como falha; o hash do host no manifesto detecta troca do arquivo. Quem desmonta o host contorna; a proteção é a de qualquer binário, reduzida pelo empacotamento.
- **Chave exposta:** a rotação prevista para o próximo release obriga **recompilar o host** com a chave pública nova (como o cliente).
- **Privacidade:** o servidor passa a saber que o módulo foi usado (uma linha de auditoria por emissão); sem dados do modelo.

## 5. Alternativas

| Opção | Resumo | Parecer |
|---|---|---|
| **A (recomendada)** | token de direito assinado, verificado pelo host, rota nova | equilibra proteção e custo |
| B | só o cliente checa o direito | burlável por patch de uma instrução; **não recomendada** |
| C | nível "Keystone": o servidor entrega uma chave por cálculo e o modelo vai ao servidor para conferência | mais forte, mas acopla cada cálculo ao servidor (latência, indisponibilidade) e leva o modelo à rede; pedir ao dono se compensa |

## 6. Custo e dependências

5 a 8 dias de trabalho (estimativa do M0), mais a publicação do servidor. Depende da **decisão do dono** sobre: (1) opção A, B ou C; (2) uma chave ou chave separada; (3) aprovação para alterar o servidor e o instalador. **Eu não alterarei servidor nem instalador sem essa aprovação**, e nada disso gera release, `.enc` ou manifesto.

## 7. Adendo 6 (09/12/2026): D9 mantido; pergunta ao dono e confirmação de rede

**Decisão registrada:** o D9 fica como implementado (commits `fc679e2` e `ec61f1e`); nada foi revertido nem alterado. O servidor de licença serve só para autenticação.

**PERGUNTA AO DONO (sem alteração feita):** com o módulo CBFEM no mesmo pacote e na mesma licença do Structura, o campo `modules` por licença, a rota `/license/module-token` com o direito separado e o botão do painel podem ser dispensáveis: bastaria o módulo liberado por padrão em toda licença Comercial (o token de direito e a verificação no host continuariam úteis para amarrar o host à máquina e à licença ativa). Opções: (a) manter como está; (b) manter a rota e o token, mas conceder o módulo por padrão a toda licença Comercial e remover o botão; (c) remover o direito separado e verificar só a licença comum. Aguardo a escolha.

**Confirmação por escrito, com prova:** o `cbfem_host` não abre socket nem escuta rede. (1) `Select-String`/`grep` por `socket|winsock|winhttp|wininet|listen|bind|connect|curl|asio|http` em `Femdll/src/cbfem` não encontra uso de rede; (2) o host liga só `cbfem_json`, `cbfem_entitlement` e `bcrypt` (`Femdll/CMakeLists.txt`); (3) `dumpbin /dependents cbfem_host.exe` lista apenas `bcrypt.dll`, `KERNEL32.dll`, `MSVCP140.dll`, `VCRUNTIME140*.dll` e `api-ms-win-crt-*`, e `dumpbin /imports` não tem nenhuma importação de socket, WSA, WinHTTP ou WinINet. A única entrada é o `stdin` (token) e a pasta do trabalho.

## 8. Adendo 7 (09/12/2026): decisão PROVISÓRIA — módulo liberado por padrão na licença Comercial

**Decisão provisória adotada (pacote único):** todo licenciado **Comercial** tem o módulo CBFEM liberado, sem ato do administrador. O campo `modules` fica como **mecanismo técnico** (para separar o módulo no futuro, se o dono decidir), **sem botão de liberação** no painel. Nada do servidor foi alterado nem publicado; este texto só prepara a mudança.

**O que muda no cliente (a fazer, pequeno):**
- O aplicativo continua pedindo o token de direito antes de lançar o `cbfem_host`; a verificação no host (assinatura, `typ`, `exp`, `fp`, `mod`, faixa do motor) **não muda**.
- Licença Comercial ativa → o pedido é sempre atendido com `mod = ["analise_numerica"]`. O código de erro `MODULE_NOT_LICENSED` deixa de ocorrer na Comercial; permanece para a Demo (que não leva o host, D10 (a)) e para licença inativa.
- Nenhuma tela de "liberar módulo" é criada.

**O que muda no servidor (a publicar só com aprovação do dono):**
- Valor padrão de `modules` na licença Comercial passa a `["analise_numerica"]` (migração aditiva: licenças existentes são lidas como tendo o módulo).
- A rota `/license/module-token` emite o token quando a licença está ativa e é Comercial, sem consultar um direito separado; o campo `modules` continua sendo lido, então remover o módulo de uma licença específica continua possível por banco de dados.
- Sem botão no painel admin. Auditoria e telemetria por emissão: sem mudança.

**Efeito se revertida:** voltar à opção A original (direito por licença com botão) exige apenas retirar o padrão do servidor e acrescentar o botão; o cliente e o host já estão preparados.

**PERGUNTA AO DONO:** confirma o módulo liberado por padrão em toda licença Comercial, ou prefere manter o direito por licença com botão no painel?
