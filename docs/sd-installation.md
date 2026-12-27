# Instalar e remover

Nenhum script daqui procura ou grava em cartão: quem copia é você. Antes da primeira vez, tenha o backup da SysNAND
deste console guardado fora do cartão.

**Aplicativo (`make cia`):** copie `build/Trinity.cia` para `CIAS/` e instale pelo FBI, com **Install CIA**. Uma versão nova
instala por cima da antiga; favoritos, capas e saves ficam.

**Homebrew Launcher (`make package`):** copie `dist/sd/3ds/Trinity/` para `3ds/` e confira com `dist/SHA256SUMS`.

**Precisa no Luma:** a opção "Enable loading external FIRMs and modules". O app avisa se estiver desligada.

**Jogos:** `roms/gba/`, com subpastas. O app não altera nada ali. **Saves:** `3ds/open_agb_firm/saves/`.

**Capas (opcional):** arquivos `.cover` em `trinity/boxes/`. Veja `tools/covers/COMO-COLOCAR-CAPAS.txt`.

**O que é gravado:**
- `trinity/`: favoritos, tamanho da tela, diário (`log.txt`) e o pedido do jogo a abrir. A pasta antiga `lireos-trinity/` é renomeada sozinha.
- `luma/agb.firm`: o motor, só durante a abertura de um jogo. Ele se apaga ao começar; se sobrar, o app apaga na próxima
  vez. Um arquivo de outra origem nunca é tocado, e nesse caso o jogo não abre.
- O save do jogo, ao sair, com a versão anterior guardada ao lado.

**Remover:** abra o Trinity uma última vez, para ele limpar sobras. Apague o aplicativo como qualquer outro, e depois
`3ds/Trinity/` e `trinity/`. Os saves ficam em `3ds/open_agb_firm/`.

**Se travar:** segure POWER até desligar, ligue normal e abra o Trinity sem abrir jogo: ele anota até onde o motor chegou.
