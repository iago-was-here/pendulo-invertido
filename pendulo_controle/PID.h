// =====================================================================
//  PID.h  -  Controlador PID com anti-windup
//
//  saida = kp*erro + ki*integral(erro) + kd*derivada
//
//  A derivada é passada de fora (ex.: velocidade angular medida pelo
//  AS5600), o que evita o "chute derivativo" quando a referência muda
//  e permite usar a derivada já filtrada pelo sensor.
// =====================================================================
#pragma once
#include <Arduino.h>

class PID {
public:
  PID(float kp = 0, float ki = 0, float kd = 0,
      float saidaMin = -255, float saidaMax = 255);

  float calcular(float erro, float derivada, float dt);
  void  reset();

  void definirGanhos(float kp, float ki, float kd) { _kp = kp; _ki = ki; _kd = kd; }
  void definirLimites(float mn, float mx) { _min = mn; _max = mx; }

  float kp() const { return _kp; }
  float ki() const { return _ki; }
  float kd() const { return _kd; }
  float integral() const { return _integral; }

  float &refKp() { return _kp; }
  float &refKi() { return _ki; }
  float &refKd() { return _kd; }

private:
  float _kp, _ki, _kd;
  float _min, _max;
  float _integral;
};
