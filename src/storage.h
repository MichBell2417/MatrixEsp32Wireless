#pragma once
#include <Arduino.h>
#include <EEPROM.h>

// Ultima impostazione, conservata nella flash
struct SavedState {
  uint32_t magic;
  uint8_t mode;
  uint8_t image;
  uint8_t animation;
  uint8_t speed;
  uint8_t brightness;
  uint8_t rotation;
  uint8_t mirrored;
  char text[193]; // 64 caratteri, fino a 3 byte l'uno in UTF-8, piu' il terminatore
  uint8_t drawing[8];
};

// Da cambiare se cambiano i campi qui sopra: i vecchi dati vengono ignorati
const uint32_t STATE_MAGIC = 0x4D584732;

// Restituisce false se non c'e' ancora nulla di salvato
inline bool loadState(SavedState &state) {
  EEPROM.begin(sizeof(SavedState));
  EEPROM.get(0, state);
  state.text[sizeof(state.text) - 1] = '\0';
  return state.magic == STATE_MAGIC;
}

// La flash viene riscritta solo se qualcosa e' davvero cambiato
inline void storeState(const SavedState &state) {
  EEPROM.put(0, state);
  EEPROM.commit();
}
