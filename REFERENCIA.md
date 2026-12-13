# HUGGO-BASE01 | referência VKD3D limpa
2026-12-13. `git ls-remote --symref` e a consulta ao GitHub retornaram [91320c71a02fcd8852d427c73c8e7cd2351cdb14](https://github.com/HansKristian-Work/vkd3d-proton/commit/91320c71a02fcd8852d427c73c8e7cd2351cdb14) para `HEAD`/`master`. Portanto há um só build pinado para upstream atual e controle 91320. Ao avaliar um master futuro, manter este commit fixo para comparar.

Reconstruído a partir da árvore upstream limpa, sem modo G0, UMAX02.1, CULL02, WRAP01, bypasses ou skips. Mantém a base de workarounds upstream para os dois Persistent*Culling, em particular clamp de wave e fair scheduling. O G0 que foi usado no aparelho continua preservado como controle físico, não como reprodução byte a byte desta árvore.

Executar `prepare.sh` e depois `build-reference.sh` com a árvore pinada. Meson e Ninja 1.12.1, MinGW-w64 GCC 14-posix, build release com suporte padrão a breadcrumbs (`enable_trace=true`, não implica ativação no jogo). Submódulos em `submodules.ref`. Compilaram quatro DLLs, PE32+/x64 e PE32/x86; conferidos D3D12GetInterface, o identificador gerado 91320c71a02fcd8 e ausência de marcadores dos patches anteriores. A extração do WCP devolveu as quatro DLLs byte a byte. Sem verificação Ludashi/RE9 no aparelho.

- WCP limpo: HUGGO-BASE01-VKD3D-Upstream-91320c7.wcp, SHA-256 071e49c0419771cde6484c87aacc2995534b23b85a81a7f43db4615915ea2edf.
- G0 físico preservado: SHA-256 443fde3cd85973e79d36dbcb843ab629befbc1c2df2363eaf2fec00d169d2d9c.

Branches, artefatos e descoberta anteriores ficam preservados e pausados.
