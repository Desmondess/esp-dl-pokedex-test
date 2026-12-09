# PokéEsp --- Pokédex Embarcada com ESP32-S3-CAM e YOLO26n

A **PokéEsp** é uma prova de conceito (MVP) de uma Pokédex executada em
um microcontrolador **ESP32-S3-CAM**. O dispositivo captura imagens ao
vivo e realiza detecção de Pokémon localmente (*Edge AI*) usando o
modelo **YOLO26n quantizado em INT8**, executado pela biblioteca
**ESP-DL**. Uma interface web responsiva, hospedada pelo próprio
firmware, apresenta o resultado e consulta informações complementares na
**PokéAPI**.

O projeto foi desenvolvido na **Universidade Federal do Ceará (UFC ---
Campus Sobral)** para investigar a viabilidade de executar inferência de
redes neurais em hardware embarcado com limitações de memória,
processamento e armazenamento.

> **Objetivo técnico:** validar a execução do YOLO26n quantizado
> diretamente no ESP32-S3, sem depender de um servidor externo para a
> etapa de visão computacional. O navegador funciona como interface de
> visualização e consulta de dados complementares.

------------------------------------------------------------------------

## Funcionalidades

-   Captura de imagens pela câmera do ESP32-S3-CAM em resolução de **320
    × 320**.
-   Transmissão de vídeo ao vivo por meio de um stream MJPEG.
-   Detecção local de Pokémon com o modelo YOLO26n quantizado em INT8.
-   Exibição da classe identificada, confiança e tempo de inferência.
-   Desenho de uma *bounding box* sobre o mesmo quadro utilizado na
    inferência.
-   Consulta à PokéAPI para obter sprite, tipos, atributos, estatísticas
    e descrição do Pokémon.
-   Interface web responsiva, acessível por celular, tablet ou
    computador conectado à mesma rede Wi-Fi.
-   Cache em memória no navegador para agilizar consultas repetidas.
-   Exibição de informações básicas da detecção quando a PokéAPI estiver
    indisponível.

## Arquitetura do sistema

A arquitetura separa a inferência, executada no microcontrolador, da
consulta de informações complementares, executada pelo navegador.

``` text
┌─────────────────────────────────────────────────────────────┐
│                        ESP32-S3-CAM                         │
│                                                             │
│  Câmera (320×320 JPEG) ──┬──► Porta 81 (/stream)             │
│                          │       Vídeo MJPEG (~30 FPS)       │
│                          │                                  │
│                          └──► Porta 80 (/infer)             │
│                                  │                          │
│                                  ▼                          │
│                           YOLO26n INT8 (ESP-DL)              │
│                                  │                          │
│                    ┌─────────────┴─────────────┐            │
│                    ▼                           ▼            │
│              /last.jpg                      JSON            │
│              (frame analisado)        (classe, confiança,   │
│                                        tempo e coordenadas) │
│                                                             │
│  Porta 80 (/) ──────────────────────────────────────────────┼──► Interface Web
└─────────────────────────────────────────────────────────────┘
                                                                  │
                                                                  ▼
                                                           ┌────────────┐
                                                           │  PokéAPI   │
                                                           │ Sprites,   │
                                                           │ tipos,     │
                                                           │ stats, bio │
                                                           └────────────┘
```

### Fluxo de análise

1.  A câmera captura e disponibiliza quadros JPEG.
2.  O navegador exibe o stream MJPEG recebido pela rota `/stream`, na
    porta 81.
3.  Ao solicitar uma análise, a interface congela o quadro exibido e
    interrompe temporariamente o stream.
4.  O firmware captura um quadro para a rota `/infer`, copia o JPEG
    analisado para a PSRAM e executa o pipeline do YOLO26n.
5.  O firmware retorna um JSON com o resultado da detecção. O navegador
    obtém também o arquivo `/last.jpg`, que corresponde exatamente ao
    quadro analisado.
6.  A interface desenha a *bounding box* sobre esse quadro e consulta a
    PokéAPI para carregar informações adicionais.

A cópia do quadro analisado evita que a caixa delimitadora seja
desenhada sobre uma imagem diferente caso a câmera se mova durante a
inferência.

### Concorrência e servidores HTTP

O firmware utiliza duas instâncias independentes de servidor HTTP:

  -----------------------------------------------------------------------
  Porta                   Rota                    Responsabilidade
  ----------------------- ----------------------- -----------------------
  `80`                    `/`                     Entrega a interface web
                                                  (HTML, CSS e JavaScript
                                                  embutidos).

  `80`                    `/infer`                Captura um quadro,
                                                  executa a inferência e
                                                  retorna o resultado em
                                                  JSON.

  `80`                    `/last.jpg`             Entrega o JPEG
                                                  correspondente à última
                                                  inferência.

  `81`                    `/stream`               Transmite quadros JPEG
                                                  continuamente em MJPEG.
  -----------------------------------------------------------------------

Essa separação é necessária porque uma conexão de streaming pode
permanecer aberta continuamente. Como cada instância do servidor HTTP do
ESP-IDF processa uma requisição por vez, manter o stream e a inferência
na mesma instância poderia bloquear as demais rotas.

O acesso físico à câmera é coordenado pelo mutex FreeRTOS `g_cam_mutex`.
Durante a análise, o navegador pausa o stream para liberar o acesso à
câmera e os recursos do ESP32-S3 para a inferência.

## Pipeline de visão computacional

O processamento é realizado no próprio ESP32-S3 por meio da biblioteca
ESP-DL:

-   **Modelo:** `yolo26n_pokemon_320_s8_s3.espdl`.
-   **Entrada:** imagem de 320 × 320 pixels.
-   **Quantização:** INT8.
-   **Tamanho aproximado do modelo:** 2,73 MB.
-   **Limiar mínimo de confiança:** `SCORE_MINIMO = 0.25` (25%).

O modelo é vinculado ao firmware em memória somente leitura
(`FBS::MODEL_LOCATION_IN_FLASH_RODATA`). Na etapa de inferência, o
quadro JPEG é decodificado para pixels RGB, processado pela rede neural
e submetido ao pós-processamento. O firmware seleciona a detecção de
maior pontuação e verifica se ela alcança o limiar mínimo de confiança.
Os buffers de imagem alocados na PSRAM são liberados após o uso para
evitar consumo acumulado de memória.

A saída inclui as coordenadas da caixa delimitadora no espaço da imagem
de 320 × 320 pixels.

## Tecnologias utilizadas

  -----------------------------------------------------------------------
  Camada                  Tecnologia              Aplicação
  ----------------------- ----------------------- -----------------------
  Hardware                ESP32-S3-CAM, câmera e  Captura de imagens,
                          PSRAM                   execução do firmware e
                                                  armazenamento de
                                                  buffers.

  Framework               ESP-IDF 5.x             Configuração e
                                                  desenvolvimento do
                                                  firmware, Wi-Fi e
                                                  servidores HTTP.

  Concorrência            FreeRTOS                Gerenciamento de
                                                  tarefas e sincronização
                                                  do acesso à câmera.

  Driver de câmera        `esp32-camera`          Captura JPEG, DMA e
                                                  double buffering na
                                                  PSRAM.

  Inferência              ESP-DL                  Execução do modelo de
                                                  IA no microcontrolador.

  Modelo                  YOLO26n INT8            Detecção de Pokémon em
                                                  imagens 320 × 320.

  Servidor web            `esp_http_server`       Interface web, API
                                                  JSON, imagem JPEG e
                                                  stream MJPEG.

  Interface               HTML5, CSS3 e           Interface responsiva,
                          JavaScript              Canvas e comunicação
                                                  com o firmware.

  Dados complementares    PokéAPI                 Sprites, tipos,
                                                  atributos, estatísticas
                                                  e descrições.
  -----------------------------------------------------------------------

## Hardware e pinagem

O firmware foi documentado para uma placa **ESP32-S3-CAM com PSRAM** e
módulo de câmera compatível com a pinagem abaixo. Confira a revisão da
sua placa antes de conectar ou adaptar sinais.

  Sinal da câmera     GPIO Sinal da câmera     GPIO
  ----------------- ------ ----------------- ------
  XCLK                `15` Y2 (D0)             `11`
  SIOD (SDA)           `4` Y3 (D1)              `9`
  SIOC (SCL)           `5` Y4 (D2)              `8`
  VSYNC                `6` Y5 (D3)             `10`
  HREF                 `7` Y6 (D4)             `12`
  PCLK                `13` Y7 (D5)             `18`
  PWDN                `-1` Y8 (D6)             `17`
  RESET               `-1` Y9 (D7)             `16`

Configurações relevantes da câmera e do dispositivo:

-   Resolução de captura: `FRAMESIZE_320X320`.
-   Formato de captura: `PIXFORMAT_JPEG`.
-   Clock XCLK: 10 MHz.
-   Double buffering na PSRAM, com `fb_count = 2` e
    `CAMERA_GRAB_LATEST`.
-   Correção de espelhamento horizontal configurada no sensor.
-   Economia de energia do Wi-Fi desativada com `WIFI_PS_NONE` para
    reduzir latência durante a operação.

## Estrutura dos arquivos

A implementação descrita neste README está organizada no exemplo
`examples/yolo26_detect`:

``` text
examples/yolo26_detect/
├── CMakeLists.txt
├── partitions.csv
├── sdkconfig.defaults.esp32s3
├── main/
│   ├── CMakeLists.txt
│   ├── idf_component.yml
│   ├── app_main.cpp
│   ├── credentials.example.h
│   └── models/
│       └── s3/
│           ├── pokemon_classes.hpp
│           └── yolo26n_pokemon_320_s8_s3.espdl
```

  --------------------------------------------------------------------------------------
  Arquivo                                            Finalidade
  -------------------------------------------------- -----------------------------------
  `partitions.csv`                                   Tabela de partições ajustada para
                                                     comportar o modelo.

  `sdkconfig.defaults.esp32s3`                       Configurações padrão de Flash,
                                                     PSRAM e CPU para o ESP32-S3.

  `main/idf_component.yml`                           Declaração das dependências do
                                                     componente.

  `main/app_main.cpp`                                Firmware: Wi-Fi, câmera,
                                                     inferência, servidores HTTP e
                                                     interface web.

  `main/credentials.example.h`                       Modelo para configurar SSID e senha
                                                     da rede Wi-Fi.

  `main/models/s3/pokemon_classes.hpp`               Mapeamento das classes de Pokémon.

  `main/models/s3/yolo26n_pokemon_320_s8_s3.espdl`   Modelo YOLO26n quantizado em INT8.

  --------------------------------------------------------------------------------------

## Como compilar e gravar

### Pré-requisitos

-   Placa ESP32-S3 com PSRAM e módulo de câmera compatível.
-   Ambiente **ESP-IDF 5.x** instalado e configurado.
-   Cabo USB adequado para conexão e gravação da placa.
-   Rede Wi-Fi local para conectar o dispositivo e acessar a interface.
-   Git instalado para clonar o repositório.

### 1. Clone o repositório

No terminal, clone o repositório e entre na pasta do exemplo utilizado
no projeto:

``` bash
git clone https://github.com/danielneco/esp-dl-pokedex.git
cd esp-dl-pokedex/examples/yolo26_detect
```

O código-fonte do exemplo também pode ser consultado diretamente em
[examples/yolo26_detect no GitHub](https://github.com/danielneco/esp-dl-pokedex/tree/master/examples/yolo26_detect).

### 2. Configure as credenciais Wi-Fi

Já dentro da pasta `examples/yolo26_detect`, crie o arquivo de
configuração:

``` bash
cp main/credentials.example.h main/credentials.h
```

Edite `main/credentials.h` e informe os dados da rede:

``` c
#define WIFI_SSID "NOME_DA_REDE"
#define WIFI_PASS "SENHA_DA_REDE"
```

Não versione o arquivo com credenciais reais. Mantenha os dados da rede
em um arquivo local.

### 3. Configure o alvo de compilação

``` bash
idf.py set-target esp32s3
```

### 4. Compile, grave e abra o monitor serial

``` bash
idf.py build flash monitor
```

### 5. Acesse a interface

Após a inicialização, aguarde no monitor serial a mensagem informando
que o dispositivo se conectou ao Wi-Fi e exibindo seu endereço IP.

Abra esse endereço no navegador de um celular ou computador conectado à
mesma rede Wi-Fi. A interface da PokéEsp será carregada pelo próprio
ESP32-S3.

Aponte a câmera para um Pokémon e utilize o botão **Analisar** para
executar a detecção.

## Integração com a PokéAPI e funcionamento offline

A inferência do YOLO26n acontece localmente no ESP32-S3: a imagem
capturada não precisa ser enviada a um servidor externo para que a
detecção seja executada.

A consulta à PokéAPI é uma etapa complementar realizada pelo JavaScript
no navegador. O código normaliza nomes de Pokémon para o formato
esperado pela API --- por exemplo, `Mr. Mime` para `mr-mime` --- e
mantém os resultados consultados em um `Map()` para reutilização durante
a sessão.

Quando a PokéAPI não está acessível, a interface utiliza a apresentação
alternativa `renderBasic()`, mostrando as informações básicas
disponíveis na detecção, como nome, confiança e tempo de inferência.

**Observação:** o funcionamento offline se aplica à inferência
embarcada. Para carregar sprites e dados atualizados da PokéAPI, o
navegador precisa ter acesso à internet.

## Exemplo de resposta da rota `/infer`

Uma resposta de detecção pode seguir este formato:

``` json
{
  "found": true,
  "pokemon": "Pikachu",
  "cls": 24,
  "conf": 0.91,
  "ms": 340,
  "box": [64, 48, 250, 276],
  "size": 320
}
```

  Campo       Descrição
  ----------- -------------------------------------------------------
  `found`     Indica se uma detecção válida foi encontrada.
  `pokemon`   Nome da classe identificada.
  `cls`       Índice numérico da classe.
  `conf`      Pontuação de confiança da detecção.
  `ms`        Tempo de inferência em milissegundos.
  `box`       Coordenadas `[x1, y1, x2, y2]` da caixa delimitadora.
  `size`      Dimensão utilizada pelo modelo (320 pixels).

Os valores acima são ilustrativos; o resultado real depende da imagem
capturada e da inferência executada.

## Riscos técnicos e soluções adotadas

  -----------------------------------------------------------------------
  Risco                               Estratégia de mitigação
  ----------------------------------- -----------------------------------
  Estouro de memória                  Modelo compacto YOLO26n em INT8,
                                      resolução 320 × 320, carregamento
                                      em Flash e uso controlado da PSRAM.

  Tempo de inferência elevado         Uso da ESP-DL e das instruções
                                      vetoriais SIMD do ESP32-S3; stream
                                      pausado durante a análise.

  Falha de conversão ou integração do Utilização do pipeline ESP-DL, do
  modelo                              modelo `.espdl` e do driver
                                      `esp32-camera`.

  Conflito entre stream e inferência  Servidores HTTP separados nas
                                      portas 80 e 81 e mutex FreeRTOS
                                      para proteger a câmera.

  Falha de acesso à PokéAPI           Cache no navegador e apresentação
                                      alternativa com os dados básicos da
                                      detecção.

  Desalinhamento da bounding box      Exibição do arquivo `/last.jpg`,
                                      correspondente ao mesmo quadro
                                      analisado pelo modelo.

  Variação de luz, distância e ângulo Exibição da imagem analisada e da
                                      pontuação de confiança para dar
                                      retorno visual ao usuário.
  -----------------------------------------------------------------------

## Escopo do MVP

A PokéEsp é uma prova de conceito voltada à validação técnica de Edge AI
em um microcontrolador de baixo custo. A interface de Pokédex é a
aplicação demonstrativa escolhida para tornar o resultado da detecção
compreensível e visual.

O escopo concentra-se na captura, inferência embarcada, comunicação com
a interface web e apresentação dos dados. A consulta à PokéAPI
complementa a experiência, mas não participa da execução do modelo de
visão computacional.

------------------------------------------------------------------------

### Testes unitários — Módulo de seleção de detecções

**Ferramenta utilizada:** GoogleTest (GTest).

**Módulo avaliado:** Seleção da melhor detecção do algoritmo YOLO26.

O módulo é responsável por analisar as detecções produzidas pelo modelo de inteligência artificial e selecionar aquela que apresenta a maior pontuação de confiança, respeitando um limite mínimo estabelecido e verificando a validade dos dados recebidos.

Foram desenvolvidos 10 testes unitários para verificar o comportamento do módulo em diferentes situações:

1. Seleção da detecção com maior confiança.
2. Rejeição de detecções abaixo da confiança mínima.
3. Aceitação de confiança exatamente igual ao limite.
4. Processamento de uma única detecção.
5. Tratamento de uma lista vazia.
6. Rejeição de categorias negativas.
7. Rejeição de categorias fora do intervalo permitido.
8. Preservação das coordenadas da caixa delimitadora (*bounding box*).
9. Rejeição de pontuações inválidas (`NaN`).
10. Rejeição de quantidade inválida de classes.

Os testes utilizam dados simulados, permitindo avaliar a lógica de seleção independentemente do hardware ESP32-S3-CAM e da execução do modelo YOLO26.

**Localização:** `examples/yolo26_detect/tests/unit/`

**Execução dos testes:**

Com CMake e GoogleTest instalados, execute no terminal:

```bash
cd examples/yolo26_detect/tests/unit
mkdir -p build
cd build
cmake ..
cmake --build .
ctest --output-on-failure
```

O CTest apresenta o resultado da execução dos testes, indicando quantos foram aprovados ou falharam.


**Universidade Federal do Ceará (UFC) --- Campus Sobral**
