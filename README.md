```
██████╗ ███╗   ██╗███████╗    ███████╗██╗███╗   ██╗██╗  ██╗██╗  ██╗ ██████╗ ██╗     ███████╗
██╔══██╗████╗  ██║██╔════╝    ██╔════╝██║████╗  ██║██║ ██╔╝██║  ██║██╔═══██╗██║     ██╔════╝
██║  ██║██╔██╗ ██║███████╗    ███████╗██║██╔██╗ ██║█████╔╝ ███████║██║   ██║██║     █████╗  
██║  ██║██║╚██╗██║╚════██║    ╚════██║██║██║╚██╗██║██╔═██╗ ██╔══██║██║   ██║██║     ██╔══╝  
██████╔╝██║ ╚████║███████║    ███████║██║██║ ╚████║██║  ██╗██║  ██║╚██████╔╝███████╗███████╗
╚═════╝ ╚═╝  ╚═══╝╚══════╝    ╚══════╝╚═╝╚═╝  ╚═══╝╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚══════╝╚══════╝
```

> bloqueador de anuncios em rede baseado em dns, rodando direto no hardware.

---

## [ status ]

- plataforma: `ESP32-S3 DevKitC-1` (N16R8 recomendado: 16 MB flash, 8 MB psram octal)
- stack: `PlatformIO + Arduino`
- funcao: dns sinkhole (udp/53) + painel web (tcp/80)
- armazenamento: `LittleFS` para configuracoes e cache de lista

---

## [ recursos ]

- servidor dns assincrono (udp/53)
- blocklist carregada em memoria (psram quando disponivel), busca rapida por hash
- encaminhamento para upstream configuravel (`1.1.1.1` com fallback `9.9.9.9`)
- cache dns em memoria respeitando ttl
- painel web responsivo (tema escuro estilo terminal)
  - consultas, bloqueios, taxa de bloqueio
  - uso de memoria/psram e uptime
  - pausa/retomada do bloqueio
  - whitelist e blacklist manual (persistidas em littlefs)
  - forcar atualizacao da blocklist
- feedback visual por led rgb (ws2812): amarelo (boot/conexao), verde (ok), pisca azul/vermelho em bloqueio
- watchdog (wdt) e reconexao wifi automatica

---

## [ requisitos ]

- platformio core (cli) ou vscode + extensao platformio ide
- placa esp32-s3 (devkitc-1)
- cabo usb de dados
- rede wifi 2.4 ghz

---

## [ estrutura do projeto ]

```
.
├── platformio.ini
├── partitions_16mb_littlefs.csv
├── partitions_8mb.csv
├── include/
│   ├── config.h
│   └── secrets.h.example
├── src/
│   ├── main.cpp
│   ├── blocklist.*
│   ├── dns_server.*
│   ├── dns_cache.*
│   ├── web_server.*
│   ├── storage.*
│   └── led.*
└── data/                (opcional)
```

---

## [ configuracao rapida ]

### 1) credenciais wifi

copie o exemplo e edite:

```bash
cp include/secrets.h.example include/secrets.h
```

edite `include/secrets.h`:

```c
#pragma once
#define WIFI_SSID "sua_rede_2g"
#define WIFI_PASSWORD "sua_senha"
```

se deixar vazio, o dispositivo inicia em modo ap: `DNS-Sinkhole-Setup`.

### 2) compilar e enviar (platformio cli)

na raiz do projeto:

```bash
pio run -e esp32s3
pio run -e esp32s3 -t upload --upload-port COM5
pio device monitor -e esp32s3 --port COM5 -b 115200
```

ajuste a porta (`COM5`, `/dev/ttyUSB0`, etc.) conforme seu sistema.

### 3) acesso ao painel

- se conectou no wifi: acesse `http://<ip-do-esp>` (ip aparece no monitor serial)
- se ficou em ap: conecte em `DNS-Sinkhole-Setup` e acesse `http://192.168.4.1`

---

## [ uso na rede ]

para bloquear anuncios em dispositivos da rede, aponte o **dns** para o ip do esp:

- opcao recomendada: configurar dns primario no roteador
- opcao alternativa: configurar dns manual em cada dispositivo

exemplo (roteador): defina dns primario = `192.168.x.y` (ip do esp).

---

## [ notas tecnicas ]

- a url da blocklist pode ser ajustada em `include/config.h` (`BLOCKLIST_URL`)
- se o download falhar, verifique conexao wifi e espaco no littlefs
- para placas 8 mb flash, use a tabela de particoes compativel (`partitions_8mb.csv`) e ajuste o `platformio.ini`

---

## [ licenca ]

defina a licenca do projeto conforme sua preferencia (ex.: mit, apache-2.0).