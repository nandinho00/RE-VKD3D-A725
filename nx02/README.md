# NX02v1 — observador de descritores de culling

Base R09 e05522a05235cbf7a6a070b67027f355c36670a9, upstream VKD3D-Proton
91320c71a02fcd8852d427c73c8e7cd2351cdb14. Somente a branch NX02-SSBO.
[WCP](../artifacts/RE9-VKD3D-NX02v1.wcp) e [hashes](../artifacts/SHA256SUMS).

## Instalação e único teste sugerido

Preserve o contêiner de referência. Importe o WCP como componente VKD3D no
Ludashi e selecione RE9-A725-NX02v1 no atalho de RE9, mantendo o Turnip
EXP21 original. Feche o contêiner antes de mudar as variáveis. Remova
VKD3D_SHADER_DUMP_PATH e VKD3D_RE9_FRESH_SHADER. Não acrescente sync ou
breadcrumbs. Mantenha as demais opções da referência, inclusive quirks.

```ini
VKD3D_RE9_NX02=1
VKD3D_RE9_A725_BYPASS=1
VKD3D_RE9_SKIP_SUSPECT=1
VKD3D_RE9_SKIP_SUSPECT2=0
VKD3D_RE9_SUBGROUP_MIN=1
VKD3D_SHADER_MODEL=6_6
VKD3D_DEBUG=err
VKD3D_LOG_FILE=./nx02-v1.log
```

Apenas o segundo alvo fica liberado no Dispatch direto, seguindo a combinação
histórica que chegou ao menu. Pode travar. Inicie uma vez e tente carregar
um save se possível. Encerre no primeiro erro ou após 30 s sem progresso.
Se entrar em gameplay, 10 s bastam. Guarde o log da pasta do jogo, inclusive
as linhas de falha. Se não houver NX02v1 active ou status=mapped, envie o
mesmo log sem repetir. Para voltar, selecione o R09 original, remova
VKD3D_RE9_NX02 e restaure ambos os skips em 1. Não execute ambos juntos.

## Significado e limites

O valor literal 1 ativa a observação no início do processo. A ausência da
variável preserva o comportamento R09. O diagnóstico substitui o log por
dispatch dos dois hashes por amostras limitadas. Não altera predicação,
skips, atomics, barreiras ou retorno das chamadas. Nenhum dump ou readback.

* O índice vem da posição 2 dos DWORD de push, pela tabela ou constantes
  da assinatura de raiz compute, depois de update_compute_state. O índice
  é absoluto, sem somar novamente o deslocamento da tabela. Não se trata
  de um valor lido na GPU. Assume-se o layout dos dois SPIR-V validados.
* A captura é de Dispatch direto, incluindo indicação de fallback de
  predicação. ExecuteIndirect independente não está coberto. No consumo
  da lista por ExecuteCommandLists, o heap e o descritor devem continuar
  válidos conforme o contrato D3D12. O observador consulta somente os
  metadados de CPU não embutidos do caminho descriptor buffer do R09.
  Verifica set global 2, binding 0, flags raw/UAV, máscara do slot e limites.
  O índice local do heap não é o número do set global. A VA e range são
  os da vista, conforme resource.c. O mapa VA associa VkBuffer e deslocamento
  relativo à base do VkBuffer. Aliasing pode impedir identificar um único
  ID3D12Resource. Não há garantia contra atualização posterior. Em caso
  de incompatibilidade use status, nunca interprete zeros como valores
  observados. short indica range abaixo de 2064. UINT32_MAX com pc=unknown
  é sentinela. Não há decodificação de descritor Vulkan opaco.
* submit é a ordem de entrada no observador de vkQueueSubmit2 do caminho
  de execução de listas. queue, batch e pos situam a lista. record é ordem
  de observação na CPU. signal0 é o primeiro sinal do lote quando disponível.
  Não deduza ordem de execução entre filas. skip=1 significa apenas que
  a lista que continha o ponto omitido foi enviada. skip=0 e vr=0 indicam
  comando gravado e submissão aceita, sem comprovar conclusão na GPU.
* prior-candidate é a tentativa anterior mais recente na mesma fila com
  sobreposição no intervalo de 2064 bytes, entre até 256 operações de
  CopyBufferRegion e fill Vulkan de ClearUAV observadas. Para cópia,
  pattern não tem significado. Não há leitura do conteúdo, rastreamento
  de todos os produtores, garantia de conclusão ou proteção contra reuso
  de handles. Verificar a cobertura e a ordem antes de inferir inicialização.
* first-wait-error mostra a primeira falha de espera de timeline vista e
  last-observed as últimas tentativas por alvo, sem atribuir causalidade.
  Os retornos originais e erros Vulkan permanecem. Até 168 mensagens
  adicionais NX02v1 por instância, independentes dos demais logs do R09.
  Tabela fixa de 1024 entradas, 12 eventos por command buffer. evictions
  conta colisões e descartes, inclusive de entradas antigas. Uma lacuna não
  comprova ausência de um evento.

## Reproduzir

No upstream fixado com submódulos, aplique full-from-91320c7.patch em
árvore limpa OU aplique tools/apply_r01.py e depois nx02/apply.py como
no workflow da branch. NX02v1.patch contém somente a diferença sobre R09
já transformado e substitui o segundo script. Não aplique em duplicidade.
O pacote publicado foi gerado localmente com LLVM-MinGW Clang 23.1.7,
Meson release, enable_trace=true, enable_tests=false, enable_extras=false
e os alvos libs/d3d12/d3d12.dll e libs/d3d12core/d3d12core.dll para
build-win64.txt e build-win32.txt. O workflow usa o MinGW da distribuição
e pode produzir hashes diferentes. O pacote mantém o perfil e o tar zstd
de R09 com nome e código exclusivos.

Teste local: gcc -Wall -Wextra -O2 -fsanitize=undefined -pthread nx02/test.c -o /tmp/nxtest
e execute /tmp/nxtest. O teste inclui o observador real com objetos simulados.
Valida desativação, hashes, tabela e constantes, atualização antes de Execute,
limites, fill, reuso, erro -4 e controle de volume. Não testa um driver real.
Testes de importação e de execução em Winlator continuam pendentes.
