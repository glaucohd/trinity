# Arquitetura

```
main ── presentation ── domain
  └──── platform/ctr ───┘
```

- `domain`: tipos e regras puras. Não conhece libctru.
- `platform/ctr`: leitura dos serviços do console, devolve tipos do domínio.
- `presentation`: `Canvas` (citro2d, duas telas) e as telas.

- `application`: biblioteca em memória. `infrastructure`: scanner de ROMs e preferências.
- `platform/ctr/title_catalog`: lista os títulos 3DS com AM e FS, só leitura. A classificação fica em `domain/ctr_title`.

Lançamento é Parte II.

## Contrato dos adaptadores de lançamento (previsto)

`probeCapabilities`, `validate`, `prepare`, `launch`, `recoverPendingSession`. No MVP só
existem as versões Mock e Disabled, e nenhuma inicia firmware.

## Escrita no SD
O app grava somente em `sdmc:/trinity/`.
