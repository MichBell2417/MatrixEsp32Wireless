#pragma once
#include <Arduino.h>

// Ogni riga e' un byte: il bit piu' a sinistra e' il LED di sinistra.

struct Image {
  const char *id;
  const char *name;
  uint8_t rows[8];
};

const Image IMAGES[] PROGMEM = {
  {"drago", "Drago", {
    0b00001100,
    0b00011110,
    0b00111011,
    0b00011111,
    0b10011100,
    0b11111110,
    0b01111100,
    0b01000100}},
  {"spada", "Spada", {
    0b00000011,
    0b00000111,
    0b00001110,
    0b01011100,
    0b00111000,
    0b00110000,
    0b01001000,
    0b10000000}},
  {"cuore", "Cuore", {
    0b00000000,
    0b01100110,
    0b11111111,
    0b11111111,
    0b11111111,
    0b01111110,
    0b00111100,
    0b00011000}},
  {"fantasma", "Fantasma", {
    0b00111100,
    0b01111110,
    0b10011001,
    0b10011001,
    0b11111111,
    0b11111111,
    0b11111111,
    0b10101010}},
  {"teschio", "Teschio", {
    0b00111100,
    0b01111110,
    0b11111111,
    0b10011001,
    0b10011001,
    0b11100111,
    0b01111110,
    0b01010100}},
  {"corona", "Corona", {
    0b00000000,
    0b10011001,
    0b10011001,
    0b11011011,
    0b11111111,
    0b10100101,
    0b11111111,
    0b00000000}},
  {"castello", "Castello", {
    0b10100101,
    0b11100111,
    0b11111111,
    0b11011011,
    0b11111111,
    0b11100111,
    0b11000011,
    0b11000011}},
  {"pozione", "Pozione", {
    0b00111100,
    0b00011000,
    0b00011000,
    0b00100100,
    0b01000010,
    0b11111111,
    0b11111111,
    0b01111110}},
};
const uint8_t IMAGE_COUNT = sizeof(IMAGES) / sizeof(IMAGES[0]);

// ---- Fotogrammi delle animazioni ----

const uint8_t HEART_FRAMES[][8] PROGMEM = {
  {0x00, 0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18},
  {0x00, 0x00, 0x24, 0x7E, 0x7E, 0x3C, 0x18, 0x00},
};

// Drago visto di fronte che batte le ali
const uint8_t DRAGON_FRAMES[][8] PROGMEM = {
  {0b10000001, 0b11000011, 0b11100111, 0b01111110, 0b00011000, 0b00111100, 0b00011000, 0b00000000},
  {0b00000000, 0b00000000, 0b11100111, 0b11111111, 0b00011000, 0b00111100, 0b00011000, 0b00000000},
  {0b00000000, 0b00000000, 0b00100100, 0b01111110, 0b11011011, 0b10111101, 0b00011000, 0b00000000},
  {0b00000000, 0b00000000, 0b11100111, 0b11111111, 0b00011000, 0b00111100, 0b00011000, 0b00000000},
};

const uint8_t BURST_FRAMES[][8] PROGMEM = {
  {0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00},
  {0x00, 0x00, 0x24, 0x18, 0x18, 0x24, 0x00, 0x00},
  {0x00, 0x5A, 0x3C, 0x66, 0x66, 0x3C, 0x5A, 0x00},
  {0x99, 0x42, 0x00, 0x81, 0x81, 0x00, 0x42, 0x99},
  {0x81, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x81},
  {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
};

enum AnimationType : uint8_t {
  ANIM_HEART,
  ANIM_FIRE,
  ANIM_STARS,
  ANIM_DRAGON,
  ANIM_BURST,
  ANIM_GHOST,
  ANIM_COUNT
};

struct Animation {
  const char *id;
  const char *name;
};

// Stesso ordine di AnimationType
const Animation ANIMATIONS[ANIM_COUNT] = {
  {"battito", "Cuore che batte"},
  {"fuoco", "Fuoco"},
  {"stelle", "Pioggia di stelle"},
  {"volo", "Drago che vola"},
  {"magia", "Esplosione magica"},
  {"spettro", "Fantasma che cammina"},
};
