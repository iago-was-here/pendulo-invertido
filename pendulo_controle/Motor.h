// =====================================================================
//  Motor.h  -  Motor DC via ponte H L298N
//  Comando com sinal: -255..+255 (positivo = carrinho para +x)
// =====================================================================
#pragma once
#include <Arduino.h>

class Motor {
public:
  Motor(uint8_t pinoEna, uint8_t pinoIn1, uint8_t pinoIn2,
        int8_t sentido = 1, int zonaMorta = 0, int pwmMaximo = 255);

  void begin();

  // Aplica um comando de -255 a +255, com compensação de zona morta.
  void aplicar(float comando);

  // Aplica PWM direto (sem compensação), útil para testes.
  void aplicarBruto(int pwm);

  void parar();   // roda livre (ENA = 0)
  void frear();   // freio ativo (IN1 = IN2 = HIGH)

  void definirZonaMorta(int zm) { _zonaMorta = constrain(zm, 0, _pwmMaximo); }
  int  zonaMorta() const { return _zonaMorta; }
  int  ultimoPwm() const { return _ultimoPwm; }  // PWM com sinal realmente aplicado

private:
  uint8_t _ena, _in1, _in2;
  int8_t  _sentido;
  int     _zonaMorta;
  int     _pwmMaximo;
  int     _ultimoPwm;
};
