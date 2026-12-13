# CULL01 · teste funcional de geometria no RE9

[Baixar WCP](../artifacts/RE9-VKD3D-CULL01.wcp) · [SHA-256](SHA256SUMS) · [Patch incremental](CULL01.patch) · [Patch completo](full-from-91320c71.patch) · [Contexto e validação](CONTEXTO.md)

**Candidata experimental para POCO F5, Adreno 725. FULL RENDER e estabilidade no aparelho ainda não foram demonstrados.**
Use **Turnip EXP21 original**. Não há novo driver e não é preciso mudar ROM, kernel, Wine, resolução ou preset.

## Primeiro teste no Winlator Ludashi

Importe `RE9-VKD3D-CULL01.wcp` e selecione **RE9-A725-CULL01** no lugar de UMAX02.1. Confira o perfil abaixo antes de iniciar. Em relação à referência física, só duas variáveis mudam:

```ini
VKD3D_RE9_CULL01_BATCH=8
VKD3D_RE9_SKIP_SUSPECT2=0
```

Não troque os dois nomes parecidos: **SKIP_SUSPECT=1** mantém as sombras ignoradas e **SKIP_SUSPECT2=0** libera a geometria principal. Configuração completa:

```ini
VKD3D_RE9_UMAX02=1
VKD3D_RE9_A725_BYPASS=1
VKD3D_RE9_NX02=1
VKD3D_RE9_CULL01_BATCH=8
VKD3D_RE9_SKIP_SUSPECT=1
VKD3D_RE9_SKIP_SUSPECT2=0
VKD3D_RE9_SUBGROUP_MIN=1
VKD3D_SHADER_MODEL=6_6
VKD3D_DEBUG=warn
VKD3D_RE9_GS01_ROBUSTNESS=0
VKD3D_RE9_GS01_WAVE_CLAMP=0
VKD3D_RE9_GS01_FAIR_SCHEDULING=0
```

Retire UMAX01, dumps, recompilação forçada, fullsync/COMPUTE_SYNC, computeroundrobin global e overrides de tradutor. Use o log integrado do Winlator, sem VKD3D_LOG_FILE. Não apague caches. Reinicie o contêiner.

1. Abra o mesmo save e enquadramento que mostravam personagens, mas quase nenhum cenário. Observe piso, paredes, objetos e personagens por 15–30 s, se estável. Não grave vídeo.
2. Guarde uma imagem da cena e o trecho do log com `CULL01`, `UMAX02.1`, `NX02v1` e eventuais falhas. Se congelar ou fechar, encerre o teste; não insista com outros lotes.
3. Esperado: `CULL01 enabled workers=8` e `CULL01 recorded hash=b677d48c0873c782 workers=8 batches=32 total=256`. Na amostragem NX02, o principal deve mostrar `skip=0` e as sombras `skip=1`. `CULL01 incompatible` ou `rejected` significa que o lote não foi liberado.
4. `CULL01 retired submission` indica que a espera de timeline já existente concluiu a submissão contendo aquele trabalho. A mensagem é limitada à primeira conclusão por alvo e processo. Não prova quantidade indireta positiva, resultado visual nem conclusão de todos os frames. A ausência da linha sozinha não prova travamento.

## Voltar à referência

Feche o jogo. **Recoloque VKD3D_RE9_SKIP_SUSPECT2=1 e mantenha VKD3D_RE9_SKIP_SUSPECT=1**. Remova VKD3D_RE9_CULL01_BATCH ou defina 0. Selecione o [WCP UMAX02.1 original](../artifacts/RE9-VKD3D-UMAX02.1.wcp) com EXP21 e reinicie o contêiner. Mantenha UMAX02=1 e GS01.1-000. Desligar apenas o lote deixando o skip principal em 0 restaura o dispatch grande do código antigo, não o perfil físico estável.

## Reproduzir

Parta de um checkout limpo da branch CULL01. Use Linux, Git, Python 3, Meson, Ninja, MinGW-w64 C/C++ para x86_64 e i686, respectivos binutils e widl, glslang, SPIRV-Tools, Zstandard, compilador C nativo e Vulkan 1.3 com Lavapipe e VK_LAYER_KHRONOS_validation. Selecione a ICD do Lavapipe. Rode:

```sh
bash cull01/build.sh
python3 cull01/package.py --verify
```

O primeiro comando prepara a base, aplica o incremental, compila ambas as arquiteturas, executa os testes públicos e cria um **novo** WCP em `upstream/build-cull01/` sem sobrescrever o publicado. O segundo confere o pacote original da branch. Os timestamps PE e o checksum PE podem variar por compilação e por strip. O workflow histórico de UMAX02.1 não é a receita CULL01.

No checkout já preparado, `bash cull01/tests/run.sh` repete a validação. Com os arquivos privados locais, indique `CULL01_SPV` (arquivo b677 original, SHA-256 conferido) e `UMAX01_DIR` (diretório dos oito módulos). Não envie capturas de shader ao GitHub. Para o teste sintético legado, use `bash cull01/tests/legacy_visibility.sh`. Para comparar logs localmente: `python3 cull01/tests/check_log.py referencia.zip teste.zip`.

SHA-256 do WCP: `c9f8974612d66b3350d99e3839e5f38aefe7caa8011132bad2c36a24eaeb3bcd`. [Hashes internos](DLL.sha256).
