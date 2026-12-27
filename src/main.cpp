// ============================================================================
//  AGGIORNAMENTO VIA WIFI (OTA): COSA NON TOCCARE
//
//  Le parti indispensabili sono racchiuse tra "[OTA] NON TOCCARE" e
//  "[OTA] FINE". "[OTA] ATTENZIONE" indica cio' che si puo' cambiare entro
//  certi limiti. Tutto il resto si puo' modificare liberamente, con tre regole
//  che valgono per QUALSIASI punto del codice:
//
//  1. Niente crash: un errore che riavvia la scheda, in setup() o in loop(),
//     impedisce di caricare la correzione.
//  2. Niente blocchi: niente cicli infiniti o delay() lunghi, altrimenti il
//     server web non risponde.
//  3. firmware.bin sotto i 375.000 byte: durante l'aggiornamento nella flash
//     devono stare insieme il firmware vecchio e quello nuovo.
//
//  Se una di queste cose va storta, si recupera solo con il cavo. 
//  Che non puoi usare perche è tutto saldato e non ha un connettore per il cavo
// ============================================================================
#include <Arduino.h>
// [OTA] NON TOCCARE
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
// [OTA] FINE
#include <DNSServer.h>
#include <MD_MAX72xx.h>

#include "battery.h"
#include "content.h"
#include "storage.h"
#include "web_page.h"

// ---- Configurazione ----
// [OTA] ATTENZIONE: nome e password si possono cambiare, ma la password deve
// avere almeno 8 caratteri, altrimenti la rete non parte
const char *AP_SSID = "MatrixMagica";
const char *AP_PASSWORD = "matrix8x8"; // almeno 8 caratteri

const uint8_t PIN_DIN = 2; // GPIO2
const uint8_t PIN_CLK = 0; // GPIO0
const uint8_t PIN_CS = 3;  // RX

// Orientamento al primo avvio; in seguito vale quello salvato dal sito
const uint8_t DEFAULT_ROTATION = 0; // 0, 1, 2, 3 = 0, 90, 180, 270 gradi
const bool DEFAULT_MIRROR = false;

const uint8_t MAX_TEXT = 64; // caratteri
const uint32_t SAVE_DELAY = 3000; // ms senza modifiche prima di salvare
const uint32_t WARNING_EVERY = 60000; // ogni quanto avvisare se la batteria e' scarica
const uint32_t WARNING_TIME = 2000;   // durata dell'avviso sulla matrice
// ------------------------

ADC_MODE(ADC_VCC); // l'ADC misura l'alimentazione

MD_MAX72XX matrix(MD_MAX72XX::FC16_HW, PIN_DIN, PIN_CLK, PIN_CS, 1);
ESP8266WebServer server(80); // [OTA] NON TOCCARE
DNSServer dns;
ESP8266HTTPUpdateServer updater; // [OTA] NON TOCCARE: aggiornamento dal browser

enum Mode : uint8_t { MODE_OFF, MODE_TEXT, MODE_IMAGE, MODE_ANIMATION, MODE_DRAW };

Mode mode = MODE_OFF;
uint8_t frame[8];  // contenuto attuale, prima di rotazione e specchio
uint8_t speedLevel = 5;
uint8_t brightness = 2;
uint8_t rotation = DEFAULT_ROTATION;
bool mirrored = DEFAULT_MIRROR;

uint8_t animation = 0;
uint8_t imageIndex = 0;
uint8_t drawing[8] = {0}; // disegno fatto dal sito
String currentText = "Ciao!";
bool unsaved = false;
uint32_t changedAt = 0;
uint16_t step = 0;
uint32_t lastStep = 0;
bool warning = false; // icona batteria sulla matrice
uint32_t warningAt = 0;

// Testo gia' trasformato in colonne (bit 0 = riga in alto), con 8 vuote per lato
uint8_t columns[MAX_TEXT * 8 + 16];
uint16_t columnCount = 0;

// ---- Display ----

void show() {
  matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  for (uint8_t y = 0; y < 8; y++) {
    for (uint8_t x = 0; x < 8; x++) {
      bool on = frame[y] & (0x80 >> x);
      uint8_t col = mirrored ? 7 - x : x;
      uint8_t row = y;
      for (uint8_t r = 0; r < rotation; r++) {
        uint8_t previous = col;
        col = 7 - row;
        row = previous;
      }
      matrix.setPoint(row, 7 - col, on); // nella libreria la colonna 0 e' a destra
    }
  }
  matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
}

// ---- Testo ----

// Converte UTF-8 nei codici del font della libreria, che segue Latin-1
uint8_t fontCode(const String &text, unsigned int &i) {
  uint8_t c = text[i++];
  if (c < 0x80) return c < 32 ? ' ' : c;

  if ((c == 0xC2 || c == 0xC3) && i < text.length()) {
    uint8_t next = text[i++];
    return c == 0xC2 ? next : next + 0x40; // accentate, gradi, ecc.
  }

  // altro carattere non supportato: salta i byte di continuazione
  while (i < text.length() && ((uint8_t)text[i] & 0xC0) == 0x80) i++;
  return '?';
}

void startText(const String &text) {
  memset(columns, 0, sizeof(columns));
  uint16_t pos = 8;
  uint8_t characters = 0;
  unsigned int i = 0;
  while (i < text.length() && characters < MAX_TEXT) {
    uint8_t glyph[8];
    uint8_t width = matrix.getChar(fontCode(text, i), sizeof(glyph), glyph);
    if (pos + width + 1u > sizeof(columns) - 8) break;
    memcpy(columns + pos, glyph, width);
    pos += width + 1; // una colonna di spazio
    characters++;
  }
  columnCount = pos + 8;
  mode = MODE_TEXT;
  step = 0;
  lastStep = millis() - 1000;
}

void drawText() {
  for (uint8_t y = 0; y < 8; y++) {
    frame[y] = 0;
    for (uint8_t x = 0; x < 8; x++) {
      if (columns[step + x] & (1 << y)) frame[y] |= 0x80 >> x;
    }
  }
  show();
  step++;
  if (step > columnCount - 8) step = 0;
}

// ---- Animazioni ----

void drawFrames(const uint8_t (*frames)[8], uint8_t count) {
  memcpy_P(frame, frames[step % count], 8);
}

void drawFire() {
  // altezza casuale per colonna, piu' alta al centro
  static const uint8_t base[8] = {2, 3, 4, 5, 5, 4, 3, 2};
  memset(frame, 0, sizeof(frame));
  for (uint8_t x = 0; x < 8; x++) {
    uint8_t height = base[x] + random(-1, 3);
    for (uint8_t h = 0; h < height && h < 8; h++) frame[7 - h] |= 0x80 >> x;
    if (random(5) == 0) frame[random(0, 3)] |= 0x80 >> x; // scintille
  }
}

void drawStars() {
  if (step == 0) memset(frame, 0, sizeof(frame));
  memmove(frame + 1, frame, 7);
  frame[0] = random(3) ? (0x80 >> random(8)) : 0;
}

void drawGhost() {
  // il fantasma entra da destra, esce a sinistra e muove l'orlo
  int offset = 8 - (step % 16);
  for (uint8_t y = 0; y < 8; y++) {
    uint8_t row = pgm_read_byte(&IMAGES[3].rows[y]);
    if (y == 7 && step % 2) row >>= 1;
    frame[y] = offset >= 0 ? row >> offset : row << -offset;
  }
}

void drawAnimation() {
  switch (animation) {
    case ANIM_HEART:  drawFrames(HEART_FRAMES, 2); break;
    case ANIM_FIRE:   drawFire(); break;
    case ANIM_STARS:  drawStars(); break;
    case ANIM_DRAGON: drawFrames(DRAGON_FRAMES, 4); break;
    case ANIM_BURST:  drawFrames(BURST_FRAMES, 6); break;
    case ANIM_GHOST:  drawGhost(); break;
  }
  show();
  step++;
  if (step >= 960) step = 0; // multiplo di tutti i cicli: nessuno scatto
}

// Millisecondi tra un passo e l'altro alla velocita' 5
uint16_t baseInterval() {
  if (mode == MODE_TEXT) return 100;
  switch (animation) {
    case ANIM_HEART:  return 400;
    case ANIM_FIRE:   return 100;
    case ANIM_STARS:  return 140;
    case ANIM_DRAGON: return 180;
    case ANIM_BURST:  return 140;
    default:          return 160;
  }
}

void updateDisplay() {
  if (warning) return;
  if (mode != MODE_TEXT && mode != MODE_ANIMATION) return;
  uint32_t interval = (uint32_t)baseInterval() * 5 / speedLevel;
  if (millis() - lastStep < interval) return;
  lastStep = millis();
  if (mode == MODE_TEXT) drawText();
  else drawAnimation();
}

void showImage(uint8_t index) {
  mode = MODE_IMAGE;
  imageIndex = index;
  memcpy_P(frame, IMAGES[index].rows, 8);
  show();
}

void startAnimation(uint8_t index) {
  mode = MODE_ANIMATION;
  animation = index;
  step = 0;
  lastStep = millis() - 1000;
}

void showDrawing() {
  mode = MODE_DRAW;
  memcpy(frame, drawing, 8);
  show();
}

void turnOff() {
  mode = MODE_OFF;
  memset(frame, 0, sizeof(frame));
  show();
}

// ---- Batteria ----

// Rimette sulla matrice cio' che c'era prima dell'avviso (testo e animazioni ripartono da soli)
void endWarning() {
  if (!warning) return;
  warning = false;
  if (mode == MODE_IMAGE) showImage(imageIndex);
  else if (mode == MODE_DRAW) showDrawing();
}

void updateBattery() {
  readBattery();

  if (warning) {
    if (millis() - warningAt >= WARNING_TIME) endWarning();
    return;
  }
  // a matrice spenta non si avvisa
  if (!batteryLow || mode == MODE_OFF || millis() - warningAt < WARNING_EVERY) return;

  static const uint8_t ICON[8] = {0x18, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x7E, 0x7E};
  warning = true;
  warningAt = millis();
  memcpy(frame, ICON, 8);
  show();
}

// ---- Memoria ----

// Il salvataggio parte dopo una pausa, per non consumare la flash
void markChanged() {
  endWarning(); // un comando dal sito ha la precedenza sull'avviso
  unsaved = true;
  changedAt = millis();
}

void saveIfNeeded() {
  if (!unsaved || millis() - changedAt < SAVE_DELAY) return;
  unsaved = false;

  SavedState state = {};
  state.magic = STATE_MAGIC;
  state.mode = mode;
  state.image = imageIndex;
  state.animation = animation;
  state.speed = speedLevel;
  state.brightness = brightness;
  state.rotation = rotation;
  state.mirrored = mirrored;
  strlcpy(state.text, currentText.c_str(), sizeof(state.text));
  memcpy(state.drawing, drawing, 8);
  storeState(state);
}

// Riprende da dove si era rimasti; al primo avvio scorre "Ciao!"
void restoreState() {
  SavedState state;
  if (!loadState(state)) {
    startText(currentText);
    return;
  }

  speedLevel = constrain(state.speed, 1, 10);
  brightness = min<uint8_t>(state.brightness, 15);
  rotation = min<uint8_t>(state.rotation, 3);
  mirrored = state.mirrored;
  imageIndex = state.image < IMAGE_COUNT ? state.image : 0;
  animation = state.animation < ANIM_COUNT ? state.animation : 0;
  currentText = state.text;
  memcpy(drawing, state.drawing, 8);
  matrix.control(MD_MAX72XX::INTENSITY, brightness);

  switch (state.mode) {
    case MODE_TEXT:      startText(currentText); break;
    case MODE_IMAGE:     showImage(imageIndex); break;
    case MODE_ANIMATION: startAnimation(animation); break;
    case MODE_DRAW:      showDrawing(); break;
    default:             turnOff(); break;
  }
}

// ---- Web ----

void sendOk() {
  server.send(200, "text/plain", "OK");
}

void handleInfo() {
  String json;
  json.reserve(1200);
  json += F("{\"speed\":");
  json += speedLevel;
  json += F(",\"brightness\":");
  json += brightness;
  json += F(",\"rotation\":");
  json += rotation;
  json += F(",\"mirror\":");
  json += mirrored ? F("true") : F("false");
  json += F(",\"drawing\":[");
  for (uint8_t y = 0; y < 8; y++) {
    if (y) json += ',';
    json += drawing[y];
  }
  json += F("],\"images\":[");
  for (uint8_t i = 0; i < IMAGE_COUNT; i++) {
    Image image;
    memcpy_P(&image, &IMAGES[i], sizeof(image));
    if (i) json += ',';
    json += F("{\"id\":\"");
    json += image.id;
    json += F("\",\"name\":\"");
    json += image.name;
    json += F("\",\"rows\":[");
    for (uint8_t y = 0; y < 8; y++) {
      if (y) json += ',';
      json += image.rows[y];
    }
    json += F("]}");
  }
  json += F("],\"animations\":[");
  for (uint8_t i = 0; i < ANIM_COUNT; i++) {
    if (i) json += ',';
    json += F("{\"id\":\"");
    json += ANIMATIONS[i].id;
    json += F("\",\"name\":\"");
    json += ANIMATIONS[i].name;
    json += F("\"}");
  }
  json += F("]}");
  server.send(200, "application/json", json);
}

void handleText() {
  String text = server.arg("text");
  text.trim();
  if (text.isEmpty()) {
    server.send(400, "text/plain", "testo vuoto");
    return;
  }
  currentText = text;
  startText(currentText);
  markChanged();
  sendOk();
}

void handleImage() {
  String id = server.arg("id");
  for (uint8_t i = 0; i < IMAGE_COUNT; i++) {
    Image image;
    memcpy_P(&image, &IMAGES[i], sizeof(image));
    if (id == image.id) {
      showImage(i);
      markChanged();
      sendOk();
      return;
    }
  }
  server.send(404, "text/plain", "immagine sconosciuta");
}

void handleAnimation() {
  String id = server.arg("id");
  for (uint8_t i = 0; i < ANIM_COUNT; i++) {
    if (id == ANIMATIONS[i].id) {
      startAnimation(i);
      markChanged();
      sendOk();
      return;
    }
  }
  server.send(404, "text/plain", "animazione sconosciuta");
}

// Riceve 16 cifre esadecimali, due per riga, dall'alto in basso
void handleDraw() {
  String rows = server.arg("rows");
  bool valid = rows.length() == 16;
  for (uint8_t i = 0; valid && i < 16; i++) valid = isHexadecimalDigit(rows[i]);
  if (!valid) {
    server.send(400, "text/plain", "disegno non valido");
    return;
  }
  for (uint8_t y = 0; y < 8; y++) {
    drawing[y] = strtoul(rows.substring(y * 2, y * 2 + 2).c_str(), nullptr, 16);
  }
  showDrawing();
  markChanged();
  sendOk();
}

long readArg(const char *name, long current, long low, long high) {
  if (!server.hasArg(name)) return current;
  return constrain(server.arg(name).toInt(), low, high);
}

void handleSettings() {
  speedLevel = readArg("speed", speedLevel, 1, 10);
  brightness = readArg("brightness", brightness, 0, 15);
  rotation = readArg("rotation", rotation, 0, 3);
  mirrored = readArg("mirror", mirrored, 0, 1);
  matrix.control(MD_MAX72XX::INTENSITY, brightness);
  show();
  markChanged();
  sendOk();
}

void handleOff() {
  turnOff();
  markChanged();
  sendOk();
}

void handleBattery() {
  String json = F("{\"volts\":");
  json += String(batteryVolts, 2);
  json += F(",\"level\":\"");
  json += batteryLevel();
  json += F("\"}");
  server.send(200, "application/json", json);
}

// Qualsiasi altro indirizzo rimanda alla pagina (captive portal)
void handleNotFound() {
  server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
  server.send(302, "text/plain", "");
}

// ---- Avvio ----

void setup() {
  // solo TX: RX (GPIO3) serve come CS
  Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);

  matrix.begin();
  matrix.control(MD_MAX72XX::INTENSITY, brightness);
  matrix.clear();
  randomSeed(ESP.random());

  // [OTA] NON TOCCARE: la rete da cui si aggiorna
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  // [OTA] FINE
  dns.start(53, "*", WiFi.softAPIP());

  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", WEB_PAGE); });
  server.on("/info", HTTP_GET, handleInfo);
  server.on("/battery", HTTP_GET, handleBattery);
  server.on("/text", HTTP_POST, handleText);
  server.on("/image", HTTP_POST, handleImage);
  server.on("/anim", HTTP_POST, handleAnimation);
  server.on("/settings", HTTP_POST, handleSettings);
  server.on("/off", HTTP_POST, handleOff);
  server.on("/draw", HTTP_POST, handleDraw);
  // [OTA] NON TOCCARE, ordine compreso
  // la nostra pagina va registrata prima: ha la precedenza su quella della libreria,
  // che continua a ricevere il file (POST)
  server.on("/update", HTTP_GET, []() { server.send_P(200, "text/html", UPDATE_PAGE); });
  updater.setup(&server, "/update");
  server.onNotFound(handleNotFound);
  server.begin();
  // [OTA] FINE

  Serial.print(F("\nRete: "));
  Serial.println(AP_SSID);
  Serial.print(F("Sito: http://"));
  Serial.println(WiFi.softAPIP());

  restoreState();
}

void loop() {
  dns.processNextRequest();
  server.handleClient(); // [OTA] NON TOCCARE: riceve il firmware
  updateBattery();
  updateDisplay();
  saveIfNeeded();
}
