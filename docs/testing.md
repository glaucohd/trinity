# Testes

| O quê | Computador (`make test`) | Emulador (Azahar) | Console |
|---|---|---|---|
| Lista, preferências, nomes e apagar | Sim | Sim | Sim |
| Telas, botões e toque | | Sim | Sim |
| Save do GBA: quedas de energia e falhas | Sim (`gba/build.sh`) | | Obrigatório |
| Abrir o jogo no hardware, painel e saída | | **Não comprova** | Obrigatório |

O Azahar roda o menu, mas não a troca para o modo GBA. Mudança no motor só vale depois de vista em um console.

## O que já foi visto em console

Old 3DS, Luma3DS 13.5:

- Instalação pelo FBI, ícone no menu HOME, abrir e sair de vários jogos, save mantido entre sessões.
- Painel aceso com um toque no HOME, Tela cheia e Original.
- Passagem limpa para o jogo desde a 0.5.7. Capas baixadas pelo Wi-Fi.

## O que falta provar

- **New 3DS e 2DS:** nunca testados.
- **0.6.0:** a interface nova foi vista só no emulador.
- *Gunstar Super Heroes* travou uma vez durante a leitura do jogo, antes de começar. Causa desconhecida.
- `cia/logo.bin`, a abertura própria: uma versão anterior derrubou o menu HOME. Fica desligada; o pacote usa a "Homebrew".

## Limites aceitos

- O aviso de nome de arquivo repetido não considera `useSavesFolder=false` nem `saveSlot` do open_agb_firm.
- Se `luma/agb.firm` não puder ser apagado, um GBA de Virtual Console pode abrir o nosso motor até o Trinity ser aberto de novo.
- Sem `gba_db.bin`, e só se um save EEPROM mudar de tamanho: faltar energia no meio da troca faz o jogo abrir sem save. Os dois
  arquivos (`.trinity-old` e `.trinity-tmp`) continuam no cartão.
