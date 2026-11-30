// =====================================================================
//  Pêndulo invertido - Arduino Uno + L298N + HC-SR04 + AS5600
//
//  Estrutura de controle em cascata:
//    laço externo (~33 Hz):  posição do carrinho  -> ângulo de referência
//    laço interno (200 Hz):  ângulo do pêndulo     -> PWM do motor
//
//  Comandos pela Serial (115200, terminador "Nova linha"):
//    ?            ajuda
//    z            zera o ângulo com o pêndulo SEGURO NA VERTICAL (para cima)
//    b            zera o ângulo com o pêndulo PARADO PENDURADO (para baixo)
//    salvar       grava o zero na EEPROM
//    i            arma: começa a equilibrar quando |θ| < ANGULO_ARMAR_GRAUS
//    p            para tudo
//    m <pwm>      teste de motor com PWM bruto (-255..255); "p" para parar
//    kp|ki|kd <v> ganhos do laço do ângulo
//    kx|kv <v>    ganhos do laço de posição
//    zm <v>       zona morta do motor (PWM)
//    g            mostra ganhos e estado dos sensores
//    t            liga/desliga a telemetria (formato do Serial Plotter)
// =====================================================================
#include "Config.h"
#include "Motor.h"
#include "AS5600.h"
#include "Ultrassonico.h"
#include "PID.h"

Motor        motor(PINO_ENA, PINO_IN1, PINO_IN2, SENTIDO_MOTOR, PWM_ZONA_MORTA, PWM_MAXIMO);
AS5600       encoder(SENTIDO_ANGULO, ALFA_VEL_ANGULAR);
Ultrassonico ultrassom(PINO_TRIG, PINO_ECHO, PERIODO_ULTRASSOM_MS, ALFA_POSICAO, ALFA_VEL_CARRINHO);
PID          pidAngulo(KP_ANGULO_INICIAL, KI_ANGULO_INICIAL, KD_ANGULO_INICIAL, -255, 255);

float kx = KX_POSICAO_INICIAL;
float kv = KV_POSICAO_INICIAL;

Estado estado = PARADO;
float  thetaRef = 0;     // graus, vindo do laço de posição
float  comando  = 0;     // saída do PID (antes da zona morta)
int    pwmTeste = 0;
bool   telemetriaLigada = true;
bool   encoderOk = false;

uint32_t tProximoControle = 0;
uint32_t tUltimaTelemetria = 0;

// Protótipos (a IDE gera sozinha, mas deixar explícito evita surpresas)
void passoDeControle(float dt);
void mudarEstado(Estado novo);
void entrarEmFalha(const __FlashStringHelper* motivo);
const __FlashStringHelper* nomeEstado(Estado e);
void enviarTelemetria();
void mostrarStatus();
void mostrarAjuda();
void lerSerial();
void processarComando(char* linha);

// ---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  motor.begin();
  ultrassom.begin();

  encoderOk = encoder.begin();
  if (!encoderOk) {
    Serial.println(F("# ERRO: AS5600 nao respondeu no I2C (SDA=A4, SCL=A5)."));
  } else {
    if (!encoder.imaDetectado()) Serial.println(F("# AVISO: AS5600 nao detecta o ima."));
    if (encoder.imaFraco())      Serial.println(F("# AVISO: ima fraco/longe demais."));
    if (encoder.imaForte())      Serial.println(F("# AVISO: ima forte/perto demais."));
    if (encoder.carregarZeroEEPROM())
      Serial.println(F("# Zero do angulo carregado da EEPROM."));
    else
      Serial.println(F("# Sem zero salvo: use 'b' (pendurado) ou 'z' (em pe) e depois 'salvar'."));
  }

  Serial.println(F("# Pronto. Digite ? para ajuda."));
  tProximoControle = micros();
}

// ---------------------------------------------------------------------
void loop() {
  ultrassom.atualizar();   // não bloqueante: chamar sempre
  lerSerial();

  // Laço de controle com período fixo
  uint32_t agora = micros();
  if ((int32_t)(agora - tProximoControle) >= 0) {
    tProximoControle += PERIODO_CONTROLE_US;
    // Se atrasou muito (ex.: Serial lenta), ressincroniza
    if ((int32_t)(agora - tProximoControle) > (int32_t)PERIODO_CONTROLE_US)
      tProximoControle = agora + PERIODO_CONTROLE_US;

    passoDeControle(PERIODO_CONTROLE_US * 1e-6f);
  }

  if (telemetriaLigada && millis() - tUltimaTelemetria >= PERIODO_TELEMETRIA_MS) {
    tUltimaTelemetria = millis();
    enviarTelemetria();
  }
}

// ---------------------------------------------------------------------
void passoDeControle(float dt) {
  if (encoderOk && !encoder.atualizar(dt)) {
    // Falha de leitura no I2C durante o controle = perigoso
    if (estado == EQUILIBRANDO) entrarEmFalha(F("leitura do AS5600 falhou"));
    return;
  }

  float theta = encoder.anguloGraus();
  float omega = encoder.velocidadeGraus();
  bool  posOk = ultrassom.valido(ULTRASSOM_TIMEOUT_MS);
  float x     = ultrassom.posicaoCm();
  float v     = ultrassom.velocidadeCmS();

  switch (estado) {
    case PARADO:
      motor.parar();
      break;

    case FALHA:
      // Mantém o freio ativo (motor em curto pela ponte H) até o usuário enviar "p"
      break;

    case TESTE_MOTOR:
      // Proteção do trilho também no teste
      if (posOk && ((x <= TRILHO_LIMITE_MIN_CM && pwmTeste < 0) ||
                    (x >= TRILHO_LIMITE_MAX_CM && pwmTeste > 0))) {
        motor.frear();
        Serial.println(F("# Teste interrompido: fim do trilho."));
        mudarEstado(PARADO);
      } else {
        motor.aplicarBruto(pwmTeste);
      }
      break;

    case ARMADO:
      motor.parar();
      if (fabs(theta) < ANGULO_ARMAR_GRAUS) {
        pidAngulo.reset();
        thetaRef = 0;
        mudarEstado(EQUILIBRANDO);
      }
      break;

    case EQUILIBRANDO: {
      // --- Segurança ---
      if (fabs(theta) > ANGULO_QUEDA_GRAUS) { entrarEmFalha(F("pendulo caiu")); return; }
      if (posOk && (x < TRILHO_LIMITE_MIN_CM || x > TRILHO_LIMITE_MAX_CM)) {
        entrarEmFalha(F("carrinho no fim do trilho"));
        return;
      }

      // --- Laço externo: posição -> ângulo de referência ---
      // Para o carrinho voltar ao centro (-x), o pêndulo precisa primeiro
      // inclinar para -x; por isso o sinal negativo.
      if (posOk) {
        thetaRef = -(kx * (x - TRILHO_CENTRO_CM) + kv * v);
        thetaRef = constrain(thetaRef, -THETA_REF_MAX_GRAUS, THETA_REF_MAX_GRAUS);
      } else {
        thetaRef = 0;  // sem posição confiável: só equilibra o ângulo
      }

      // --- Laço interno: ângulo -> PWM ---
      // Pêndulo tombando para +x => carrinho deve ir para +x (comando > 0)
      float erro = theta - thetaRef;
      comando = pidAngulo.calcular(erro, omega, dt);
      motor.aplicar(comando);
      break;
    }
  }
}

// ---------------------------------------------------------------------
void mudarEstado(Estado novo) {
  estado = novo;
  if (novo != EQUILIBRANDO) comando = 0;
  Serial.print(F("# Estado: "));
  Serial.println(nomeEstado(novo));
}

void entrarEmFalha(const __FlashStringHelper* motivo) {
  motor.frear();
  Serial.print(F("# FALHA: "));
  Serial.println(motivo);
  mudarEstado(FALHA);
}

const __FlashStringHelper* nomeEstado(Estado e) {
  switch (e) {
    case PARADO:       return F("PARADO");
    case TESTE_MOTOR:  return F("TESTE_MOTOR");
    case ARMADO:       return F("ARMADO");
    case EQUILIBRANDO: return F("EQUILIBRANDO");
    case FALHA:        return F("FALHA");
  }
  return F("?");
}

// ---------------------------------------------------------------------
// Telemetria no formato "nome:valor," (abre direto no Serial Plotter)
void enviarTelemetria() {
  Serial.print(F("theta:"));    Serial.print(encoder.anguloGraus(), 2);
  Serial.print(F(",ref:"));     Serial.print(thetaRef, 2);
  Serial.print(F(",omega:"));   Serial.print(encoder.velocidadeGraus() / 10.0f, 1); // /10 para caber no gráfico
  Serial.print(F(",x:"));       Serial.print(ultrassom.posicaoCm(), 1);
  Serial.print(F(",pwm:"));     Serial.print(motor.ultimoPwm() / 10.0f, 1);         // /10 idem
  Serial.print(F(",estado:"));  Serial.println((int)estado);
}

void mostrarStatus() {
  Serial.print(F("# Estado: ")); Serial.println(nomeEstado(estado));
  Serial.print(F("# kp=")); Serial.print(pidAngulo.kp(), 3);
  Serial.print(F(" ki="));  Serial.print(pidAngulo.ki(), 3);
  Serial.print(F(" kd="));  Serial.print(pidAngulo.kd(), 3);
  Serial.print(F(" | kx=")); Serial.print(kx, 3);
  Serial.print(F(" kv="));  Serial.print(kv, 3);
  Serial.print(F(" | zm=")); Serial.println(motor.zonaMorta());
  Serial.print(F("# AS5600: ")); Serial.print(encoderOk ? F("ok") : F("SEM RESPOSTA"));
  Serial.print(F("  bruto=")); Serial.print(encoder.leituraBruta());
  Serial.print(F("  zero="));  Serial.print(encoder.zeroBruto());
  Serial.print(F("  theta=")); Serial.println(encoder.anguloGraus(), 2);
  Serial.print(F("# HC-SR04: x=")); Serial.print(ultrassom.posicaoCm(), 1);
  Serial.print(F(" cm  v="));      Serial.print(ultrassom.velocidadeCmS(), 1);
  Serial.print(F(" cm/s  valido=")); Serial.println(ultrassom.valido(ULTRASSOM_TIMEOUT_MS) ? F("sim") : F("nao"));
}

void mostrarAjuda() {
  Serial.println(F("# z | b | salvar | i | p | m <pwm> | kp|ki|kd|kx|kv <v> | zm <v> | g | t"));
  Serial.println(F("#  z=zero em pe, b=zero pendurado, i=armar, p=parar, m=teste motor"));
}

// ---------------------------------------------------------------------
// Leitura não bloqueante de comandos pela Serial
void lerSerial() {
  static char buf[24];
  static uint8_t n = 0;

  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      buf[n] = '\0';
      if (n > 0) processarComando(buf);
      n = 0;
    } else if (n < sizeof(buf) - 1) {
      buf[n++] = c;
    }
  }
}

void processarComando(char* linha) {
  char* cmd = strtok(linha, " ");
  char* arg = strtok(nullptr, " ");
  if (!cmd) return;
  float valor = arg ? atof(arg) : 0;

  // Comandos que mexem no motor ficam bloqueados enquanto equilibra,
  // exceto "p" (parar), que funciona sempre.
  if (!strcmp(cmd, "p")) {
    motor.parar();
    pwmTeste = 0;
    mudarEstado(PARADO);
  }
  else if (!strcmp(cmd, "?")) mostrarAjuda();
  else if (!strcmp(cmd, "g")) mostrarStatus();
  else if (!strcmp(cmd, "t")) telemetriaLigada = !telemetriaLigada;
  else if (!strcmp(cmd, "kp")) { pidAngulo.refKp() = valor; mostrarStatus(); }
  else if (!strcmp(cmd, "ki")) { pidAngulo.refKi() = valor; pidAngulo.reset(); mostrarStatus(); }
  else if (!strcmp(cmd, "kd")) { pidAngulo.refKd() = valor; mostrarStatus(); }
  else if (!strcmp(cmd, "kx")) { kx = valor; mostrarStatus(); }
  else if (!strcmp(cmd, "kv")) { kv = valor; mostrarStatus(); }
  else if (!strcmp(cmd, "zm")) { motor.definirZonaMorta((int)valor); mostrarStatus(); }
  else if (estado == EQUILIBRANDO || estado == ARMADO) {
    Serial.println(F("# Pare antes (p)."));
  }
  else if (!strcmp(cmd, "z")) {
    encoder.zerarEmCima();
    Serial.print(F("# Zero (em pe) = ")); Serial.println(encoder.zeroBruto());
  }
  else if (!strcmp(cmd, "b")) {
    encoder.zerarEmBaixo();
    Serial.print(F("# Zero (pendurado +180) = ")); Serial.println(encoder.zeroBruto());
  }
  else if (!strcmp(cmd, "salvar")) {
    encoder.salvarZeroEEPROM();
    Serial.println(F("# Zero salvo na EEPROM."));
  }
  else if (!strcmp(cmd, "i")) {
    if (!encoderOk) { Serial.println(F("# AS5600 indisponivel.")); return; }
    mudarEstado(ARMADO);
    Serial.println(F("# Levante o pendulo ate a vertical..."));
  }
  else if (!strcmp(cmd, "m")) {
    pwmTeste = constrain((int)valor, -255, 255);
    mudarEstado(TESTE_MOTOR);
  }
  else {
    Serial.println(F("# Comando desconhecido. Digite ?"));
  }
}
