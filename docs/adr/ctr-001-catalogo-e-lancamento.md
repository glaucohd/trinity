# ADR-CTR-001: catálogo e lançamento de jogos 3DS

**Estado:** catálogo e E1 implementados. O salto (E1) ainda não foi provado em um console.

## Evidência
- O Luma dá ao `.3dsx` os serviços `am:net`, `ns:s`, `cfg:u` e `fs:USER`, e acesso total ao FS
  ([hbldr.c](https://github.com/LumaTeam/Luma3DS/blob/78d2a27cc92220bde8365caa48e3291363f2e253/sysmodules/loader/source/hbldr.c#L284)).
- O Homebrew Launcher, também `.3dsx`, já lista títulos com `AM_GetTitleList` e lê nome e ícone (SMDH) com
  `FSUSER_OpenFileDirectly`
  ([titles.c](https://github.com/devkitPro/3ds-hbmenu/blob/5a0110a6e8f790c1b6a621e91ed6c733ebfcefd7/source/titles.c)).
- `AM_GetTitleInfo` devolve Title ID, tamanho e versão.
- O README do `app_launch` diz que ele não funciona pelo Homebrew Launcher. Mas o Luma liga `RUNFLAG_APTCHAINLOAD` no
  `.3dsx`, e a libctru usa esse salto de aplicativo para voltar ao launcher. O salto existe; falta provar com outro título.

## Respostas ao adendo
1. **Enumerar por `.3dsx`:** sim para base, update e DLC no SD, NAND e cartucho. Confirmar no console.
2. **Associação:** pelos 32 bits baixos do Title ID, com a categoria nos altos: `00040000` jogo, `0004000E` update,
   `0004008C` DLC, `00040010` app de sistema, `00040002` demo. Nunca por nome. Região vem do SMDH.
3. **Versão:** base e update têm cada um a sua. Falha da consulta é "desconhecido"; lista lida sem o título é
   "não detectado". Versão efetiva fica "desconhecida" até ser comparada com o HOME Menu.
4. **Lançar:** E1 `aptSetChainloader`; E2 `NS_RebootToTitle`; E3 app instalado, que exige aprovação à parte. Nessa ordem.
5. **Firmware mínimo:** não achamos fonte confiável antes de abrir. O sistema decide e mostramos o erro dele.
6. **Recursos nativos:** nos três caminhos quem executa é o Horizon, então 3D, saves e controles não passam pelo Trinity.
   Comparar com o HOME Menu.
7. **Fork:** nenhum necessário.

## Decisão
`CtrCatalogAdapter` só leitura com AM e FS, e classificação pura em `domain`, testada com fixtures. Só `00040000` e
`00040002` aparecem na biblioteca. Jogar usa o E1 a pedido do Glauco (26/12/2026): confirma o título com
`AM_GetTitleInfo`, chama `aptSetChainloader` e sai. Jogos de DS usam o mesmo salto para o TWiLight Menu++. Falta de update ou DLC nunca bloqueia.

DLC presente significa conteúdo instalado, não direito de uso. Homebrew instalado também usa `00040000` e pode aparecer
como jogo; não há marca confiável para separar.

## Riscos
Os experimentos E1 e E2 fecham o app e podem reiniciar o console. Usar um jogo sem save valioso.
