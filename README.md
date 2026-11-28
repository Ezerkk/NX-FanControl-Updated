# NX-FanControl Updated (Fork por Ezerkk)

Este é o fork mantido por **[Ezerkk](https://github.com/Ezerkk)** do projeto **NX-FanControl**, atualizado para garantir compatibilidade completa com as versões mais recentes da firmware do Nintendo Switch (**HOS 19.x, 20.x, 21.x, 22.x e 23.x+**), **Atmosphère (1.8.0 – 1.12.2+)**, **Tesla** e **Ultrahand Overlay**.

## 🚀 O que há de novo (v1.1.0)
- **Compatibilidade com HOS 21.x / 22.x / 23.x+**: Recompilado com `libnx v4.12.0` e `devkitA64 r29.1` (GCC 15.2), atendendo às mudanças de ABI de TLS introduzidas a partir da firmware 21.0.0.
- **Ultrahand Overlay (`libultrahand v2.5.4`)**: Overlay atualizado com assinatura `ULTR`, suporte completo a temas/wallpapers personalizados em `/config/NX-FanControl/`, traduções JSON, entrada por toque e controle preciso de 1°C / 1% via `TrackBar`.
- **Otimização de Memória para HOS 20.0.0+**: Heap interna do sysmodule reduzida de `512 KB` para `64 KB` (com stacks estáticas), economizando memória do pool de sistema reduzido nas firmwares 20.x–23.x+.
- **Modo de Suspensão Real via `psc:m`**: Substituída a detecção anterior por monitoramento nativo do serviço `psc:m`, pausando leituras de I2C/fan durante o sleep sem travar a suspensão e retomando instantaneamente ao acordar.
- **Maior Estabilidade**: Tratamento resiliente para falhas transitórias de leitura do sensor TMP451 / serviço `fan` (evitando crashes ao acordar do sleep ou em uso conjunto com Status Monitor / widget do Ultrahand), proteção contra divisão por zero na interpolação da curva e correções de gerenciamento de arquivos e memória.
- **Monitoramento em Tempo Real + Curva de 10 Pontos**: Exibição ao vivo da temperatura do SoC e velocidade da ventoinha diretamente no overlay, mantendo a curva customizável de 10 pontos (`P0`–`P9`).

## 📜 Créditos e Reconhecimento
- **Criador e Mantenedor deste Fork**: **[Ezerkk](https://github.com/Ezerkk)**
- **Criador Original**: [Zathawo](https://github.com/Zathawo)
- **Contribuições e Referências Upstream**:
  - [masagrator](https://github.com/masagrator) (Driver TMP451 e melhorias de estabilidade/performance)
  - [dominatorul](https://github.com/dominatorul) (Curva de 10 pontos e monitoramento em tempo real)
  - [Insektaure](https://github.com/Insektaure) (Atualizações de compatibilidade com firmwares recentes)
  - [ppkantorski](https://github.com/ppkantorski) (`libultrahand` e integração com Ultrahand Overlay)

> **Nota**: Todos os direitos e créditos do código original pertencem aos seus respectivos autores. Este repositório segue a licença original do projeto.

## 📥 Instalação
1. Baixe a última versão na aba de [Releases](https://github.com/Ezerkk/NX-FanControl-Updated/releases/).
2. Copie as pastas `atmosphere` e `switch` para a raiz do seu cartão SD.
   - Sysmodule: `/atmosphere/contents/00FF0000B378D640/exefs.nsp`
   - Overlay: `/switch/.overlays/NX-FanControl.ovl`
3. Reinicie o console.
4. Abra o menu **Ultrahand** ou **Tesla** (`L + D-Pad Baixo + R3`) e selecione **NX-FanControl** para ativar e configurar sua curva da ventoinha.

## 🛠️ Compilação
Requer [devkitPro](https://devkitpro.org) instalado com `devkitA64`, `libnx` (`>= 4.10.0`), `switch-curl`, `switch-zlib` e `switch-mbedtls`.

```bash
# No Linux/macOS ou devkitPro MSYS2 (use um caminho sem espaços):
export MSYS2_ARG_CONV_EXCL='/config/'
make
```

Os arquivos prontos para o cartão SD serão gerados na pasta `out/`.

---
*Fork criado e mantido por **[Ezerkk](https://github.com/Ezerkk)** para a comunidade de homebrew do Nintendo Switch.*
