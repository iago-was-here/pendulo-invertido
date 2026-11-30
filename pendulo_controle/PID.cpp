#include "PID.h"

PID::PID(float kp, float ki, float kd, float saidaMin, float saidaMax)
  : _kp(kp), _ki(ki), _kd(kd), _min(saidaMin), _max(saidaMax), _integral(0) {}

void PID::reset() {
  _integral = 0;
}

float PID::calcular(float erro, float derivada, float dt) {
  float p = _kp * erro;
  float d = _kd * derivada;

  // Integra tentativamente; só aceita se a saída não estiver saturando
  // no mesmo sentido do erro (anti-windup por integração condicional).
  float novaIntegral = _integral + erro * dt;
  float saida = p + _ki * novaIntegral + d;

  if (saida > _max) {
    if (erro < 0) _integral = novaIntegral;  // ajudaria a sair da saturação
    saida = _max;
  } else if (saida < _min) {
    if (erro > 0) _integral = novaIntegral;
    saida = _min;
  } else {
    _integral = novaIntegral;
  }
  return saida;
}
