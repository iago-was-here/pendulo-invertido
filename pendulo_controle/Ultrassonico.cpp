#include "Ultrassonico.h"
#include <avr/interrupt.h>

Ultrassonico*     Ultrassonico::_instancia   = nullptr;
volatile uint32_t Ultrassonico::_tSubida     = 0;
volatile uint32_t Ultrassonico::_duracao     = 0;
volatile bool     Ultrassonico::_pronto      = false;
volatile uint8_t  Ultrassonico::_mascaraEcho = 0;

namespace {
  const float    CM_POR_US        = 0.0343f / 2.0f;
  const uint32_t ECO_MAXIMO_US    = 25000;  // ~4 m
  const float    DIST_MINIMA_CM   = 2.0f;
  const float    DIST_MAXIMA_CM   = 200.0f;
  const float    SALTO_MAXIMO_CM  = 15.0f;  // rejeita saltos absurdos entre leituras
}

ISR(PCINT2_vect) {
  Ultrassonico::isr();
}

void Ultrassonico::isr() {
  uint32_t agora = micros();
  if (PIND & _mascaraEcho) {          // borda de subida
    _tSubida = agora;
  } else if (_tSubida != 0) {         // borda de descida
    _duracao = agora - _tSubida;
    _tSubida = 0;
    _pronto  = true;
  }
}

Ultrassonico::Ultrassonico(uint8_t pinoTrig, uint8_t pinoEcho, uint32_t periodoMs,
                           float alfaPosicao, float alfaVelocidade)
  : _trig(pinoTrig), _echo(pinoEcho), _periodoMs(periodoMs),
    _alfaPos(alfaPosicao), _alfaVel(alfaVelocidade),
    _tUltimoTrigger(0), _tUltimaValida(0), _aguardando(false),
    _nHist(0), _idxHist(0), _bruta(0), _posicao(0), _posAnterior(0), _velocidade(0),
    _temPosicao(false) {}

void Ultrassonico::begin() {
  pinMode(_trig, OUTPUT);
  digitalWrite(_trig, LOW);
  pinMode(_echo, INPUT);

  _instancia   = this;
  _mascaraEcho = (uint8_t)(1 << _echo);   // D0..D7 = PD0..PD7

  // Habilita interrupção de mudança de pino só no ECHO
  PCMSK2 |= _mascaraEcho;
  PCIFR  |= (1 << PCIF2);
  PCICR  |= (1 << PCIE2);
}

float Ultrassonico::mediana3(float a, float b, float c) const {
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;
}

bool Ultrassonico::atualizar() {
  uint32_t agoraMs = millis();
  bool novaMedida = false;

  // 1) Chegou eco?
  if (_pronto) {
    noInterrupts();
    uint32_t dur = _duracao;
    _pronto = false;
    interrupts();
    _aguardando = false;

    if (dur > 0 && dur < ECO_MAXIMO_US) {
      float d = dur * CM_POR_US;
      bool plausivel = (d >= DIST_MINIMA_CM && d <= DIST_MAXIMA_CM);
      if (plausivel && _temPosicao && fabs(d - _posicao) > SALTO_MAXIMO_CM)
        plausivel = false;  // salto grande demais: provavelmente eco espúrio

      if (plausivel) {
        _bruta = d;
        // Mediana das 3 últimas leituras remove picos isolados
        _hist[_idxHist] = d;
        _idxHist = (_idxHist + 1) % 3;
        if (_nHist < 3) _nHist++;
        float filtrada = (_nHist >= 3) ? mediana3(_hist[0], _hist[1], _hist[2]) : d;

        float dt = (agoraMs - _tUltimaValida) / 1000.0f;
        if (!_temPosicao) {
          _posicao = filtrada;
          _velocidade = 0;
          _temPosicao = true;
        } else {
          _posicao += _alfaPos * (filtrada - _posicao);
          if (dt > 0 && dt < 0.5f) {
            float vBruta = (_posicao - _posAnterior) / dt;
            _velocidade += _alfaVel * (vBruta - _velocidade);
          } else {
            _velocidade = 0;
          }
        }
        _posAnterior   = _posicao;
        _tUltimaValida = agoraMs;
        novaMedida = true;
      }
    }
  }

  // 2) Hora de disparar novo pulso? (ou o anterior expirou sem eco)
  if (agoraMs - _tUltimoTrigger >= _periodoMs) {
    if (_aguardando) {
      // eco perdido: limpa estado da ISR
      noInterrupts();
      _tSubida = 0;
      _pronto  = false;
      interrupts();
    }
    digitalWrite(_trig, HIGH);
    delayMicroseconds(10);
    digitalWrite(_trig, LOW);
    _tUltimoTrigger = agoraMs;
    _aguardando = true;
  }

  return novaMedida;
}

bool Ultrassonico::valido(uint32_t maxIdadeMs) const {
  return _temPosicao && (millis() - _tUltimaValida) <= maxIdadeMs;
}
