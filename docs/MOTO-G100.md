# Cashew Native para o Moto G100

Edição separada do app, no branch `moto-g100`, para o Motorola Moto G100 (Snapdragon 870, Adreno 650, Android 12). A versão do POCO X6 Pro continua no `main` e não muda.

## O que é diferente

- **Driver da GPU incluído.** O APK traz o Turnip da Mesa 26.3.3, compilado do código-fonte por `scripts/build-turnip.sh` para a Adreno 650 e o Android 12. Ele é instalado e
  escolhido na primeira abertura; depois disso vale a escolha do jogador. O driver do próprio aparelho é Vulkan 1.1, e o Turnip 24.0 não tem os mapas de memória que o jogo usa.
- **Android 12 aceito.** O carregador Vulkan do Android 12 responde 1.1 com qualquer driver. Com um driver próprio que tenha Vulkan 1.3, o app agora segue pela versão do driver.
- **Atualizações próprias.** As versões terminam em `-g100`. Este app só recebe essas, e o app principal nunca as oferece.

O pacote e a chave de assinatura são os mesmos do app principal: instala por cima e mantém jogos, configurações e saves.

## O que ainda não se sabe

Nenhum jogo foi testado neste aparelho. Os ajustes automáticos do POCO (GPU Mali) não valem aqui.

## Trazer novidades do `main`

`git merge main` neste branch. Um push aqui gera o APK (`.github/workflows/build-g100.yml`).
