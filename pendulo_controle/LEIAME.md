# Guia de configuração e teste

Este guia leva você do Arduino recém-montado até o pêndulo equilibrando.
Siga as etapas **na ordem**: cada uma depende da anterior.

---

## 1. Carregar o código

1. Abra **`pendulo_controle.ino`** na IDE do Arduino. As outras abas (`Config.h`, `Motor`, `AS5600`, ...) abrem junto.
2. Placa: **Arduino Uno**. Carregue o código.
3. Abra o **Monitor Serial** e ajuste, no canto inferior direito:
   - **115200 baud**
   - **Nova linha** (sem isso os comandos não são reconhecidos)

Para enviar um comando, digite-o na caixa de texto e aperte Enter.
Dica: envie `t` para pausar os números que ficam rolando na tela. Envie `t` de novo para voltar.

---

## 2. Conferir os sensores

Envie **`g`**. Resultado esperado:

```
# AS5600: ok  ...
# HC-SR04: x=19.6 cm  ...  valido=sim
```

| Se aparecer | Causa provável |
|---|---|
| `AS5600: SEM RESPOSTA` | Fiação do I2C: SDA→A4, SCL→A5, VCC→5 V, GND |
| `AVISO: ima fraco` / `ima forte` | Ímã longe/perto demais do AS5600 (ideal: 0,5 a 3 mm) |
| `valido=nao` | Fiação do HC-SR04 ou nada à frente do sensor |
| `x` não muda ao mover o carrinho | Sensor desalinhado com o alvo no carrinho |

---

## 3. Calibrar o zero do ângulo

O código considera:

| Posição do pêndulo | `theta` |
|---|---|
| Em pé (vertical para cima) | **0°** |
| Deitado para um lado | **±90°** |
| Pendurado para baixo | **±180°** (pode alternar entre 180 e -180: é normal) |

**Como calibrar:**
1. Deixe o pêndulo **pendurado e totalmente parado**.
2. Envie **`b`** e depois **`salvar`**. O zero fica gravado mesmo depois de desligar.

> Use `b` (pendurado), não `z` (em pé). Pendurado, o pêndulo para sozinho na posição exata. Segurando em pé com a mão, sempre fica um pouco torto.

**Confira** com `g`:
- pendurado: `theta` ≈ **±180**
- segurando em pé, bem reto: `theta` ≈ **0** (entre -2 e 2)

Se o zero se perder sozinho com o tempo, verifique se o **ímã está bem colado no eixo**.

---

## 4. Conferir os sentidos ⚠️ (etapa mais importante)

Regra do projeto: **positivo = lado LONGE do sensor ultrassônico.**
O ângulo e o motor precisam obedecer a essa regra. Se um deles estiver invertido, o carrinho foge do pêndulo em vez de corrigir a queda, e nenhum ajuste de ganho resolve.

**Teste do ângulo**
1. Envie `p`. Incline o pêndulo ~10° a partir da vertical, para o lado **longe do sensor**.
2. Envie `g`. O `theta` deve ser **positivo**.
3. Se der negativo: em `Config.h`, inverta o sinal de `SENTIDO_ANGULO` (`1` ↔ `-1`), carregue o código e refaça a etapa 3.

**Teste do motor**
1. Carrinho no meio do trilho. Envie `m 255` e, logo depois, `p`.
2. O carrinho deve se **afastar do sensor**.
3. Se ele se aproximar: em `Config.h`, inverta o sinal de `SENTIDO_MOTOR` (`1` ↔ `-1`) e carregue o código.

> Corrija **só o que falhou**. Inverter os dois ao mesmo tempo não muda nada: um cancela o outro.

---

## 5. Medir a zona morta do motor

A zona morta é o **menor PWM que faz o carrinho andar**.

1. Carrinho no meio. Envie `m 40`, observe e envie `p`.
2. Repita subindo de 10 em 10 (`m 50`, `m 60`, ...) até o carrinho andar.
3. Registre o valor com `zm <valor>` (ex.: `zm 70`). Depois, grave-o em `PWM_ZONA_MORTA`, no `Config.h`.

| Zona morta | Situação |
|---|---|
| até ~120 | ✅ Bom, siga em frente |
| 120 a 180 | ⚠️ Vai funcionar mal; vale melhorar a mecânica |
| acima de ~180 | ❌ **Não vai equilibrar.** Resolva antes de continuar (veja abaixo) |

**Se a zona morta estiver alta:**
1. **Desacople o motor** do carrinho (tire a correia/fio) e repita o teste.
   - O motor solto gira com PWM baixo → problema **mecânico**: correia apertada demais, trilho torto, rodas raspando, polia desalinhada. Empurrado com a mão, o carrinho deve deslizar livre de ponta a ponta.
   - Mesmo solto, ele precisa de PWM alto → problema **elétrico**:
     - Fonte fraca: meça os 12 V **com o motor ligado** (`m 255`). Se cair muito, troque por uma fonte de 2 A ou mais.
     - Jumper do **ENA** no L298N: precisa estar **removido**, com o pino 10 ligado no ENA.
     - Mau contato nos bornes do motor ou da fonte.

---

## 6. Ajustar os limites do trilho

Com `g`, meça o `x` com o carrinho encostado em cada ponta e no meio. Em `Config.h`:

- `TRILHO_LIMITE_MIN_CM`: um pouco **acima** da ponta perto do sensor
- `TRILHO_LIMITE_MAX_CM`: um pouco **abaixo** da ponta longe do sensor
- `TRILHO_CENTRO_CM`: o meio

Fora desses limites, o controle desliga sozinho.

---

## 7. Equilibrar e ajustar os ganhos

### Fazendo uma tentativa
1. Carrinho no meio, pêndulo pendurado.
2. Envie **`i`** (estado `ARMADO`).
3. Levante o pêndulo devagar até a vertical. O motor liga sozinho quando |θ| < 2°.
4. Solte com cuidado e observe.
5. Para encerrar, envie **`p`**.

O controle desliga sozinho e entra em **`FALHA`** se o pêndulo passar de 25°, se o carrinho sair do trilho ou se o AS5600 parar de responder.
O motivo aparece numa linha `# FALHA: ...`. Para sair da FALHA, envie **`p`**.

### O que cada ganho faz

| Ganho | Função | Valor inicial |
|---|---|---|
| `kp` | **Força** da reação à inclinação | 25 |
| `kd` | **Amortecimento**: freia a reação, evita tremedeira | 1 |
| `kx` | Puxa o carrinho de volta ao **centro** | 0 |
| `kv` | Acalma o **vaivém** do carrinho | 0 |
| `ki` | Raramente necessário; deixe em 0 | 0 |

Para mudar um ganho, digite o nome e o valor (ex.: `kp 35`). Não precisa recarregar o código.

### Ordem de ajuste

**Etapa A: equilibrar o ângulo** (com `kx 0`, `kv 0`, `ki 0`)

| O que acontece | O que fazer |
|---|---|
| Carrinho corre para o lado **contrário** da queda | Sentido errado → volte à etapa 4 |
| Carrinho quase não reage e o pêndulo cai | Aumente `kp` (+5 a +10) |
| Carrinho segue a queda, mas chega atrasado | Aumente `kp` |
| Tremedeira rápida de um lado para o outro | Aumente `kd` (+0,5) ou reduza `kp` |
| Movimento travado, motor "chiando" | Reduza `kd` |

Meta: o pêndulo fica **alguns segundos em pé**. É normal o carrinho ir derivando até o fim do trilho; isso é resolvido na etapa B.

**Etapa B: manter o carrinho no centro**
1. Envie `kx 0.3`.
   - Carrinho passou a voltar para o meio → ✅
   - Carrinho foge mais rápido → use o sinal oposto: `kx -0.3`
2. Se ele ficar indo e voltando em torno do centro, ajuste `kv` com o mesmo sinal do `kx` (ex.: `kv 0.3`).

### Guardar os ganhos
Os ganhos alterados pela Serial **se perdem ao reiniciar**. Quando achar bons valores, envie `g`, anote e grave-os em `Config.h` (`KP_ANGULO_INICIAL`, `KD_ANGULO_INICIAL`, `KX_POSICAO_INICIAL`, ...).

---

## Gráficos em tempo real

Feche o Monitor Serial e abra **Ferramentas → Plotter Serial** (115200 baud, telemetria ligada com `t`).

| Curva | Significado |
|---|---|
| `theta` | ângulo do pêndulo (°) |
| `ref` | ângulo pedido pelo controle de posição (°) |
| `omega` | velocidade angular ÷ 10 |
| `x` | posição do carrinho (cm) |
| `pwm` | comando do motor ÷ 10 |
| `estado` | 0 PARADO, 1 TESTE, 2 ARMADO, 3 EQUILIBRANDO, 4 FALHA |

Os comandos também podem ser enviados pela caixa de texto do Plotter.

---

## Referência rápida de comandos

| Comando | Ação |
|---|---|
| `?` | ajuda |
| `g` | status de sensores, ganhos e estado |
| `b` | zero com o pêndulo **pendurado** (recomendado) |
| `z` | zero com o pêndulo **em pé** |
| `salvar` | grava o zero na EEPROM |
| `m <pwm>` | teste do motor, de -255 a 255 |
| `zm <valor>` | define a zona morta |
| `i` | arma o controle |
| `p` | **para tudo** / sai da FALHA |
| `kp` `ki` `kd` `kx` `kv` `<valor>` | altera um ganho |
| `t` | liga/desliga a telemetria |

`z`, `b`, `salvar`, `i` e `m` só funcionam com o sistema parado. O `p` funciona sempre.
