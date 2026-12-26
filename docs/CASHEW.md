# Cashew Native: como funciona e o que mudou

Fork do [Peanuts Native](https://github.com/igawa6/peanuts-native) 0.2.3 (commit `7e40b7708`, GPL-3.0-or-later) para o POCO X6 Pro: Dimensity 8300 Ultra
(MT6897), Mali-G615 MC6, driver de fábrica da Arm r44p1, HyperOS / Android 16, 12 GB. As melhorias vêm do registro dos quatro apps X6 (Galar, Scarlet,
Let's Go e Arceus).

> **Nada disto foi testado no celular ainda.** O que foi conferido está em [Testes](#testes).

## Como o port funciona

Não é emulador: o código ARM64 do jogo roda direto na CPU do celular.

```mermaid
flowchart TD
    D[Dump do jogo, prod.keys e firmware do jogador] --> P[Preparar no celular: packer em Python embutido]
    P --> N[patch_nso.py: reescreve só o que o Android exige]
    P --> X[dmsh_xlate: shaders do Switch para SPIR-V]
    N --> K[Pack do jogo]
    X --> K
    K --> G[GameActivity, processo :game]
    G --> H[engine/host: SVCs e serviços do Horizon]
    G --> V[engine/gfx/vk_android: comandos NVN refeitos em Vulkan]
    H --> V
    V --> S[Tela]
```

| Parte | Onde | O que faz |
|---|---|---|
| Reescritor | `packer/patch_nso.py` | Troca SVCs, TLS e as instruções que o Android não aceita; o resto do código fica igual |
| Host | `engine/host` | Carrega os módulos, faz a memória, as threads, as travas e os serviços (áudio, controle, arquivos, saves) |
| Gráficos | `engine/gfx/vk_android` | Lê os comandos NVN do jogo e os refaz em Vulkan |
| Shaders | `packer/dmsh_*`, `packer/vk_android_*` | Tradução no próprio celular, guardada no pack |
| Perfis | `games/<title ID>/game.tsv` | O que cada um dos cerca de 280 jogos precisa |
| App | `app` | Biblioteca, preparo, menus, controles, atualização |
| Companion | `engine/peanuts` | Página do jogo na segunda tela |

É um motor diferente do `dm` dos apps X6. Por isso as correções foram **reescritas** para este motor, e chaves como `DM_NR_*` e `DM_GR_*` não existem aqui.

## Correções de Mali trazidas do registro

Todas funcionam com o driver de fábrica, valem para todos os jogos e podem ser desligadas. O que o jogador escolhe vence o padrão.

| Do registro | Aqui | Como desligar |
|---|---|---|
| Texturas BC convertidas na CPU | Novo: só os formatos que o driver não lê (`engine/gfx/tex/bc_decode.c`, `etc_encode.c`) | Avançado › BC texture conversion, `DM_VK_BC_DECODE=0` |
| Pontos pretos por NaN, limite em ±65000 | Novo: `vka_nanfix.h`, ligado no driver da Arm | Avançado › Black dot fix, `DM_VK_NAN_FIX=0` |
| Threads fora dos núcleos fracos; clock ilegível no HyperOS | Novo: núcleo forte medido pela capacidade (`cpu_place.h`); ligado de fábrica no MT6897 e no MT6896 | Use fast cores; `DM_CPU_NO_LITTLE=0` |
| Barreira estreita entre passes que só desenham (GPU 42 → 35 ms no Sword) | Novo: `DM_VK_BAR_PASS` (`vka_gbar.h`, vkpb). O fim do passe segura só os fragmentos do seguinte; antes segurava tudo | Avançado › Overlap render passes, `DM_VK_BAR_PASS=0` |
| Cópias pequenas dentro do passe (`DM_GR_CBFWD`, cerca de 220 por quadro na Wild Area) | Novo: `DM_VK_COPY_DEFER`. A cópia entra na fila das atualizações de constantes e atravessa os passes sem barreira | Avançado › Keep small copies in the pass, `DM_VK_COPY_DEFER=0` |
| Auto = 30 fps na Mali | Novo: Sword, Shield e Legends: Arceus começam em 30 no MT6897 e no MT6896 (`Prefs.phoneCap`) | Frame rate cap do jogo |
| (faltava no Peanuts) memória do jogo no driver da Arm | Novo: memória dividida por dma-buf quando o driver não tem mapas posicionados (`vka_fd_alias.h`) | `DM_VK_DMAHEAP=0` |

### Já existia no Peanuts

| Do registro | No Peanuts |
|---|---|
| Quadro enviado em partes de 150 desenhos (`DM_GR_SPLIT`) | `DM_VK_CHUNK_PASS`, 150 de fábrica; linha Split long passes no menu |
| Barreiras estreitas entre dispatches (não entre passes: veja acima) | `DM_VK_BAR_SCOPED`, `DM_VK_BAR_NARROW` |
| Pipelines em segundo plano | Background pipelines, ligado de fábrica |
| 3 threads de pipeline | `DM_VK_PSO_SLOTS`, 4 fora do Turnip |
| Espera ativa nas travas (`DM_SVC_SPIN_US`) | `PN_LOCK_SPIN=<µs>`, 0 de fábrica: ainda não foi medido neste motor |
| Preempção no mesmo núcleo | chave `core_preempt` do perfil |

### Não veio, e por quê

- Cubos de reflexo em camadas (`DM_GR_LAYERED`, 158 → 68 passes no Sword): **ainda falta**. Exige juntar as seis faces num passe só e reescrever os shaders delas. As duas linhas novas acima tiram as barreiras desses passes, não os passes.
- `DM_NR_VDROP_NOFS`, Steady picture, `mali_lit_standin`: são de partes do motor `dm` que não existem aqui.
- LOD, sombras e grama de Sword, Scarlet e Arceus: usam endereços fixos de cada versão do jogo.
- O que o registro reprovou: `SYNC_LAG`, rodízio dos cubos, prioridade -10 na thread principal.

## Interface e menu do X6

O tema **Graphite** (grafite e ciano do X6) é o padrão, e o menu dentro do jogo usa as mesmas cores. Os outros temas continuam em Theme.

| Menu do X6 | Aqui |
|---|---|
| Desempenho / Equilibrado / Qualidade | Novo: Picture preset, com escala 0.75x / 1x / 1.25x, SGSR 1 e pipelines em segundo plano |
| Cor Vibrante e Cinema | Novo: últimos dois modos do CRT filter, com troca ao vivo. Eles ocupam o lugar do upscaler |
| Sensibilidade da câmera | Novo: Camera stick speed, 50 a 200 %, ao vivo no menu do jogo |
| Desempenho sustentado | Novo: Steady clocks; só aparece se o celular oferecer |
| Correções da Mali | Novo: três linhas em Advanced, só com GPU da Arm |
| Formato de tela, upscaler, nitidez, limite de fps, geração de quadros, overlay, vibração, idioma, giroscópio, botões, controles na tela, mods, cheats, saves, driver, economia de RAM | Já existiam |
| Steady picture, medição por passe, testes `DM_GR_*` / `DM_NR_*` | Não têm função neste motor, então não aparecem |

## Instalar e atualizar

- O pacote é `dev.nxnative.android.cashew`. Ele instala ao lado do Peanuts Native, com pasta e saves próprios, e não pode mudar: quem já usa perderia tudo.
- O workflow **Build APK** publica cada build como release `v<VERSION>.<número>`; o app encontra a nova versão sozinho.
- **Chave de assinatura:** crie o segredo `KEYSTORE_B64` no repositório. Sem ele a chave fica só no cache do GitHub; se o cache sumir, será preciso desinstalar o
  app para atualizar, e isso apaga o setup e os saves.
- O app não traz jogo, keys nem firmware. O build pega as listas de aquecimento de pipelines dos releases do Peanuts Native (`scripts/upstream_seeds.py`) e confere o SHA-256 de cada uma.
- Os kits de mods continuam vindo dos releases do Peanuts Native, com a assinatura deles.

## Testes

- Conferido no PC: testes unitários das correções de Mali e da câmera, a suíte Python do projeto e a compilação de todo o Java contra a API do Android 16.
- Falta: a compilação nativa completa com o NDK (feita pelo workflow) e qualquer teste no celular.

O que olhar primeiro no POCO X6 Pro: Settings › Readiness check, um jogo leve, e o log (Share log) se a tela ficar preta.

## Cashew — biblioteca e perfis X6

Esta revisão substitui os padrões descritos acima. A consulta de APK é manual em Settings → App. O número completo distingue os builds. As listas de aquecimento vêm dos APKs anteriores deste repositório, com os mesmos hashes do manifesto. A criação inicial da biblioteca usa os kits incluídos. O catálogo remoto exige configuração própria.

No MT6897/MT6896, Sword, Shield, Arceus, Scarlet, Violet, Pikachu e Eevee começam com limite de 30 fps e até três compilações simultâneas. Em Let's Go, o perfil desliga a divisão de passes, ativa a preempção e espera até 40 µs nas travas. Os demais mantêm a divisão padrão do motor. As opções manuais e env.txt têm prioridade. São hipóteses de desempenho a medir em aparelho. Não há equivalência direta entre slots e threads de compilação.

Teste local com JDK 21 a partir da raiz:

```sh
javac -d /tmp/cashew-test app/src/main/java/dev/peanuts/app/CashewProfile.java app/src/main/java/dev/peanuts/update/Shown.java tests/CashewTest.java
java -ea -cp /tmp/cashew-test dev.peanuts.app.CashewTest
make -C engine/host/tests GAME=0100187003A36000 CLANG=gcc peanuts-lockspin
```
