#include "AS5600.h"
#include <Wire.h>
#include <EEPROM.h>

namespace {
  const uint8_t  ENDERECO       = 0x36;
  const uint8_t  REG_STATUS     = 0x0B;
  const uint8_t  REG_RAW_ANGLE  = 0x0C;   // 0x0C (MSB) e 0x0D (LSB)
  const uint8_t  BIT_MH = 3, BIT_ML = 4, BIT_MD = 5;

  const int      EEPROM_END     = 0;      // posição na EEPROM
  const uint16_t EEPROM_ASSINATURA = 0xA560;

  const float    GRAUS_POR_CONTAGEM = 360.0f / 4096.0f;
}

AS5600::AS5600(int8_t sentido, float alfaVelocidade)
  : _sentido(sentido >= 0 ? 1 : -1), _alfa(alfaVelocidade),
    _zero(0), _bruto(0), _angulo(0), _anguloAnterior(0),
    _velocidade(0), _primeiraLeitura(true) {}

bool AS5600::begin() {
  Wire.begin();
  Wire.setClock(400000);
#if defined(WIRE_HAS_TIMEOUT)
  // Evita que o Arduino trave se o fio do I2C soltar
  Wire.setWireTimeout(3000 /* us */, true);
#endif
  return conectado();
}

bool AS5600::conectado() {
  Wire.beginTransmission(ENDERECO);
  return Wire.endTransmission() == 0;
}

bool AS5600::lerRegistrador8(uint8_t reg, uint8_t &valor) {
  Wire.beginTransmission(ENDERECO);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(ENDERECO, (uint8_t)1) != 1) return false;
  valor = Wire.read();
  return true;
}

bool AS5600::lerRegistrador16(uint8_t reg, uint16_t &valor) {
  Wire.beginTransmission(ENDERECO);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(ENDERECO, (uint8_t)2) != 2) return false;
  uint8_t msb = Wire.read();
  uint8_t lsb = Wire.read();
  valor = ((uint16_t)(msb & 0x0F) << 8) | lsb;
  return true;
}

uint16_t AS5600::lerBrutoBloqueante() {
  // Média de 16 leituras para calibração do zero (média circular simples)
  float sx = 0, sy = 0;
  for (uint8_t i = 0; i < 16; i++) {
    uint16_t v;
    if (lerRegistrador16(REG_RAW_ANGLE, v)) {
      float a = v * (TWO_PI / 4096.0f);
      sx += cos(a);
      sy += sin(a);
    }
    delay(2);
  }
  float a = atan2(sy, sx);
  if (a < 0) a += TWO_PI;
  return (uint16_t)(a * 4096.0f / TWO_PI + 0.5f) & 0x0FFF;
}

bool AS5600::atualizar(float dt) {
  uint16_t v;
  if (!lerRegistrador16(REG_RAW_ANGLE, v)) return false;
  _bruto = v;

  // Diferença em relação ao zero, ajustada para -2048..+2047
  int16_t delta = (int16_t)v - (int16_t)_zero;
  if (delta >  2047) delta -= 4096;
  if (delta < -2048) delta += 4096;

  _angulo = _sentido * delta * GRAUS_POR_CONTAGEM;

  if (_primeiraLeitura || dt <= 0) {
    _anguloAnterior  = _angulo;
    _velocidade      = 0;
    _primeiraLeitura = false;
    return true;
  }

  // Derivada com correção de volta completa (caso passe de +180 para -180)
  float dAng = _angulo - _anguloAnterior;
  if (dAng >  180.0f) dAng -= 360.0f;
  if (dAng < -180.0f) dAng += 360.0f;
  _anguloAnterior = _angulo;

  float velBruta = dAng / dt;
  _velocidade += _alfa * (velBruta - _velocidade);
  return true;
}

void AS5600::zerarEmCima() {
  _zero = lerBrutoBloqueante();
  _primeiraLeitura = true;
}

void AS5600::zerarEmBaixo() {
  _zero = (lerBrutoBloqueante() + 2048) & 0x0FFF;  // +180°
  _primeiraLeitura = true;
}

bool AS5600::salvarZeroEEPROM() const {
  EEPROM.put(EEPROM_END, EEPROM_ASSINATURA);
  EEPROM.put(EEPROM_END + 2, _zero);
  return true;
}

bool AS5600::carregarZeroEEPROM() {
  uint16_t assinatura, zero;
  EEPROM.get(EEPROM_END, assinatura);
  if (assinatura != EEPROM_ASSINATURA) return false;
  EEPROM.get(EEPROM_END + 2, zero);
  _zero = zero & 0x0FFF;
  _primeiraLeitura = true;
  return true;
}

bool AS5600::imaDetectado() { uint8_t s; return lerRegistrador8(REG_STATUS, s) && (s & (1 << BIT_MD)); }
bool AS5600::imaFraco()     { uint8_t s; return lerRegistrador8(REG_STATUS, s) && (s & (1 << BIT_ML)); }
bool AS5600::imaForte()     { uint8_t s; return lerRegistrador8(REG_STATUS, s) && (s & (1 << BIT_MH)); }
