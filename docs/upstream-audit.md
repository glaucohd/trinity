# Auditoria dos upstreams (26/12/2026)

Feita por leitura de código nos commits abaixo. **Nada aqui foi testado em console.** Os projetos marcados com * são
forks pessoais: servem de referência, não de dependência.

| Projeto | Commit | Licença |
|---|---|---|
| LumaTeam/Luma3DS (release v13.5) | `78d2a27c` | GPL-3.0 com termos adicionais |
| profi200/open_agb_firm (release beta_2024-12-24) | `401c3dff` | GPL-3.0 |
| profi200/libn3ds (o OAF fixa `ccbb6a94`) | `a3975be4` | GPL-3.0 |
| DS-Homebrew/nds-bootstrap (release v2.17.0) | `388fda5b` | GPL-3.0 |
| DS-Homebrew/TWiLightMenu (release v27.25.1) | `c98b0c70` | GPL-3.0 |
| devkitPro/libctru | `b6a14879` | zlib |
| devkitPro/3ds-hbmenu | `5a0110a6` | a confirmar antes de reutilizar código |
| devkitPro/3ds-examples | `be2001fe` | a confirmar antes de reutilizar código |
| TeamAuroraOS/AuroraOS | `62f300d6` | GPL-3.0 |
| Igor-Domin/open_agb_firm * | `19b00b59` | GPL-3.0 |
| AlienGurke/Advance-Menu * | `62106e53` | GPL-3.0 |
| AeEn123AI/linux3ds-enhanced * | `c7343555` | GPL-2.0-or-later (arquivo do launcher) |

## GBA (AGB)
- **Confirmado:** o OAF lê o caminho da ROM de `/3ds/open_agb_firm/autoboot.txt` e só abre o navegador se o arquivo
  não existir ([open_agb_firm.c#L284](https://github.com/profi200/open_agb_firm/blob/401c3dff900f658d3edf77ababcfaf5dca54a0a8/source/arm11/open_agb_firm.c#L284)).
  Ele não apaga o arquivo: sobrar um `autoboot.txt` prende o usuário no mesmo jogo.
- **Confirmado:** o ARM11 do OAF segue rodando durante o jogo e lê HOME e POWER pelo MCU. O upstream só usa POWER, e
  sempre desliga ([main.c](https://github.com/profi200/open_agb_firm/blob/401c3dff900f658d3edf77ababcfaf5dca54a0a8/source/arm11/main.c#L44)).
  A libn3ds já tem `power_reboot()`.
- **Confirmado:** trocar de ROM exige reboot, por limite do hardware (issues 49 e 157 do OAF).
- **Confirmado:** o save só vai ao SD na saída, por cima do arquivo original, e o resultado da escrita é descartado
  por `LGY11_deinit()`.
- **Confirmado:** `LGY_backupGbaSave()` atualiza o hash antes de gravar
  ([lgy9.c#L181](https://github.com/profi200/libn3ds/blob/a3975be4d544a0a60406b9570e504092b43f1ea2/source/arm9/drivers/lgy9.c#L181)).
  Se a escrita falha, a chamada seguinte vê hash igual e devolve sucesso sem gravar. O retry do Advance Menu cai nisso.
- **Provável:** sair do Horizon sem segurar START, com `/luma/agb.firm` temporário e `PMAPP_LaunchFIRMSetParams`
  (fork do Igor-Domin). Exige `enable_external_firm_and_modules = 1`. O autor testa em New 3DS XL, o README ainda pede
  qualificação em hardware, e o linux3ds-enhanced ficou de tela preta com a mesma técnica.
- **Provável:** HOME salva e reinicia. O Advance Menu declara teste em New 3DS XL.

## DS (TWL)
- **Confirmado:** o nds-bootstrap lê ROM e save de `sd:/_nds/nds-bootstrap.ini` (`NDS_PATH`, `SAV_PATH`).
- **Provável:** a entrada a partir do 3DS precisa de um título DSi instalado, como o do TWiLight.
- **Sem solução:** voltar ao Trinity. `configureHomebrewAutoboot()` sai logo se o boot veio de modo legado
  ([deliver_arg.c](https://github.com/LumaTeam/Luma3DS/blob/78d2a27cc92220bde8365caa48e3291363f2e253/arm9/source/deliver_arg.c)).

## Autoboot
- **Confirmado:** `autoboot_mode = 3ds` abre o título do hbldr, que carrega `/boot.3dsx`. O Trinity teria que ocupar
  esse arquivo, hoje do Homebrew Launcher.
- **Confirmado:** com `bootenv == 7` o Luma pula o autoboot; com 1, configura
  ([main.c#L228](https://github.com/LumaTeam/Luma3DS/blob/78d2a27cc92220bde8365caa48e3291363f2e253/arm9/source/main.c#L228)).
  O fork do Igor-Domin grava 1 no ARM9.
- **Confirmado:** o caminho por botões do Luma (START e payloads) exige tecla física.

## 3DS (CTR)
Ver [ADR-CTR-001](adr/ctr-001-catalogo-e-lancamento.md).
