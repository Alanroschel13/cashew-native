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
| Pontos pretos por NaN, limite em ±65000 | Novo: `vka_nanfix.h`, ligado no driver da Arm. Nos jogos em que o X6 não precisou dele (Sword, Shield, Let's Go, Arceus), só no que o shader grava: em cada leitura de textura ele pesa em todo pixel; Scarlet e Violet seguem com os dois | Avançado › Black dot fix, `DM_VK_NAN_FIX=0` |
| Threads fora dos núcleos fracos; clock ilegível no HyperOS | Novo: núcleo forte medido pela capacidade (`cpu_place.h`); ligado de fábrica no MT6897 e no MT6896 | Use fast cores; `DM_CPU_NO_LITTLE=0` |
| Barreira estreita entre passes que só desenham (GPU 42 → 35 ms no Sword) | Novo: `DM_VK_BAR_PASS` (`vka_gbar.h`, vkpb). O fim do passe segura só os fragmentos do seguinte; antes segurava tudo | Avançado › Overlap render passes, `DM_VK_BAR_PASS=0` |
| Cópias pequenas dentro do passe (`DM_GR_CBFWD`, cerca de 220 por quadro na Wild Area) | Novo: `DM_VK_COPY_DEFER`. A cópia entra na fila das atualizações de constantes e atravessa os passes sem barreira | Avançado › Keep small copies in the pass, `DM_VK_COPY_DEFER=0` |
| Cubos de reflexo em camadas (`DM_GR_LAYERED`, 158 → 68 passes por quadro no Sword) | Novo: `DM_VK_LAYERED`. As faces do mesmo nível entram num passe só, e cada desenho escolhe a sua face. Ligado no Sword e no Shield do X6 Pro a partir da 0.2.3.37: a Wild Area filtra dois cubos por quadro, 216 passes e 6,5 a 10,6 ms de GPU. O fechamento que o tinha desligado voltou no mesmo ponto sem ele (0.2.3.25). Falta medir no aparelho | Avançado › Join reflection passes, `DM_VK_LAYERED=0` |
| Desenhos em mais de 8 camadas, feitos de 8 em 8 (Scarlet e Violet: tabela de cor quase vazia, mundo preto) | Novo: `DM_VK_LAYER_CAP`, 8 no driver da Arm. Falta conferir no aparelho | Avançado › Layers drawn at a time, `DM_VK_LAYER_CAP=0` |
| Capturas de vértices em sequência num passe só (Arceus: personagens e grama abriam um passe e duas esperas cada) | Novo: `DM_VK_TF_JOIN`, ligado só no Arceus, Scarlet e Violet no X6 Pro (os logs deles mostraram o problema); nos outros jogos fica desligado. Falta medir no aparelho | Avançado › Join character skinning, `DM_VK_TF_JOIN=0` |
| Cidades do Sword (Motostoke: 17 a 25 fps; o processador gasta 41 ms por quadro só para montar os comandos) | Novo: `DM_NVN_CMD_SHADOW`, os comandos ficam em memória comum em vez da memória sem cache do jogo. Só Sword e Shield no X6 Pro. Medido no aparelho: de cerca de 41 ms para 13,9 ms por quadro | Avançado › Draw commands in fast memory, `DM_NVN_CMD_SHADOW=0` |
| Cidades do Sword: 62 cópias de textura por quadro, cada uma esperando a GPU inteira | Novo: `DM_VK_COPY_RUN`, as cópias seguidas que não se tocam dividem uma espera só. Só Sword e Shield no X6 Pro. Falta medir no aparelho | Avançado › Join texture copies, `DM_VK_COPY_RUN=0` |
| Engasgos do Sword quando aparecem texturas novas (quadros de 55 a 330 ms) | `DM_VK_TEX_BULK`, leitura das texturas em pedaços de 512 bytes. Medido no aparelho: sem ganho claro (38 MB em 251 ms com e sem), então voltou a ficar desligado | Avançado › Fast texture loading |
| Engasgos do Sword: 64 MB de memória de textura pedidos no meio do quadro | Novo: `DM_VK_IMG_AHEAD`, outra thread pede o próximo bloco antes da hora (até 64 MB a mais). Só Sword e Shield no X6 Pro. Medido no aparelho: os blocos (56 a 143 ms cada) saem de dentro do quadro | Avançado › Texture memory ready ahead, `DM_VK_IMG_AHEAD=0` |
| Threads do jogo na sessão de desempenho do Android, com meta de 75 % do quadro (Let's Go e Sword no X6) | Novo: `DM_VK_ADPF_GAME` (`vka_gamehint.h`). Antes só o renderizador pedia velocidade, e os núcleos fortes ficavam perto de 1900 de 3200 MHz com o jogo atrasado. Só Sword e Shield no X6 Pro. Falta medir no aparelho | Avançado › Processor speed for the game, `DM_VK_ADPF_GAME=0` |
| Todos os núcleos fortes para o jogo | Novo: `DM_CPU_GAME_STRONG`. O núcleo mais rápido era só do renderizador, que usa 6 de 33 ms. Só Sword e Shield no X6 Pro. Falta medir no aparelho | Avançado › Game on every fast core, `DM_CPU_GAME_STRONG=0` |
| Compressão das texturas de tela na Mali (AFBC), como as listas de formato do X6 | Novo: no Sword todos os alvos de 1920x1080 eram criados sem compressão. `DM_VK_IMG_FAMILY=0` e `DM_VK_IMG_STORAGE_LATE=1`. Só Sword e Shield no X6 Pro. Medido no aparelho (0.2.3.25, as três juntas): a cidade foi de 37 a 40 para 44 a 51 fps | Avançado › Compressed screen textures, `DM_VK_IMG_FAMILY=1` |
| Passes só na parte usada da tela (`DM_GR_AREA` no X6) | Novo: `DM_VK_RP_AREA_MIN` (`vka_rparea.h`) aprende a área pelos passes anteriores, e `DM_VK_CHUNK_PASS=400` mantém a cena em um passe. Só Sword e Shield no X6 Pro. Medido no aparelho (0.2.3.25, as três juntas): a cidade foi de 37 a 40 para 44 a 51 fps | Avançado › Draw only the part in use, `DM_VK_RP_AREA_MIN=16777216` |
| Threads do jogo esperando núcleo | Novo: os botões na tela vão para os núcleos pequenos (`DM_CPU_UI_SMALL`) e as threads do jogo ganham a prioridade do renderizador (`DM_CPU_GAME_NICE=-8`). Só Sword e Shield no X6 Pro. Medido no aparelho (0.2.3.25, as três juntas): a cidade foi de 37 a 40 para 44 a 51 fps | Avançado › On-screen buttons on small cores e Game threads first, `=0` |
| Cópias da profundidade só na parte usada (cidade do Sword: 5 cópias de 1920x1080 por quadro, cerca de 3 ms) | Novo: `DM_VK_DEPTH_PART` (`vka_dcorner.h`). Só Sword e Shield no X6 Pro. Até a 0.2.3.31 quase não atuou (os efeitos de tela inteira contavam como mudança na profundidade); depois dela só conta quem escreve. Falta medir no aparelho | Avançado › Copy only the depth in use, `DM_VK_DEPTH_PART=0` |
| Sword fechando sozinho dentro do driver da Mali (duas vezes no mesmo ponto, na thread do Android que desenha os botões) | Novo: `DM_UI_CPU`, os botões e menus sobre o jogo são desenhados pelo processador, fora do driver. Só Sword e Shield no X6 Pro. Primeira sessão (0.2.3.26): 18 minutos sem fechar | Avançado › Buttons drawn without the GPU, `DM_UI_CPU=0` |
| Batalha de ginásio do Sword parada para sempre a 60 fps (o jogo segue desenhando a mesma cena; a 30 fps passa) | Novo: `DM_CASHEW_GYM_30` (`galar_gym.h`), 30 fps dentro dos ginásios e estádios e o limite do jogador fora deles. Só Sword e Shield no X6 Pro. Confirmado num ginásio na 0.2.3.31 | Avançado › Gyms at 30 fps, `DM_CASHEW_GYM_30=0` |
| Arceus em câmera lenta a 60 e 120 fps | Corrigido no relógio do jogo (`games/01001F5010DFA000/game.tsv`): a conversão do tempo do quadro estragava a própria conta, e o jogo sempre avançava o mínimo do limite. Vale em todos os aparelhos; `packer/tests/test_arceus_clock.py` executa o trecho. Falta conferir no aparelho | não tem |
| Scarlet e Violet lentos acima de 30 fps | Novo: `DM_FPS_STEP_VSYNC`, passo em múltiplos inteiros de 1/60 s, como no X6, e o resto vai para o quadro seguinte. A causa neles é uma hipótese. Em 30 fps nada muda. Falta medir no aparelho | Avançado › Real speed above 30 fps, `DM_FPS_STEP_VSYNC=0` |
| Scarlet fechando sozinho (a GPU leu memória que não existia mais) | Novo: `DM_VK_SLOT_DEAD`. Uma textura encerrada pelo jogo deixava a tabela dos shaders apontando para a imagem liberada. Só Scarlet e Violet no X6 Pro. O defeito combina com a falha, mas o log não prova que foi ele | Avançado › Clear finished textures, `DM_VK_SLOT_DEAD=0` |
| Controles na tela redesenhados a cada toque (até 120 vezes por segundo) | Novo, em todos os jogos: o analógico que só se move é redesenhado no máximo 30 vezes por segundo; o jogo recebe a posição na hora | não tem |
| Scarlet e Violet no modo portátil, 720p com SGSR (no X6: 53 ms de GPU na TV, 38 a 45 no portátil) | Padrão no X6 Pro; a escolha do jogador vale mais | Console mode › Docked |
| Escala 3D do próprio jogo pelo tempo da GPU (`DM_RES_CAP`, `hle_resscale.c`) | Novo: `DM_CASHEW_SCENE_SCALE` (`hle_scenescale.c`), na versão 1.3.2. Automático entre 50 % e 100 %, começa em 70 %: em 30 fps desce quando o quadro passa de 26 ms de GPU e sobe quando sobra tempo. Com o limite em 40, 45 ou 60 fps os tempos seguem o limite (60 fps: desce acima de 15,5 ms). Só age se a linha de baixo não reduziu a cena | Opções › Resolução 3D automática · X6 |
| Resolução do Sword caindo para 50 % (960x540) e voltando, 20 vezes em 6 minutos (0.2.3.35) | Novo: a cena só diminui depois de 3 medições seguidas acima do tempo (antes bastava uma), e `DM_CASHEW_SCENE_MIN` é o menor tamanho. O piso de 60 % da 0.2.3.36 deixou a Wild Area mais lenta, então voltou para 50 %. Só Sword e Shield no X6 Pro | Avançado › Smallest 3D size, `DM_CASHEW_SCENE_MIN=60` |
| Wild Area do Sword em câmera lenta com o limite em 60 fps e o jogo a 35 a 40 | Novo: `DM_FPS_STEP_VSYNC` também no Sword e no Shield (`hle_fpslock.c`): o passo do jogo segue o tempo que o quadro levou, em múltiplos de 1/60 s. Antes era sempre 1/60 s. Em 30 fps e nos ginásios nada muda. Falta medir no aparelho | Avançado › Real speed above 30 fps, `DM_FPS_STEP_VSYNC=0` |
| Celular quente e jogo esperando núcleo logo depois de atualizar o app | Corrigido, em todos os jogos: depois de cada atualização o app relê os jogos preparados, e agora espera o jogo fechar. O log ganhou `pace beside the game` (quanto os outros processos do app usam do processador) e a temperatura da bateria. Falta confirmar no aparelho se era só isso | não tem |
| Cena em 70 % da resolução no Sword (1344x756 na Wild Area, build-21) | Novo: Sword e Shield começam em 0.75x (1440x810) no MT6897 e no MT6896; antes era 1x (1920x1080). Os outros jogos seguem em 1x | Resolution scale do jogo |
| Spawn a 70 % no Sword (`DM_SPAWN_DIST`) | Novo: `DM_CASHEW_NEAR_SPAWN`, feito do `placement.gfpak` do jogador na hora de abrir o jogo; o original não muda | Opções › Pokémon mais perto · X6 |
| Auto = 30 fps na Mali | Novo: Sword, Shield e Legends: Arceus começam em 30 no MT6897 e no MT6896 (`Prefs.phoneCap`) | Frame rate cap do jogo |
| (faltava no Peanuts) memória do jogo no driver da Arm | Novo: memória dividida por dma-buf quando o driver não tem mapas posicionados (`vka_fd_alias.h`) | `DM_VK_DMAHEAP=0` |

**No painel de fps (Pill, e Table no Full), só com o driver da Arm:** `Scene` é o tamanho da cena 3D; `Passes` e `Barriers` são por quadro; `Copies` é `dentro do passe/total`. Um print da
Wild Area mostra o que está agindo. Referência do X6 antes do build-21: 268 passes, cerca de 540 barreiras completas e 220 cópias por quadro, com 46 ms de GPU.

### Teclado de PC

Settings › Controls › **PC keyboard** (também em Controllers, no menu do jogo). Vale em todos os jogos, com teclado USB (adaptador OTG) ou Bluetooth, e vem ligado; sem teclado não muda nada.

| Teclas | No jogo |
|---|---|
| W A S D | Analógico esquerdo |
| P, L, Ç, ~ | X, Y, B, A (a posição do losango) |
| Setas | Analógico direito (câmera) |
| Q, E, Shift esquerdo, Espaço | L, R, ZL, ZR |
| Enter, Backspace | +, − |
| T, F, G, H | Direcional para cima, esquerda, baixo, direita |
| C, V | Apertar o analógico esquerdo, o direito |
| Esc | Menu do jogo |

Cada tecla pode ser trocada na página. Com um controle ligado junto, o teclado é o próximo jogador. Falta testar no celular com um teclado.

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

- Anexos que o passe não muda ou que ninguém lê depois não voltam à memória (`DM_GR_STORE_NONE`, stores left out): o Cashew grava todos. O registro não tem o ganho medido.
- `DM_NR_VDROP_NOFS`, Steady picture, `mali_lit_standin`: são de partes do motor `dm` que não existem aqui.
- LOD e grama de Sword, Scarlet e Arceus, e as sombras de Scarlet e Arceus: usam endereços fixos de cada versão do jogo.
- O que o registro reprovou: `SYNC_LAG`, rodízio dos cubos, prioridade -10 na thread principal.

## Interface e menu do X6

O tema **Cashew** é o padrão: fundo índigo `#15173A`, cartões `#212453`, coral `#FF6F5B` para jogar, manga `#FFC65C` para o que o jogador escolheu e verde `#4FDDB8` para o que está em Auto. Os outros temas continuam em Theme.

| Menu do X6 | Aqui |
|---|---|
| Desempenho / Equilibrado / Qualidade | Novo: Picture preset, com escala 0.75x / 1x / 1.25x, SGSR 1 e pipelines em segundo plano |
| Cor Vibrante e Cinema | Novo: últimos dois modos do CRT filter, com troca ao vivo. Eles ocupam o lugar do upscaler |
| Sensibilidade da câmera | Novo: Camera stick speed, 50 a 200 %, ao vivo no menu do jogo |
| Desempenho sustentado | Novo: Steady clocks; só aparece se o celular oferecer |
| Correções da Mali | Novo: seis linhas em Advanced, só com GPU da Arm |
| Formato de tela, upscaler, nitidez, limite de fps, geração de quadros, overlay, vibração, idioma, giroscópio, botões, controles na tela, mods, cheats, saves, driver, economia de RAM | Já existiam |
| Steady picture, medição por passe, testes `DM_GR_*` / `DM_NR_*` | Não têm função neste motor, então não aparecem |

## Instalar e atualizar

- O pacote é `dev.nxnative.android.cashew`. Ele instala ao lado do Peanuts Native, com pasta e saves próprios, e não pode mudar: quem já usa perderia tudo.
- O workflow **Build APK** publica cada build como release `v<VERSION>.<número>`; a consulta de versão é manual.
- **Chave de assinatura:** crie o segredo `KEYSTORE_B64` no repositório. Sem ele a chave fica só no cache do GitHub; se o cache sumir, será preciso desinstalar o
  app para atualizar, e isso apaga o setup e os saves.
- O app não traz jogo, keys nem firmware. O build pega as listas de aquecimento de pipelines dos releases anteriores do próprio Cashew (`scripts/upstream_seeds.py`) e confere o SHA-256 de cada uma.
- O APK inclui os kits do build.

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

## Tela inicial e sombras de Sword e Shield

### Auto

No MT6897 e no MT6896, o perfil de cada jogo suportado vale sem ligar nada: limite de quadros, resolução, escala 3D, sombras, spawn e shaders. Ele vem antes dos padrões gerais das configurações; só uma escolha feita no próprio jogo vem antes dele. Na primeira abertura desta versão, o app devolve essas opções para Auto uma única vez, porque valores salvos antes impediam o perfil de agir. O overlay também passa para uma linha no topo, fora dos botões. Início mostra cada valor em uso; quando há um ajuste do jogador, aparece **Tudo em Auto** (`CashewAuto`).

### Início

Início mostra um jogo pronto com a capa dentro da silhueta da castanha (`CashewFrame`), e ações para jogar, ajustar e abrir os saves. A tela que prepara os shaders usa a mesma silhueta, e o contorno é a barra de progresso. Toque em uma capa na faixa de recentes para mudar o destaque. Biblioteca abre a coleção sem o destaque. Preparos abre a fila. Busca, Carrossel, Linha e o painel dividido preservam seus layouts próprios.

Para Sword e Shield 1.3.2, em Opções → Sombras leves · X6, o Cashew reproduz a opção lowest de [X6 Native](https://github.com/Alanroschel13/x6-native/blob/main/dm/host/loader.c) em memória. As sombras têm 512 × 512 e só a cascata próxima. A opção vem ligada nos MT6897 e MT6896. Uma escolha explícita prevalece. Reinicie o jogo depois de mudar. Cada perfil seleciona o identificador da versão e o carregador confere as seis instruções antes de escrever. Se uma modificação incompatível impedir o carregamento, desligue a opção. Não há alterações no arquivo original ou nos saves.

Compare a mesma câmera e o mesmo save com o aparelho em temperatura semelhante e os shaders já preparados. A referência informada no Sword foi 20 a 22 fps. A diferença para os 30 do X6 ainda precisa ser medida no aparelho. O agrupamento das faces dos reflexos (`DM_VK_LAYERED`) existia, mas até a 0.2.3.22 nunca juntou nenhuma face: comparava o ponteiro da textura, que muda a cada comando. A partir da 0.2.3.23 compara a identidade da textura. No aparelho juntou as faces (de cerca de 260 para 67 passes), mas a cidade continuou em 37 a 40 fps e o jogo fechou dentro do driver da GPU depois de 40 segundos. Por isso ficou desligado da 0.2.3.24 à 0.2.3.36. A 0.2.3.25 fechou no mesmo ponto sem ele, e a causa eram os botões na tela (`DM_UI_CPU`): a partir da 0.2.3.37 volta ligado no Sword e no Shield do X6 Pro.
