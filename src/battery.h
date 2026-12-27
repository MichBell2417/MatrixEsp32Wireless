#pragma once
#include <Arduino.h>

// Il chip misura la propria alimentazione (VCC). Il pin ADC deve restare libero.
// VCC arriva dopo il diodo, quindi batteria = VCC + caduta del diodo.
// Taratura: sommare a DIODE_DROP la differenza tra multimetro e sito.
const float DIODE_DROP = 0.77;    // volt: caduta del diodo piu' errore di lettura del chip
const float BATTERY_LOW = 3.50;   // sotto questa tensione: scarica
const float BATTERY_OK = 3.60;    // l'avviso rientra solo sopra questa
const float BATTERY_GOOD = 3.80;  // sopra questa: carica buona
const float CHARGING_ON = 4.15;   // da qui in su la consideriamo in carica
const float CHARGING_OFF = 4.10;  // lo stato rientra solo sotto questa

float batteryVolts = 0;
bool batteryLow = false;
bool batteryCharging = false;

// Una lettura ogni 2 secondi, mediata per ignorare i cali durante le trasmissioni
inline void readBattery() {
  static uint32_t lastRead = 0;
  if (batteryVolts > 0 && millis() - lastRead < 2000) return;
  lastRead = millis();

  float volts = ESP.getVcc() / 1000.0f + DIODE_DROP;
  batteryVolts = batteryVolts > 0 ? batteryVolts * 0.8f + volts * 0.2f : volts;

  if (batteryVolts < BATTERY_LOW) batteryLow = true;
  else if (batteryVolts > BATTERY_OK) batteryLow = false;

  if (batteryVolts >= CHARGING_ON) batteryCharging = true;
  else if (batteryVolts < CHARGING_OFF) batteryCharging = false;
}

inline const char *batteryLevel() {
  if (batteryLow) return "scarica";
  if (batteryCharging) return "in carica";
  return batteryVolts >= BATTERY_GOOD ? "buona" : "media";
}
