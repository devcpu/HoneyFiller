
# Honey Filling Machine

### Ziel
Mittels einer Waage und eines Servomotors, der ein Abfüllhahn öffnet und schließt
sollen Honiggläser automatisch mit einem einstellbarem Gewicht gefüllt werden.


## Hardware - Komponenten

- ESP32
- 5V - Servormotor
- Wägezelle
- LEDs
- Touchsensoren
- SSD1309 128x64 Display
- Summer


## Konfiguration 

**Alle Einstellungen werden über einen integrierten Webserver gemacht**

Via JS sollte je nach Auswahl die richtigen Eingabefelder ein- und die unnötigen Eingabefelder ausgeblendet werden

### Einrichtung WLAN/Netzwerk

- Auswahl AP oder Client-Modus
  - SSID
  - Passwort
- IP-Adresse:
  - Auswahl DHCP oder manuell
    - Manuell:
      - IP
      - GW
      - DNS
      - Netzmaske

- MQTT-Server (Checknbox aktiv)
  - TLS
  - IP
  - Username
  - Passwort
  - MQTT-Topic

- API-Server (Checknbox aktiv)
  - TLS
  - IP/Name + Endpoint
  - Username
  - Passwort (Token, dann darf Usernamen leer sein)

### Grundeinstellungen

- Servo max. Winkel [Test]
- Servo min Winkel [Test]
- Abfüllung Winkel max. [Test]
- Abfüllung Winkel min. [Test]
- Abfüllung Winkel Feinfüllung [Test]

- Glas Gewichtstoleranz


### Abfüllung

- Füllgewicht / Zielgewicht
- Leergewicht Glas [Eingabefeld] oder [Leerglas auswiegen] (gleiche wie aus Waage kalibrieren +) Gewicht dann in Leergewicht Glas [Eingabefeld] übernehmen.
- Datum der Abfüllung, voreingestellt auf heute (JS-Kalender im Feld, Freitext möglich)
- Chargennummer (Batch/Los): voreingestellt auf heute + 2 Jahre (JS-Kalender im Feld, Freitext möglich)
- Eimernummer optional
- Erntedatum optional
- Honigsorte optional

### Waage kalibrieren

2 Schritte:
  1. Button [Waage leer] drücken
  2. Eingabefeld Kalibriergewicht + Button [Jetzt kalibrieren]
  +  Button [Leerglas auswiegen] um das Leergewicht einer Glasserie zu ermitteln für die Auto-Leerglas-Erkennung
  
### System Neustart

- mit Sicherheitsabfrage und automatischer Weiterleitung nach 5 Sekunden zu Startseite

### Abfüllung (Startseite)

#### Anzeige

- Run-Mode: [Stopped|manual|automatik]
- Honig in g
- Summe in g (Honig+Glas)
- Charge-Nr: 	(aus Abfüllung)
- Datum: 	(aus Abfüllung)
- Gewicht: 	(aus Abfüllung)
- Anzahl: erfolgreiche Abfüllungen

#### Buttons:

##### Manual
- Start
- Fein
- Schließen
- Glas buchen (nur anzeigen wenn API oder MQTT konfiguriert)

##### Modi

- Handbetrieb
- Alarmstop (Rot!)
- Automatik

- Checkbox Expertenmodus Anzeige von:
  - Nachjustierung Füllwinkel Hauptfüllung: mit Button +10° und -10° Eingabefeld 
  - Nachjustierung Füllwinkel Feinfüllung: mit Button +10° und -10° Eingabefeld 
  - Nachjustierung Gewicht Feinfüllung: mit Button +10° und -10° Eingabefeld 


### System-Info

z.B. mit diesen Informationen

SoftwareVersion:	v 0.3
Build DateTime:	2026-03-06 15:52:57
SDKVersion:	v4.4.7-dirty
Uptime:	21min
ESP32 Chip ID:	5CF09A12CFA4
Chip Revision:	1
Chip Model:	ESP32-D0WDQ6
Chip Cores:	2
Chip Features:	WiFi BT BLE extFlash noPSRAM
Reset Reason CPU0:	POWERON_RESET
Reset Reason CPU1:	EXT_CPU_RESET
CpuFreqMHz:	240MHz
CycleCount:	17344727
FlashChipSize:	4MB
FlashChipSpeed:	40MHz
FlashChipMode:	2
Flash Layout:	1212kB used / 1920kB free
SketchSize:	1212kB
FreeSketchSpace:	1920kB
SketchMD5:	62e713fb184a06f5cf08df1db5a1d7fa
HeapSize:	301kB
FreeHeap:	176kB
MaxAllocHeap:	107kB
MinFreeHeap:	157kB
MaxFreeBlockSize:	107kB
HeapFragmentation:	20%
 
enthalten sein sollte Git-Tag und Git-Hash

### Firmware - Update

- Buttons [Datei suchen] + [Update]
- Bei fehlerhaftem Update erfolgt automatischer Rollback zur vorherigen Version nach 30 Sekunden.

## Füllvorgang

- System wird via WebUI oder Touch in Automatik-Mode gesetzt
- Waage erkennt ein leeres Glas (Leergewicht einstellbar mit einstellbarer Toleranz) macht Tara und öffnet mittels des Servos den Hahn auf einen einstellbaren Winkel.
- Wenn ca. 85% - 90% des Zielgewichtes erreicht sind (einstellbar), wird der Hahn in Finefüllung (Feinfüll-Winkel ebenfalls einstellbar) gebracht. 
- Kurz vor Erreichung des Zielgewichtes schließt der Servo den Hahn komplett. Wann er schließen muss ist etwas tricky. Nach dem Schließen fällt noch einmal eine größere Menge Honig vom Hahn runter. Jetzt wird ca. 3 Sekunden gewartet, dann das Gewicht noch einmal ermittelt und die Differenz von realem Gewicht und Zielgewicht ermittelt. Dann ist klar wann beim nächsten mal geschlossen werden muss. Das wird fortlaufen jedes mal neu ermittelt und berücksichtigt.
- Wenn die 3 Sekunden Cooldown-Zeit um sind, das Gewicht noch einmal ermittelt wurde und das neue Schließgewicht klar ist, soll der Buzzer 3x kurz pipen und eine LED (grün) leuchten. Die LED leuchtet so lange das Glas auf der Waage ist.
- Honige habe sehr unterschiedliche Konsistenz und je nach Füllgewicht der Abfüllkanne sind die Winkel und Cut-Off-Gewicht sehr unterschiedlich und ändert sich auch das Cut-Off-Gewicht fortlaufend.
- Neben der automatischen Füllung soll es auch die Möglichkeit geben, die Gläser im Handbetrieb zu füllen.


### Automatikfunktion (Smartfilling)

- Eine Honigglasfüllung dauert i.d.R. zwischen 5 und 20 Sekunden, je nach Konsistenz des Honigs. Deswegen kann nach der 2 oder 3. Messung nach dem Öffnen des Hahns die Konsistenz ganz gut ermittelt werden. Daraus können dann die Winkel (Füll- und Feinfüllwinkel) sowie Feinfüllgewicht ermittelt werden.
- Nach einem Start, Reset o.ä. soll immer vorsichtig mit einem kleinen Füllwinkel gestartet werden. Wird dann nach 5 Sekunden festgestellt, das nicht viel gekommen ist, kann Schrittweise (5°) weiter auf gemacht werden.
- Ziel ist das ein Glas unabhängig von der Größe in 15 Sekunden + 3 Sekunden Cooldown = 18 Sekunden gefüllt ist, egal wie fest oder flüssig der Honig ist. Außer es ist extrem zähflüssing dann dauert es eben länger.
- Sicherheitsfeature: Sollten nach der 3. Messung schon mehr als 20% gefüllt sein oder nach 1 Sekunde mehr als 30% SOFORT auf Feinfüllung gehen. Dann ist der Honig sehr flüssig.
 

## Aufbau

- UI über einen Webserver + Anzeigen auf dem Display / LEDs
- Display ist eher optional und soll nur die aktuelle IP, das aktuelle Netto-Füllgewicht, Modus oder Fehler anzeigen.
- Es soll 4 Touchsensoren geben:
  - Panik-Aus
  - Auf: 1. Touch öffnet Grobfüllung 2. Touch Feinfüllung 3. Touch Zu
  - Zu
  - Modus (Automatikbetrieb/Handbetrieb)


## Sicherheitsfeatures


- Panik-Aus: Kann durch den Touchsensor ausgelöst werden ode durch einen erkannten Systemfehler
- ändert sich das Gewicht 5 Sekunden lang nicht, obwohl der Hahn offen ist, dann Panik-Aus
- Watchdog erkennt das der ESP32 abgestürtzt ist -> Panik-Aus
- ändert sich das Gewicht während der Füllung mehr als 10g nach unten (z.B. Glas wurde von der Waage genommen) -> Panik-Aus
- Gewicht beträgt mehr als Zielgewicht + 10g -> Panik-Aus
- Gibt es weitere sinnvolle Zustände, die abgesichert werden sollten?
- Die Panik-Aus Routinge muss so sein, das sie immer greifen kann. Interrupt? Priorisierung? ...?


## weitere Komponeneten

- Jeder erfolgreichen Abfüllvorgang sollte an einen konfigurierbaren MQTT(s) gemeldet werden können. Ausfall oder Nichterreichbarkeit des MQTT sollte nicht blockieren! Nur Fehlermeldung in WebUI und Display.
- Jeder erfolgreichen Abfüllvorgang sollte einen Konfigurierbaren API-Request auslösen können. Ausfall oder Nichterreichbarkeit des API-Endpunktes sollte nicht blockieren! Nur Fehlermeldung in WebUI und Display.


# Architektur / Herausforderungen

- Projekt ist  als PlatformIO - Projekt zu relalisieren
- Übersichtliches, sauberes C++ - Design, jede Klasse sollte nur für eine Sache verantwortlich sein.
- Projekt sollte ein FreeRTOS sein.
- Es ist besonders zu berücksichtigen, das der Head nicht zu sehr fragmentiert wird
- Es gibt eine Reihe zeitkritischer Vorgänge, die permanent ausgeführt werden müssen
  - WLAN
  - Wägezelle
  - während des Abfüllens Gewicht ermitteln, Gewichtszunahme je Zeiteinheit, Winkel und Schließung usw. berechnen
- Multilanguage: nur zur Kompilezeit, nicht zur Laufzeit
- Anzeige optimiert für Handy, aber Browser auch möglich
- Es soll eine Datei geben in der die Pin-Konfiguration vorgenommen werden kann, mit sinnvollen Voreinstellungen 
- Sprache wird zur Kompilezeit via platform.ini vorgenommen
- Die html/css-Dateien sollen nicht auf einer extra spiffs-Partition liegen, sondern via Gzip-komprimierte PROGMEM-Einbettung realisiert werden
- Debugging über Console mit einbauen
