# TODO

## Hardware-Verifizierung

- [ ] HX711 Waage anschliessen und kalibrieren
- [ ] Servo-Winkel am realen Abfuellhahn einstellen
- [ ] Touch-Schwellwerte am Aufbau kalibrieren (DEFAULT_TOUCH_THRESHOLD)
- [ ] SSD1309 Display am I2C-Bus testen
- [ ] LED und Buzzer Verdrahtung pruefen

## Feintuning Smart-Filling

- [ ] EMA-Alpha (0.3) an realen Honig-Konsistenzen validieren
- [ ] Flow-Rate Schwellwerte fuer Konsistenz-Klassen kalibrieren
- [ ] Cautious-Start Winkel und Inkremente optimieren
- [ ] Safety-Schwellwerte (20%/30% Emergency-Fine) verifizieren
- [ ] Cooldown-Zeit (3s) an verschiedenen Honigen pruefen

## Tests

- [ ] Langzeittest: 100+ Fuellungen, Heap-Fragmentierung beobachten
- [ ] Stresstest: 1 Stunde Dauerbetrieb
- [ ] WiFi-Trennung waehrend Fuellung
- [ ] Power-Cycle waehrend Fuellung
- [ ] OTA-Update + Rollback testen
- [ ] MQTT mit Mosquitto-Broker testen
- [ ] API-Endpoint testen

## Erweiterungen

- [ ] mDNS: `honeyfiller.local` statt IP-Adresse
- [ ] Statistik-Seite im WebUI (Fuellhistorie, Durchschnitte)
- [ ] NTP-Zeitsynchronisation fuer korrekte Timestamps
- [ ] WiFi-Reconnect bei Verbindungsverlust (im Client-Modus)
- [ ] Config-Export/Import als JSON-Datei
