# Pêndulo Invertido com Arduino

Pêndulo invertido sobre carrinho, controlado por um Arduino Uno.
O carrinho anda sobre um trilho para manter o pêndulo equilibrado na vertical.

## Hardware

| Componente | Função |
|---|---|
| Arduino Uno | Controle |
| Motor DC 12 V | Move o carrinho |
| Driver L298N | Ponte H do motor |
| Sensor magnético AS5600 | Ângulo do pêndulo (12 bits, I2C) |
| Sensor ultrassônico HC-SR04 | Posição do carrinho no trilho |
| Fonte 12 V (2 A ou mais) | Alimentação do motor |

## Ligações

| Componente | Pino | Arduino |
|---|---|---|
| L298N | ENA | D10 (remova o jumper do ENA) |
| L298N | IN1 | D8 |
| L298N | IN2 | D9 |
| HC-SR04 | TRIG | D7 |
| HC-SR04 | ECHO | D6 |
| AS5600 | SDA | A4 |
| AS5600 | SCL | A5 |
| AS5600 | VCC / GND / DIR | 5 V / GND / GND |

⚠️ O GND do Arduino, do L298N e da fonte de 12 V precisam estar **interligados**.

## Estrutura do repositório

```
pendulo_invertido/
├── pendulo_invertido.ino     # Teste simples: carrinho indo e voltando no trilho
└── pendulo_controle/         # Código completo do pêndulo
    ├── pendulo_controle.ino  # Programa principal (abra este)
    ├── Config.h              # Pinos, limites, sentidos e ganhos
    ├── Motor.h/.cpp          # Driver L298N
    ├── AS5600.h/.cpp         # Leitura do ângulo
    ├── Ultrassonico.h/.cpp   # HC-SR04 sem bloquear o código
    ├── PID.h/.cpp            # Controlador PID
    └── LEIAME.md             # Guia completo de configuração e teste
```

Nenhuma biblioteca externa é necessária: só `Wire` e `EEPROM`, que já vêm com a IDE do Arduino.

## Início rápido

1. Abra `pendulo_controle/pendulo_controle.ino` na IDE do Arduino e carregue no Uno.
2. Abra o Monitor Serial em **115200 baud** com **"Nova linha"**.
3. Siga o **[guia de configuração e teste](pendulo_controle/LEIAME.md)**. Resumo:

| # | Etapa | Comandos |
|---|---|---|
| 1 | Conferir os sensores | `g` |
| 2 | Calibrar o zero (pêndulo pendurado e parado) | `b`, `salvar` |
| 3 | Conferir os sentidos do ângulo e do motor | `g`, `m 255`, `p` |
| 4 | Medir a zona morta do motor | `m 40`, `m 50`, ... , `zm <valor>` |
| 5 | Equilibrar e ajustar os ganhos | `i`, `kp <v>`, `kd <v>`, `p` |

## Como funciona

Controle em cascata com dois laços:

```
 posição do carrinho (HC-SR04, ~33 Hz)
        │
 [laço externo]  calcula o ângulo de referência que traz o carrinho ao centro
        │
 ângulo do pêndulo (AS5600, 200 Hz)
        │
 [laço interno]  PID: inclinação → PWM do motor
        │
      motor
```

O HC-SR04 é lido por interrupção (sem `pulseIn`), para não travar o laço de 200 Hz.

## Limitações conhecidas

- **HC-SR04**: lento (~33 leituras/s) e ruidoso. Um encoder no eixo do motor melhoraria bastante o controle de posição.
- **L298N**: perde ~2 V internamente, então o motor recebe ~10 V com fonte de 12 V.
- **Atrito e folga mecânica**: se o carrinho só andar com PWM muito alto (acima de ~180), o pêndulo não vai equilibrar. Veja a seção de zona morta no guia.
