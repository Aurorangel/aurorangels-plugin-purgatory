# Relatório de erros 2 (sessão iniciada às 14:54, log até 15:37 de 26/12)

297 linhas de erro. O relatório anterior (14:58), da mesma sessão, tinha 295.

## Sobre o Better Log
Ele não grava um registro próprio. Os erros ficam no Player.log; o Better Log muda a exibição
(mensagens no canto da tela, botão de log) e tem a opção de retirar o limite de mensagens.

## Novos desde as 14:58
| Hora | Erro | Efeito provável | Situação |
|---|---|---|---|
| 15:36 | `Briar has no available melee attack` | naquele momento não conseguiu atacar corpo a corpo | observar |
| 15:37 | `[MeleeAnim] failed to spawn flyer` | a animação de agarrar falhou | observar |

## Sumiu
Nenhum grupo: é a mesma sessão, então os erros do carregamento continuam registrados.

## Continua (detalhes no relatório anterior, rimworld-relatorio-erros.md)
Caça do Colony Manager (1), listas de animais do Giddy-Up (5), referências a armas do save (24),
definições e patches entre mods, avisos de código antigo.

## Correções de hoje
| Correção | Carregada nesta sessão? | Resultado |
|---|---|---|
| Skipdoor Pathing | sim | nenhum AccessViolation em 40 minutos |
| Conversas do Psychology | sim | nenhum HoldingConversation em 40 minutos |
| Caça (animais repetidos) | não, instalada depois | testar após reabrir |
| Aviso de Kinsey na tela (reforço) | não, instalada depois | testar após reabrir |
