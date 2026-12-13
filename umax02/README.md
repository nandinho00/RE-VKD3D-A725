# RE9 UMAX02 • redução por repetição de dispatch

Experimento funcional para FD725. Base GS01.1 4686a7402f6b7a0934b5b3857f35dcfea1ccb6d1,
upstream 91320c71a02fcd8852d427c73c8e7cd2351cdb14 e dxil-spirv 7ce4a2d2aae92fd4a078c10a59178bafa0668af0.
EXP21 original sem alterações. UMAX01 continua em sua própria branch.

## Teste

Selecione RE9-A725-UMAX02 com a EXP21 original. Mantenha o mesmo save e resolução do GS01.1-000.
Use o log integrado. Remova VKD3D_RE9_UMAX01, VKD3D_SHADER_DUMP_PATH, VKD3D_LOG_FILE,
VKD3D_RE9_FRESH_SHADER, VKD3D_RE9_COMPUTE_SYNC, IR3_SHADER_DEBUG e VKD3D_RE9_TRANSLATOR_QUIRKS.
Não force computeroundrobin. Preserve os caches.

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

Teste a mesma cena por 15–30 segundos, guarde o log e uma captura. UMAX02 active
confirma o perfil. pair indica criação dos dois pipelines. recorded indica gravação
dos comandos, sem atestar conclusão na GPU. Para controle desligue UMAX02 com 0
e reinicie o contêiner. Sem a variável a alteração fica desligada.

## Contrato

O transformador em libs/vkd3d/umax02.h conserva o índice calculado pelo shader,
a tabela de descritores, o stride 8 e o escopo da operação. O retorno original
precisa estar morto. O código ativo limita-se a 07e43d096e42a457, 0ba12036091e60e2
e 1cdc3417fdb87b17. Requer descriptor buffer sem descriptor heap nem DGC.
Substitui a célula uint64 por uma estrutura de dois uint32 nos offsets 0 e 4.
O primeiro passe faz UMax na alta e AND atômico na baixa com zero se a alta
cresceu, ou com todos os bits 1 se não cresceu. Todos os ANDs comutam.
Assim preserva a baixa inicial exatamente quando a alta inicial vence ou empata.
Após a dependência de memória, a alta é estável. O segundo passe usa AtomicLoad
e UMax da baixa somente para a alta vencedora (zero é o elemento neutro).
O máximo prévio entra na redução. Não se combinam máximos independentes.

O limite de nós do protótipo EXP15–20 não tinha garantia de capacidade. Aqui
os temporários são registradores e um segundo pipeline por PSO, sem lista ou
reserva por pixel. command.c repete o dispatch direto ou indireto com o mesmo
estado, inclusive a predicação. Restaura o pipeline e publica as escritas
para compute e fragment na fila direta. A ordem de cada dispatch reduzido
preserva máximos de faixas sobrepostas dentro da mesma fila. Nenhum endereço
é guardado para resolver depois da reutilização. As demais dependências D3D12
continuam necessárias, inclusive entre filas. O custo inclui repetir o cálculo.
O cache tem identidade própria. Cada PSO alvo é retraduzida para obter ambos
os módulos. A extração de recursos e a validação normal são aplicadas aos dois.
O bypass OPTIONS11 preexistente permanece separado.

Premissas do experimento: entradas e argumentos imutáveis entre passes, sem
alias de leitura com o destino, candidatos reproduzíveis nos dois pipelines,
sem observação concorrente das palavras ou escritores de outras filas. O driver
não consegue verificar esses contratos dinâmicos integralmente. Contadores de
estatísticas de dispatch podem crescer. A implementação não oferece Atomic64
geral. O pixel a6abd6924b9550dc tem lowering validado offline. Repetir seu draw
sem garantia de cobertura idêntica e ausência de efeitos de profundidade,
stencil, queries e demais estágios seria inseguro. Continua com validação
original no WCP. 2da56519650e5bc6 e outros desconhecidos também.

Em device_workarounds.c o modo ativo restringe o fair scheduling à seleção
por entrada do upstream na FD725, removendo a expansão global do perfil.
No controle 000 já era seletivo. Não resolve por si só o progresso dos shaders
persistentes. Os skips e as proteções de ocupação IR3 ficam intactos.

## Reprodução

Aplique full-from-91320c71.patch à árvore upstream com submódulos ou siga
.github/workflows/build.yml para aplicar UMAX02.patch sobre a árvore preparada
GS01.1. O binário publicado foi compilado incrementalmente com LLVM-MinGW.
O workflow usa a toolchain da distribuição.

Execute bash umax02/test.sh com o SDK Vulkan, glslang e SPIRV-Tools.
Opcionalmente acrescente a pasta de pares DXIL/SPV e o diretório de build
nativo Meson do upstream. Os shaders do jogo não estão no repositório.
O teste adapta o harness de tests/atomic64 do projeto Turnip.
No Lavapipe Mesa 25.0.7 com descriptor buffer, sem habilitar shaderBufferInt64Atomics,
o shader de teste passou 32 rodadas diretas e 32 indiretas com 4096 candidatos,
61 células em disputa e três sentinelas. Os oito módulos de cada conjunto
(arquivado e retraduzido com assinatura de teste) passaram spirv-val Vulkan 1.3.
As seis pipelines compute retraduzidas foram criadas no Lavapipe sem despachar
os dados reais do jogo. Não houve teste no Wine, no aparelho ou no RE9.
