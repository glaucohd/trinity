# Riscos

R1 a R4 estão em uso. R5 e R6 não são feitos pelo Trinity.
Fora de `sdmc:/trinity/`, o app só grava `luma/agb.firm`, temporário. O motor grava os saves.

| # | Operação | Em risco | Proteção exigida | Recuperação |
|---|---|---|---|---|
| R1 | Gravar save do GBA na saída | O `.sav` do jogo | Temporário, releitura, comparação, renomear; sem reboot se falhar | Cópia anterior do `.sav` |
| R2 | `/luma/agb.firm` temporário | Abertura de GBA Virtual Console | Guardar o existente, conferir hash, remover ao iniciar | Apagar o arquivo pelo Mac |
| R3 | Ligar "external FIRMs" no Luma | Todo FIRM externo presente em `luma/` passa a valer | Inventariar `luma/` antes | Desligar a opção (SELECT ao ligar) |
| R4 | Payload `.firm` modificado | Roda com privilégio total, alcança a NAND | Revisão independente, diff mínimo, hash, arquivo separado | GodMode9 e backup da NAND |
| R5 | Trocar `/boot.3dsx` | Acesso ao Homebrew Launcher | Guardar o original, testar escape antes | Restaurar pelo Mac |
| R6 | Autoboot | Loop de boot | Escape comprovado no console | Reverter `luma/config.ini` pelo Mac |

Backup não elimina o risco de brick, só ajuda na recuperação. Falta de energia durante escrita em FAT32 pode corromper
arquivo mesmo com temporário e renomeação.
