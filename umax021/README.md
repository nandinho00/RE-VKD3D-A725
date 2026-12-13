# UMAX02.1 • sete produtores compute da captura UMAX01

Base UMAX02 b73228d16e9a3b0657bc09dc973121b0d3bf9334 sobre GS01.1-000.
EXP21 original intacta. Patch incremental sobre UMAX02 e patch completo sobre
91320c71a02fcd8852d427c73c8e7cd2351cdb14. A receita está em .github/workflows/build.yml.

## Captura de 13/12/2026, 05:45:56

Os dois ZIPs passaram no CRC. O log contém 24 gravações bem-sucedidas,
perfil 000, db=1, heap=0, ambos os skips observados e nenhum VK_ERROR_DEVICE_LOST textual.
Os oito DXIL conferem pelo FNV-1. Em todos, dxc -dumpbin mostra um único
dx.op.atomicBinOp.i64 de tipo 7, RWVisibilityStructuredBuffer u0 space0.
Todos os SPIR-V mostram um único OpAtomicUMax unsigned 64 sem uso posterior,
escopo QueueFamily (5), Relaxed (0), stride 8. O hash é do bytecode DXIL.

|Hash|Estágio|Avisos Int64Atomic|WCP|
|---|---|---:|---|
|07e43d096e42a457|CS|8067|UMAX02|
|2da56519650e5bc6|CS|6406|adicionado|
|714a4b300eafeae8|CS|2|adicionado|
|0ba12036091e60e2|CS|1|UMAX02|
|1cdc3417fdb87b17|CS|1|UMAX02|
|75815e8c51168802|CS|1|adicionado|
|86b7ac3c3ba8ff47|CS|1|adicionado|
|a6abd6924b9550dc|PS|2|validação original|

Os avisos indicam tentativas de criação de PSO. Não quantificam trabalho da GPU.
Os sete compute usam 128x1x1, três stores em Workgroup, uma barreira interna
Workgroup/Workgroup 0x108 e UAV na tabela 2, offset 0, set 2 binding 0, índice
no offset 8 das push constants. 714a e 86b7 também amostram textura com LOD
explícito. O pixel EarlyFragmentTests usa tabela 0, offset 11, set 2 binding 0,
índice no offset 0 mais 11. A assinatura não identifica a alocação física.

## Implementação e limites

Amplia a lista do UMAX02. Mantém o algoritmo, as dependências e as restrições
de umax02/README.md. A repetição exige entradas estáveis e candidatos reproduzíveis
sem leitura concorrente do destino. Não há suporte geral Atomic64. O pixel segue
excluído porque dois draws podem alterar a cobertura, profundidade e queries.
Cache de PSO isolado. Logs limitados por hash e tipo de dispatch.
Não altera Round Robin, os skips ou o driver.

Execute bash umax021/test.sh PASTA_UMAX01 com upstream preparado, Vulkan SDK
e Lavapipe. Passaram spirv-val Vulkan 1.3 os 8 originais e 16 transformados.
As 14 pipelines compute dos módulos capturados foram criadas no Lavapipe com
layout de teste, descriptor buffer e set 2 binding 0 mutable (UBO/SSBO), sem
ativar atomics de 64 bits. Os shaders reais não foram despachados nesse teste.
Não houve teste físico desta versão. Nenhum shader proprietário foi publicado.

## Ludashi

Importe RE9-VKD3D-UMAX02.1.wcp, selecione EXP21 original e mantenha a mesma
configuração do UMAX01. Retire VKD3D_RE9_UMAX01 e ative VKD3D_RE9_UMAX02=1.
Sem dump, fullsync, recompilação forçada ou VKD3D_LOG_FILE.

```ini
VKD3D_RE9_UMAX02=1
VKD3D_RE9_A725_BYPASS=1
VKD3D_RE9_NX02=1
VKD3D_RE9_SKIP_SUSPECT=1
VKD3D_RE9_SKIP_SUSPECT2=1
VKD3D_RE9_SUBGROUP_MIN=1
VKD3D_SHADER_MODEL=6_6
VKD3D_DEBUG=warn
VKD3D_RE9_GS01_ROBUSTNESS=0
VKD3D_RE9_GS01_WAVE_CLAMP=0
VKD3D_RE9_GS01_FAIR_SCHEDULING=0
```

Use a mesma cena por 15–30 s. Guarde log Winlator e imagem.
UMAX02.1 pair confirma a criação das pipelines. recorded confirma apenas
a gravação dos dois comandos. Para desativar use VKD3D_RE9_UMAX02=0 e reinicie.
