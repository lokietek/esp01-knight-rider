# ESP-01 + WS2812 — Knight Rider

Kod powstał przy pomocy AI (Muse); testy na sprzęcie i decyzje projektowe: FlyLokietek.

Efekt KITT z Knight Ridera na module ESP-01 i pasku WS2812: czerwone światło
z zanikającym ogonem jeździ tam i z powrotem, a niebieska dioda na module świeci
najmocniej, gdy światło przechodzi przez środek paska.

![Pasek WS2812 z efektem Knight Rider](images/pasek-knight-rider.jpg)

Status: **v0.1.0 potwierdzona na sprzęcie** (30.12.2026, pasek 20 diod).

## Podłączenie

- WS2812 **DIN** → **GPIO3 (RX)** ESP-01, przez rezystor 330–470 Ω. GPIO3 nie jest
  pinem strapującym, więc pasek nie blokuje startu modułu. Przy wgrywaniu programu
  odłącz DIN od RX.
- WS2812 **+5 V** → zasilacz 5 V (nie z pinu 3,3 V ESP-01).
- WS2812 **GND** → GND zasilacza 5 V **i** GND ESP-01 (wspólna masa obowiązkowa).
- ESP-01 **VCC** → 3,3 V, **EN (CH_PD)** → 3,3 V.
- Opcjonalny przycisk: GPIO0 → przycisk → GND; krótkie naciśnięcie zmienia kolor.
  Nie trzymaj go wciśniętego przy włączaniu zasilania.

![Moduł ESP-01 podłączony do paska](images/esp01-modul.jpg)

Dane do paska wysyła sprzętowe DMA (I2S na GPIO3, biblioteka NeoPixelBus),
a nie programowy bit-banging — przy włączonym Wi-Fi bit-banging dawał zakłócenia
i szarpany ruch, co wyszło w pierwszym teście na sprzęcie.

## Wgrywanie

Gotowe firmware `ESP01-KnightRider-v0.1.0-1MB.bin` z Release — web flasher,
adres **0x0** (build 1 MB, DOUT, 26 MHz).

Kompilacja ze źródeł: Arduino IDE / arduino-cli, płytka Generic ESP8266 Module,
Flash Size 1 MB, Flash Mode DOUT, Crystal Frequency 26 MHz, biblioteka NeoPixelBus.

## Konfiguracja

Połącz się z siecią Wi-Fi **FlyLokietek-KnightRider** i otwórz http://192.168.4.1 —
liczba diod (domyślnie 16, maks. 300), prędkość, jasność, długość ogona i kolor
(czerwony KITT, niebieski, zielony, fioletowy, pomarańczowy, cyjan, biały).
Suwaki działają od razu jako podgląd, klawisz **Zapisz** utrwala ustawienia
w EEPROM, klawisz **Restart** restartuje moduł.

![Panel konfiguracyjny](images/panel-www.jpg)

## English summary

Knight Rider (KITT) scanner effect on an ESP-01 (ESP8266) driving a WS2812 strip.
Data goes out on GPIO3 (RX) via hardware DMA (I2S, NeoPixelBus), so the built-in
Wi-Fi access point does not disturb the strip timing. Connect DIN to GPIO3 through
a 330–470 Ω resistor, power the strip from 5 V with a common ground, and the ESP-01
from 3.3 V. Configure LED count, speed, brightness, tail length and color in the
web panel at http://192.168.4.1 (AP `FlyLokietek-KnightRider`); settings persist
in EEPROM. Flash the release binary with a web flasher at address 0x0.

## Licencja / License

MIT — patrz [LICENSE](LICENSE).
