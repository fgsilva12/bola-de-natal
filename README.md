# Bola de Natal

**Português** | [English](README.en.md)

Porta-retratos redondo para colocar dentro de uma bola de Natal transparente.
Um ESP32-C3 com bateria mostra as fotos em um display redondo de 2,1", com efeitos de
troca, e tem uma página própria para colocar as fotos pelo celular.

Testado na placa em dezembro de 2026.

| Página de manutenção | Efeitos de troca |
|---|---|
| ![Página](imagens/pagina.jpg) | ![Efeitos](imagens/efeitos.jpg) |

## O que faz

- Cria a própria rede Wi-Fi: não precisa de internet, roteador nem aplicativo.
- Reduz e corta as fotos em círculo no celular, antes de enviar. Dá para arrastar e aproximar.
- Guarda **cerca de 116 fotos** na memória de 4 MB.
- Mostra ou apaga qualquer foto guardada, pela página.
- 10 efeitos: troca direta, fusão, apaga e acende, círculo, cortina, persiana, deslizar, zoom,
  neve caindo e brilhos. A bola sorteia entre os marcados.
- Ajusta tempo de cada foto, duração do efeito, brilho, ordem e rotação da imagem.
- Desliga o Wi-Fi sozinha para poupar a bateria.

## Material

- ESP32-C3 Super Mini (4 MB)
- Display redondo 2,1" 360x360 com controlador **GC9B72**, SPI, 10 pinos
- Bateria de lítio, carregador **com proteção** (tipo TP4056) e uma chave
- Bola transparente que abra ao meio e tenha espaço para o display

## Ligação

| Display | ESP32-C3 |
|---|---|
| GND | GND |
| VCC | 3V3 (**nunca 5 V**) |
| SCL | GPIO 6 |
| SDA | GPIO 7 |
| RST | GPIO 4 |
| DC | GPIO 5 |
| CS | GPIO 10 |
| BL / BLK | GPIO 3 |
| SDO, TE | sem ligação |

Bateria → carregador com proteção → chave → pinos 5V e GND da placa.

> **Desligue a chave antes de conectar o USB na placa.** O pino 5V é ligado ao USB e
> empurraria 5 V para a bateria.

## Gravar

1. Instale o [VS Code](https://code.visualstudio.com) com a extensão PlatformIO.
2. Abra esta pasta, conecte a placa no USB e clique em **Upload**, ou rode:

   ```
   pio run -t upload
   ```

O projeto precisa do Arduino para ESP32 versão 3 (compilado com a 3.3.11). Não usa nenhuma
biblioteca de fora. A memória das fotos é formatada sozinha na primeira vez que liga.

## Uso

1. Ligue a bola. Ela mostra o nome da rede e cria o Wi-Fi **Bola de Natal**.
   A senha de fábrica está em `src/config.h`. **Troque-a na página.**
2. Conecte o celular nessa rede e abra `http://192.168.4.1`.
3. Escolha as fotos, ajuste a posição e envie.
4. Para apagar uma foto, toque nela em **Fotos na bola** e depois em **Apagar foto**.
5. Toque em **Desligar o Wi-Fi e começar**. Sem ninguém na página por 3 minutos, ele desliga sozinho.

Para voltar à página, desligue e ligue a bola.

Botão BOOT da placa: um toque reabre o Wi-Fi; segurar 5 segundos volta o nome e a senha de fábrica.

## Se algo sair errado

| Sintoma | O que fazer |
|---|---|
| Chuvisco na imagem | Em `src/config.h`, baixe `SPI_HZ` para `20000000` |
| Cores em negativo | `TELA_INVERTIDA` para `1` |
| Vermelho e azul trocados | `TELA_BGR` para `1` |
| Imagem torta | "Girar a imagem", na página |
| Tela preta | Confira o fio BL (GPIO 3) e o 3V3 |
| O botão de fotos não abre a galeria | Abra o endereço no Chrome ou no Safari, e não na janela que aparece ao conectar no Wi-Fi |
| Esqueceu a senha | Segure o BOOT por 5 segundos |

## Arquivos

| Arquivo | Para que serve |
|---|---|
| `src/config.h` | Pinos e valores de fábrica: o que muda de uma montagem para outra |
| `src/main.cpp` | Apresentação, Wi-Fi, página e botão |
| `src/tela.*` | Comunicação com o GC9B72 e letras na tela |
| `src/foto.*` | Abertura dos JPEG |
| `src/efeitos.*` | Efeitos de troca |
| `src/fonte.h` | Letras 5x7 |
| `web/pagina.html` | Página de manutenção, gravada junto com o programa |
| `particoes.csv` | Divisão da memória de 4 MB |

## Como funciona

- **Capacidade.** Medida com 76 fotos reais em uma memória LittleFS de 2,69 MB, igual à da placa:

  | Qualidade | Média por foto | Fotos |
  |---|---|---|
  | 70 | 17,5 KB | 141 |
  | **80 (usada)** | 21,5 KB | **116** |
  | 90 | 29,9 KB | 86 |

  A qualidade é `QUALIDADE` em `web/pagina.html`.
- **Efeitos.** A tela inteira ocupa 253 KB, e o C3 não tem essa memória livre. Os efeitos usam as
  duas fotos em 180x180, ampliadas, e no fim a foto nova é redesenhada em resolução cheia.
- **JPEG.** Usa o decodificador que já vem gravado no ESP32-C3. Ele só abre JPEG comum, que é o
  que o navegador gera. A bola recusa arquivo que não seja JPEG de 360x360.
- **Sem atualização por Wi-Fi.** O espaço dela foi para as fotos. Programa novo, só pelo USB.
- **Bateria.** Com o Wi-Fi desligado, o processador cai de 160 para 80 MHz. Com a página aberta, a
  apresentação pausa.

### Criar um efeito novo

1. Acrescente um nome em `enum Efeito`, antes de `FX_TOTAL`, em `src/efeitos.h`.
2. Desenhe uma linha da tela em `montarLinha`, em `src/efeitos.cpp`. `t` vai de 0 a 256.
3. Acrescente o nome no fim de `EFEITOS`, em `web/pagina.html`, na mesma ordem.

## Créditos

- Inicialização do GC9B72: [MaliosDark/Arduino_GC9B72](https://github.com/MaliosDark/Arduino_GC9B72), a partir do projeto xboot.
- Letras: Adafruit GFX.

As licenças deles estão em [LICENCAS-DE-TERCEIROS.md](LICENCAS-DE-TERCEIROS.md).

## Licença

[MIT](LICENSE), © 2026 Flavio Silva (PP1FS). Pode usar, modificar e distribuir, mantendo o aviso de autoria.
