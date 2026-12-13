# CULL01 · continuação da pesquisa RE9 / POCO F5 · 13/12/2026

**Objetivo:** restaurar a geometria principal sem perder o acesso ao gameplay.
Ainda não há evidência de FULL RENDER ou de estabilidade do CULL01 na FD725.

## Ponto de recuperação

- Branch independente CULL01 a partir de UMAX02.1 `150949df1375cc767bdb54d6cbe375512b5957aa`.
  A tarefa anterior parou antes de registrar patch ou artefato CULL01 recuperável. Patamar físico:
  EXP21 original + UMAX02.1, GS01.1-000, ambos os skips, sete pares aceitos, duas rejeições
  do pixel, personagens presentes, cenário parcial, sem DEVICE_LOST registrado.
- Upstream vkd3d-proton `91320c71a02fcd8852d427c73c8e7cd2351cdb14` e submódulos exatos.
  O diff produzido pela base confere SHA-256 `0db5ddc2aae351b2aaab200d0614bca4914f2418c75631d7978e9470b21c7dbc`.
- Nenhuma troca de Turnip, QSA, GS01.1, Wave, heap, bypass, técnica UMax ou versão anterior.
  Estado anterior e configurações em [UMAX02.1](../umax021/README.md).

## Decisões e execução

1. Verificar diretamente o módulo privado do PersistentClusterCulling e o caminho RR da FD725.
   Não publicar shaders, capturas, dados de jogo ou logs pessoais.
2. Ativar só o dispatch direto de b677d48c0873c782 em lotes ordenados, conservando 256 grupos
   e a fila original. Manter d4a17001fc5d0f80 (sombras) ignorado por padrão no experimento.
   Sem espera de CPU, alteração de bytecode, recompilação forçada ou sincronização global.
3. O módulo capturado tem local size 32×1×1 e apenas SubgroupSize como BuiltIn. Conta trabalho
   de forma dinâmica, sem barreira de execução entre os 256. A fila admite processamento local
   quando o CAS não publica; o contador de produtores não é uma contagem fixa de 256.
   Isso não demonstra que o jogo respeita os contratos de inicialização, nem elimina watchdog.
4. As duas chamadas indiretas principais do log são **gravações**, não conclusões. Testar separadamente
   as sequências Vulkan reais em cargas sintéticas e a integração do gravador.
5. As mensagens de IA são de consulta CPU a VA não mapeada. Preservar avisos e código de ligação;
   não deduzir relação causal com o culling nem fabricar endereços.

## Controle de integração

Cinco frentes separadas: recuperação; gravador e seleção; FD725; indiretos/UMax; VA e regressões.
Revisão e integração centralizadas. O patch final passou por nova revisão da seleção, do cache,
da cópia de estado por valor até a timeline, das dependências, dos testes e do conteúdo do WCP.

## Alterações integradas

- [Incremental sobre UMAX02.1](CULL01.patch) e [diff integral sobre 91320c71](full-from-91320c71.patch).
  Quatro arquivos upstream no incremental: `libs/vkd3d/device.c` (perfil e chave), `cache.c`
  (sufixo por lote), `command.c` (emissão, skips e aposentadoria da submissão) e `vkd3d_private.h`
  (estado por dispositivo/lista/submissão). Sem mudanças em tradução DXIL, shaders, UMax,
  mapa de endereços, IA, Turnip ou distribuição de bibliotecas de terceiros.
- `build.sh`, `package.py`, testes em `tests/`, instruções e manifestos locais.
  Artefato novo: `artifacts/RE9-VKD3D-CULL01.wcp`, versão interna RE9-A725-CULL01/10501,
  quatro DLLs compiladas do fonte, sem dumps. WCPs anteriores e seus manifestos preservados.
- `VKD3D_RE9_CULL01_BATCH` desligado (ausente ou 0) não muda as escolhas originais.
  Ligado: re9.exe exato, driver MESA_TURNIP, nome com Adreno (TM) 725, UMAX02=1, GS01.1-000,
  descriptor buffer sem heap/embedded. Valores exatos 1, 2, 4, 8, 16, 32, 64 ou 128.
  Primeiro teste: 8 (32 envios). É uma hipótese para limitar concorrência sem concentrar toda
  a cena num único grupo. Não é um número de residências medidas no chip. Dispositivo ou lote
  incompatível no perfil ativo mantém o principal ignorado e registra o motivo.
- Só divisão direta 256×1×1 sem predicação, fora de render pass, em lista DIRECT ou COMPUTE.
  Forma não contemplada nesse caminho fica ignorada no modo ativo. Não converte ExecuteIndirect
  para direto. Não duplica o caminho de predicação. SKIP_SUSPECT2=1 vence a divisão.
  Nos lotes, a dependência de storage write para storage read/write tem escopo compute→compute.
  Não é um flush de todos os estágios. Publicação posterior para consumidores, transição a
  INDIRECT_ARGUMENT e sincronização entre filas continuam com o contrato D3D12 e o VKD3D
  anteriores. Não assumir que todo contador de saída já é um triplo de argumentos.
- O identificador da interface e o nome do cache separam o lote do arquivo da UMAX02.1.
  Nenhuma limpeza de cache. No caso de caminho longo, o cache em disco fica desativado em vez de
  truncar o sufixo e colidir com a referência.
- Três bits marcam lotes do principal e gravações das duas fases indiretas de 07e4… e 2da5…
  na lista. A cópia por valor acompanha ExecuteCommandLists e a espera já existente do último
  sinal da submissão; a mensagem `retired submission` exige conclusão positiva do callback,
  não é emitida em falha e sai no máximo uma vez por alvo. Não há espera ou readback extra.
  Não equivale a medir argumentos não nulos nem a provar a conclusão de outros frames.

## Progresso e escopo da hipótese

Árvore EXP21 reconstituída na revisão: `d47a210f5f45233339eed1ca0f6d94a58665421b`
([recuperação](https://github.com/nandinho00/RE-Turnip-A725/blob/76d3312a9b72f7b120a42d395a7fbdb2bd6570c1/recovery/README.md)).
FD725 herda `round_robin_errata` na tabela A7xx. A extensão não semântica de dxil-spirv,
opcode 15, consta no módulo b677 capturado: tradutor SPIR-V → NIR
`occupancy_bounded_workgroup_fairness` → IR3 `cs.round_robin_mode` → Turnip
`COMPUTERRMODEEN`. No EXP21, IR3 limita a oito waves ativas por esse cálculo de ocupação,
elevando a reserva de registradores (mínimo calculado de 20 full GPR para wave64).
Isso não significa oito grupos em toda a GPU, nem garante a admissão de grupos ainda não
escalonados. A solicitação por entrada não foi removida pelo modo global 000. Não se comprova
o binário nativo ativo em cada frame pelo SPIR-V arquivado.
[Contexto do Mesa](https://gitlab.freedesktop.org/mesa/mesa/-/merge_requests/41562)
e [modelo de memória Vulkan](https://docs.vulkan.org/spec/latest/appendices/memorymodel.html).

A captura do b677 tem SHA-256 `289c85f64cb33b2176925033c99622540f741b0dce79ae21e9c7ca06119b1f6e`.
O log da FD725 indica subgrupo 64 para grupo de 32. Não há BuiltIn de índice global, identificador
de grupo ou dimensões de dispatch. Um líder por subgrupo adquire e readquire tickets no UAV
base+2, palavra 2, até esgotar a quantidade da palavra 1; não existe um trabalho fixo por grupo.
A fila de 2.064 bytes é a tabela UAV na base, DWORDs 0–511 para tokens, 512 pendentes,
513 produtores ativos, 514/515 tickets de leitura/escrita. O CAS32 publica um token inteiro
no slot; UMin com zero o retira. Há tentativas de publicação limitadas a quatro no laço inicial
e processamento local de tokens não publicados. O teste de término observa trabalho pendente
e produtores ativos, sem esperar pela entrada de 256 grupos. A barreira de execução é de
workgroup, não de dispositivo. Os atomics da captura são Relaxed, escopo QueueFamily.

A hipótese é que um subconjunto de trabalhadores admitidos pode esgotar as sementes e drenar
a fila. Os lotes posteriores ainda executam e podem só avançar o cursor de sementes esgotadas.
O lote **não** limita o número de tarefas processadas por grupo nem divide o tempo de GPU de forma
uniforme. Uma fila mal inicializada, publicação concorrente, divergência, falta de progresso entre
grupos de um lote ou timeout ainda são possíveis. Não há prova geral de ausência de deadlock.
Os slots, atomics, entradas e UAVs de saída base+1 (pares de meshlets), base+2 (contadores)
e base+3 (índices de raster) não são limpos nem recriados pela divisão. A ordem de alocação por
atomics e os tickets de tentativa podem variar: comparar conjuntos e relações, não a sequência bruta.

## Testes finais locais · 13/12/2026

1. Base e submódulos fixados; `git diff --check` no upstream limpo de erros. Teste em índice isolado
   confirmou igualdade de árvores entre incremental e completo, e reversão integral ao conteúdo
   UMAX02.1. C extraído das fontes verificou oito larguras, 256 grupos, ordem, máscaras,
   dispositivo, perfil, rejeições, skips independentes e não emissão em callback malsucedido.
2. MinGW-w64 GCC 14.2 POSIX, Meson 1.7.0, Ninja 1.12.1: compilação release Win64/Win32.
   Há avisos de formato preexistentes no build 32. Concluídos teste Zstd, catálogo tar, perfil,
   máquinas PE, exportações, dependências, marcadores e SHA-256 do pacote e quatro DLLs.
   Segundo empacotamento dos mesmos objetos: idêntico exceto timestamp e checksum nos PE.
   O Wine do ambiente não inicializou nem para o controle `cmd /c ver`; **carga das DLLs
   Windows, importação no Ludashi e jogo não verificados aqui**.
3. Vulkan por software: Lavapipe Mesa 25.0.7, LLVM 19.1.7, camada Khronos 1.4.309.
   O teste privado `b677.sh` emite o código C do gravador real contra comandos Vulkan.
   Em cada rodada, 54 submissões com o **módulo original inalterado** (6 cargas × controle
   256 e 8 larguras). Dois subgrupos de 16, execução CPU serial e cargas balanceadas; não wave64.
   Inclui fila vazia e cena sintética de 48 × 352 = 16.896 meshlets, wrap e colisões.
   Mais 99 submissões com **somente LocalSize 16** em cópia temporária, um subgrupo ativo e
   cargas também ímpares. Essa adaptação do teste não está na build. A tentativa de impor
   vetor de 1.024 bits ao Lavapipe abortou no host; as validações utilizaram 512 bits.
   Três repetições completas, além da rodada final: passaram fences, guardas, cursor, slots vazios,
   contadores finais, cada par objeto/meshlet exatamente uma vez e permutação válida no remapeamento
   de raster, para todos os lotes e o controle. Isso não reproduz recursos reais do cenário.
4. Os 8 SPIR-V arquivados e 16 transformações passaram `spirv-val --target-env vulkan1.3`.
   Criação dos 7 pares compute com mutable descriptor buffer sem erros de validação registrados.
   Pixel a6abd6924b9550dc só offline, nunca repetido no WCP. Os módulos reais dos produtores
   não foram despachados com dados da cena. Gravador UMax: 14.336 replays de CPU com sete hashes,
   comandos diretos/indiretos, pipelines, restauração e barreiras. Vulkan sintético: 96 submissões
   com argumentos gerados pelo primeiro compute na GPU lógica (92 com trabalho, 4 vazias),
   duas fases no mesmo buffer/offset, fence, leitura de argumentos e sentinelas e comparação
   de 64 células com oráculo uint64. Inverter as fases falhou como esperado no controle negativo.
5. O teste antigo `umax02/test.sh` isoladamente dava VUID-RuntimeSpirv-vulkanMemoryModel-06265
   na camada Khronos por desativar DeviceScope enquanto o GLSL de teste usa escopo Device.
   `tests/legacy_visibility.sh` habilita a capacidade suportada só em uma cópia do host de teste:
   32 rodadas diretas + 32 indiretas passaram sem VUID. Não muda os módulos reais QueueFamily,
   o código anterior ou as DLLs.
6. Build nativo Linux do mesmo upstream: 2.111 verificações, zero falhas e zero skips nos
   nove filtros de `tests/native.sh` (GPU VA, index buffer, ExecuteIndirect, offsets VBO, estado,
   predicação e multidispatch). A primeira janela agregada de 60 s não comportou a predicação;
   o teste isolado terminou com 1.570 verificações. O executável nativo de teste sob o nome
   de perfil re9.exe no Lavapipe foi rejeitado corretamente pelo seletor FD725 em BATCH=8;
   26 verificações VBO passaram em BATCH=0 e mais 26 no modo incompatível, sem alterar a chave.
7. Leitor de logs: quatro testes sintéticos e duas capturas originais. UMAX02 (~289,3 s)
   tinha 3 pares e 6.590 rejeições Int64Atomic, sem avisos IA registrados; UMAX02.1 (~290,7 s)
   tinha 7 pares e apenas duas rejeições do mesmo pixel. Os 1.222 avisos IB e 6.110 VB ocorreram
   em 13,286 s e formam grupos exatos de 5 VB depois de cada IB, filtrando por processo/thread.
   Não são contagens de endereços únicos ou draws. Os avisos em IASetIndexBuffer/IASetVertexBuffers
   vêm da consulta CPU de BufferLocation não zero no mapa de alocação, não do parser indireto.
   Cenas e volume de binds válidos não estão controlados. Não concluir regressão nem descartar
   correlação indireta via fluxo do aplicativo. Nenhum endereço ou contador foi inventado.

## Próximo bloqueio e decisão

Apenas o teste físico pode estabelecer se houve restauração do cenário, estabilidade e progresso
no EXP21 real. [Primeiro teste e retorno](README.md). Não confundir `pair`, `recorded`,
`submit` e `retired submission`. Sem alteração visual mesmo com aposentadoria dos três alvos,
comparar avisos IA na mesma cena e investigar vínculo de vida útil dos buffers e o produtor dos
argumentos antes de experimentar sombras. Se o perfil rejeitar o dispositivo, conferir a linha
`CULL01 incompatible`. Se travar, retornar às duas exclusões e ao WCP anterior, sem ampliar lotes.
