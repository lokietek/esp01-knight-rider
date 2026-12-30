// Kod powstal przy pomocy AI (Muse); testy na sprzecie i decyzje projektowe: FlyLokietek.
// ESP-01 (ESP8266) + WS2812 - efekt Knight Rider (KITT), wersja v0.1.0.
// Dane do paska wysyla sprzetowe DMA (I2S na GPIO3) zamiast bit-bangingu,
// ktory przy wlaczonym Wi-Fi dawal zaklocenia i szarpany ruch (sprawdzone
// na sprzecie 30.12.2026). W panelu sa klawisze Zapisz i Restart,
// suwaki dzialaja od razu jako podglad.
//
// Podlaczenie:
//   WS2812 DIN  -> GPIO3 (RX) ESP-01, przez rezystor 330-470 om
//                  (GPIO3 nie jest pinem strapujacym, wiec pasek nie blokuje startu;
//                   przy wgrywaniu programu odlacz DIN od RX!)
//   WS2812 +5V  -> zasilacz 5 V (NIE z pinu 3,3 V ESP-01)
//   WS2812 GND  -> GND zasilacza 5 V i GND ESP-01 (wspolna masa - obowiazkowo)
//   ESP-01 VCC  -> 3,3 V, EN (CH_PD) -> 3,3 V
//   Opcjonalny przycisk: GPIO0 -> przycisk -> GND (krotkie nacisniecie zmienia kolor;
//                  nie trzymaj wcisnietego przy wlaczaniu zasilania)
// Niebieska dioda na module (GPIO1 w starym ESP-01, GPIO2 w ESP-01S) swieci
// najmocniej, gdy swiatlo przechodzi przez srodek paska, i gasnie przy krawedziach.
//
// Konfiguracja bez przeprogramowywania: polacz sie z siecia Wi-Fi
// "FlyLokietek-KnightRider" i otworz http://192.168.4.1
// (liczba diod, predkosc, jasnosc, dlugosc ogona, kolor; zapis w EEPROM).
// Uwaga: Serial jest wylaczony, bo GPIO1 i GPIO3 pracuja jako wyjscia.

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>
#include <NeoPixelBus.h>

const char *FW_VERSION = "v0.1.0";

const int PIN_DATA = 3;        // RX -> DIN paska WS2812
const int PIN_LED_TX = 1;      // niebieska dioda starego ESP-01, LOW = wlaczona
const int PIN_LED_GPIO2 = 2;   // niebieska dioda ESP-01S, LOW = wlaczona
const int PIN_BUTTON = 0;      // opcjonalny przycisk do GND
const uint16_t MAX_LEDS = 300;

struct Settings {
  uint32_t magic;
  uint16_t numLeds;
  uint8_t speed;       // diod na sekunde
  uint8_t brightness;  // 5..255
  uint8_t tail;        // 1..10
  uint8_t colorIdx;
};
const uint32_t SETTINGS_MAGIC = 0x4B524944UL;  // "KRID"
Settings cfg;

struct ColorDef { uint8_t r, g, b; const char *name; };
const ColorDef COLORS[] = {
  {255, 0, 0,     "Czerwony (KITT)"},
  {0, 60, 255,    "Niebieski"},
  {0, 255, 60,    "Zielony"},
  {180, 0, 255,   "Fioletowy"},
  {255, 90, 0,    "Pomaranczowy"},
  {0, 220, 255,   "Cyjan"},
  {255, 255, 255, "Bialy"},
};
const uint8_t NUM_COLORS = sizeof(COLORS) / sizeof(COLORS[0]);

// Metoda DMA (I2S) zawsze uzywa GPIO3 (RX) i nie blokuje przerwan,
// wiec Wi-Fi nie zakloca transmisji do paska.
NeoPixelBus<NeoGrbFeature, NeoEsp8266DmaWs2812xMethod> strip(MAX_LEDS);
ESP8266WebServer server(80);

uint8_t trailBuf[MAX_LEDS];
float headPos = 0.0f;
int headDir = 1;
uint32_t lastFrameMs = 0;

void setDefaults() {
  cfg.magic = SETTINGS_MAGIC;
  cfg.numLeds = 16;
  cfg.speed = 16;
  cfg.brightness = 160;
  cfg.tail = 5;
  cfg.colorIdx = 0;
}

void clampSettings() {
  if (cfg.numLeds < 1) cfg.numLeds = 1;
  if (cfg.numLeds > MAX_LEDS) cfg.numLeds = MAX_LEDS;
  if (cfg.speed < 4) cfg.speed = 4;
  if (cfg.speed > 60) cfg.speed = 60;
  if (cfg.brightness < 5) cfg.brightness = 5;
  if (cfg.tail < 1) cfg.tail = 1;
  if (cfg.tail > 10) cfg.tail = 10;
  if (cfg.colorIdx >= NUM_COLORS) cfg.colorIdx = 0;
}

void loadSettings() {
  EEPROM.begin(64);
  EEPROM.get(0, cfg);
  if (cfg.magic != SETTINGS_MAGIC) {
    setDefaults();
    saveSettings();
  }
  clampSettings();
}

void saveSettings() {
  cfg.magic = SETTINGS_MAGIC;
  EEPROM.put(0, cfg);
  EEPROM.commit();
}

void applyLedCount() {
  // Bufor DMA ma zawsze MAX_LEDS; diody poza ustawiona liczba gasimy w renderze.
  memset(trailBuf, 0, sizeof(trailBuf));
  if (headPos > cfg.numLeds - 1) headPos = cfg.numLeds - 1;
  if (headPos < 0) headPos = 0;
}

void renderFrame(float dtSec) {
  // Zanik ogona: im dluzszy ogon w ustawieniach, tym wolniej gasnie.
  float decay = 0.60f + cfg.tail * 0.035f;          // 0,635 .. 0,95 na klatke 20 ms
  float fade = powf(decay, dtSec / 0.020f);
  for (uint16_t i = 0; i < cfg.numLeds; i++) {
    trailBuf[i] = (uint8_t)(trailBuf[i] * fade);
  }

  // Ruch glowy z odbiciem od koncow paska.
  if (cfg.numLeds > 1) {
    headPos += headDir * cfg.speed * dtSec;
    float maxPos = cfg.numLeds - 1;
    while (headPos > maxPos || headPos < 0) {
      if (headPos > maxPos) { headPos = 2 * maxPos - headPos; headDir = -1; }
      if (headPos < 0)      { headPos = -headPos;              headDir = 1; }
    }
  } else {
    headPos = 0;
  }

  // Glowa swieci na pelno, z interpolacja miedzy sasiednimi diodami.
  int idx = (int)headPos;
  float frac = headPos - idx;
  trailBuf[idx] = 255;
  int next = idx + headDir;
  if (next >= 0 && next < cfg.numLeds) {
    uint8_t v = (uint8_t)(frac * 255);
    if (v > trailBuf[next]) trailBuf[next] = v;
  }

  const ColorDef &c = COLORS[cfg.colorIdx];
  for (uint16_t i = 0; i < MAX_LEDS; i++) {
    uint16_t v = (i < cfg.numLeds) ? (trailBuf[i] * cfg.brightness) / 255 : 0;
    strip.SetPixelColor(i, RgbColor((c.r * v) / 255, (c.g * v) / 255, (c.b * v) / 255));
  }
  if (strip.CanShow()) strip.Show();

  // Dioda na module: najmocniej w srodku paska, gasnie przy krawedziach.
  float centerDist = 0;
  if (cfg.numLeds > 1) {
    float center = (cfg.numLeds - 1) / 2.0f;
    centerDist = fabsf(headPos - center) / center;   // 0 = srodek, 1 = krawedz
  }
  int pwm = (int)((1.0f - centerDist) * 1023);       // LOW = wlaczona
  analogWrite(PIN_LED_TX, 1023 - pwm);
  analogWrite(PIN_LED_GPIO2, 1023 - pwm);
}

// ---------- Panel WWW ----------
String pageHtml() {
  String h;
  h.reserve(2600);
  h += F("<!DOCTYPE html><html lang='pl'><head><meta charset='utf-8'>"
         "<meta name='viewport' content='width=device-width,initial-scale=1'>"
         "<title>Knight Rider ESP-01</title><style>"
         "body{font-family:sans-serif;background:#111;color:#eee;margin:20px}"
         "h1{font-size:20px;color:#f33}label{display:block;margin:16px 0 4px}"
         "input[type=range]{width:100%;height:36px}select{width:100%;height:40px;font-size:16px}"
         ".v{color:#f88;font-weight:bold}"
         "button{width:100%;height:52px;font-size:18px;border:0;border-radius:8px;margin-top:14px}"
         "#save{background:#c00;color:#fff}#restart{background:#333;color:#eee}"
         "#msg{min-height:22px;color:#8f8}</style></head><body>"
         "<h1>Knight Rider ESP-01</h1>");
  h += "<label>Liczba diod WS2812: <span class='v' id='nv'>" + String(cfg.numLeds) + "</span></label>"
       "<input type='range' id='n' min='1' max='300' value='" + String(cfg.numLeds) + "'>";
  h += "<label>Predkosc: <span class='v' id='sv'>" + String(cfg.speed) + "</span> diod/s</label>"
       "<input type='range' id='s' min='4' max='60' value='" + String(cfg.speed) + "'>";
  h += "<label>Jasnosc: <span class='v' id='bv'>" + String(cfg.brightness) + "</span></label>"
       "<input type='range' id='b' min='5' max='255' value='" + String(cfg.brightness) + "'>";
  h += "<label>Dlugosc ogona: <span class='v' id='tv'>" + String(cfg.tail) + "</span></label>"
       "<input type='range' id='t' min='1' max='10' value='" + String(cfg.tail) + "'>";
  h += F("<label>Kolor</label><select id='c'>");
  for (uint8_t i = 0; i < NUM_COLORS; i++) {
    h += "<option value='" + String(i) + "'";
    if (i == cfg.colorIdx) h += " selected";
    h += ">" + String(COLORS[i].name) + "</option>";
  }
  h += F("</select>"
         "<button id='save'>Zapisz</button>"
         "<button id='restart'>Restart</button>"
         "<p id='msg'></p>"
         "<p style='color:#888'>Suwaki dzialaja od razu jako podglad. "
         "Klawisz Zapisz utrwala ustawienia, zeby przetrwaly restart.</p>"
         "<script>"
         "function q(){return 'n='+n.value+'&s='+s.value+'&b='+b.value+'&t='+t.value+'&c='+c.value}"
         "function labels(){nv.textContent=n.value;sv.textContent=s.value;bv.textContent=b.value;tv.textContent=t.value}"
         "['n','s','b','t','c'].forEach(function(id){document.getElementById(id).addEventListener('change',"
         "function(){labels();msg.textContent='Podglad - nie zapisano';fetch('/preview?'+q())})});"
         "save.onclick=function(){fetch('/save?'+q()).then(function(){msg.textContent='Zapisano OK'})};"
         "restart.onclick=function(){if(confirm('Restartowac modul?')){"
         "msg.textContent='Restart... polacz sie ponownie za kilka sekund';fetch('/restart')}};"
         "</script></body></html>");
  return h;
}

uint32_t restartAtMs = 0;

void readArgs() {
  uint16_t oldCount = cfg.numLeds;
  if (server.hasArg("n")) cfg.numLeds = server.arg("n").toInt();
  if (server.hasArg("s")) cfg.speed = server.arg("s").toInt();
  if (server.hasArg("b")) cfg.brightness = server.arg("b").toInt();
  if (server.hasArg("t")) cfg.tail = server.arg("t").toInt();
  if (server.hasArg("c")) cfg.colorIdx = server.arg("c").toInt();
  clampSettings();
  if (cfg.numLeds != oldCount) applyLedCount();
}

void handlePreview() {           // podglad na zywo, bez zapisu do EEPROM
  readArgs();
  server.send(200, "text/plain", "OK");
}

void handleSave() {              // klawisz Zapisz: zastosuj i utrwal w EEPROM
  readArgs();
  saveSettings();
  server.send(200, "text/plain", "OK");
}

void handleRestart() {           // klawisz Restart
  server.send(200, "text/plain", "OK");
  restartAtMs = millis() + 500;
}

void setup() {
  loadSettings();

  pinMode(PIN_LED_TX, OUTPUT);
  pinMode(PIN_LED_GPIO2, OUTPUT);
  analogWriteFreq(5000);
  analogWrite(PIN_LED_TX, 1023);
  analogWrite(PIN_LED_GPIO2, 1023);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  strip.Begin();
  strip.ClearTo(RgbColor(0));
  strip.Show();

  WiFi.mode(WIFI_AP);
  WiFi.setOutputPower(15);       // mniejsza moc = mniejsze skoki poboru pradu
  WiFi.softAP("FlyLokietek-KnightRider");
  server.on("/", []() { server.send(200, "text/html", pageHtml()); });
  server.on("/preview", handlePreview);
  server.on("/save", handleSave);
  server.on("/restart", handleRestart);
  server.begin();

  lastFrameMs = millis();
}

void loop() {
  if (restartAtMs && millis() >= restartAtMs) ESP.restart();
  server.handleClient();

  // Opcjonalny przycisk na GPIO0: krotkie nacisniecie = nastepny kolor.
  static bool btnPrev = HIGH;
  static uint32_t btnChangeMs = 0;
  bool btn = digitalRead(PIN_BUTTON);
  if (btn != btnPrev && millis() - btnChangeMs > 40) {
    btnChangeMs = millis();
    btnPrev = btn;
    if (btn == LOW) {
      cfg.colorIdx = (cfg.colorIdx + 1) % NUM_COLORS;
      saveSettings();
    }
  }

  uint32_t now = millis();
  if (now - lastFrameMs >= 16) {   // ok. 60 klatek/s - plynniejszy ruch
    float dt = (now - lastFrameMs) / 1000.0f;
    if (dt > 0.1f) dt = 0.1f;
    lastFrameMs = now;
    renderFrame(dt);
  }
}
