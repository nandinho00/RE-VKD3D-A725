# UMAX01 • captura seletiva do RE9

Base GS01.1 4686a7402f6b7a0934b5b3857f35dcfea1ccb6d1.
VKD3D-Proton 91320c71a02fcd8852d427c73c8e7cd2351cdb14,
dxil-spirv 7ce4a2d2aae92fd4a078c10a59178bafa0668af0.
UMAX01.patch é incremental sobre a árvore preparada GS01.1.
full-from-91320c71.patch aplica-se sozinho ao upstream fixado com submódulos.
A receita incremental está em .github/workflows/build.yml.
O WCP local usa os builds incrementais LLVM-MinGW de GS01.1.
As somas correspondem ao artefato publicado. O workflow usa a toolchain da distribuição.

## Uma execução no Ludashi

Importe artifacts/RE9-VKD3D-UMAX01.wcp e selecione RE9-A725-UMAX01.
Mantenha a EXP21 original, o save e a configuração funcional do GS01.1-000.
Use o log do Winlator. Remova VKD3D_SHADER_DUMP_PATH, VKD3D_LOG_FILE,
VKD3D_RE9_FRESH_SHADER, VKD3D_RE9_TRANSLATOR_QUIRKS, VKD3D_RE9_COMPUTE_SYNC
e IR3_SHADER_DEBUG. Preserve os caches.

```ini
VKD3D_RE9_UMAX01=1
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

Entre no jogo até o gameplay, permaneça por cerca de 15 segundos e saia.
Procure UMAX01 active dir= no log. A pasta UMAX01-<tempo>-<pid> fica na raiz de
D: ou, se a criação falhar, ao lado de re9.exe. Use o mapeamento de D: do
contêiner. Cada UMAX01 file com error=0 confirma uma gravação completa.
Compacte essa pasta e o log do Winlator, inclusive se a execução for parcial.
Prioridade para 2da56519650e5bc6.dxil, .spv e .txt. Remova VKD3D_RE9_UMAX01
para desligar. Não publique os shaders proprietários no repositório.

## Limites e testes

Na seleção exata de re9.exe, libs/vkd3d/state.c chama umax_capture antes de
d3d12_device_validate_shader_meta em vkd3d_setup_shader_stage, para compute,
fallback e gráficos. O filtro está em libs/vkd3d/umax01.h. Nenhuma exportação
por padrão. O primeiro módulo disponível por hash é preservado, sem capturar
variantes subsequentes de root signature. Reservas atômicas de CPU antes da E/S
limitam a uma tentativa por formato e hash por processo, até 24 arquivos.
DXIL é o contêiner original validado por FNV-1. O SPIR-V é o recebido pelo
pipeline. Sem cópia integral adicional. CreateFileW com CREATE_NEW e WriteFile.
Um hit só com identificador pode fornecer apenas o DXIL. O slot de SPIR-V
continua disponível. Não há recompilação forçada. Ausência de um arquivo
não prova ausência de uso. Não há leitura de memória da GPU.

O TXT tem limite de 32 KiB. Os offsets word são índices de palavras SPIR-V
de 32 bits. opcode 239 indica OpAtomicUMax. Os bindings são a tabela estática
da assinatura raiz, inclusive entradas não utilizadas. Não identificam o
recurso dinâmico nem seu endereço. O tamanho do grupo nos metadados pode ser
zero quando ausente. Consulte o SPIR-V. Use opcionalmente
`python3 umax01/check.py PASTA` para conferir hashes, largura de resultados
inteiros, escopos, semântica e decorações diretas dos descritores.

Verificação local com E/S Win32 simulada, 16 threads, 64 mil chamadas com
quatro pares arquivados (07e4, a6ab, 0ba1, 1cdc), identificador antes do
SPIR-V e controle fora da lista. Foram 12 gravações, zero desligado e 12
tentativas mesmo com falha de abertura. Oito binários idênticos aos de entrada.
WCP extraído e comparado às DLLs x64 e x86. Falta validação no Ludashi.
