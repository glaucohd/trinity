# ADR-002: saída segura do GBA

**Estado:** implementado em `gba/`, a pedido do Glauco. Abrir, sair e salvar funcionaram em um Old 3DS em 27/12/2026.

| Opção | Escolhe ROM | HOME sai | Save conferido | Volta sozinho |
|---|---|---|---|---|
| 1. open_agb_firm original | Sim, `autoboot.txt` | Não, só desliga | Não | Não |
| 2. Advance Menu | Sim | Sim | Não, retry falho | Só para o HOME Menu ou com X |
| 3. Fork do Igor-Domin | Sim, pelo Horizon | Sim | Não | Ao HOME Menu; ao Trinity com autoboot (a testar) |
| 4. Virtual Console (AGB_FIRM) | Não, exige instalar cada jogo | Sim | Do sistema | Ao HOME Menu |
| **5. Patch mínimo sobre a 1** | Sim | Sim | **Sim** | Com autoboot (a testar) |

**Decisão:** opção 5, com 2 e 3 como referência. O patch faz apenas isto:
1. Consumir `autoboot.txt` uma vez.
2. HOME pede a saída. Pedidos repetidos não têm efeito.
3. Salvar em `.sav.tmp`, fechar, reler, comparar com a memória e então renomear, mantendo o `.sav` anterior como cópia.
4. Atualizar o hash só depois do sucesso.
5. Deu certo: `bootenv = 1` e reboot. Falhou: não reinicia, avisa na tela de baixo e permite tentar de novo.

Emulação, vídeo e temporização não mudam. A correção do hash deve ser oferecida ao libn3ds.

**O que mudou na prática:** o motor entra por `/luma/agb.firm`, como no fork do Igor-Domin, sem `autoboot.txt` e sem segurar
START. A saída volta ao menu HOME, não ao Trinity. Detalhes em `gba/README.md`.

**Em aberto, só o console responde:** se o reboot cai no Trinity; se o aviso de erro aparece após encerrar o vídeo; e
se o jogo ainda pode escrever no save durante a cópia. Progresso que o jogo não salvou se perde.
**Escape:** POWER continua como no original.
