# thBem: Implementierung

Hier steht, was festgelegt ist. Offene Ideen und Notizen gehören in [working.md](working.md)
und kommen erst hierher, wenn sie genau genug beschrieben sind, um sie umzusetzen.

## Ziel

Ein Programm, das die Laplace-Gleichung in 2D mit der Randelementmethode (BEM) löst.

Anschauliches Modell ist der elektrolytische Trog: ein Wasserbecken mit Elektroden, in dem sich
eine Spannung verteilt. Das Programm zeigt die Äquipotentiallinien und reagiert live, wenn man
Trog, Elektroden oder Störkörper verändert.

Dieselbe Gleichung beschreibt Magnetfelder. Ein zweiter Tab zeigt deshalb die Feldlinien von Magneten, Drähten und Eisen, siehe
[Magnetfeld](#magnetfeld). Wo nichts anderes steht, handelt diese Spec vom Trog.

thBem ist ein Lernprojekt. Die Formeln werden deshalb selbst programmiert, ohne fertige BEM-Bibliothek. Nur das
Gleichungssystem löst eine Bibliothek.

Vorgänger ist [HBem](https://github.com/Hinderk/HBem) von Hinderk Buss (MIT-Lizenz). thBem liest und schreibt dessen
`.bem`-Dateien, übernimmt aber keinen Quellcode. Formeln, Genauigkeit, offene Fehler und ein Vergleich gehören
dort in den Branch `macos-build-fixes`, in `analyse.md` und `optimize.md`. Die aktuelle Fassung ist noch nicht veröffentlicht.

## Rahmen

- Sprachen: C++20 für Rechenkern und Programm, TypeScript für die GUI
- Plattformen: Linux, macOS und Windows, gleichwertig, siehe [Bauen und Veröffentlichen](#bauen-und-veröffentlichen).
- Das Projekt liegt öffentlich auf GitHub: [thorstendb/thBem](https://github.com/thorstendb/thBem). Jede Änderung
  wird dort auf allen drei Systemen gebaut und getestet, und für jede Version gibt es fertige Programme zum Herunterladen.
- Lizenz: MIT.
- GUI, Hilfe, Fehlermeldungen, README, Code und Kommentare sind englisch, diese Spec und die Notizen deutsch. Eine
  Umschaltung der Sprache gibt es nicht.
- Zum Bauen wird wegen TypeScript auch Node.js gebraucht, zum Ausführen nicht.

| Bibliothek | Aufgabe | Lizenz |
|---|---|---|
| cxxopts | Kommandozeile | MIT |
| cpp-httplib | Webserver (HTTP über TCP) | MIT |
| nlohmann/json | Modell lesen und schreiben | MIT |
| LAPACK | Gleichungssystem lösen (`dgesv`) | macOS: Teil des Systems (Accelerate). Linux und Windows: OpenBLAS, BSD |

Die ersten drei bestehen nur aus Headern und werden nur im Programm rund um den Rechenkern benutzt. Der
Rechenkern selbst verwendet nur die C++-Standardbibliothek und LAPACK.

## Aufbau

| Teil | Ordner | Aufgabe |
|---|---|---|
| Rechenkern | `core/` | berechnet alles Physikalische: Spannungen, Äquipotentiallinien, Feldlinien und die Werte der Messelektroden. Eigene Bibliothek ohne Datei-, Netz- und Bildschirmausgabe |
| `.bem`-Dateien | `bem/` | Export (Stufe 2 → `.bem`), Import (`.bem` → Stufe 1), Spannungstabelle `.dat` |
| Programm `thbem` | `app/` | Kommandozeile, Webserver, JSON. Hält das aktuelle Modell und ruft den Rechenkern auf |
| GUI | `gui/` | HTML-Seite im Browser, geschrieben in TypeScript. Sie zeichnet und nimmt die Maus entgegen, rechnet aber nicht |
| Tests | `tests/`, `gui/test/` | ein Test je Modul des Rechenkerns, dazu die [Testfälle](#testfälle), JSON, Dateien, Server und GUI |
| Beispiele | `examples/` | Modelle zum Ausprobieren. Die Tests von Rechenkern und GUI lesen dieselben Dateien |

Bis auf das Lösen des Gleichungssystems ist der ganze Rechenkern eigener Code. Er arbeitet in vier Stufen,
jede entsteht nur aus der vorherigen:

| Stufe | Inhalt |
|---|---|
| 1. Modell | Trog, Elektroden, Störkörper mit ihren Maßen |
| 2. Rechengeometrie | Gebiete und geschlossene Ränder aus Strecken, Bögen und Kreisen mit Randbedingung |
| 3. Netz | jede Kante in Randstücke geteilt, mit Eckexponent; je Kreis die Zahl der Wellen |
| 4. Lösung | Polynome für Spannung und Strom je Randstück, daraus Linien und Messwerte |

### Module des Rechenkerns

Jede Berechnung hat ein eigenes Modul aus einer Header- und einer Quelldatei. Wer eine Formel aus dieser
Spec sucht, findet sie an genau einer Stelle:

| Ordner in `core/` | Modul | Berechnet | Abschnitt |
|---|---|---|---|
| `model` | `model`, `magnet_model` | Objekte und ihre Maße | [Modell](#modell), [Magnetfeld](#objekte-im-magnetfeld) |
| | `curve` | Abstand, Schnitt und Lage von Strecken, Bögen und Kreisen | [Rechengeometrie](#rechengeometrie) |
| | `outline` | Umriss jeder Form | [Elektroden](#elektroden) |
| | `validation`, `magnet_validation` | ob das Modell gültig ist. Gemeinsame Prüfungen der Körper in `body_checks` | [Ungültige Modelle](#ungültige-modelle), [Magnetfeld](#objekte-im-magnetfeld) |
| `geometry` | `geometry`, `magnet_geometry` | Gebiete, Ränder, Kanten und Kreise aus dem Modell, Skalierung. Gemeinsame Schritte in `builder` | [Rechengeometrie](#rechengeometrie), [Skalierung](#skalierung), [Magnetfeld](#rechengeometrie-und-netz-im-magnetfeld) |
| | `region` | in welchem Gebiet ein Punkt liegt | [Rechengeometrie](#rechengeometrie) |
| `formulas` | `legendre` | $P_k$, Gauß-Punkte, $Q_k$, $L_k$ | [Beitrag eines Randstücks](#beitrag-eines-randstücks) |
| | `panel` | Form eines Randstücks, $S_k$, $D_k$ und deren Ableitung | [Randstücke](#randstücke), [Beitrag](#beitrag-eines-randstücks) |
| | `circle` | $S$, $D$ und deren Ableitung für die Wellen eines Kreises | [Kreise](#kreise) |
| | `far_field` | Reihe für entfernte Randstücke | [Weit entfernte Randstücke](#weit-entfernte-randstücke) |
| `mesh` | `corner_exponent` | $\beta$ aus dem Winkel der Ecke | [Vernetzung](#vernetzung) |
| | `mesh` | Randstücke je Kante, Wellen je Kreis | [Vernetzung](#vernetzung) |
| `solver` | `equations` | Matrix und rechte Seite aus Netz und Randbedingungen | [Randbedingungen](#randbedingungen), [Gleichungssystem](#gleichungssystem) |
| | `surface_current` | bekanntes $q$ auf den Kanten von Magneten | [Quellen](#quellen) |
| | `linear_solver` | Lösung des Gleichungssystems, einzige Stelle mit LAPACK | [Lösen](#lösen) |
| `evaluation` | `potential` | Spannung und Feld an einem Punkt | [Spannung und Feld](#spannung-und-feld-an-einem-punkt) |
| | `line` | Linien aus Bézier-Stücken, gemeinsam für beide Arten von Linien | [Ergebnis](#ergebnis) |
| | `equipotential` | Äquipotentiallinien | [Äquipotentiallinien](#äquipotentiallinien) |
| | `field_lines` | Feldlinien | [Feldlinien](#feldlinien) |
| | `magnetic_field` | Feldlinien von Magneten, Stärke und Richtung an den Sonden | [Magnetfeld](#feldlinien-von-magneten) |
| | `electrodes` | Ströme und angezeigte Spannungen | [Elektroden](#elektroden) |
| | `accuracy` | Genauigkeit und Kontrolle der Ströme | [Genauigkeit](#genauigkeit) |

Direkt in `core/` liegen die Hilfsmodule: `simulation` ruft die Stufen für den Trog der Reihe nach auf, `magnet_simulation` für das
Magnetfeld. Beide sind der einzige Zugang von außen. `settings` enthält alle festen Zahlenwerte des Verfahrens, z. B. $p=10$ oder
die Grenze $2{,}5\,h$, jeweils mit Begründung. `parallel` verteilt Schleifen auf die Prozessorkerne, `numbers` enthält den Typ für Punkte
(`Complex`), `error` die einzige Fehlerart mit `code`, `message` und `objects`.

**Abhängigkeiten** gehen nur in eine Richtung: `evaluation` → `solver` → `mesh` → `geometry` → `model`.
`formulas` kennt keinen dieser Ordner, also auch keine Elektroden und Störkörper. Alle dürfen `formulas`
benutzen.

### Lesbarkeit

- Formelzeichen heißen im Code wie in dieser Spec, z. B. `beta`, `lambda`, `zeta`, `Q`, `L`, `S`, `D`. Alles
  andere bekommt ausgeschriebene englische Namen.
- Jeder Header beginnt mit zwei bis drei Sätzen: was das Modul berechnet und in welchem Abschnitt der Spec
  die Formeln stehen.
- Rechenschritte stehen in der Reihenfolge der Spec, ein Schritt je Zeile. Zahlenwerte des Verfahrens stehen
  nur in `settings`.
- Funktionen in `formulas` hängen nur von ihren Eingaben ab. Threads gibt es dort nicht.
- Verfahren und Beschleunigung sind getrennt. Wo eine schnelle Fassung nötig ist, etwa die Fernreihe,
  vergleicht ein Test sie mit der einfachen Formel.
- Jedes Modul in `formulas` wird für sich gegen numerische Integration getestet.

## Programmstart

Ohne Argumente startet `thbem` das Modell mit dem Startaufbau, öffnet den TCP-Port und gibt die
Adresse aus, z. B. `http://127.0.0.1:8080`. Es läuft, bis es mit Strg+C beendet wird.

| Option | Bedeutung | Standard |
|---|---|---|
| `-p`, `--port <n>` | TCP-Port | 8080 |
| `-i`, `--input <datei>` | Modell aus einer Datei statt des Startaufbaus. Endung `.json`: Modell, `.bem`: [Import](#import-der-geometrie-bem). Die GUI öffnet den Tab, zu dem die Datei gehört | – |
| `-o`, `--output <datei>` | einmal rechnen, Ergebnis schreiben und beenden, ohne Port. Endung `.json`: Linien und Messwerte, `.dat`: [Spannungstabelle](#spannungstabelle-dat), nur beim Trog | – |
| `-e`, `--export <datei.bem>` | Aufbau als `.bem`-Datei schreiben und beenden, ohne Port. Mit `-o` kombinierbar, nur beim Trog | – |
| `-v`, `--version` | Version ausgeben und beenden | – |
| `-h`, `--help` | Hilfe | – |

Ist der Port belegt, bricht das Programm mit einer Meldung ab, die auf `--port` hinweist. Fehlermeldungen gehen nach
`stderr`, der Rückgabewert ist dann 1, sonst 0.

**Startaufbau:** Trog 10 × 6 ohne Störkörper.

- Zwei Speiseelektroden am Rand, parallel und symmetrisch über die volle Breite: unten 30 V,
  oben 0 V.
- Zwei Messelektroden als Punkte: die feste Leitung (Bezug) an der oberen Elektrode, die Sonde in
  der Mitte des Trogs. Angezeigt werden dort 15 V.

## Modell

Im Trog gibt es drei Arten von Objekten, alle frei positionierbar:

| Objekt | Standard | Einfluss auf das Feld |
|---|---|---|
| Speiseelektrode | oben und unten am Rand, symmetrisch und parallel | erzeugt es |
| Messelektrode | Punkt | keiner, solange sie ein Punkt ist |
| Störkörper | im Startaufbau keiner | verbiegt es |

Längen haben keine Einheit, für die Spannungen zählen nur die Verhältnisse. Der Nullpunkt liegt
in der Mitte des Trogs, x zeigt nach rechts, y nach oben. Spannungen sind in Volt angegeben.

Das Modell enthält nur Objekte und ihre Maße. Gerechnet wird mit der
[Rechengeometrie](#rechengeometrie), die daraus entsteht. Neue Formen brauchen deshalb nur eine neue
Übersetzung in Kanten, Netz und Löser bleiben unverändert.

### Trog

- `rectangle`: Rechteck mit frei einstellbarer Breite und Höhe. Der Mittelpunkt `x`, `y` ist ohne
  Angabe 0, 0.
- `polygon`: freie Form mit `points`, der Liste der Ecken gegen den Uhrzeigersinn. Sie entsteht durch Ziehen in der GUI oder
  durch einen Import. Ein Rechteck wird dabei zum Vieleck mit der Ecke unten links als erstem Punkt.
- Die Wände sind isoliert, außer dort, wo eine Randelektrode sitzt.

### Elektroden

Beliebig viele. Jede hat eine Aufgabe und einen Ort, beides lässt sich frei kombinieren.

**Aufgabe**

- **Speiseelektrode:** Die Spannung ist vorgegeben.
- **Messelektrode:** Die Spannung stellt sich ein und wird angezeigt.

**Ort** ([Beispiele](vorschau/elektroden-am-rand.png))

- **Am Rand:** klebt an einer beliebigen Trogkante, mit einstellbarer Position und Länge.
  Elektroden müssen sich nicht gegenüberliegen. Eine Randelektrode ist ein Abschnitt der Kante
  und hat keine Dicke. Die Länge `"full"` bedeutet die ganze Kante und wächst mit dem Trog mit,
  eine Zahl bleibt fest. Die Speiseelektroden im Startaufbau haben die Länge `"full"`. `side` ist
  beim Rechteck `bottom`, `right`, `top` oder `left`, bei freier Trogform die Nummer der Kante ab 1.
  `center` ist der Abstand von der Kantenmitte, positiv nach rechts oder oben, bei freier Trogform
  in Laufrichtung.
- **Frei im Wasser:** steht mit wählbarer Form im Trog und bildet dort einen inneren Rand.

| Form ([Beispiele](vorschau/elektrodenformen.png)) | `shape` | Felder |
|---|---|---|
| Punkt | `point` | `x`, `y` |
| Kreis | `circle` | `x`, `y`, `radius` |
| Stab | `rod` | `x`, `y`, `length`, `thickness`, `angle` |
| Rechteck | `rectangle` | `x`, `y`, `width`, `height`, `angle` |
| Bogen | `arc` | `x`, `y`, `radius`, `thickness`, `start`, `end` |
| Freie Form | `polygon` | `points`: Liste der Ecken |

`x` und `y` sind der Mittelpunkt, beim Bogen der des Kreises. `radius` ist dort die Mittellinie.
Winkel stehen in Grad gegen den Uhrzeigersinn, 0 zeigt nach rechts.

- Mindestradius: 1/1000 der längeren Trogseite. Eine punktförmige Speiseelektrode wird als
  Kreis mit diesem Radius gerechnet, denn ganz ohne Ausdehnung hätte sie keine Wirkung auf das
  Feld.
- Mindestdicke von Stab und Bogen, Mindestlänge des Stabs sowie Mindestbreite und -höhe des Rechtecks: 1/100 der längeren
  Trogseite. Mindestlänge einer Randelektrode: 1/1000.

**Messelektroden** ([Beispiele](vorschau/messelektroden.png))

- **Als Punkt** (Standard) beeinflusst sie das Feld nicht. Der Rechenkern wertet nur die
  Spannung an dieser Stelle aus. Das gilt im Wasser und am Rand.
- **Mit Ausdehnung** (wählbar) ist sie ein Stück Metall ohne Anschluss an die Speisung: Sie hat
  überall dieselbe Spannung und verbiegt das Feld.
- Angezeigt wird die Spannung gegenüber der Bezugselektrode, also der festen Leitung des
  Voltmeters. Bezug kann jede Elektrode sein, auch eine speisende. Ohne Angabe gilt die Null des
  Modells.

### Störkörper

Gleiche Formen wie freie Elektroden, aber statt einer Spannung eine Leitfähigkeit relativ zum
Wasser: 1 wirkt wie Wasser, größer leitet besser, kleiner leitet schlechter, 0 isoliert. Beispiele:
[Trog mit Block](vorschau/trog-mit-block.png), [drei Störkörper im Vergleich](vorschau/stoerkoerper-vergleich.png).
Die Form `point` gibt es hier nicht.

### Ungültige Modelle

Das Programm meldet einen Fehler, wenn

- Elektroden oder Störkörper sich berühren, überlappen oder aus dem Trog ragen. Punktförmige
  Messelektroden dürfen überall im Trog liegen, auch auf anderen Objekten,
- der Abstand zwischen Elektroden, Störkörpern und Trogwand kleiner ist als 1/500 der längeren Trogseite,
  denn enge Spalte brauchen sehr viele Randstücke,
- eine freie Form sich selbst schneidet oder zwei Ecken am selben Ort hat, oder die Ecken des Trogs im Uhrzeigersinn stehen,
- die Enden eines Bogens sich näher kommen als dieser Mindestabstand,
- Randelektroden länger als ihre Kante sind oder auf derselben Kante überlappen,
- Randelektroden sich in einer Ecke treffen, außer zwei Speiseelektroden mit gleicher Spannung,
- eine Speiseelektrode keine Spannung hat (`null`, kommt nur nach einem Import vor),
- keine Speiseelektrode vorhanden ist, denn dann fehlt der Bezug für die Null,
- eine `id` doppelt vorkommt oder `reference` keine Elektrode nennt,
- mehr als 200 Äquipotential- oder Feldlinien verlangt sind.

Punktförmige Messelektroden dürfen die Trogwand um 1/1000000 der längeren Trogseite verfehlen, denn gerundete Zahlen
treffen eine schräge Wand nie genau.

### Dateiformat

Ein JSON-Format für alles: Datei für `--input`, gespeichertes Modell und Anfrage der GUI. `.bem` dient
nur dem Austausch, siehe [Dateien im `.bem`-Format](#dateien-im-bem-format).

```json
{
  "version": 1,
  "trough": { "shape": "rectangle", "width": 10, "height": 6 },
  "electrodes": [
    { "id": "e1", "role": "supply", "voltage": 30,
      "place": "edge", "side": "left", "center": -1.5, "length": 2 },
    { "id": "e2", "role": "supply", "voltage": 0,
      "place": "free", "shape": "circle", "x": 3, "y": 1, "radius": 0.5 },
    { "id": "m1", "role": "measure",
      "place": "free", "shape": "point", "x": 0.5, "y": -0.4 },
    { "id": "m2", "role": "measure",
      "place": "edge", "side": "top", "center": 0, "length": 1 }
  ],
  "obstacles": [
    { "id": "s1", "shape": "rectangle", "x": -2, "y": 0, "width": 1, "height": 1, "angle": 0,
      "conductivity": 8 }
  ],
  "reference": "e2",
  "display": { "spacing": 1.5, "fieldLines": 20 }
}
```

- `reference`, `display` und seine Felder, `angle` sowie `x` und `y` des Trogs dürfen fehlen. Dann gelten: Null des Modells,
  Standard-Linien, 0° und der Nullpunkt.
- `points` ist eine Liste von Paaren: `[[0, 0], [1, 0], [0, 1]]`.
- `version` steigt, wenn sich das Format unverträglich ändert. Unbekannte Versionen lehnt das Programm ab, ebenso unbekannte
  Felder, damit Tippfehler auffallen. Die Meldung nennt die Stelle, z. B. `electrodes[0]: "side" must be …`.

### Ergebnis

Antwort an die GUI und Inhalt von `--output` mit Endung `.json`:

```json
{
  "version": 1,
  "equipotentials": [ { "voltage": 15, "path": [[-5, 0], [-4.9, 0], [-4.8, 0], [-4.7, 0]] } ],
  "fieldLines": [ { "path": [[0, -3], [0, -2.9], [0, -2.8], [0, -2.7]] } ],
  "electrodes": [ { "id": "m1", "voltage": 15, "current": 0 } ],
  "accuracy": { "mean": 1e-7, "max": 5e-6 }
}
```

- `path` ist eine zusammenhängende Bézier-Kurve: erst der Startpunkt, dann je Stück zwei Kontrollpunkte und der
  Endpunkt.
- Alle Spannungen gelten gegenüber der Bezugselektrode. `current` ist der Strom ins Wasser bei Leitfähigkeit 1.
- `voltage` ist `null`, wenn eine punktförmige Messelektrode in einem isolierenden Störkörper liegt.
- Koordinaten sind auf ein Millionstel der längeren Trogseite gerundet.
- Bei einem Fehler enthält die Antwort nur `error` mit `code` (z. B. `overlap`), `message` und `objects`, der Liste der
  betroffenen `id`.

## Rechengeometrie

- **Gebiet:** Wasser (Leitfähigkeit 1) und jeder Störkörper mit eigener Leitfähigkeit. Das Innere
  freier Elektroden ist kein Gebiet, dort wird nicht gerechnet.
- **Rand:** geschlossener Zug aus Strecken und Bögen oder ein einzelner Kreis. Das Gebiet liegt in
  Laufrichtung links, die Normale zeigt aus dem Gebiet heraus.
- **Kante:** Strecke oder Bogen mit genau einer Art: isoliert, feste Spannung, Messelektrode (alle Kanten
  derselben Elektrode haben dieselbe unbekannte Spannung) oder Grenze zu einem Störkörper.

| Objekt im Modell | In der Rechengeometrie |
|---|---|
| Trog | äußerer Rand des Wassers, alle Kanten isoliert |
| Elektrode am Rand | Trogkante wird an ihren Enden geteilt, das Stück dazwischen bekommt die Art der Elektrode |
| Elektrode frei im Wasser | innerer Rand des Wassers |
| Störkörper | innerer Rand des Wassers und zugleich äußerer Rand des eigenen Gebiets |
| Störkörper mit Leitfähigkeit 0 | innerer Rand des Wassers, isoliert, kein eigenes Gebiet |
| Messelektrode als Punkt | kein Rand, nur eine Stelle zum Auswerten |

Kreise und Bögen bleiben exakt rund. Ein Vieleck aus 24 Ecken würde die Spannung im Mittel um 0,012 V
verfälschen, viel mehr als alle anderen Fehler. Ungültige Modelle werden vor diesem Schritt erkannt.

## Dateien im `.bem`-Format

### Export der Geometrie (`.bem`)

Der Export schreibt die Rechengeometrie im Format `hbem-domain-data` 1.0. Geprüftes Beispiel:
[start.bem](examples/start.bem)

| Rechengeometrie | In der `.bem`-Datei |
|---|---|
| Ecken | `.points:` |
| Kanten gleicher Art hintereinander | `.segment:` mit eigener Nummer unter `.material:` |
| Gebiet mit Leitfähigkeit | `.domain:` und `.constant:` |
| Rand | `.boundary:` und `.segments:`, Minuszeichen kehrt die Laufrichtung um. Danach folgt ein eigener Abschnitt `.materials:` nur mit den Arten dieses Rands |
| Kreis, Bogen | Vieleck mit 96 Ecken je Vollkreis. Das ändert die Spannung im Mittel um etwa 0,0008 V, gemessen mit zwei runden Elektroden |
| Feste Spannung U | Zeile `<material> 1 0 U` unter `.materials:` |
| Isoliert | Zeile `<material> 0 1 0` unter `.materials:` |
| Grenze zu einem Störkörper | gleiches Segment in beiden Gebieten, keine Zeile unter `.materials:` |

Zwei Dinge kennt das Format nicht:

- **Messelektrode mit Ausdehnung:** wird als Störkörper mit Leitfähigkeit 100000 geschrieben. Am
  Trogrand ist er ein Streifen, der 1/100 der längeren Trogseite ins Wasser ragt, höchstens aber bis zur Hälfte des freien
  Raums davor.
- **Messelektrode als Punkt:** entfällt. Sie beeinflusst das Feld nicht.

Regeln, ohne die eine Datei nicht lesbar ist:

- Zeilenende ist immer LF, auch unter Windows. Die letzte Zeile `.end` braucht ebenfalls eines.
- Keine Leerzeilen, Reihenfolge der Abschnitte wie im Beispiel, Dezimalpunkt statt Komma.

### Import der Geometrie (`.bem`)

Die Datei wird in ein Modell übersetzt und in der GUI angezeigt. Danach lässt sich alles wie
gewohnt verschieben und ändern.

| In der `.bem`-Datei | Im Modell |
|---|---|
| Gebiet mit dem äußersten Rand | Wasser. Seine Konstante gilt als Leitfähigkeit 1, alle anderen werden durch sie geteilt |
| Äußerster Rand | Trog: `rectangle`, wenn er ein achsenparalleles Rechteck ist, sonst `polygon` |
| Abschnitt des äußersten Rands mit fester Spannung | Speiseelektrode am Rand, je Kante eine |
| Zeile `<material> c0 c1 cr` mit `c1` = 0 | feste Spannung `cr / c0` |
| Innerer Rand mit fester Spannung | freie Speiseelektrode als `polygon` |
| Innerer Rand, isoliert | Störkörper mit Leitfähigkeit 0 |
| Weiteres Gebiet im Wasser | Störkörper als `polygon` |
| Weiteres Gebiet, mindestens 100000-fach leitfähig, auch als Streifen an der Wand | Messelektrode, denn so schreibt sie der Export |
| Innerer Rand mit mindestens 16 Ecken, die auf 1/1000 des Radius genau auf einem Kreis liegen, Lücken höchstens 30° | `circle` statt `polygon` |

- **Unbekannte Randbedingung:** Ränder mit Plugin (`.evaluate:`), vorgegebenem Strom oder gemischter
  Bedingung werden als Speiseelektrode ohne Spannung (`null`) übernommen. Die Geometrie ist dann
  sichtbar, die GUI markiert diese Ränder, und gerechnet wird erst, wenn eine Spannung eingetragen
  ist.
- **Nicht möglich** sind der Außenraum (negative Gebietsnummer), Gebiete in einem anderen Störkörper,
  Störkörper mit Loch oder an der Trogwand und innere Ränder mit verschiedenen Bedingungen. Der Import bricht dann mit einer Meldung samt Zeilennummer ab, das bisherige
  Modell bleibt erhalten.
- Beim Lesen sind Windows-Zeilenenden, Leerzeilen und Kommentare ab `#` erlaubt.
- **Kein Ersatz für das Speichern:** Wer eine selbst exportierte Datei wieder importiert, bekommt
  Bögen als freie Form zurück und punktförmige Messelektroden gar nicht. Verlustfrei ist nur JSON.

### Spannungstabelle (`.dat`)

Format `hbem-area-data` 1.0: je Zeile x, y und Spannung, nach jeder Spalte des Gitters eine Leerzeile, `nan` außerhalb
aller Gebiete, also auch in freien Elektroden. Die Gitterweite ist 1/100 der längeren Trogseite. Zahl der Spalten ist
2 + Breite / Gitterweite, abgerundet, ebenso die Zeilen. Sie verteilen sich gleichmäßig von Rand zu Rand. Die Datei
lässt sich mit gnuplot zeichnen. Die Spannungen gelten wie im JSON gegenüber der Bezugselektrode.

## Mathematische Grundlagen

### Gleichung

Im Wasser und in jedem Störkörper gilt für die Spannung $u$ bei Leitfähigkeit $\sigma$:

$$\nabla\cdot(\sigma\,\nabla u)=0 \quad\Rightarrow\quad \Delta u=0 \text{ in jedem Gebiet}$$

Das elektrische Feld ist $E=-\nabla u$, die Stromdichte $\sigma E$. Am Rand zählt neben $u$ die
Ableitung nach außen, $q=\partial u/\partial n$. Der Strom, der dort in das Gebiet hineinfließt, ist
$\sigma q$ je Länge.

### Vom Gebiet zum Rand

Mit der Grundlösung $G=-\frac{1}{2\pi}\ln r$ folgt die Spannung an jedem Punkt $p$ im Gebiet allein
aus den Randwerten:

$$u(p)=\oint\Big(G\,q-\frac{\partial G}{\partial n}\,u\Big)\,ds$$

Deshalb muss nur der Rand vernetzt werden. Auf dem Rand selbst steht links $\frac12 u(p)$.

### Randstücke

Der Rand wird in Randstücke geteilt. Ein Randstück ist eine gerade Strecke oder ein Kreisbogen bis 90°.
Üblich ist es, $u$ und $q$ auf jedem Randstück konstant zu setzen. thBem nimmt stattdessen Polynome und bildet den
steilen Verlauf an Ecken und Elektrodenenden mit ab. Deshalb reichen etwa 100 bis 600 Unbekannte.

Punkte werden als komplexe Zahlen geschrieben: $P=x+iy$. $\bar{\ }$ ist die konjugierte Zahl, Re und Im
sind Real- und Imaginärteil.

**Form.** Ein Randstück geht von $a$ nach $b$, $m$ ist der Punkt auf halbem Weg. Für Strecke und Bogen
gilt dieselbe Formel mit $t\in[0,1]$:

$$\lambda=\frac{m-a}{b-m},\qquad \zeta(t)=\frac{a\,(1-t)+\lambda\,b\,t}{(1-t)+\lambda\,t}$$

Bei der Strecke ist $\lambda=1$. Umgekehrt gehört zu jedem Punkt $P$ der Ebene

$$N(P)=(P-a)+\lambda\,(b-P),\qquad z(P)=\frac{P-a}{N(P)}$$

**Ecke.** Liegt an einem Ende eine Ecke oder ein Elektrodenende, heißt dieses Ende $a$. Der
Eckexponent $\beta$ staucht das Randstück dorthin (Werte unter [Vernetzung](#vernetzung)):

$$t=\Big(\frac{1+x}{2}\Big)^{\beta},\qquad x\in[-1,1]$$

Läuft der Rand von $a$ nach $b$, ist $s=1$, sonst $s=-1$.

**Ansatz** mit Legendre-Polynomen $P_k$ und $p=10$ Werten je Randstück:

$$u=\sum_{k=0}^{p-1}u_k\,P_k(x),\qquad q\,ds=\tfrac12\sum_{k=0}^{p-1}q_k\,P_k(x)\,dx$$

$q_0$ ist damit genau $\int q\,ds$ über das ganze Randstück, also der Strom bei $\sigma=1$.

Die Gleichung wird an $p$ Punkten je Randstück erfüllt (Kollokation), nämlich bei den Nullstellen
$x_i$ von $P_p$ (Gauß-Punkte):

$$\sum_{\text{Randstücke}}\ \sum_k\big(D_k\,u_k-S_k\,q_k\big)=0$$

Die Summe läuft nur über Randstücke desselben Gebiets.

### Beitrag eines Randstücks

Alle Integrale sind exakt lösbar, auch dicht am Randstück. Gebraucht werden die Legendre-Funktionen
2. Art $Q_k$ und ihre Stammfunktionen $L_k$ für komplexe $x$:

$$Q_0=\tfrac12\ln\frac{x+1}{x-1},\qquad Q_1=x\,Q_0-1,\qquad (k+1)\,Q_{k+1}=(2k+1)\,x\,Q_k-k\,Q_{k-1}$$

$$L_0=\tfrac12\big[(x+1)\ln(x+1)-(x-1)\ln(x-1)\big]-1,\qquad L_k=\frac{Q_{k+1}-Q_{k-1}}{2k+1}$$

Aufwärts gerechnet verstärkt diese Rekursion Rundungsfehler, wenn $x$ weit weg liegt. Mit
$w=x+\sqrt{x-1}\,\sqrt{x+1}$ und $\rho=\max(|w|,1/|w|)$ gilt:

- $\rho^p<100$: aufwärts wie oben.
- sonst abwärts: bei $M=p+2+\lfloor 18{,}4/\ln\rho\rfloor$ mit $Q_{M+1}=0$ und $Q_M=10^{-30}$ beginnen,
  $k\,Q_{k-1}=(2k+1)\,x\,Q_k-(k+1)\,Q_{k+1}$ bis $Q_0$ rechnen und zuletzt alle Werte so skalieren, dass
  $Q_0$ stimmt.

Zu einem Punkt $P$ gehören wegen des Eckexponenten $\beta$ Stellen $x_j$, über die summiert wird:

$$x_j=2\,z(P)^{1/\beta}\,e^{2\pi i j/\beta}-1,\qquad
A_k=\sum_{j=0}^{\beta-1}\big(L_k(x_j)-\delta_{k0}\ln 2\big),\qquad B_k=\sum_{j=0}^{\beta-1}Q_k(x_j)$$

$\delta_{k0}$ ist 1 für $k=0$, sonst 0. Der Beitrag des Randstücks ist

$$S_k(P)=-\frac{1}{2\pi}\Big[\operatorname{Re}A_k+\delta_{k0}\ln|N(P)|-\alpha_k\Big],\qquad
D_k(P)=\frac{s}{\pi}\Big[\operatorname{Im}B_k-\gamma_k\Big]$$

- **Strecke:** $\alpha_k=\gamma_k=0$.
- **Bogen:** zwei feste Zahlenreihen je Randstück, einmal berechnet an der Stelle
  $z_\infty=\frac{1}{1-\lambda}$, wo der unendlich ferne Punkt liegt:
  $\alpha_k=\operatorname{Re}A_k(z_\infty)+\delta_{k0}\ln|1-\lambda|$ und
  $\gamma_k=\operatorname{Im}B_k(z_\infty)$.
- **Randstück auf sich selbst:** $S_k$ wie oben. $x_0$ ist hier reell, in seinen Logarithmen stehen
  deshalb Beträge. $D_k$ wird direkt eingesetzt: $D_k=\tfrac12P_k(x_i)-\frac{s}{\pi}\gamma_k$. Über den
  Logarithmus berechnet hinge das Vorzeichen bei schrägen Kanten an Rundungsfehlern.
- **Grenze zu einem Störkörper:** Von der anderen Seite aus gesehen dreht sich nur das Vorzeichen von
  $s$ um.

Mit $p=1$, $\beta=1$ und $\lambda=1$ entstehen die bekannten Formeln für konstante Randstücke.

### Kreise

Kreise werden nicht geteilt. Auf dem Kreis mit Mittelpunkt $c$ und Radius $R$ sind $u$ und $q$ eine
Summe aus Wellen:

$$u=u_0+\sum_{k=1}^{M}\big(u_k^c\cos k\varphi+u_k^s\sin k\varphi\big),\qquad q \text{ ebenso}$$

Für einen Punkt $P$ im Wasser ist mit $r=\frac{R}{P-c}$:

| Welle | $S(P)$ | $D(P)$ außerhalb | $D$ auf dem Kreis selbst |
|---|---|---|---|
| $k=0$ | $-R\ln\lvert P-c\rvert$ | 0 | 1 |
| $\cos k\varphi$ | $\frac{R}{2k}\operatorname{Re}r^k$ | $-\frac12\operatorname{Re}r^k$ | $\frac12\operatorname{Re}r^k$ |
| $\sin k\varphi$ | $-\frac{R}{2k}\operatorname{Im}r^k$ | $\frac12\operatorname{Im}r^k$ | $-\frac12\operatorname{Im}r^k$ |

Je Kreis gibt es $2M+1$ Gleichungen, an den Winkeln $\varphi_i=2\pi\,\frac{i+1/4}{2M+1}$. Die Unbekannten:

- **Speiseelektrode:** $u_0=U$, alle anderen $u_k=0$. Gesucht sind die $q_k$, der Strom ist $2\pi R\,q_0$.
- **Messelektrode:** $q_0=0$, denn insgesamt fließt kein Strom. Gesucht sind $u_0=U_K$ und die übrigen $q_k$.
- **Störkörper mit Leitfähigkeit $\sigma$:** Gesucht sind die $u_k$. Es gilt $q_k=-\sigma\frac{k}{R}u_k$,
  das Innere braucht deshalb keine eigenen Gleichungen. Im Kreis ist im Abstand $d$ von der Mitte
  $u=u_0+\sum_k(d/R)^k\,(u_k^c\cos k\varphi+u_k^s\sin k\varphi)$.

### Skalierung

Vor dem Rechnen wird der Nullpunkt in die Mitte des Trogs verschoben, und alle Längen werden durch die längere Trogseite
geteilt, bei freier Trogform durch die längere Seite des umschließenden Rechtecks. Die Spannungen ändern sich dadurch nicht, das Feld wird
anschließend zurückgerechnet.

Ohne Skalierung ist das Gleichungssystem bei einer bestimmten Troggröße fast nicht lösbar, bei einem Quadrat nahe der
Seitenlänge 1,695. Mit der Skalierung tritt dieser Fall nie ein.

## Vernetzung

Das Netz wird bei jeder Änderung aus dem Modell neu erzeugt. Es gibt nur eine Genauigkeitsstufe.

**1. Eckexponent $\beta$.** Er hängt vom Winkel $\omega$ ab, den das Gebiet an der Ecke einnimmt. Sind
beide Kanten isoliert oder beide Elektroden, ist $\mu=\pi/\omega$. Ist nur eine isoliert, ist
$\mu=\pi/(2\omega)$. $\beta$ ist die kleinste Zahl von 1 bis 4, für die $\beta\mu$ ganzzahlig ist
(auf 0,01 genau). Gibt es keine, gilt $\beta=4$, bei $\mu>4$ aber $\beta=1$. Bei Bögen zählt die Richtung der Tangente.

| Stelle | $\beta$ |
|---|---|
| Ecke des rechteckigen Trogs | 1 |
| Ende einer Randelektrode auf gerader Wand | 2 |
| Rechtwinklige Ecke einer freien Elektrode oder eines isolierten Körpers | 3 |
| Ecke eines leitenden Störkörpers | 3 |
| Fast gerade Ecke: weniger als 20° Knick, beide Kanten von derselben Art | 1 |

**2. Teilen.** Jede Kante beginnt als ein Randstück und wird so lange halbiert, bis keine Bedingung mehr
zutrifft:

- An beiden Enden ist $\beta>1$. Nach dem Teilen gilt für das innere Ende $\beta=1$.
- Es ist ein Bogen über 90°.
- Es ist länger als das Doppelte seines Abstands zum nächsten fremden Teil: Kanten, die es nicht
  berührt, Kreise und Ecken mit $\beta>1$. Gemessen wird an 9 gleichmäßig verteilten Punkten.

An der Grenze zu einem Störkörper haben beide Seiten dieselben Randstücke.

**3. Wellen je Kreis.** Mit dem Abstand $g$ zum nächsten Rand ist $d=R+g$, wenn der nächste Rand eine
Kante ist, und $d=R+g/2$ bei einem anderen Kreis:

$$M=\Big\lceil \frac{0{,}75\,p\,\ln 10}{\ln\big((d+\sqrt{d^2-R^2})/R\big)}\Big\rceil,\qquad 2\le M\le 256$$

## Randbedingungen

| Rand | Bedingung | Als Formel |
|---|---|---|
| Speiseelektrode | Spannung vorgegeben | $u=U$ |
| Isolierte Wand | kein Strom durch den Rand | $q=0$ |
| Grenze Gebiet a / Gebiet b | gleiche Spannung; was auf einer Seite hineinfließt, kommt auf der anderen heraus | $u_a=u_b$, $\sigma_a q_a+\sigma_b q_b=0$ |
| Messelektrode mit Ausdehnung | überall dieselbe, unbekannte Spannung; insgesamt kein Strom | $u=U_K$, $\sum_{\text{Randstücke von }K} q_0=0$ |

## Löser

### Gleichungssystem

Die Randbedingungen werden vor dem Aufbau eingesetzt. Zu jedem Randstück gehören $p$ Unbekannte, an
einer Grenze $2p$. Dazu kommt eine für jede Messelektrode, die aus Kanten besteht. Kreise stehen
[oben](#kreise).

| Randstück | Unbekannte | Spalten der Matrix | Rechte Seite |
|---|---|---|---|
| Feste Spannung $U$ | $q_k$ | $-S_k$ | $-D_0\,U$ |
| Isoliert | $u_k$ | $D_k$ | – |
| Grenze a / b | $u_k$ | $D^a_k+D^b_k$ | – |
| | $q_k$ auf Seite a | $-S^a_k+\frac{\sigma_a}{\sigma_b}S^b_k$ | – |
| Messelektrode $K$ | $q_k$ | $-S_k$ | – |
| | $U_K$, einmal je Elektrode | $\sum D_0$ über ihre Randstücke | – |

- $S^a$ und $D^a$ zählen nur in Zeilen, deren Punkt zu Gebiet a gehört, $S^b$ und $D^b$ nur in Zeilen von
  Gebiet b. Randstücke an einer Grenze kommen in beiden Gebieten vor und liefern deshalb $2p$ Zeilen.
- Für jede Messelektrode aus Kanten kommt die Zeile $\sum q_0=0$ über ihre Randstücke hinzu.

### Lösen

- Die Matrix ist voll besetzt und unsymmetrisch. LAPACK löst sie mit `dgesv`, also direkt mit einer
  LU-Zerlegung (Gauß-Verfahren mit Zeilentausch). Die Matrix wird dabei überschrieben.
- Der Löser steckt hinter einer einzigen Funktion: Matrix und rechte Seite hinein, Lösung heraus. So
  lässt er sich austauschen, ohne den Rest zu ändern.
- OpenBLAS bekommt höchstens 4 Threads. Mit allen Kernen eines Apple M4 Max brauchten 600 Unbekannte im
  Probebau bis zu 27 ms, mit 4 Threads 1,1 ms und damit so lange wie mit Accelerate.
- Meldet LAPACK eine nicht lösbare Matrix, gibt das Programm einen Fehler aus.
- Die Tests setzen die Lösung in die Gleichungen ein und prüfen den Restfehler. Er muss relativ unter
  $10^{-12}$ liegen.
- Obergrenze sind 8192 Unbekannte, das sind 0,5 GB. Darüber meldet das Programm einen Fehler. Üblich sind
  unter 1000 Unbekannte und wenige MB.
- Matrixaufbau, Gitter und Linien werden mit `std::thread` auf alle Kerne verteilt. Jeder Teil schreibt
  nur eigene Werte, das Ergebnis hängt nicht von der Zahl der Kerne ab.

## Auswertung

### Spannung und Feld an einem Punkt

$$u(P)=\sum_{\text{Randstücke}}\ \sum_k\big(S_k(P)\,q_k-D_k(P)\,u_k\big)$$

über den ganzen Rand des Gebiets, in dem $P$ liegt, Kreise eingeschlossen. Das gilt für Gitterpunkte und
punktförmige Messelektroden. Auf einer isolierten Wand oder einer Grenze liefert der Ansatz
$u=\sum u_kP_k(x)$ den Wert direkt, auf und in einer Elektrode gilt deren Spannung.

Das Feld entsteht aus denselben $Q_k$. Jeder Beitrag ist der Realteil einer komplexen Funktion $W(P)$,
und es gilt $\nabla u=\overline{W'(P)}$, als komplexe Zahl gelesen. Für die Randstücke ist:

$$S_k:\ W'=-\frac{1}{2\pi}\Big[\sum_j Q_k(x_j)\,x_j'+\delta_{k0}\frac{1-\lambda}{N}\Big],\qquad
D_k:\ W'=\frac{s}{\pi i}\sum_j Q_k'(x_j)\,x_j'$$

$$x_j'=2\,e^{2\pi ij/\beta}\,\frac{z^{1/\beta}}{\beta\,z}\cdot\frac{\lambda\,(b-a)}{N^2},\qquad
Q_0'=\frac{-1}{x^2-1},\qquad Q_k'=\frac{k\,(x\,Q_k-Q_{k-1})}{x^2-1}$$

Bei Kreisen steht $W$ schon in der [Tabelle](#kreise): $-R\ln(P-c)$ statt $-R\ln|P-c|$, $r^k$ statt
$\operatorname{Re}r^k$ und $i\,r^k$ statt $-\operatorname{Im}r^k$. Die Ableitung von $r^k$ ist
$-\frac{k}{P-c}\,r^k$.

### Weit entfernte Randstücke

Die meisten Punkte sind von den meisten Randstücken weit weg. Dort ersetzt eine kurze Reihe die Formeln
oben, ohne Wurzeln und mit nur einem Logarithmus. Sie gilt, wenn $|P-m|>2{,}5\,h$ ist. Dabei ist $m$ der
Punkt bei $t=\frac12$ und $h$ der größte Abstand des Randstücks von $m$. Der Beitrag ist

$$W(P)=-\frac{1}{2\pi}\Big[a_0\ln(P-m)-\sum_{k=1}^{K}\frac{a_k/k+i\,b_{k-1}}{(P-m)^k}\Big],\qquad
K=\min\Big(24,\ 1+\Big\lfloor\frac{18{,}4}{\ln(|P-m|/h)}\Big\rfloor\Big)$$

$$a_k=\int q\,(\zeta-m)^k\,ds,\qquad b_k=\int u\,(\zeta-m)^k\,d\zeta$$

$a_k$ und $b_k$ werden nach dem Lösen einmal je Randstück mit 32 Gauß-Punkten berechnet, an einer Grenze
für jede Seite. $d\zeta$ zeigt dabei in Laufrichtung des jeweiligen Gebiets.

### Äquipotentiallinien

1. **Gitter:** Zellen von etwa 1/50 der längeren Trogseite, annähernd quadratisch, denn auf jede Seite passt eine ganze Zahl. An jedem Knoten werden Spannung und
   Feld berechnet. Knoten auf der Trogwand rücken um $10^{-10}$ nach innen.
2. **Verfeinern:** Eine Zelle wird geviertelt, wenn für zwei ihrer Ecken
   $|u_2-u_1-\frac12(\nabla u_1+\nabla u_2)\cdot(P_2-P_1)|$ größer ist als 1/5 des Linienabstands, höchstens
   sechsmal. Zellen, durch die der Rand eines Gebiets läuft, werden immer dreimal geviertelt. So entstehen auch
   enge Ringe um Punktelektroden. Hat eine Zelle feiner geteilte Nachbarn, übernimmt sie deren Knoten auf der gemeinsamen
   Kante, damit keine Lücken entstehen.
3. **Schnittpunkte:** In jeder Zelle wird mit Marching Squares bestimmt, welche Kanten eine Linie
   schneidet. Den ersten Wert liefert ein Polynom 3. Grades aus Spannung und Feld an beiden Knoten, danach
   Newton-Schritte entlang der Kante, bis die Spannung auf ein Millionstel des Linienabstands stimmt.
   Liegen die beiden Knoten in verschiedenen Gebieten, wird stattdessen mit der Regula falsi (Illinois-Variante) gesucht.
4. **Enden:** Wo eine Linie auf eine isolierte Wand trifft, wird der Punkt auf der Wand gesucht, der ihre Spannung hat.
5. **Verbinden:** Die Stücke aller Zellen werden zu durchgehenden Linien verkettet. Zwischen den Schnittpunkten verlaufen Bézier-Kurven. Deren Richtung steht senkrecht auf
   dem Feld. Dadurch sind die Linien trotz des groben Gitters glatt.

Die Linien liegen bei ganzen Vielfachen des Linienabstands, gemessen gegenüber der Bezugselektrode. Standard für den Abstand
ist 1/20 der Gesamtspannung, also des Unterschieds zwischen höchster und niedrigster Speisespannung. Höchstens
200 Linien sind erlaubt. Linien mit der höchsten und der niedrigsten Speisespannung entfallen, sie wären die Elektrode selbst. Ist
die Gesamtspannung null, gibt es weder Äquipotential- noch Feldlinien.

Beispiele: [vier Aufbauten mit Äquipotential- und Feldlinien](vorschau/neues-verfahren.png),
[zwei Elektroden frei im Trog](vorschau/elektroden-frei.png).

### Feldlinien

- Sie folgen $-\nabla u$. Gerechnet wird mit dem Verfahren von Bogacki und Shampine (Runge-Kutta
  3. Ordnung), das die Schrittweite selbst anpasst: erlaubter Fehler je Schritt 1/100000 der längeren
  Trogseite, größter Schritt 1/25.
- Sie starten an Elektroden dort, wo Strom ins Wasser fließt ($q>0$), und enden an der nächsten Elektrode.
  Zwischen zwei Linien fließt immer der gleiche Strom, als Standard 1/20 des gesamten Speisestroms. So liegen die Linien
  dort dicht, wo das Feld stark ist.
- Messelektroden mit Ausdehnung bekommen auf der Seite, auf der der Strom wieder austritt, eigene
  Startpunkte mit demselben Strom je Linie.

### Genauigkeit

- Jede Rechnung wird mit $p=8$ statt 10 wiederholt. Der Unterschied auf einem Gitter von 1/50 der längeren
  Trogseite ist die angezeigte Genauigkeit. In allen Probeaufbauten war der tatsächliche mittlere Fehler
  kleiner als der angezeigte oder lag unter $10^{-9}$ V.
- Kontrolle bei jeder Rechnung: Die Ströme aller Speiseelektroden zusammen ergeben null. Weicht die Summe um mehr als 1/1000
  ab, meldet das Programm einen Fehler, statt ein falsches Bild zu zeigen.

## Testfälle

Alle mit 30 V Gesamtspannung. Erlaubte Abweichung: 0,0001 V. Die Sollwerte ändern sich nicht mehr, wenn
man das Netz verfeinert.

| Testfall | Prüft | Sollwert |
|---|---|---|
| Startaufbau | Grundrechnung | Spannung linear, 15 V in der Mitte |
| Quadratischer leerer Trog, um 30° und 200° gedreht | schräge Kanten | Spannung linear zwischen den Elektroden |
| Trog 10 × 6. Speisung unten und oben mittig, je 4 breit | Elektrodenenden | Strom 32,399600 bei Leitfähigkeit 1, exakt bekannt |
| Trog 9 × 9. Unten ganze Breite 15 V, oben −15 V. Block 4 × 4 in der Mitte, Leitfähigkeit 8 | Störkörper | 1,760542 V bei (−0,02486188; −2,01381215) |
| Trog 10 × 6. Speisung links y −2,5 bis −0,5 mit 30 V, oben x 1,5 bis 4 mit 0 V. Messstab 3 × 0,2 bei (0,513; −0,407), 20° | freie Messelektrode mit Körper | 11,872564 V am ganzen Stab |
| Trog 10 × 6. Speisung links wie oben, rechts y 0 bis 2 mit 0 V. Messelektrode oben, Mitte 0, Länge 1 | Messelektrode am Rand | 13,910645 V |
| Trog 10 × 6. Unten ganze Breite 30 V. Bogen mit 0 V: Mitte (1; 0,5), Radius 1,5, Dicke 0,2, von 20° bis 200° | Bogen | 5,161194 V bei (1; 0,5) |
| Startaufbau mit rundem Störkörper, Leitfähigkeit 8, Radius 1 bei (0,7; 0,4) | runder Störkörper | 10,365946 V bei (−1; 1), 12,753825 V in seiner Mitte |
| Trog 10 × 6. Zwei runde Elektroden, Radius 0,5 bei (−0,51; 0,2) mit 30 V und (0,51; 0,2) mit 0 V | enger Spalt | 5,659887 V bei (0,4; 0,9) |
| Quadrat mit Seite 1,6946. Links ganze Kante 30 V, unten rechte 40 % der Kante 0 V | Skalierung | 18,956644 V in der Mitte, wie bei jeder anderen Größe |
| Feld an Punkten im Wasser | Feldformel | gleich dem Differenzenquotienten der Spannung |
| Aufbau mit Kreisen und Vielecken, ohne Bögen und Messelektroden, exportieren und wieder importieren | `.bem`-Format | gleiche Rechengeometrie, Kreise wieder als Kreise |
| Punkte dicht an der Grenze $2{,}5\,h$ | Reihe für entfernte Randstücke | gleich den vollständigen Formeln |

## Magnetfeld

Der zweite Tab der GUI zeigt magnetische Feldlinien von Magneten und Drähten und wie Eisen sie verbiegt. Er benutzt
denselben Rechenkern: Formeln, Netz, Löser und Liniensuche des Trogs gelten unverändert. Dieser Abschnitt beschreibt nur,
was anders ist. So sieht es aus: [Magnet und Eisen](vorschau/magnete.png), [Hufeisenmagnet](vorschau/hufeisenmagnet.png),
[Elektromagnet](vorschau/elektromagnet.png).

Gerechnet wird in 2D: Alles ist senkrecht zur Zeichenebene unendlich lang. Beim Trog stimmt das, weil das Wasser überall gleich
tief ist. Das Feld eines echten, kurzen Magneten nimmt nach außen dagegen schneller ab.

### Gleichung des Magnetfelds

Statt der Spannung wird das Vektorpotential $A$ berechnet, in 2D eine einzige Zahl je Punkt. Außerhalb von Strömen gilt in
Luft und in jedem Eisenkörper wieder $\Delta A=0$, mit $1/\mu_r$ anstelle der Leitfähigkeit:

$$\nabla\cdot\Big(\frac1{\mu_r}\nabla A\Big)=-\mu_0 J,\qquad B=\Big(\frac{\partial A}{\partial y},\,-\frac{\partial A}{\partial x}\Big)=-i\,\nabla A$$

$J$ ist die Stromdichte senkrecht zur Zeichenebene. $B$ steht also senkrecht auf $\nabla A$. Daraus folgt:

- **Linien mit gleichem $A$ sind die Feldlinien.** Die Suche nach [Äquipotentiallinien](#äquipotentiallinien) findet sie direkt, auch
  geschlossene. Feldlinien müssen nicht verfolgt werden.
- Zwischen zwei benachbarten Linien liegt immer gleich viel Fluss. Wo sie dicht liegen, ist das Feld stark.
- $A$ ist überall eindeutig, auch rund um einen Draht. Für ein magnetisches Skalarpotential gälte das nicht.

| Trog | Magnetfeld |
|---|---|
| Spannung $u$ | Vektorpotential $A$ |
| Äquipotentiallinie | Feldlinie |
| Leitfähigkeit des Störkörpers | $1/\mu_r$ |
| Störkörper isoliert, Linien enden senkrecht auf ihm | Eisen mit großem $\mu_r$, Linien treten fast senkrecht ein |
| Messelektrode mit Ausdehnung | Supraleiter, $\mu_r=0$: $A$ ist überall gleich, das Feld bleibt draußen |
| – | Magnet und Draht: bekannte Ströme |
| Wand des Trogs | keine. Das Fenster begrenzt nur die Anzeige, das Feld reicht ins Unendliche |

**Einheiten:** Längen in cm, Ströme in A, Remanenz in T, das Feld wird in mT angezeigt. $A$ steht damit in mT·cm, und es ist
$\mu_0=4\pi\cdot10^{-2}$ mT·cm/A. Ein Draht mit 100 A erzeugt in 1 cm Abstand 2 mT.

### Objekte im Magnetfeld

| Objekt | Liste im JSON | Eigenschaften |
|---|---|---|
| Magnet | `magnets` | Form, `remanence` in T, `direction` |
| Eisen und andere Störkörper | `obstacles` | Form, `permeability` ($\mu_r$): 1 wirkt wie Luft, 1000 wie Eisen, 0 ist ein Supraleiter |
| Draht senkrecht zur Zeichenebene | `wires` | `x`, `y`, `radius`, `current` in A. Positiv: Strom zum Betrachter hin, das Feld läuft gegen den Uhrzeigersinn |
| Messsonde | `probes` | `x`, `y`. Sie zeigt Stärke und Richtung des Felds und beeinflusst es nicht |

- Es gelten die [Formen](#elektroden) der freien Elektroden, außer `point`.
- **Magnetisierung:** überall gleich stark und parallel. `direction` zeigt von S nach N in Grad gegen den Uhrzeigersinn, gemessen ab dem
  `angle` der Form. Dreht man den Körper, drehen sich die Pole also mit. Formen ohne `angle` zählen ab der x-Achse.
- **Hufeisenmagnet:** Beim Bogen läuft die Magnetisierung am Bogen entlang, S liegt bei `start` und N bei `end`. `direction` gibt es
  dort nicht. `remanence` gilt auf der Mittellinie, nach innen ist die Magnetisierung stärker: $B_r\,R/r$ im Abstand $r$ vom
  Mittelpunkt. Dann fließen Ströme nur an der Oberfläche, siehe [Quellen](#quellen).
- Eine negative `remanence` vertauscht die Pole. Magnete verhalten sich gegenüber fremden Feldern wie Luft ($\mu_r=1$), bei Neodym
  sind es etwa 1,05.
- Eisen hat ein festes $\mu_r$. Sättigung gibt es nicht.
- **Fenster** (`window`): Rechteck mit `width`, `height` und dem Mittelpunkt `x`, `y`, ohne Angabe 0, 0. Es legt fest, wo Linien gesucht und
  gezeichnet werden, und dient als Bezug für alle Mindestmaße, wie beim Trog die längere Seite.

**Startaufbau:** Fenster 20 × 12. Ein Stabmagnet 6 × 2 mit 1,2 T bei (−4; 0), N rechts, davor ein Eisenblock 1,5 × 7 mit $\mu_r=1000$ bei
(3; 0) und eine Sonde bei (0; 0).

**Ungültig** ist ein Modell, wenn

- ein Körper oder eine Sonde nicht ganz im Fenster liegt,
- ein Störkörper einem anderen Körper näher kommt als 1/500 der längeren Fensterseite. Dort liegen Unbekannte, und enge Spalte
  brauchen sehr viele davon,
- Magnete oder Drähte einander überlappen. Berühren dürfen sie sich, denn ihre Ströme sind bekannt,
- `permeability` negativ ist, eine `id` doppelt vorkommt, eine Form [ungültig](#ungültige-modelle) ist oder mehr als 200 Linien
  verlangt sind.

Ein Joch, das einen Magneten berührt, braucht also einen kleinen Spalt, und ein Joch aus mehreren Teilen muss eine einzige freie
Form sein.

### Dateiformat im Magnetfeld

```json
{
  "version": 1,
  "kind": "magnets",
  "window": { "width": 20, "height": 12 },
  "magnets": [
    { "id": "magnet1", "shape": "rectangle", "x": -4, "y": 0, "width": 6, "height": 2, "angle": 0,
      "remanence": 1.2, "direction": 0 }
  ],
  "obstacles": [
    { "id": "iron1", "shape": "rectangle", "x": 3, "y": 0, "width": 1.5, "height": 7, "angle": 0,
      "permeability": 1000 }
  ],
  "wires": [ { "id": "wire1", "x": 6, "y": 2, "radius": 0.2, "current": 500 } ],
  "probes": [ { "id": "probe1", "x": 0, "y": 0 } ],
  "display": { "lines": 30 }
}
```

- `kind` unterscheidet die beiden Arten von Dateien. Ohne `kind` ist es ein Trog. Alle Dateien des Trogs bleiben also gültig, und
  `version` steigt nicht.
- Fehlen dürfen alle Listen, `display`, `direction`, `angle` sowie `x` und `y` des Fensters.
- `lines` ist die ungefähre Zahl der Linien, siehe [Feldlinien von Magneten](#feldlinien-von-magneten).

**Ergebnis:**

```json
{
  "version": 1,
  "kind": "magnets",
  "fieldLines": [ { "potential": 120, "path": [[-5, 0], [-4.9, 0], [-4.8, 0], [-4.7, 0]] } ],
  "probes": [ { "id": "probe1", "strength": 84.2, "direction": 0 } ],
  "accuracy": { "mean": 1e-7, "max": 5e-6 }
}
```

- `path` läuft in Richtung des Felds, also außen von N nach S. `potential` ist $A$ in mT·cm.
- `strength` ist $|B|$ in mT, `direction` die Richtung in Grad von −180 bis 180. Ohne Feld, also im Supraleiter, ist sie `null`.
- `accuracy` ist der Unterschied im Feld in mT, sonst wie [beim Trog](#genauigkeit).

### Quellen

Magnete und Drähte bringen keine Unbekannten mit. Sie stehen als bekannter Beitrag auf der rechten Seite.

**Magnet.** Ein gleichmäßig magnetisierter Körper wirkt wie ein Strom, der an seiner Oberfläche entlangläuft. Seine Kanten sind
Randstücke, auf denen $u$ keine Rolle spielt und $q$ bekannt ist. Läuft die Kante so, dass die Luft links liegt, ist
$q\,ds=B_r\cdot d\zeta$, also der Anteil der Remanenz längs der Kante. In den [Ansatz](#randstücke) mit Legendre-Polynomen übersetzt:

$$q_k=(2k+1)\int_{-1}^{1}\operatorname{Re}\Big(\overline{B_r(\zeta)}\,\frac{d\zeta}{dx}\Big)P_k(x)\,dx$$

$S_k$ und die [Fernreihe](#weit-entfernte-randstücke) gelten damit unverändert. Das Integral berechnen 32 Gauß-Punkte. Bei geraden Kanten
bleibt nur $q_0$ übrig, und die Rechnung ist exakt. Kreise werden für diesen Zweck in vier Bögen geteilt.

- Gleichmäßig: $B_r$ ist überall gleich.
- Am Bogen entlang: $B_r(\zeta)=B_r\,R\,\frac{i\,(\zeta-c)}{|\zeta-c|^2}$ mit Mittelpunkt $c$ und Radius $R$ der Mittellinie. Dieses Feld hat
  keine Wirbel, deshalb fließt auch hier nur an der Oberfläche Strom.

**Draht.** Der Strom $I$ ist gleichmäßig über den Kreis mit Radius $R$ verteilt. Im Abstand $r$ von der Mitte ist

$$A=-\frac{\mu_0 I}{2\pi}\ln r\quad(r\ge R),\qquad A=-\frac{\mu_0 I}{2\pi}\Big[\ln R+\tfrac12\Big(\frac{r^2}{R^2}-1\Big)\Big]\quad(r<R)$$

Außen ist das die Welle $k=0$ eines [Kreises](#kreise) mit $q_0=\frac{\mu_0 I}{2\pi R}$.

### Rechengeometrie und Netz im Magnetfeld

| Objekt im Modell | In der Rechengeometrie |
|---|---|
| Fenster | Rand ohne Wirkung: Er wird weder vernetzt noch steht er im Gleichungssystem |
| Störkörper | Grenze Luft / Körper mit $\sigma=1/\mu_r$ |
| Störkörper mit $\mu_r=0$ | wie eine Messelektrode mit Ausdehnung |
| Magnet | geschlossener Zug aus Kanten mit bekanntem $q$. Innen und außen ist Luft |
| Draht | Kreis mit bekanntem $q_0$ |

- **Skaliert** wird mit der längeren Fensterseite. $A$ ändert sich dabei nicht, $B_r$ wird durch den Maßstab geteilt und das Feld damit malgenommen.
- **Netz:** wie beim Trog. Beim Teilen und bei der Zahl der Wellen zählt auch der Abstand zu Magneten und Drähten. Deren eigene Kanten
  werden nur geteilt, wenn ein Bogen länger als 45° ist.
- **Gleichungssystem:** Für jeden Punkt in der Luft kommt auf die rechte Seite $\sum S_k\,q_k$ über alle Magnetkanten und Drähte. Weil der äußere Rand
  fehlt, ist $A$ weit weg von allem null, solange sich die Ströme der Drähte aufheben. Ohne Störkörper gibt es keine
  Unbekannten.

### Feldlinien von Magneten

- Der Abstand der Linien ist $(A_{max}-A_{min})/n$ mit $n$ = `lines`, als Standard 30. Die Linien liegen bei ganzen Vielfachen davon.
- $A$ erreicht seinen größten und kleinsten Wert nur dort, wo Strom fließt, oder am Fensterrand. Gesucht wird deshalb nur in der Mitte der Drähte, an 9
  Stellen je Randstück der Magnete und an 100 Stellen des Fensterrands. So ändert sich der Abstand beim Ziehen ohne Sprünge.
- Gefunden werden sie wie [Äquipotentiallinien](#äquipotentiallinien). Magnetkanten zählen beim Verfeinern als Rand, weil die Linien dort knicken, der
  Fensterrand nicht.
- Jede Linie wird so gedreht, dass sie in Richtung von $B$ läuft: $A$ ist links von ihr größer.
- Ohne Magnete und Drähte gibt es keine Linien.

### Testfälle im Magnetfeld

| Testfall | Prüft | Sollwert |
|---|---|---|
| Draht neben rundem Eisen, $\mu_r$ = 5, 1000, 0,001 und 0, als Kreis und aus vier Bögen | Grenze Luft / Eisen, Supraleiter | exakte Lösung mit Spiegelströmen, auf $10^{-6}$ des größten Werts |
| Runder Magnet | Magnetkanten aus Bögen | innen $B_r/2$, außen Dipol, auf $10^{-8}$ von $B_r$ |
| Stabmagnet, gedreht | gerade Magnetkanten | geschlossene Formel aus zwei Stromblättern, auf $10^{-10}$ von $B_r$ |
| Hufeisenmagnet | Magnetisierung längs des Bogens | gleich der numerischen Integration über die Oberfläche |
| Draht mit 100 A | Einheiten | 2 mT in 1 cm, 1 mT in 2 cm Abstand, in der Mitte 0 |
| Magnet mit Eisenblock | Netz, Ecken | ändert sich mit feinerem Netz im Mittel um weniger als $10^{-7}$ der Remanenz |
| Alles doppelt so groß | Skalierung | Feld von Magneten gleich, Feld von Drähten halb so groß |
| $\mu_r=1$ | Störkörper wie Luft | Feld wie ohne ihn |
| Magnet zweimal halb so lang, aneinandergesetzt | Berührung | Feld wie bei einem Magneten |
| Alle Beispiele | Linien | verlaufen überall in Richtung von $B$, sind geschlossen oder enden am Fensterrand |

## Verbindung zum Browser

Der Browser verbindet sich per HTTP über TCP. Der Server nimmt nur Verbindungen vom eigenen
Rechner an (127.0.0.1).

| Anfrage | Antwort |
|---|---|
| `GET /` | die GUI als HTML-Seite |
| `GET /models` | die aktuellen Modelle beider Tabs: `{ "active": "trough", "trough": …, "magnets": … }`. `active` ist der zuletzt benutzte Tab |
| `GET /model.bem` | der aktuelle Trog als `.bem`-Datei |
| `POST /import` | mitgeschickte `.bem`-Datei als Modell oder Fehlermeldung mit Zeilennummer |
| `POST /solve` | Ergebnis zum mitgeschickten Modell, für [Trog](#ergebnis) oder [Magnetfeld](#dateiformat-im-magnetfeld) |

- Beim Bauen wird das TypeScript in JavaScript übersetzt und zusammen mit HTML und CSS in das
  Programm eingebettet. Ausgeliefert wird nur die eine ausführbare Datei. Die GUI greift nicht
  auf das Internet zu.
- Ein importiertes Modell und jedes gültige Modell aus `POST /solve` wird das aktuelle Modell seines Tabs. Nach
  dem Neuladen der Seite sind Aufbau und Tab deshalb noch da.
- Bei einem ungültigen Modell ist der HTTP-Status 422, bei unlesbarem JSON oder `.bem` 400. Der Inhalt ist
  dann `error` wie im [Ergebnis](#ergebnis).
- Gerechnet wird immer nur eine Anfrage zur Zeit, weitere warten.
- Der Server antwortet nur, wenn die Anfrage an `127.0.0.1` oder `localhost` gerichtet ist und von einer eigenen Seite kommt,
  sonst mit Status 403. Fremde Webseiten im selben Browser können ihn dadurch nicht benutzen.
- Anfragen sind höchstens 4 MB groß.

## GUI

So sieht sie aus: [hell](vorschau/gui.png), [dunkel](vorschau/gui-dunkel.png). Sie richtet sich nach der Einstellung des
Systems.

- Oben zwei Tabs, „Trough“ und „Magnets“. Jeder hat sein eigenes Modell, seine eigene Ansicht und seine eigenen Schritte zum Rückgängigmachen.
- Links die Vorschau des Trogs, rechts Knöpfe für neue Speiseelektroden, Messelektroden und Störkörper, die Eigenschaften des
  ausgewählten Objekts als Zahlenfelder, die Messwerte und die Einstellungen der Linien.
- Geschrieben in TypeScript, damit sie sich später leichter erweitern lässt. Kein Framework. esbuild fasst alles zu einer
  JavaScript-Datei zusammen, `tsc` prüft die Typen.
- Gezeichnet wird mit SVG. Jedes Objekt und jeder Griff ist ein eigenes Element.
- **Farben:** Äquipotentiallinien und Speiseelektroden haben je nach Spannung ein helles bis dunkles Blau, Feldlinien sind
  grau, Messelektroden orange. Störkörper sind umso dunkler, je besser sie leiten.

**Auswählen und Ziehen**

- Ein Klick wählt ein Objekt aus, ein Klick ins Wasser den Trog. Das ausgewählte Objekt zeigt seine Griffe.
- Ziehen am Objekt verschiebt es, Ziehen an einem Griff ändert Form und Größe. Das jeweils gegenüberliegende Ende bleibt
  stehen, beim Kreis und beim Bogen der Mittelpunkt.
- Beim rechteckigen Trog bleibt die Mitte stehen, damit alle Koordinaten ihre Bedeutung behalten. Elektroden am Rand behalten
  ihren Abstand von der Kantenmitte und werden gekürzt, wenn sie nicht mehr passen. Punktförmige Messelektroden auf der Wand
  bleiben auf der Wand.
- **Freie Formen**, auch der Trog: Ecken lassen sich ziehen, mit einem Doppelklick löschen und an den kleinen Punkten dazwischen
  einfügen. Wird dabei eine Trogkante geteilt, bleibt eine Randelektrode auf dem Teil, auf dem ihre Mitte liegt.
- Eine freie Elektrode, die beim Ziehen die Trogwand berührt, rastet dort als Randelektrode ein. Eine Randelektrode lässt sich
  um den ganzen Trog ziehen. Punktförmige Messelektroden bleiben Punkte und rasten auf der Wand ein.
- Jede Form lässt sich über ein Auswahlfeld in eine andere umwandeln, auch Rechteck und freie Form beim Trog.
- Ziehen im Wasser verschiebt die Ansicht, das Mausrad zoomt.
- Strg+Z und Strg+Umschalt+Z machen rückgängig und wiederholen, am Mac mit Cmd. Ein ganzer Zug mit der Maus ist ein Schritt.
  Entf löscht das ausgewählte Objekt.

**Rechnen und Anzeigen**

- Beim Ziehen wird bei jeder Änderung mit voller Genauigkeit gerechnet. Es ist immer nur eine Anfrage
  unterwegs. Danach wird der neueste Stand geschickt, Zwischenstände entfallen.
- Bei einem ungültigen Modell bleiben die letzten gültigen Linien blass stehen. Das betroffene Objekt
  wird markiert und die Meldung angezeigt. So lange ist kein `.bem`-Export möglich.
- Einstellbar sind der Abstand der Äquipotentiallinien und die Zahl der Feldlinien. Beide Arten lassen sich ausblenden.
- Angezeigt werden die Spannung jeder Elektrode, der Strom jeder Speiseelektrode und die Genauigkeit. Zeigt die Maus auf eine
  Äquipotentiallinie, erscheint deren Spannung.
- Das Modell lässt sich als JSON-Datei speichern und laden sowie als `.bem`-Datei exportieren und
  importieren. Nach dem Laden passt sich die Ansicht an die Größe des Trogs an. Eine JSON-Datei mit einem ungültigen Aufbau,
  z. B. mit Überlappungen, wird geladen und lässt sich dann korrigieren.
  Mehrere kurz nacheinander geöffnete Dateien werden der Reihe nach geladen, es gilt die letzte.

**Tab „Magnets“**

- Bedient wird er wie der Trog: auswählen, ziehen, Griffe, Zahlenfelder, Zoom, Rückgängig. Knöpfe gibt es für Magnet, Eisen, Draht und
  Sonde. Ein Klick ins Leere wählt das Fenster aus, dessen Größe sich wie die des Trogs ändern lässt.
- Magnete sind auf der Seite von N rot und auf der von S grün und tragen beide Buchstaben. Runde Magnete und freie Formen haben einen
  Griff für die Richtung. Eine andere Form lässt die Pole, wo sie sind. Eisen ist grau, umso dunkler, je größer $\mu_r$ ist.
- Drähte zeigen einen Punkt, wenn der Strom zum Betrachter fließt, sonst ein Kreuz. An Sonden zeigt ein Pfeil die Richtung des Felds.
  Beim Ziehen bleiben sie im Fenster.
- Feldlinien tragen Pfeile in Richtung des Felds. Wo Linien dicht liegen, trägt nur ein Teil von ihnen Pfeile. Einstellbar ist die
  ungefähre Zahl der Linien. Sie liegen unter den Körpern und scheinen durch, damit die Farben der Pole sichtbar bleiben.
- Neue Magnete haben 1,2 T, neues Eisen $\mu_r=1000$ und neue Drähte 500 A.
- Eine geöffnete Datei wechselt in den Tab, zu dem sie gehört. `.bem` gibt es nur beim Trog.

**Aufbau des Codes, damit die GUI erweiterbar bleibt**

- Was nur zu einem Tab gehört, liegt in `trough/` und `magnets/`: Änderungen am Modell, Zeichnung und Eigenschaften. Maus, Ansicht,
  Rückgängig, Formen und Bausteine von Zeichnung (`canvas`) und Feldern (`fields`) nutzen beide gemeinsam. Was ein Tab dafür über sein
  Modell wissen muss, steht in `kind`.
- Modell und Ergebnis sind als TypeScript-Typen an einer einzigen Stelle beschrieben.
- Jede Bedienung (Maus oder Zahlenfeld) ändert nur das Modell. Zeichnung und neue Rechnung folgen
  daraus. Rückgängig machen heißt, ein früheres Modell wieder einzusetzen.
- Auswahl, Zoom und laufendes Ziehen gehören zur Ansicht und werden nicht gespeichert.
- Modellkoordinaten und Bildschirmpunkte werden an genau einer Stelle umgerechnet.
- Jede Form (Kreis, Stab, Bogen …) ist ein eigenes Modul mit Zeichnung, Griffen und
  Eingabefeldern. Eine neue Form ist ein neues Modul, der Rest bleibt unverändert.
- Das JSON-Format ist in C++ und in TypeScript beschrieben. Damit beides zusammenpasst, lesen die
  Tests beider Seiten dieselben Beispieldateien. Ein weiterer Test schickt alles, was die Bedienung erzeugen kann, an das
  echte Programm.
- Die Bedienung selbst wird in Chrome ohne sichtbares Fenster getestet, mit Maus, Tastatur und Dateien. Ohne Chrome entfällt
  dieser Test.

## Bauen und Veröffentlichen

### Fertige Programme

| System | Datei | Läuft ab |
|---|---|---|
| Linux, x86-64 | `thbem-<version>-linux-x86_64.tar.gz` | glibc 2.35, z. B. Ubuntu 22.04 |
| macOS, Apple- und Intel-Prozessor in einer Datei | `thbem-<version>-macos-universal.zip` | macOS 13.3 |
| Windows, x86-64 | `thbem-<version>-windows-x86_64.zip` | Windows 10 |

- Jedes Archiv enthält das Programm, eine kurze Anleitung, Beispiele, die Lizenz und die Lizenztexte der
  Bibliotheken. Es muss nichts installiert werden: OpenBLAS und die Laufzeitbibliothek von C++ sind
  eingebaut, bei macOS gehören beide zum System.
- Dazu kommt `SHA256SUMS.txt` mit den Prüfsummen.
- Die Programme sind zunächst nicht signiert. macOS blockiert den Download deshalb beim ersten Start, und Windows zeigt eine
  Warnung. Die Anleitung erklärt den Ausweg, bei macOS `xattr -d com.apple.quarantine thbem`.

### Versionen

Die Versionsnummer folgt [Semantic Versioning 2.0.0](https://semver.org/lang/de/): `MAJOR.MINOR.PATCH`. Die erste Version ist
0.5.0.

| Stelle | Steigt bei | Beispiel |
|---|---|---|
| MAJOR | Änderungen, durch die Vorhandenes nicht mehr funktioniert | Option umbenannt, JSON-Dateien älterer Versionen nicht mehr lesbar |
| MINOR | neuen Funktionen, alles Bisherige funktioniert weiter | neue Form, neue Option |
| PATCH | Fehlerbehebungen ohne neue Funktion | falsche Linie, Absturz |

- Als Schnittstelle zählt, worauf sich andere verlassen: Kommandozeile, JSON-Format von Modell und Ergebnis und die Dateien
  `.bem` und `.dat`. Aussehen der GUI, Anfragen zwischen Browser und Programm und der Quellcode gehören nicht dazu.
- **Solange MAJOR 0 ist**, darf auch eine neue MINOR-Version Vorhandenes ändern. Mit 1.0.0 gilt die Schnittstelle als stabil.
- `version` im [JSON-Format](#dateiformat) ist eine eigene Nummer. Sie steigt nur, wenn sich das Format unverträglich ändert.
- **Der Git-Tag bestimmt die Version**, z. B. `0.5.0`, ohne `v` davor. Vorabversionen heißen z. B. `0.5.0-rc.1`. Ein Tag wird
  danach nicht mehr geändert, eine Korrektur ist eine neue Version.
- Im Quellcode steht keine Versionsnummer, die man pflegen muss. Alles, was nicht aus einem Tag entsteht, also auch jeder
  lokale Bau, heißt `0.0.0-dev`. Das ist nach Semver kleiner als jede echte Version. Der Release-Ablauf übergibt den Tag
  beim Bauen mit `-D THBEM_VERSION=0.5.0`.
- `thbem --version` gibt die Version aus.

### Bauen

- CMake auf allen Systemen, mit je einer Voreinstellung in `CMakePresets.json`:
  `cmake --preset linux`, `macos` oder `windows`.
- CMake lädt die Bibliotheken selbst, jeweils in fester Version und mit Prüfsumme:
  cxxopts 3.3.1, cpp-httplib 0.72.0, nlohmann/json 3.12.0, OpenBLAS 0.3.34.
- Die GUI wird vorher mit Node.js übersetzt und in das Programm eingebettet. `package-lock.json` hält die Versionen fest. Für die Tests der
  GUI ist Node.js 24 nötig, weil es TypeScript direkt ausführt.
- Die Tests brauchen keine Bibliothek, `tests/check.hpp` enthält das Nötige.

| System | Compiler | LAPACK |
|---|---|---|
| Linux | GCC, im Container `ubuntu:22.04`, damit das Programm auch auf älteren Systemen läuft | OpenBLAS, fest eingebaut |
| macOS | Apple Clang, für beide Prozessorarten zugleich | Accelerate |
| Windows | `clang-cl`, das mit Visual Studio kommt. MSVC kann die schnellen Teile von OpenBLAS nicht übersetzen | OpenBLAS, fest eingebaut |

- **OpenBLAS** wird als eigenes Projekt (`ExternalProject`) und ohne Fortran-Compiler gebaut (`C_LAPACK`, `NOFORTRAN`) und nur für `double`.
  `DYNAMIC_ARCH` ist eingeschaltet. Sonst liefe das Programm nur auf Prozessoren wie dem des Baurechners.
  Dazu gehört das feste Bauziel `TARGET=PRESCOTT`. Ohne es bekommen auch die Rechenkerne für ältere Prozessoren
  AVX-512-Befehle, sobald der Baurechner AVX-512 hat, und das Programm bricht zum Beispiel auf vielen Ryzen ab.
- OpenBLAS 0.3.34 enthält unter Windows einen Fehler: Der Rechenkern für Prozessoren mit AVX-512 schreibt ab
  etwa 700 Unbekannten über seine Puffer hinaus. thBem stürzt dann ab oder rechnet falsch
  ([Fehler 6232](https://github.com/OpenMathLib/OpenBLAS/issues/6232)). `cmake/patch_openblas.cmake` baut die
  Korrektur von OpenBLAS vor dem Übersetzen ein. Ab der nächsten Version entfällt das Skript, bis dahin bricht
  es ab, wenn die Datei nicht mehr passt. AVX-512 abzuschalten hilft nicht, denn das führt in 0.3.34 zu
  einem anderen Absturz ([Fehler 6013](https://github.com/OpenMathLib/OpenBLAS/issues/6013)).
  Der Test `linear_solver` löst deshalb auch ein System mit 1600 Unbekannten.
- **Optimierung:** `-O3` und `-fcx-limited-range`, wie im Probeprogramm gemessen. `-ffast-math` bleibt aus, weil
  die Formeln das Vorzeichen der Null und `nan` brauchen.
- **Zeilenenden:** `.gitattributes` legt für alle Textdateien LF fest. Git würde sie unter Windows sonst umwandeln. `.bem`-Dateien
  wären dann für andere Programme unlesbar.
- **Packen:** `cmake --build --preset <system> --target package` legt das Archiv in `build/<system>/package` ab.
  `package/test.mjs` prüft es.

### GitHub Actions

| Ablauf | Startet bei | Tut |
|---|---|---|
| `build.yml` | jedem Push auf einen Branch und Pull Request | baut, testet und packt auf allen drei Systemen. Die Archive hängen am Lauf |
| `release.yml` | einem Tag wie `0.5.0` oder `0.6.0-rc.1` | ruft `build.yml` mit dieser Version auf und legt mit den drei Archiven und `SHA256SUMS.txt` ein GitHub-Release an |

Eine neue Version entsteht also mit `git tag 0.5.0` und `git push origin 0.5.0`.

- **Tests** auf jedem System: alle Module, alle [Testfälle](#testfälle) mit derselben erlaubten Abweichung und die
  Typprüfung der GUI. Zeiten werden nur ausgegeben, denn die Rechner von GitHub sind verschieden schnell.
- **Das gepackte Archiv wird ebenfalls getestet:** auspacken, `--version`, Startaufbau rechnen (15 V in der Mitte),
  Port öffnen und die GUI abrufen.
- Ist der Tag keine gültige Version nach Semver, bricht `release.yml` ab.
- Schlägt ein System fehl, entsteht kein Release.
- Das Release wird als Entwurf angelegt und von Hand veröffentlicht. Wer stattdessen auf GitHub ein Release mit einem neuen Tag
  anlegt, stößt denselben Ablauf an. Die Archive kommen dann in dieses Release.
- Tags mit Vorabversion, z. B. `0.6.0-rc.1`, werden als Vorabversion gekennzeichnet.

## Nicht vorgesehen

- Spannungen, die sich entlang einer Elektrode ändern, und vorgegebene Ströme
- Störkörper in anderen Störkörpern und der Raum außerhalb des Trogs
- Im Magnetfeld: Sättigung von Eisen, Körper mit endlicher Länge (3D), Kräfte, Wechselfelder und Wirbelströme

**Spätere Möglichkeiten**

- Programme für Linux und Windows auf ARM. GitHub bietet dafür Rechner an.
- Signierte Programme. Für macOS ist ein kostenpflichtiges Entwicklerkonto bei Apple nötig.
- Beim rechteckigen Trog lassen sich die isolierten Wände in die Grundlösung einbauen (Greensche Funktion des Rechtecks).
  Dann brauchen nur noch Elektroden und Störkörper Unbekannte. Das lohnt sich erst, wenn das Lösen spürbar Zeit kostet.

## Reihenfolge

Stand 29.12.2026: Die Schritte 1 bis 5 und 7 sind umgesetzt. GitHub baut und testet das Programm unter Linux, macOS und Windows.

1. Gerüst, lokal auf dem Mac: Ordner, CMake und Tests. Das erste Programm löst nur ein kleines Gleichungssystem mit
   `dgesv`.
2. Rechenkern Modul für Modul mit Tests, Kommandozeile, `.bem`-Export und Testfälle
3. Webserver und Anzeige ohne Bedienung, `.bem`-Import
4. Trog und Elektroden ziehen, zuerst das Rechteck, dann freie Trogformen
5. Weitere Formen, Störkörper, Messelektroden und Feldlinien
6. Bei Bedarf ein eigenes Programmfenster, das dieselbe Seite anzeigt (Webview)
7. Zweiter Tab für das [Magnetfeld](#magnetfeld)

## Messwerte und Begründungen

Gemessen vor der Umsetzung mit einem Probeprogramm auf einem Apple M4 Max, 30 V Gesamtspannung, $p=10$. thBem braucht genau
so viele Unbekannte und ist gleich schnell (2,4 bis 11,3 ms) und gleich genau (im Mittel 0,00000003 bis 0,0000004 V, größter
Fehler 0,000016 V).

| Aufbau | Unbekannte | Fehler im Mittel | größter Fehler | Aufbauen und Lösen | alles zusammen |
|---|---|---|---|---|---|
| Randelektroden, 4 breit | 100 | 0,0000001 V | 0,000005 V | 0,2 ms | 3,9 ms |
| Messstab | 381 | 0,00000005 V | 0,000002 V | 1,3 ms | 7,4 ms |
| Block, Leitfähigkeit 8 | 240 | 0,0000002 V | 0,000005 V | 0,5 ms | 8,7 ms |
| Bogenelektrode | 470 | 0,0000001 V | 0,000004 V | 1,6 ms | 8,8 ms |
| 4 Elektroden und 3 Störkörper | 592 | 0,00000004 V | 0,000008 V | 2,4 ms | 11,3 ms |

„Alles zusammen“ enthält auch Äquipotentiallinien, Feldlinien und die Genauigkeit. Das ganze Programm brauchte 7 bis 11 MB
Arbeitsspeicher. Der Fehler ist an rund 6000 Punkten gegen eine feinere Rechnung bestimmt.

| Festlegung | Grund |
|---|---|
| $p=10$ | $p=6$ ergibt rund 0,00001 bis 0,00005 V mittleren Fehler, $p=8$ rund 0,000001 V, $p=12$ rund 0,00000001 V. Mehr Genauigkeit nützt nichts, weniger spart kaum Zeit |
| Eckexponent $\beta$ | Ohne ihn, nur mit immer kleineren Randstücken zur Ecke hin, blieben selbst bei 900 Unbekannten 0,000002 V Fehler |
| Fast gerade Ecken mit $\beta=1$ | Halbiert bei Vielecken mit vielen Ecken etwa die Unbekannten. Mittlerer Fehler rund 0,000001 V |
| Kreise exakt | Ein 24-Eck verfälscht die Spannung im Mittel um 0,012 V, ein 96-Eck um 0,0008 V |
| Mindestabstand 1/500 | Ein Messstab in diesem Abstand über einer Elektrode braucht schon 2400 Unbekannte und rund 50 ms |
| Mindestradius | Der Radius wirkt stark: Im Abstand 0,5 von einer 30-V-Elektrode im Trog 10 × 6 sind es 29,1 V bei Radius 0,4, 22,1 V bei 0,01 und 20,5 V bei 0,001 |
| LAPACK statt eigener LU-Zerlegung | 640 Unbekannte: 1 ms statt 3 ms (blockweise, parallel) oder 15 ms (einfach) |
| OpenBLAS mit 4 Threads | 600 Unbekannte: 3,2 ms mit 1 Thread, 1,1 ms mit 4, bis zu 27 ms mit 14. Accelerate: 1,0 ms |
| Randelektroden ohne Dicke, im Export als dünner Streifen | Die Dicke spielt kaum eine Rolle: 13,902, 13,906 und 13,909 V bei 0,1, 0,05 und 0,02, exakt 13,911 V |

**Geprüft**

- Die Formeln für Randstücke, Kreise, Feld und Fernreihe stimmen mit numerischer Integration überein. Von 11 absichtlich
  eingebauten Fehlern haben die Tests 10 gemeldet, der letzte ändert das Ergebnis praktisch nicht.
- 2189 zufällig erzeugte Aufbauten: kein Absturz, die angezeigte Genauigkeit war immer schlechter als der wirkliche Fehler.
  3 von rund 86 000 Linienenden blieben offen, 1 von rund 47 000 Feldlinien endete an einer Wand. Die längste Rechnung dauerte
  187 ms bei 3200 Unbekannten. Bei beliebigen Vielecken kann der mittlere Fehler etwa 0,00001 V erreichen.
- HBem (mit behobenen Fehlern) liest die exportierten Dateien von zehn Beispielaufbauten. Die Spannungen unterscheiden sich im Mittel um 0,00003 bis
  0,006 V, mit ausgedehnten Messelektroden an der Wand um bis zu 0,05 V. Diese schreibt der Export als Streifen, und HBem
  rechnet an den Enden von Elektroden ungenauer.
- Beim Ziehen in der GUI vergehen etwa 33 ms von der Mausbewegung bis zum fertigen Bild, gemessen mit 6 Elektroden und
  2 Störkörpern.
- Das gemeinsame Programm für beide Mac-Prozessoren ist gebaut und getestet.
- Alle Tests laufen unter Linux, macOS und Windows. Nur die Tests in Chrome laufen unter Linux nicht mit, weil der Container keinen Browser hat.
- Ein Windows-Programm, das auf einem Prozessor mit AVX-512 gebaut wurde, lief auf 18 Rechnern mit fünf verschiedenen Prozessoren von AMD
  und Intel fehlerfrei, darunter einer ohne AVX-512 (Zen 3). Ohne die Korrektur stürzte es auf allen drei getesteten Rechnern
  mit AVX-512 ab.

**Noch ungeprüft** ist die GUI in anderen Browsern als Chrome und unter Linux.
