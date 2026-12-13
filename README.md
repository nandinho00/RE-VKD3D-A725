# RE-VKD3D-A725
Experimental VKD3D-Proton for Adreno 725 and Resident Evil Requiem on Android.

## Branch experimental WRAP01

**[WCP WRAP01](artifacts/RE9-VKD3D-WRAP01.wcp)** · [Teste e retorno](wrap01/README.md) · [Contexto e validações](wrap01/CONTEXTO.md) · [SHA-256](wrap01/SHA256SUMS)

Corrige, por opção, o cálculo do endereço de geometria de sete shaders compute. Mantém o CULL02 e o EXP21 original. Não é confirmação de estabilidade na Adreno 725.

## Histórico: CULL02

**[WCP CULL02](artifacts/RE9-VKD3D-CULL02.wcp)** · [Perfil local8 e retorno à referência](cull02/README.md) · [Contexto, KGSL e testes](cull02/CONTEXTO.md) · [SHA-256](cull02/SHA256SUMS)

A variante local8 mantém o EXP21, a UMAX02.1 e os lotes de oito grupos. No shader principal reconhecido, cada grupo termina os blocos que assumiu sem esperar indefinidamente pelos demais. No POCO F5, passou do menu. Com o EXP21 e IR3_SHADER_DEBUG=fullsync, o usuário relatou a primeira gameplay com cenário completo, seguida de congelamento.

## Histórico: CULL01.1

**[WCP CULL01.1](artifacts/RE9-VKD3D-CULL01.1.wcp)** · [Perfil guard8 e retorno à referência](cull011/README.md) · [Contexto e testes](cull011/CONTEXTO.md) · [SHA-256](cull011/SHA256SUMS)

Correção de ativação do culling principal na FD725, com ambos os skips legados em 1. Use o EXP21 original. O caminho guard8 ativou no aparelho, mas não evitou os timeouts da GPU nas duas execuções analisadas.

## Histórico: CULL01

**[WCP CULL01](artifacts/RE9-VKD3D-CULL01.wcp)** · [Configuração e retorno à UMAX02.1](cull01/README.md) · [Contexto, testes e limites](cull01/CONTEXTO.md)

Reativa o culling principal por opção. Não é uma confirmação de FULL RENDER no aparelho.
