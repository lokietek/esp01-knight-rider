# Changelog

## v0.1.0 — 2026-12-30

- Pierwsze wydanie potwierdzone na sprzęcie (ESP-01 + pasek WS2812 20 diod).
- Efekt Knight Rider: światło z zanikającym ogonem, ok. 60 klatek/s,
  niebieska dioda modułu świeci najmocniej przy przejściu przez środek paska.
- Dane do paska przez sprzętowe DMA (I2S na GPIO3, NeoPixelBus) zamiast
  bit-bangingu, który przy włączonym Wi-Fi dawał zakłócenia i szarpany ruch.
- Panel WWW w trybie AP (FlyLokietek-KnightRider, 192.168.4.1): liczba diod,
  prędkość, jasność, długość ogona, kolor; suwaki jako podgląd na żywo,
  klawisze Zapisz (EEPROM) i Restart.
- Opcjonalny przycisk na GPIO0 zmienia kolor.
