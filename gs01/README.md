# GS01 — perfil global RE9

Base NX02v1 ab5d85269405b873ad0308c04549c8a77a8daf13 com VKD3D-Proton
91320c71a02fcd8852d427c73c8e7cd2351cdb14 e dxil-spirv 7ce4a2d2aae92fd4a078c10a59178bafa0668af0.
Adaptação exclusiva da reconstrução GameSir 0001 (74bf7a8347c1d12376719c0907e116e30961c9af).
A base privada e a equivalência binária da GameSir permanecem desconhecidas.

## Alteração

Em device_workarounds.c, após copiar a regra exata de re9.exe, agrega
DESCRIPTOR_HEAP_ROBUSTNESS, CLAMP_WAVE_SIZE_TO_THREAD_GROUP32 e ENABLE_FAIR_SCHEDULING
ao quarto campo global_quirks. A tabela gerada pelo JSON, os defaults e o
fallback RE Engine ficam intactos. A máscara do perfil é 0xC00010000.
Outras flags do dispositivo podem somar bits à máscara efetiva.
A seleção independe dos hashes e de VKD3D_RE9_TRANSLATOR_QUIRKS.
O bypass herdado do R09 continua experimental e não emula Atomic64.

O cache interno ganha o sufixo .gs01.cache e seu arquivo .write.
vkd3d_compute_shader_interface_key inclui a máscara global e o identificador
RE9-GS01-v1. A validação das bibliotecas e PSOs usa essa chave. Os caches do
Turnip e do jogo não são apagados nem modificados por esse mecanismo.

## Teste inicial no POCO F5

Feche o contêiner, importe artifacts/RE9-VKD3D-GS01.wcp como VKD3D no
Ludashi e selecione RE9-A725-GS01 (10301) com EXP21 original. Mantenha o
mesmo save, resolução e opções gráficas. Use as variáveis abaixo.

```ini
VKD3D_RE9_A725_BYPASS=1
VKD3D_RE9_NX02=1
VKD3D_RE9_SKIP_SUSPECT=1
VKD3D_RE9_SKIP_SUSPECT2=1
VKD3D_RE9_SUBGROUP_MIN=1
VKD3D_SHADER_MODEL=6_6
VKD3D_DEBUG=err
VKD3D_LOG_FILE=./gs01.log
```

Deixe ausentes VKD3D_RE9_TRANSLATOR_QUIRKS, VKD3D_RE9_FRESH_SHADER,
VKD3D_RE9_COMPUTE_SYNC, VKD3D_SHADER_DUMP_PATH, VKD3D_SHADER_QUIRKS e
IR3_SHADER_DEBUG. Evite overrides de robustez ou desativação dos perfis.
Não force recompilação. O primeiro uso do cache separado pode ser demorado.
Observe a mudança de cena do menu, carregamento e 30 s de gameplay se possível.
Registre geometria, personagem, pausas e recuperação. Guarde gs01.log da pasta
do jogo, mesmo em falha. Volte ao NX02v1 original selecionando o WCP anterior.
Somente após estabilidade considere liberar um alvo por vez.

## Leitura dos registros

- GS01 active indica correspondência exata. entries=2 default=0x0 é o esperado.
- GS01 device mostra a máscara efetiva e a chave da primeira GPU inicializada.
  heap indica EXT_descriptor_heap, db indica descriptor buffer em uso,
  embedded indica representação mutable embutida. pad_required é a decisão
  do alocador. A decisão sozinha não prova alocação.
- GS01 descriptor-buffer registra os contadores do primeiro heap visível
  CBV/SRV/UAV nesse caminho após o padding e antes de ajustes adicionais.
  Um incremento de 1 confirma o cálculo de reserva, sem garantir criação
  bem-sucedida nem proteção de todo acesso.
- GS01 DXIL aparece após o conversor aceitar as opções, uma vez por combinação
  de alias e heap_lowering (até quatro). robust_option=0 indica ausência da
  opção específica no conversor nesse caminho. A reserva ainda pode ocorrer.
  Na FD725 original espera-se db=1, embedded=0 e robust_option=0 pelo limite
  de tamanho dos descritores. Confirmar pelo log. Um hit de cache pode omitir
  a linha DXIL. O sinal fair não garante progresso em hardware.
- NX02v1 skip=1 marca omissão do Dispatch direto. Não comprova execução.
  Os marcadores GS01 usam nível err para aparecer no log reduzido.

## Reprodução e verificação

No upstream fixado com submódulos recursivos aplique gs01/full-from-91320c71.patch
em árvore limpa OU use a sequência do workflow atualizado para aplicar
gs01/GS01.patch sobre NX02v1. Não combine os dois métodos.
Build local LLVM-MinGW 23.1.7 e Meson 1.12.1 release, enable_trace=true,
enable_tests=false e enable_extras=false. Para cada cross file build-win64.txt
e build-win32.txt use os alvos libs/d3d12/d3d12.dll e libs/d3d12core/d3d12core.dll.
Na raiz do projeto execute python3 tools/package.py e empacote com
tar --zstd -cf RE9-VKD3D-GS01.wcp -C package profile.json system32 syswow64.
Hashes de reconstruções podem variar com a ferramenta e timestamps.

Após build-64, execute python3 ../gs01/check.py dentro de upstream.
O teste de host extrai a tabela gerada, o trecho de seleção e a função de
configuração do conversor. Simula o recebimento de opções. Verifica as duas
entradas, um nome desconhecido, ausência de nome, controle de outro aplicativo,
máscara, alias ligado/desligado e limitação de logs. PASS local.
Reaplicação do workflow e comparação dos dez arquivos modificados passaram.
Tar zstd reaberto e conferido com os quatro PE e o mapa NX02v1.
Importação e execução no Ludashi permanecem pendentes.
