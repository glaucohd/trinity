# ADR-001: launcher próprio sobre Horizon e Luma

**Estado:** proposto, aguarda revisão cruzada.

**Decisão:** app `.3dsx` original em userland, com adaptadores pequenos para cada modo.

| Alternativa | Por que não |
|---|---|
| Fork do AuroraOS | Sistema próprio, em beta; jogos 3DS dependem do Horizon, que ele substitui |
| Híbrido, um `.firm` como menu | Código privilegiado para só navegar; perde títulos e serviços do Horizon |
| Fork do Homebrew Launcher | Resolve outro problema; aproveitamos só as APIs que ele demonstra |

**Consequência:** GBA e DS exigem reboot ou troca de firmware, e a interface precisa dizer isso.
**Rollback:** apagar a pasta do app.
