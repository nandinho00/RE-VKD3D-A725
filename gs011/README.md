# GS01.1 — isolamento da regressão de inicialização do RE9

[WCP único](../artifacts/RE9-VKD3D-GS01.1.wcp) · [Patch sobre GS01](GS01.1.patch) · [Patch completo](full-from-91320c71.patch) · [SHA-256](SHA256SUMS)

Base GS01 fc7b2aa264591050e5927fdce9eee3d7e47709df, NX02v1
ab5d85269405b873ad0308c04549c8a77a8daf13 e upstream
91320c71a02fcd8852d427c73c8e7cd2351cdb14. Turnip EXP21 original.

## Evidência e comparação de inicialização

No POCO F5, NX02v1 chegou à gameplay anteriormente. GS01 falhou na abertura.
O log do Ludashi de 13/12/2026 às 04:07:53 confirma o perfil (382), o caminho
heap=0 db=1 embedded=0 pad_required=1 (478), o bypass OPTIONS11 (650), o aviso
de alinhamento (660), início da criação de swapchain (703) e opções DXIL
aceitas para 9699fb1be9d79961 (712). A linha 713 agenda gravação de cache.
O log não registra DEVICE_LOST, exceção fatal, alocação visível com padding
concluída ou execução de culling. O marcador DXIL registra a primeira configuração
por interface, sem identificar o shader que falhou. Uma entrada de cache parcial
é ignorada por d3d12_pipeline_library_read_blob_stream_format. Houve progresso
após esse aviso. Não há causa comprovada.

* libs/vkd3d/device_workarounds.c e libs/vkd3d-shader/vkd3d_shader_main.c.
  NX02v1 conserva as regras por nome de PersistentClusterCulling e
  PersistentShadowClusterCulling e o reforço R09 opcional por hash.
  GS01 soma 0xC00010000 no perfil exato do RE9. GS01.1 soma somente os bits
  escolhidos. As duas regras e o fallback upstream permanecem. O bit 0x4
  INVARIANT_POSITION explica a diferença entre profile e global na captura.
* libs/vkd3d/resource.c, d3d12_descriptor_heap_require_padding_descriptors
  e d3d12_descriptor_heap_create_descriptor_buffer. Sem outros overrides,
  a robustez ativa a reserva de um slot em CBV/SRV/UAV, altera contagem,
  tamanhos e potencialmente offsets dos conjuntos seguintes. Também eleva
  a capacidade mínima de samplers visíveis. O laço copia o mesmo payload
  nulo por tipo para a contagem ampliada. MUTABLE_EXT usa SAMPLED_IMAGE
  nesse preenchimento. Samplers e conjuntos sobrepostos ficam fora do laço.
  Não se presume que NULL seja zero. pad_required é uma decisão. O marcador
  after_pad precede a alocação e não prova sucesso.
* libs/vkd3d/state.c, d3d12_root_signature_may_require_global_heap_binding.
  A mesma decisão pode acrescentar contagem e vínculos internos de CBV/SRV/UAV
  inclusive sem a flag DIRECTLY_INDEXED. Com ela, o caminho já é necessário.
  Não há alteração de formatos de SSBO ou descritor.
* libs/vkd3d-shader/dxil.c, vkd3d_dxil_converter_set_quirks. O caminho físico
  observado não usa RAW_VA_ALIAS_DESCRIPTOR_BUFFER nem HEAP_LOWERING. Portanto
  robust_option=0 nesse registro, mesmo com padding. Clamp e fair atingem
  outras traduções quando globais. O primeiro afeta consultas elegíveis de
  tamanho de subgroup. O segundo solicita o sinal de workgroups concorrentes.
  O experimento não muda o tamanho físico da wave nem a sincronização.
* libs/vkd3d/memory.c, vkd3d_memory_allocation_init. O aviso compara o BDA
  após eventual realinhamento com a exigência limitada a 64 KiB. A reserva
  condicional padded_bda é independente do padding dos descritores. O endereço
  0x4000164000 deixa resto 0x4000. Não há identificação do recurso nem vínculo
  demonstrado com a falha. O código desse alocador é comum às duas versões.

## Teste no Ludashi

Importe o WCP, selecione RE9-A725-GS01.1 e EXP21 original. Preserve resolução,
save e demais opções do controle. Encerre o contêiner antes de cada mudança.
Use o log integrado do Winlator. Não force recompilação, dump, fullsync ou
overrides extras de robustez. Deixe VKD3D_LOG_FILE, VKD3D_RE9_FRESH_SHADER,
VKD3D_RE9_TRANSLATOR_QUIRKS e VKD3D_RE9_COMPUTE_SYNC ausentes.

```ini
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

Os três últimos valores formam mode na ordem indicada. Somente 1 liga.
Ausente ou inválido vale 0. O bypass herdado não emula Atomic64.

|Modo|Máscara adicional|Uso|
|---|---|---|
|000|0x0|Controle NX02v1|
|100|0x10000|Robustez|
|010|0x400000000|Clamp|
|001|0x800000000|Fair|
|110|0x400010000|Robustez e clamp|
|101|0x800010000|Robustez e fair|
|011|0xC00000000|Clamp e fair|
|111|0xC00010000|Perfil original GS01|

Comece com 000. Se falhar, pare e compare o log com NX02v1. Se passar,
tente 100. Se falhar, volte a 000 para verificar repetibilidade. Se passar,
teste 010 e 001 separadamente. Reserve os pares para investigar interações
se os três isolados passarem. Mantenha os dois skips em 1 em todos os casos.
Anote o último ponto alcançado e, se possível, 30 s de gameplay.

GS01.1 active mostra mode e profile, GS01.1 device mostra global efetivo,
caminho e chave. O log DXIL herdado só aparece com os três bits globais
e tradução efetiva. Cada modo usa sufixo .gs011-XYZ.cache e arquivo .write
próprio. vkd3d_compute_shader_interface_key inclui o identificador da variante
e o modo além das quirks. cache.c confere a chave em blobs PSO e bibliotecas.
O cache interno do driver Vulkan e os arquivos do jogo seguem inalterados.

## Reprodução e testes locais

Siga .github/workflows/build.yml ou aplique somente full-from-91320c71.patch
no upstream fixado com submódulos recursivos. O patch incremental pressupõe
o upstream já transformado por GS01. Ferramentas locais da GS01 preservadas,
LLVM-MinGW 23.1.7, Meson 1.12.1 release, Ninja incremental, x64 e x86.
Após build-64 rode python3 ../gs011/check.py na árvore upstream. Teste local
com trechos reais e conversor simulado aprovou 8 perfis, 8 chaves e caminhos
distintos, 64 casos de opções, entradas por nome, fallback, entradas inválidas
e controle de outro aplicativo. WCP reaberto e DLLs verificadas. Importação,
inicialização e estabilidade no POCO F5 aguardam validação física.
