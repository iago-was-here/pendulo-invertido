// =====================================================================
//  Config.h  -  Todos os parâmetros ajustáveis do pêndulo invertido
// =====================================================================
#pragma once
#include <Arduino.h>

// ----------------------------- Pinos ---------------------------------
#define PINO_TRIG   7
#define PINO_ECHO   6     // PCINT22 (porta D) - leitura por interrupção
#define PINO_ENA    10    // PWM (Timer1, ~490 Hz)
#define PINO_IN1    8
#define PINO_IN2    9
// AS5600 no barramento I2C do Uno: SDA = A4, SCL = A5 (endereço 0x36)

// --------------------------- Temporização ----------------------------
const uint32_t PERIODO_CONTROLE_US   = 5000;  // 200 Hz no laço do ângulo
const uint32_t PERIODO_ULTRASSOM_MS  = 30;    // ~33 Hz (limite prático do HC-SR04)
const uint32_t PERIODO_TELEMETRIA_MS = 50;    // 20 Hz na Serial

// ----------------------------- Trilho --------------------------------
// Distâncias medidas pelo HC-SR04, em cm
const float TRILHO_CENTRO_CM     = 14.0;
const float TRILHO_LIMITE_MIN_CM = 4.0;   // abaixo disso: desliga (perto do sensor)
const float TRILHO_LIMITE_MAX_CM = 25.0;  // acima disso: desliga (longe do sensor)

// ------------------------------ Sentidos -----------------------------
// Convenção do código:  "+x" = carrinho se afastando do sensor.
// SENTIDO_MOTOR : comando positivo deve mover o carrinho para +x.
//                 Se ele andar para o lado errado, troque para -1.
// SENTIDO_ANGULO: ângulo positivo quando o pêndulo tomba para +x.
//                 Se o sinal estiver invertido, troque para -1.
const int8_t SENTIDO_MOTOR  = -1;
const int8_t SENTIDO_ANGULO = 1;

// ------------------------------- Motor -------------------------------
const int PWM_MAXIMO     = 255;
const int PWM_ZONA_MORTA = 60;   // PWM mínimo em que o carrinho começa a andar

// ----------------------------- Segurança -----------------------------
const float ANGULO_ARMAR_GRAUS  = 2.0;   // começa a equilibrar só se |θ| < isto
const float ANGULO_QUEDA_GRAUS  = 25.0;  // desiste se |θ| > isto
const float THETA_REF_MAX_GRAUS = 3.0;   // inclinação máxima pedida pelo laço de posição
const uint32_t ULTRASSOM_TIMEOUT_MS = 250; // sem leitura válida por mais que isso => ignora posição

// ------------------------- Ganhos iniciais ---------------------------
// Laço interno (ângulo -> PWM). Unidades: PWM por grau, PWM por grau/s.
const float KP_ANGULO_INICIAL = 25.0;
const float KI_ANGULO_INICIAL = 0.0;
const float KD_ANGULO_INICIAL = 1.0;

// Laço externo (posição do carrinho -> ângulo de referência).
// Unidades: graus por cm, graus por cm/s. Começam em zero: ajuste depois do ângulo.
const float KX_POSICAO_INICIAL = 0.0;
const float KV_POSICAO_INICIAL = 0.0;

// ------------------------ Estados do sistema -------------------------
// (definido aqui, e não no .ino, para o gerador de protótipos do
//  Arduino IDE enxergar o tipo antes das funções)
enum Estado : uint8_t {
  PARADO,        // motor desligado, só telemetria
  TESTE_MOTOR,   // PWM fixo enviado pelo comando "m"
  ARMADO,        // esperando o pêndulo ficar quase vertical
  EQUILIBRANDO,  // laço de controle ativo
  FALHA          // caiu / saiu do trilho / sensor falhou
};

// ------------------------------ Filtros ------------------------------
const float ALFA_VEL_ANGULAR  = 0.3;  // passa-baixa da velocidade angular (0..1, maior = menos filtro)
const float ALFA_POSICAO      = 0.5;  // passa-baixa da posição
const float ALFA_VEL_CARRINHO = 0.2;  // passa-baixa da velocidade do carrinho
