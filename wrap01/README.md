# WRAP01 · endereços dos meshlets na FD725

[WCP para Winlator Ludashi](../artifacts/RE9-VKD3D-WRAP01.wcp) · [SHA-256](SHA256SUMS) · [DLLs](DLL.sha256) · [Contexto e testes](CONTEXTO.md) · [Patch sobre CULL02](WRAP01.patch) · [Patch completo](full-from-91320c71.patch)

**Candidata experimental.** O cenário completo foi visto com **EXP21 original + CULL02 + fullsync**, mas o jogo congelou logo depois. WRAP01 ainda não foi medido na Adreno 725. A correção evita que bits de classificação sejam interpretados como parte do endereço dos dados de geometria. Não reduz workgroups, não altera o Turnip nem acrescenta esperas.

## Um teste, uma variável

1. Mantenha o EXP21 original e o perfil que deu o primeiro cenário completo. Importe o WCP e selecione **RE9-A725-WRAP01** (10701) no atalho correto.
2. Acrescente somente **`VKD3D_RE9_STRICT_MESHLET=1`**. Confira o conjunto abaixo. Não duplique chaves.

```ini
VKD3D_RE9_STRICT_MESHLET=1
IR3_SHADER_DEBUG=fullsync
VKD3D_RE9_CULL01_BATCH=local8
VKD3D_RE9_SKIP_SUSPECT=1
VKD3D_RE9_SKIP_SUSPECT2=1
```

O `fullsync` acima mantém **o controle visual anterior**, não é instalado pelo WCP. Mantenha as [demais opções da referência](../cull02/README.md#demais-valores-da-referência-não-mudar), em particular UMAX02=1 e GS01.1-000. Não force recompilação, override de shaders, novas opções globais ou limpeza de cache. Não troque o driver neste teste.

3. Reinicie o contêiner. Use o mesmo save, resolução e câmera. Se passar do ponto do congelamento, verifique por cerca de 90 s piso, paredes, objetos, personagem e estabilidade. Se travar, não repita em sequência. Guarde os marcadores do log normal e o trecho KGSL do mesmo intervalo, não dumps nem o dmesg completo.

### Como confirmar

- `WRAP01 wrapper build=10701` e `WRAP01 core build=10701`: ambos necessários.
- `WRAP01 strict_meshlet=1 local8=1` indica seleção da política. Com os mesmos insumos da captura CULL02, a chave esperada passa de `9eaf17ddf7b5c7d4` a `e546173efe444a3e`. Uma chave diferente, sozinha, não demonstra defeito.
- `WRAP01 meshlet=07e43d096e42a457 strict=1 removed=1 override=0` e análogo para `2da56519650e5bc6`: recompilação do alvo sem assumir que o driver já faz o wrap. `removed=0` indica que a suposição já estava ausente; `override=1` impede interpretar o resultado como teste limpo. Conferir os pares `UMAX02.1 ... validation=pass`.
- `CULL02 b677d48c0873c782 local_owner=1 bytes=36648 identifier=0` e os marcadores CULL01 de gravação e conclusão continuam válidos. Uma submissão concluída não comprova o conteúdo da cena.

### Retorno

Tirar `VKD3D_RE9_STRICT_MESHLET` ou usar `0` com os mesmos valores volta à compilação e chave do CULL02. Para voltar ao controle visual, selecione [CULL02 original](../artifacts/RE9-VKD3D-CULL02.wcp) e reinicie o contêiner. Para a referência de estabilidade com cenário incompleto, selecione [UMAX02.1](../artifacts/RE9-VKD3D-UMAX02.1.wcp) com EXP21, remova o lote, a opção nova e o `fullsync`, deixe ambos os skips em 1 e reinicie. Não zere o segundo skip.

## Reproduzir

[Pré-requisitos](../cull01/README.md#reproduzir): Linux, MinGW-w64 x64/x86, Meson, Ninja, WIDL, SPIRV-Tools, glslang, Vulkan com Lavapipe e camada Khronos. Num checkout limpo:

```bash
bash wrap01/build.sh
python3 wrap01/package.py --verify
bash cull01/tests/native.sh
bash cull01/tests/legacy_visibility.sh
bash wrap01/tests/route.sh
bash wrap01/tests/draw/run.sh upstream
LP_NUM_THREADS=4 bash wrap01/tests/run.sh
```

O pacote recompilado fica em `upstream/build-wrap01`. `--verify` verifica a cópia publicada. O teste de rota usa outra árvore temporária. Para o diferencial privado, depois do build nativo, forneça `CULL01_SPV` (SPIR-V original) e `UMAX01_DIR` (sete conjuntos DXIL/SPIR-V/mapa e o controle de pixel). Sem esses arquivos locais, os testes correspondentes são explicitamente pulados. Não incluir capturas no repositório.
