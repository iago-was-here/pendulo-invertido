#include "Motor.h"

Motor::Motor(uint8_t pinoEna, uint8_t pinoIn1, uint8_t pinoIn2,
             int8_t sentido, int zonaMorta, int pwmMaximo)
  : _ena(pinoEna), _in1(pinoIn1), _in2(pinoIn2),
    _sentido(sentido >= 0 ? 1 : -1),
    _zonaMorta(zonaMorta), _pwmMaximo(pwmMaximo), _ultimoPwm(0) {}

void Motor::begin() {
  pinMode(_ena, OUTPUT);
  pinMode(_in1, OUTPUT);
  pinMode(_in2, OUTPUT);
  parar();
}

void Motor::aplicar(float comando) {
  comando *= _sentido;
  comando = constrain(comando, -255.0f, 255.0f);

  // Abaixo de 1 PWM consideramos zero (evita "zumbido" do motor)
  if (fabs(comando) < 1.0f) {
    parar();
    return;
  }

  // Mapeia 1..255 para zonaMorta..pwmMaximo
  float mag = fabs(comando);
  int pwm = (int)(_zonaMorta + mag * (_pwmMaximo - _zonaMorta) / 255.0f + 0.5f);
  pwm = constrain(pwm, 0, _pwmMaximo);

  if (comando > 0) {
    digitalWrite(_in1, HIGH);
    digitalWrite(_in2, LOW);
  } else {
    digitalWrite(_in1, LOW);
    digitalWrite(_in2, HIGH);
  }
  analogWrite(_ena, pwm);
  _ultimoPwm = (comando > 0 ? pwm : -pwm) * _sentido;
}

void Motor::aplicarBruto(int pwm) {
  pwm *= _sentido;
  pwm = constrain(pwm, -_pwmMaximo, _pwmMaximo);
  if (pwm == 0) { parar(); return; }
  digitalWrite(_in1, pwm > 0 ? HIGH : LOW);
  digitalWrite(_in2, pwm > 0 ? LOW : HIGH);
  analogWrite(_ena, abs(pwm));
  _ultimoPwm = pwm * _sentido;
}

void Motor::parar() {
  analogWrite(_ena, 0);
  digitalWrite(_in1, LOW);
  digitalWrite(_in2, LOW);
  _ultimoPwm = 0;
}

void Motor::frear() {
  digitalWrite(_in1, HIGH);
  digitalWrite(_in2, HIGH);
  analogWrite(_ena, 255);
  _ultimoPwm = 0;
}
