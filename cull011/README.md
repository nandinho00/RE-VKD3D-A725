# CULL01.1 · RE9 no POCO F5

[Baixar WCP](../artifacts/RE9-VKD3D-CULL01.1.wcp) · [SHA-256](SHA256SUMS) · [Hashes das DLLs](DLL.sha256) · [Contexto e evidências](CONTEXTO.md) · [Incremental sobre CULL01](CULL01.1.patch) · [Patch completo](full-from-91320c71.patch)

**Objetivo:** fazer o culling principal passar por 32 lotes de 8 grupos sem liberar por engano o dispatch grande da referência. É uma candidata funcional para teste. A estabilidade na Adreno 725 e o FULL RENDER ainda não foram comprovados.

## Primeiro teste no Winlator Ludashi

1. Mantenha o **Turnip EXP21 original**. Importe o WCP e selecione **RE9-A725-CULL01.1** (10502). Confira o atalho e o contêiner antes de iniciar. Não apague o cache.
2. Parta da configuração **estável** do UMAX02.1. O valor é literalmente `guard8`, em minúsculas. **Os dois skips devem ficar em 1**, inclusive o segundo. Com um core antigo ou sem a variável nova, os dois skips preservam a proteção do perfil físico conhecido.
3. Reinicie o contêiner. Observe primeiro a transição em que o menu travava. Se passar, abra o mesmo save e observe piso, paredes, objetos e personagens por 15–30 s se estiver estável. Se congelar, encerre e volte à referência. Não tente outros lotes.

```ini
VKD3D_RE9_CULL01_BATCH=guard8
VKD3D_RE9_SKIP_SUSPECT=1
VKD3D_RE9_SKIP_SUSPECT2=1
```

Restante da referência, sem alterações:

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

Sem UMAX01, dumps, recompilação forçada, fullsync/COMPUTE_SYNC ou Round Robin global. Use o log integrado. Basta relatar se passou da transição, uma imagem se chegar à cena e as linhas com `CULL01` e eventual primeira falha. Não é necessário gravar vídeo.

## Como distinguir carregamento, gravação e conclusão

- `CULL01.1 wrapper build=10502` identifica o carregador. `core_location=system` classifica o diretório da biblioteca resolvida; `other` não significa necessariamente versão errada.
- **`CULL01.1 core build=10502`** identifica o núcleo de fato consultado. Ver só o carregador não confirma o núcleo. O hash do upstream sozinho também não os distingue.
- `CULL01.1 config batch_env=guard8 main_skip=1 shadow_skip=1` mostra o que o processo leu. `CULL01.1 enabled workers=8` confirma que o dispositivo passou nos filtros. Se houver `incompatible`, verifique essa linha, sem forçar o filtro.
- `CULL01 recorded hash=b677d48c0873c782 workers=8 batches=32 total=256` confirma a gravação dos lotes. O NX02 deve mostrar o principal com **skip efetivo 0** e as sombras com 1. O guard8 substitui o skip do principal pelos lotes, nunca por um dispatch inteiro.
- `CULL01 retired submission hash=b677d48c0873c782` indica que uma submissão contendo os lotes concluiu a espera de timeline preexistente. Não prova a conclusão dos frames seguintes nem o conteúdo da cena. As linhas de 07e4… e 2da5… também não confirmam trabalho indireto não nulo.
- Sem o marcador do núcleo ou com `rejected`, não libere o segundo skip para tentar contornar. Registre as linhas acima e volte à referência.

## Retorno à referência

Feche o jogo, selecione [UMAX02.1 original](../artifacts/RE9-VKD3D-UMAX02.1.wcp), preserve EXP21 e **ambos os skips em 1**, retire `VKD3D_RE9_CULL01_BATCH` e reinicie o contêiner. Não use `BATCH=0` com o segundo skip zerado: essa combinação restaura o caminho sem divisão que apresentou perda do dispositivo.

## Reprodução

No Linux, use os [pré-requisitos de CULL01](../cull01/README.md#reproduzir), Lavapipe e a camada Khronos. Os scripts não substituem o pacote publicado:

```sh
bash cull011/build.sh
python3 cull011/package.py --verify
bash cull011/tests/route/setup.sh upstream cull011
bash cull01/tests/native.sh
bash cull01/tests/legacy_visibility.sh
```

O primeiro comando exige um checkout sem a pasta `upstream`. Gera outro pacote em `upstream/build-cull011/`. Timestamps e checksums PE podem variar a cada compilação. A matriz de rota usa uma cópia temporária **separada** e um shader sintético. Para as provas opcionais com arquivos privados, defina `CULL01_SPV` (módulo b677) e `UMAX01_DIR` (oito módulos) ao rodar `bash cull011/tests/run.sh`. Não publique capturas.

WCP SHA-256: `b49958aa5c0547951095dbd668c7d24e449d53a8cc4d6a66b6a0a336f51ff953`.
