// =====================================================================
//  AS5600.h  -  Encoder magnético de 12 bits (I2C, endereço 0x36)
//  Fornece ângulo do pêndulo (graus, relativo ao "zero" = vertical
//  para cima) e velocidade angular filtrada (graus/s).
// =====================================================================
#pragma once
#include <Arduino.h>

class AS5600 {
public:
  explicit AS5600(int8_t sentido = 1, float alfaVelocidade = 0.3f);

  // Inicia o I2C (400 kHz). Retorna false se o sensor não responder.
  bool begin();

  // Lê o sensor e atualiza ângulo/velocidade. dt em segundos.
  // Retorna false se houve erro de comunicação.
  bool atualizar(float dt);

  float anguloGraus() const     { return _angulo; }      // -180..+180
  float velocidadeGraus() const { return _velocidade; }  // graus/s
  uint16_t leituraBruta() const { return _bruto; }       // 0..4095

  // ---- Calibração do zero ----
  // Pêndulo segurado na vertical, para cima:
  void zerarEmCima();
  // Pêndulo parado pendurado para baixo (mais preciso: é equilíbrio natural):
  void zerarEmBaixo();
  void definirZeroBruto(uint16_t zero) { _zero = zero & 0x0FFF; }
  uint16_t zeroBruto() const { return _zero; }

  bool salvarZeroEEPROM() const;  // grava o zero na EEPROM
  bool carregarZeroEEPROM();      // retorna false se não houver zero salvo

  // ---- Diagnóstico do ímã ----
  bool imaDetectado();  // MD
  bool imaFraco();      // ML (ímã longe)
  bool imaForte();      // MH (ímã perto demais)
  bool conectado();

private:
  bool lerRegistrador16(uint8_t reg, uint16_t &valor);
  bool lerRegistrador8(uint8_t reg, uint8_t &valor);
  uint16_t lerBrutoBloqueante();

  int8_t   _sentido;
  float    _alfa;
  uint16_t _zero;
  uint16_t _bruto;
  float    _angulo;
  float    _anguloAnterior;
  float    _velocidade;
  bool     _primeiraLeitura;
};
