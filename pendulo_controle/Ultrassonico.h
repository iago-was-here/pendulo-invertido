// =====================================================================
//  Ultrassonico.h  -  HC-SR04 NÃO bloqueante
//
//  O pulseIn() trava o Arduino por até 30 ms a cada leitura, o que
//  impede o laço de controle de rodar a 200 Hz. Aqui o pino ECHO é
//  lido por interrupção de mudança de pino (PCINT): o trigger é
//  disparado em atualizar() e a duração do eco é medida em segundo
//  plano.
//
//  IMPORTANTE: esta implementação usa o vetor PCINT2 (pinos D0..D7).
//  O pino ECHO precisa estar entre D0 e D7 (o projeto usa D6).
// =====================================================================
#pragma once
#include <Arduino.h>

class Ultrassonico {
public:
  Ultrassonico(uint8_t pinoTrig, uint8_t pinoEcho,
               uint32_t periodoMs = 30,
               float alfaPosicao = 0.5f, float alfaVelocidade = 0.2f);

  void begin();

  // Chame em TODO ciclo do loop(). Retorna true quando há medida nova.
  bool atualizar();

  float posicaoCm() const     { return _posicao; }     // filtrada
  float velocidadeCmS() const { return _velocidade; }  // filtrada, cm/s
  float ultimaBrutaCm() const { return _bruta; }

  // Há leitura válida nos últimos 'maxIdadeMs' ms?
  bool valido(uint32_t maxIdadeMs) const;

  // Chamada pela ISR (não use diretamente)
  static void isr();

private:
  float mediana3(float a, float b, float c) const;

  uint8_t  _trig, _echo;
  uint32_t _periodoMs;
  float    _alfaPos, _alfaVel;

  uint32_t _tUltimoTrigger;
  uint32_t _tUltimaValida;
  bool     _aguardando;

  float _hist[3];
  uint8_t _nHist, _idxHist;
  float _bruta, _posicao, _posAnterior, _velocidade;
  bool  _temPosicao;

  // Compartilhado com a ISR
  static Ultrassonico* _instancia;
  static volatile uint32_t _tSubida;
  static volatile uint32_t _duracao;
  static volatile bool     _pronto;
  static volatile uint8_t  _mascaraEcho;
};
