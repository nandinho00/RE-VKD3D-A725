# CULL02 · fila local do PersistentClusterCulling

[WCP para Winlator](../artifacts/RE9-VKD3D-CULL02.wcp) · [SHA-256](SHA256SUMS) · [DLLs](DLL.sha256) · [Contexto, evidências e limites](CONTEXTO.md) · [Patch incremental](CULL02.patch) · [Patch completo](full-from-91320c71.patch)

**Candidata experimental para RE9 no POCO F5, não confirmação de FULL RENDER.** Com CULL01.1, os lotes chegaram à GPU e uma submissão inicial terminou nas duas capturas, mas o KGSL registrou timeout depois. O novo modo mantém 32 lotes de 8 e muda como cada grupo conclui o próprio trabalho: não publica novos blocos na fila compartilhada nem aguarda indefinidamente que outro grupo termine. Drena tarefas já publicadas sem impor limite ao número real de folhas. Não muda o Turnip, a preempção ou o watchdog.

## Um único teste no Ludashi

1. Mantenha o **EXP21 original**, o mesmo perfil estável da UMAX02.1 e os dois skips em **1**. Importe o WCP e selecione **RE9-A725-CULL02** (10601) no atalho/contêiner correto.
2. Troque apenas o valor do lote, de `guard8` para **`local8`** (minúsculas). Confira estes três valores, sem duplicar as chaves:

```ini
VKD3D_RE9_CULL01_BATCH=local8
VKD3D_RE9_SKIP_SUSPECT=1
VKD3D_RE9_SKIP_SUSPECT2=1
```

3. Reinicie o contêiner, sem apagar caches. Passe pela transição que congelava. Se entrar no gameplay, compare o mesmo save por cerca de 90 s, observando piso, paredes, objetos e personagens. Uma submissão concluída ou o menu aberto não bastam. Se travar, encerre e volte à referência; não repita com outros lotes.
4. Use o log normal. Procure os marcadores abaixo e a primeira falha, se houver. Uma imagem da cena, se chegar nela, é suficiente. Não há necessidade de vídeo, dump de shader ou dmesg completo.

### Demais valores da referência (não mudar)

```ini
VKD3D_RE9_UMAX02=1
VKD3D_RE9_A725_BYPASS=1
VKD3D_RE9_NX02=1
VKD3D_RE9_SUBGROUP_MIN=1
VKD3D_SHADER_MODEL=6_6
VKD3D_DEBUG=warn
VKD3D_RE9_GS01_ROBUSTNESS=0
VKD3D_RE9_GS01_WAVE_CLAMP=0
VKD3D_RE9_GS01_FAIR_SCHEDULING=0
```

O Fair Scheduling **por shader** continua habilitado no alvo. Não force RR global, sync global, recompilação global ou opções de kernel.

### Como saber o que rodou

| Log | O que demonstra |
|---|---|
| `CULL02 wrapper build=10601` e `CULL02 core build=10601` | Carregador e núcleo corretos. O carregador sozinho não comprova o núcleo. |
| `CULL02 config batch_env=local8 main_skip=1 shadow_skip=1` | Opções lidas pelo processo. |
| `CULL02 enabled workers=8` e `local=1` | Perfil elegível. Prevê-se a chave `9eaf17ddf7b5c7d4` somente se os demais insumos forem os mesmos da captura anterior. |
| **`CULL02 b677d48c0873c782 local_owner=1 bytes=36648 identifier=0`** | Reconhecimento e troca do módulo exato, com wave64 na preparação do estágio. |
| `CULL01 recorded hash=b677d48c0873c782 workers=8 batches=32 total=256` | Gravação dos lotes. Os rótulos CULL01 de gravação e conclusão são herdados. |
| `CULL01 retired submission hash=b677d48c0873c782` | Conclusão de pelo menos uma submissão com o trabalho. Não comprova os frames seguintes nem o conteúdo dos buffers. |

Com `local_owner=0`, `skipped main` ou `incompatible`, **o experimento não ativou**. Não tente zerar o segundo skip. Sombras continuam bloqueadas por projeto.

### Voltar à referência

Feche o jogo, selecione [UMAX02.1 original](../artifacts/RE9-VKD3D-UMAX02.1.wcp) com EXP21, mantenha ambos os skips em 1, remova `VKD3D_RE9_CULL01_BATCH` e reinicie o contêiner. Não combine `BATCH=0` com `SKIP_SUSPECT2=0`: isso permitiria o dispatch original sem limite.

## Reproduzir

Em Linux, use os [pré-requisitos da base](../cull01/README.md#reproduzir), MinGW-w64 para as duas arquiteturas, Meson, Ninja, WIDL, SPIRV-Tools, glslang, carregador Vulkan, Lavapipe recente e validação Khronos. Em checkout limpo:

```bash
bash cull02/build.sh
python3 cull02/package.py --verify
bash cull01/tests/native.sh
bash cull01/tests/legacy_visibility.sh
bash cull02/tests/route/setup.sh upstream cull02
```

O build cria `upstream/build-cull02` e não sobrescreve o WCP publicado. A última linha cria outra cópia temporária, instrumentada apenas para testar a rota COM. O script `cull02/tests/run.sh` aceita `CULL01_SPV` (arquivo SPIR-V original local) e `UMAX01_DIR` (diretório privado de visibilidade). Sem essas entradas os respectivos testes aparecem como `SKIP`. Nada do jogo acompanha este repositório.
