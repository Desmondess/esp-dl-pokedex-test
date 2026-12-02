# PokéEsp — Pokédex Embarcada com ESP32-S3-CAM e YOLO26n

A **PokéEsp** é uma Pokédex funcional executada diretamente em um microcontrolador **ESP32-S3-CAM**. O dispositivo realiza a captura de imagens ao vivo, executa detecção de objetos na borda (*Edge AI*) com o modelo **YOLO26n quantizado em INT8** via biblioteca **ESP-DL** e hospeda uma interface web responsiva com visual clássico de Pokédex para exibir o resultado e consultar dados detalhados na **PokéAPI**.

---

## Arquitetura do Sistema

O projeto divide as responsabilidades entre processamento local no microcontrolador e enriquecimento de dados no navegador do cliente:

```text
┌─────────────────────────────────────────────────────────────┐
│                        ESP32-S3-CAM                         │
│                                                             │
│  Câmera (320×320 JPEG) ──┬──► Porta 81 (/stream) ───────────┼──► Vídeo MJPEG (~30 FPS)
│                          │    [Semáforo FreeRTOS]           │
│                          └──► Porta 80 (/infer)             │
│                                 │                           │
│                                 ▼                           │
│                          YOLO26n INT8 (ESP-DL)              │
│                                 │                           │
│                                 ├──► /last.jpg (PSRAM) ─────┼──► Frame exato analisado
│                                 └──► JSON (classe, box) ────┼──► Detecção + Bounding Box
│                                                             │
│                          Porta 80 (/) ──────────────────────┼──► Interface Web (HTML/CSS/JS)
└─────────────────────────────────────────────────────────────┘
                                                                      │
                                                                      ▼ (no navegador)
                                                              ┌───────────────┐
                                                              │    PokéAPI    │
                                                              │ (Sprite, Tipo,│
                                                              │  Stats, Bio)  │
                                                              └───────────────┘
```

### Destaques Técnicos
* **Inferência 100% Local (*Edge AI*):** O modelo `yolo26n_pokemon_320_s8_s3.espdl` (`320×320`, quantização `INT8`) roda embarcado na Flash/PSRAM do ESP32-S3 com `SCORE_MINIMO = 0.25`, sem depender de servidores externos para visão computacional.
* **Servidores HTTP Separados (Portas 80 e 81):** Como o servidor HTTP do ESP-IDF atende uma requisição por vez em cada instância, o stream contínuo MJPEG fica isolado na **porta 81** (`/stream`), enquanto a página principal (`/`), a inferência (`/infer`) e a última captura (`/last.jpg`) rodam na **porta 80**.
* **Sincronização de Câmera sem Conflito:** Um mutex FreeRTOS (`g_cam_mutex`) coordena o acesso ao sensor entre o stream e a inferência. Ao clicar em **Analisar**, o navegador pausa o stream para liberar CPU e banda para o YOLO26n e, em seguida, exibe a *bounding box* desenhada sobre o frame exato analisado (`/last.jpg`).
* **ESP32 Offline da Internet:** O microcontrolador precisa apenas de conexão Wi-Fi local (modo *Station*, com economia de energia desativada via `WIFI_PS_NONE` para maior fluidez). A busca por sprites oficiais, tipagem, altura, peso, habilidades, descrição e *base stats* é feita pelo próprio navegador na **PokéAPI** (com cache em memória).

---

## Rotas da API Embarcada

| Porta | Rota | Método | Descrição |
| :--- | :--- | :--- | :--- |
| `80` | `/` | `GET` | Entrega a interface web da PokéEsp (HTML, CSS e JS embutidos). |
| `80` | `/infer` | `GET` | Captura 1 frame, executa o YOLO26n e retorna JSON com classe, confiança, tempo em `ms` e coordenadas `box`. |
| `80` | `/last.jpg` | `GET` | Retorna o JPEG exato armazenado na PSRAM que foi utilizado na última inferência. |
| `81` | `/stream` | `GET` | Transmissão de vídeo ao vivo em `multipart/x-mixed-replace` (MJPEG). |

Exemplo de resposta do endpoint `/infer`:
```json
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

---

## Hardware e Pinagem

Projetado para placas **ESP32-S3 com PSRAM** e módulo de câmera (ex.: ESP32-S3-CAM / Freenove ESP32-S3 WROOM CAM), operando com `XCLK` em `10 MHz` e double buffering na PSRAM (`CAMERA_GRAB_LATEST`).

| Sinal | GPIO | Sinal | GPIO |
| :--- | :---: | :--- | :---: |
| **XCLK** | `15` | **Y5 (D3)** | `10` |
| **SIOD (SDA)** | `4` | **Y6 (D4)** | `12` |
| **SIOC (SCL)** | `5` | **Y7 (D5)** | `18` |
| **VSYNC** | `6` | **Y8 (D6)** | `17` |
| **HREF** | `7` | **Y9 (D7)** | `16` |
| **PCLK** | `13` | **PWDN** | `-1` (não usado) |
| **Y2 (D0)** | `11` | **RESET** | `-1` (não usado) |
| **Y3 (D1)** | `9` | **Y4 (D2)** | `8` |

---

## Estrutura dos Arquivos

```text
examples/yolo26_detect/
├── CMakeLists.txt
├── partitions.csv                           # Tabela de partições ajustada para o modelo .espdl
├── sdkconfig.defaults.esp32s3               # Configurações de PSRAM, Flash e CPU para ESP32-S3
├── main/
│   ├── CMakeLists.txt
│   ├── idf_component.yml                    # Dependências (esp-dl, esp32-camera)
│   ├── app_main.cpp                         # Firmware completo (Wi-Fi, câmera, YOLO26, servidores HTTP e UI)
│   ├── credentials.example.h                # Modelo de configuração de SSID e senha Wi-Fi
│   └── models/
│       └── s3/
│           ├── pokemon_classes.hpp          # Mapeamento das classes de Pokémon
│           └── yolo26n_pokemon_320_s8_s3.espdl  # Modelo YOLO26n quantizado em INT8
└── results/
    └── visualize_logs.py                    # Script auxiliar para análise dos logs de detecção
```

---

## Como Compilar e Gravar

### Pré-requisitos
* **ESP-IDF** (v5.x) configurado no ambiente
* Placa **ESP32-S3** com PSRAM habilitada

### Passo a passo

1. **Configure as credenciais Wi-Fi:**
   Crie o arquivo `main/credentials.h` a partir do exemplo fornecido:
   ```bash
   cp main/credentials.example.h main/credentials.h
   ```
   Edite `main/credentials.h` e preencha `WIFI_SSID` e `WIFI_PASS` com os dados da sua rede local.

2. **Defina o target para ESP32-S3:**
   ```bash
   idf.py set-target esp32s3
   ```

3. **Compile, grave na placa e abra o monitor serial:**
   ```bash
   idf.py build flash monitor
   ```

4. **Acesse a PokéEsp:**
   No monitor serial, aguarde a mensagem de conexão:
   ```text
   I (xxxx) Pokedex_HTTP: WiFi conectado! Abra no navegador: [http://192.168.](http://192.168.)x.x
   ```
   Abra o endereço IP exibido no navegador do celular ou computador (conectado na mesma rede Wi-Fi), aponte a câmera para um Pokémon e toque em **Analisar**.

---

## Tecnologias Utilizadas
* **C++ / ESP-IDF & FreeRTOS** — Firmware, controle de DMA da câmera, gerenciamento de PSRAM e servidores HTTP concorrentes.
* **ESP-DL & YOLO26n (INT8)** — Execução acelerada de rede neural convolucional quantizada no ESP32-S3.
* **HTML5 Canvas, CSS3 & Vanilla JavaScript** — Interface responsiva estilo Pokédex com renderização de *bounding boxes* e integração com a **PokéAPI**.
