# Importação no Ludashi

Use **HUGGO-BASE01-VKD3D-91320c7-IMPORT02.wcp** no lugar do primeiro WCP da referência. Nome interno `RE9-HUGGO-91320c7-IMPORT02`, código `30102`, SHA-256 `b45c99b08609fa3ef9bde5d89dfe8b2a4c1f8b47f22d06a128ad8642199e16f3`.

O primeiro WCP continha os arquivos, mas não continha entradas TAR explícitas para seus diretórios. O [extrator do Ludashi](https://github.com/StevenMXZ/Winlator-Ludashi/blob/5.0/app/src/main/java/com/winlator/cmod/core/TarCompressorUtils.java#L230-L265) cria pastas quando lê uma entrada de diretório; ao abrir um arquivo não cria automaticamente a pasta pai. Por isso um TAR que funciona no GNU tar pode falhar no Ludashi.

Para empacotar de novo: mantenha profile.json na raiz, adicione as pastas como entradas explícitas antes de seus arquivos, use a lista files com source/target correspondentes e compacte o TAR em Zstd streaming com janela de 2 MiB (zstd -3, lendo stdin). Verifique a janela, a ordem de extração e os hashes dos quatro payloads. O IMPORT02 reproduz a árvore, ordem e permissões do WCP G0 físico, com as mesmas quatro DLLs upstream do WCP anterior, verificadas byte por byte. Nenhum patch no Turnip ou no VKD3D. A importação ainda não foi confirmada no aparelho.
