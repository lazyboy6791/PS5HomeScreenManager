<div align="center">

<img src="../assets/banner.png" alt="Home Screen Manager">

---

🇩🇪 **Deutsch** · 🇬🇧 [English](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/README.md) · 🇪🇸 [Español](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_ES.md) ·  🇫🇷 [Français](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_FR.md) · 🇮🇹 [Italiano](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_IT.md) · 🇧🇷 [Português](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_PT.md) · 🇹🇷 [Türkçe](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_TR.md)

---

**Es macht einfach alles auf deinem PS5-Startbildschirm.**<br>
Ordner erstellen; eigene Schriften, Themes, Musik, Profilbilder, Kachelsymbole,<br>Stand- und Live-Hintergründe; jede Kachel neu anordnen, umbenennen und ausblenden und noch viel mehr...

![Platform Playstation 5](https://img.shields.io/badge/Platform-PlayStation%205-003791?style=flat&amp;logo=playstation)
![Tested on FW 13.60](https://img.shields.io/badge/tested-FW%2013.60-2ea44f)
![Version 2.6](https://img.shields.io/badge/version-2.6-7a4bf2)
![License GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-555)

</div>

---

<div align="center">
<details>
<summary><b>📸 Klicken für ein paar Screenshots 📸</b></summary>
<br>
<div align="left">
<b>Ordner-Layout „Raster 2x2“</b>
<img src="../assets/screenshot004.png" alt="Ordner-Layout Raster 2x2">
<br>
<b>Ordner-Layout „Raster 3x3“</b>
<img src="../assets/screenshot005.png" alt="Ordner-Layout Raster 3x3">
<br>
<b>Ordner-Layout „Hervorgehoben“</b>
<img src="../assets/screenshot002.png" alt="Ordner-Layout Hervorgehoben">
<br>
<b>Ordner-Layout „Stapel“</b>
<img src="../assets/screenshot003.png" alt="Ordner-Layout Stapel">
<br>
<b>Symbol-Ansicht im geöffneten Ordner</b>
<img src="../assets/screenshot006.png" alt="Symbol-Ansicht im geöffneten Ordner">
<br>
<b>Kompakt-Ansicht im geöffneten Ordner</b>
<img src="../assets/screenshot007.png" alt="Kompakt-Ansicht im geöffneten Ordner">
<br>
<b>Listen-Ansicht im geöffneten Ordner</b>
<img src="../assets/screenshot008.png" alt="Listen-Ansicht im geöffneten Ordner">
<br>
<b>Die Kacheln PS Store, PS+ und Willkommen-Hub öffnen, was du willst</b>
<img src="../assets/screenshot001.png" alt="Die Kacheln PS Store, PS+ und Willkommen-Hub öffnen, was du willst">
<br>
</details>
</div>
</div>

---

> [!IMPORTANT]
> Deine Änderungen am Startbildschirm bleiben auch dann bestehen, wenn die PS5 nicht gejailbreakt ist. Home Screen Manager schreibt sie in die eigene Datenbank der Konsole, daher überstehen sie Neustarts. Manche Funktionen, wie das Öffnen von Ordnern, funktionieren nur, wenn Home Screen Manager nach dem Jailbreak geladen ist – über Autoload, einen Payload Manager oder die Kachel im Tab Medien. Mehr dazu in der [Installationsanleitung](#installation-guide). Am besten öffnest du das HSM-Menü von einem PC oder Handy im selben Netzwerk wie die PS5 unter `http://<PS5-IP>:9797`.

<a name="home-screen-manager-features"></a>
## Funktionen von Home Screen Manager

**ES WIRD NIE ETWAS GELÖSCHT! VON ALLEM WIRD EINE SICHERUNG ANGELEGT! JEDE ÄNDERUNG KANN RÜCKGÄNGIG GEMACHT WERDEN!**

   - **[Installationsanleitung](#requirements)**
   - **[Eigene Ordner erstellen](#folders)**
   - **Jede Kachel umbenennen**
   - **Jede Kachel ausblenden**
   - **[Kacheln und Ordner neu anordnen](#rearrange-tiles-and-folders)**
   - **Kacheln zwischen den Tabs verschieben**
   - **Eigene Symbole für jede Kachel und jeden Ordner**
   - **Jedes Spiel und jede App aus dem Menü starten, vom PC oder Handy aus**
   - **[Eigene Kacheln für PS Store, PS+ und Willkommen-Hub](#ps-store-ps-and-welcome-hub-tiles)**
   - **[Eigene Hintergründe für jede Kachel und jeden Ordner](#wallpapers)**
   - **[Animierte Hintergründe](#animated-backgrounds)**
   - **[Eigenes Profilbild (Avatar)](#profile-pictures)**
   - **[Eigene Startbildschirm-Musik](#home-screen-music)**
   - **[Eigene Systemschrift](#system-font)**
   - **[Spielnamen bereinigen](#clean-up-game-names)**
   - **[Stiller Autoload](#start-up-options)**
   - **[Alle deine Anpassungen exportieren und importieren](#export--import)**
   - **[PlayStation 5 App](#playstation-5-app)**
   - **Heller und dunkler Modus**
   - **Menü in 7 Sprachen**


<a name="requirements"></a>
## Voraussetzungen

- Eine gejailbreakte PS5 (getestet mit Firmware **13.60**)
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) und/oder [ShadowMount+](https://github.com/drakmor/ShadowMountPlus)
- `HomeScreenManager.elf` und/oder **PPSA979797.zip** von der [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases)-Seite, aus dem [Prospero Store](https://prosperostore.net/app/PPSA97979/), von [Brewology](https://store.brewology.com/ps5/home-screen-manager/) oder aus dem [Recomp Store](https://recompstore.com/game/SUB8268)


<a name="installation-guide"></a>
## Installationsanleitung

Es gibt 2 Wege, Home Screen Manager zu installieren. Am besten nutzt du beide, musst sie dann aber auch getrennt aktualisieren.

**Weg 1:** Starte den [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) auf der PlayStation 5 und füge die neueste `HomeScreenManager.elf` von der [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases)-Seite auf eine dieser Arten hinzu:
   - **Im Payload Manager:** Gehe zu **Settings > Multiple Payload Sources > Manage Sources**, füge [diese URL](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/payloads.json) hinzu und lade sie von dort herunter. Bei diesem Weg werden auch Updates gefunden.
   - **Handy oder PC:** Öffne im selben Netzwerk wie die PS5 `http://<PS5-IP>:8084`, gehe zu **Get Payloads > Upload ELF Payload** und wähle die Datei auf deinem Gerät.
   - **USB-Laufwerk:** Kopiere die Datei in die oberste Ebene eines exFAT- oder FAT32-Laufwerks, gehe im Payload Manager zu **Settings > Scan USB Payloads** und dann zu **Get Payloads > USB Storage > Copy to Internal**.
   - **FTP oder Dateimanager:** Kopiere die Datei von deinem Gerät nach `/data/pldmgr/payloads/`.
   - Starte **HomeScreenManager** aus dem Payload Manager.
   - Das Menü öffnet sich im Browser der PS5 und ist auch von einem PC oder Handy im selben Netzwerk wie die PS5 unter `http://<PS5-IP>:9797` erreichbar.
>  [!Note]
> Füge HSM dem Autoloader des Payload Managers hinzu, damit seine Funktionen immer verfügbar sind.
> - Gehe im Payload Manager zu **Autoload > Add Item to Sequence** und wähle **HomeScreenManager**.
> - Öffne in Home Screen Manager die **Startoptionen** und wähle **Still beim Start über Autoload**.
> - Ab dann startet HSM still im Hintergrund. Das Menü ist weiterhin von einem PC oder Handy im selben Netzwerk wie die PS5 unter `http://<PS5-IP>:9797` erreichbar, und das Menü im Browser der PS5 erreichst du, indem du HSM erneut über den Payload Manager oder die **Kachel im Tab Medien** startest, wie in **Weg 2** beschrieben.

**Weg 2:** Eine Kachel im Tab Medien der PS5 installieren
   - Lade die neueste **PPSA97979.zip** von der [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases)-Seite, aus dem [Prospero Store](https://prosperostore.net/app/PPSA97979/), von [Brewology](https://store.brewology.com/ps5/home-screen-manager/) oder aus dem [Recomp Store](https://recompstore.com/game/SUB8268) herunter
   - Kopiere den entpackten **Ordner PPSA97979** per **FTP oder Dateimanager** nach `/data/homebrew/` auf deiner PS5.
   - Danach erkennt [ShadowMount+](https://github.com/drakmor/ShadowMountPlus) ihn und **installiert eine Kachel im Tab Medien**
   - Klicke auf die Kachel und Home Screen Manager wird geladen
   - Das Menü öffnet sich im Browser der PS5 und ist auch von einem PC oder Handy im selben Netzwerk wie die PS5 unter `http://<PS5-IP>:9797` erreichbar.
>  [!IMPORTANT]
> Wenn du nur Weg 2 nutzt, musst du HSM nach dem Jailbreak immer von Hand starten, um seine Funktionen zu nutzen.

<a name="getting-started"></a>
## Erste Schritte

| Um... | Mach das |
|---|---|
| eine Kachel auszublenden | Suche sie mit dem Suchfeld oder den Tab-Filtern und drücke **Ausblenden**. **Zeigen** holt sie zurück. |
| einen Ordner zu erstellen | Drücke **Neuen Ordner erstellen**, gib einen Namen ein, wähle Tab und Farbe, tippe die Spiele an und drücke **Ordner speichern**. |
| eine Kachel umzubenennen oder ihr Bild oder ihren Hintergrund zu ändern | Drücke **Bearbeiten** daneben. |
| ein Spiel oder eine App zu starten | Drücke **Öffnen**. Das geht auch bei ausgeblendeten. |
| deine Änderungen zu sehen | Ausblenden und Ordner erscheinen, nachdem du ein beliebiges Spiel geöffnet und geschlossen oder neu gestartet hast. Namen, Bilder und Hintergründe erscheinen nach **Startbildschirm jetzt aktualisieren**. |

<a name="the-menu"></a>
## Das Menü

1. **Ordner und Kacheln**
2. **Ordner- und Kacheloptionen**
3. **Kacheln für PS Store, PS+ und Willkommen-Hub**
4. **Hintergründe**
5. **Animierte Hintergründe**
6. **Profilbilder**
7. **Startbildschirm-Musik**
8. **Systemschrift**
9. **Spielnamen bereinigen**
10. **Startoptionen**
11. **Update-Einstellungen**
12. **Export & Import**
13. **Erweiterte Einstellungen**

Die Liste **Sprache** oben, unter der Schaltfläche Heller Modus, zeigt das Menü, die Ordnerseiten und die Benachrichtigungen auf der Konsole auf Englisch, Deutsch, Französisch, Spanisch, Portugiesisch, Italienisch oder Türkisch. **Wie die Konsole** (die Vorgabe) folgt der Sprache, auf die die PS5 eingestellt ist; eine Sprache ohne Liste zeigt Englisch. Das Log bleibt auf Englisch.

<a name="folders"></a>
## Ordner

Ein Ordner ist eine Kachel im Tab **Spiele** oder **Medien**. Wenn du ihn auswählst, öffnet sich eine Seite, die wie die Spielebibliothek aussieht: Wähle ein Spiel und es startet.

- Spiele in einem Ordner werden auf dem Startbildschirm ausgeblendet. Ein Spiel kann in mehr als einem Ordner sein und bleibt ausgeblendet, solange es in einem davon ist. Nimmst du es aus seinem letzten Ordner, kommt es zurück, außer du hattest es vorher ausgeblendet.
- Gib dem Ordner eine Farbe (**PS5-Stil** ist eine stehende Mischung der Farben des Markierungsrings der PS5) oder wähle das karierte Feld für **keine Farbe** (durchsichtig).
- Verwende die Spiele als Ordnerbild (fünf Stile: Raster 2×2, Raster 3×3, Stapel, Hervorgehoben, Einzeln) oder wähle dein eigenes Bild und deinen eigenen Hintergrund. Jedes Bild, das du wählst, öffnet zuerst ein Fenster zum Zuschneiden und Zoomen.
- **Zufällige Spiele auf dem Ordner-Cover zeigen**, **Zufällige Farbe** und **Zufälliges Layout** (im Ordner-Editor, für das automatische Bild; jedes einzeln ankreuzbar) ändern das Cover ab und zu: andere Spiele des Ordners, eine andere der zwölf einfachen Farben, ein anderes Layout (Raster 2×2, Raster 3×3, Stapel oder Hervorgehoben; nicht Einzeln). Sie wechseln, wenn der Ordner geöffnet wird und wenn ein Spiel startet, höchstens so oft, wie **Wechseln alle** es erlaubt (**Standard**: jedes Mal, oder 5 bis 120 Minuten). Jedes Spiel und jede Farbe kommt einmal dran, bevor eines wiederkommt, und die Farbe und das Layout, die du gewählt hast, bleiben gespeichert, wenn du die Häkchen wieder entfernst. Das neue Cover erscheint, wenn der Startbildschirm neu gezeichnet wird, zum Beispiel wenn du aus einem Spiel zurückkommst. Mit einem eigenen Bild sind alle drei abgewählt und ausgegraut. Ein Spiel, das nicht mehr installiert ist, verschwindet von selbst vom Cover (beim Start von Home Screen Manager und beim Öffnen des Ordners), egal ob zufällig oder nicht.
- Web-Apps wie der Payload Manager können auch in Ordner. Wenn du eine auswählst, öffnet sich ihre Seite.
- Läuft gerade ein anderes Spiel, fragt die Ordnerseite, bevor sie es schließt.
- Das Steuerkreuz funktioniert auf der Ordnerseite. Beim Öffnen eines Ordners ist das erste Spiel markiert, das Steuerkreuz bewegt die Markierung und X startet das markierte Spiel. Wenn du den Zeiger bewegst, übernimmt wieder der Zeiger.
- Die Ordnerseite zeigt oben das Bild und den Namen des Ordners, eine Zeile mit der Anzahl, der Schaltfläche **Sortieren nach** und dem Menü **Ansicht** (**Symbole** mit den Bildern, **Kompakt** mit Bild und Titel in einer Zeile oder **Liste** nur mit den Titeln) und daneben ein Menü für **Kacheln pro Reihe** (Symbole, 5 bis 10, Vorgabe 6) oder **Spalten** (Kompakt und Liste, 1 bis 3, Vorgabe 1); deine Auswahl wird gemerkt. Unter den Spielen steht der Link **Diesen Ordner in Home Screen Manager bearbeiten**. Jedes davon lässt sich in den **Ordneroptionen** ausschalten. **Markierungsfarbe** in der Zeile mit **Sortieren nach** auf der Ordnerseite legt die Farbe der Markierung um das ausgewählte Spiel fest: **PS5-Stil** (die Vorgabe, der umlaufende Ring, den die Spielebibliothek der PS5 selbst verwendet), Weiß, Gold, PlayStation-Blau oder eine der Ordnerfarben.
- **Sortieren nach** ist ein Ausklappmenü: Name, Zuletzt verwendet oder Installationsdatum, jeweils ↑ oder ↓, oder **Eigene**, die Reihenfolge aus dem Ordner-Editor (der Editor zeigt die Spiele des Ordners zuerst, mit ▲▼ zum Verschieben). Sortieren nach, Ansicht, Kacheln pro Reihe / Spalten und Markierungsfarbe werden für jeden Ordner einzeln auf der Konsole gespeichert, sind also auf der PS5 und auf dem Handy gleich, und Sicherungen behalten sie. **Standard**, die erste Wahl in jedem Menü, kehrt zu den Standard-Ordnereinstellungen zurück. Verschiebst du im Editor Spiele mit ▲▼, steht der Ordner nach dem Speichern auf **Eigene**. **Diese Farbe auch als Hintergrundfarbe in diesem Ordner verwenden** (unter der Farbe im Ordner-Editor, nicht bei PS5-Stil oder ohne Farbe) gibt dem geöffneten Ordner einen Hintergrund in der Ordnerfarbe, im dunklen und im hellen Modus.
- Ein Ordner bleibt in dem Tab, in dem er erstellt wurde. Der Tab wird beim Erstellen gewählt; die Bearbeitungsseite hat keine Tab-Auswahl. Für einen Ordner im anderen Tab erstelle dort einen neuen.
- Eine Kachel hinzuzufügen läuft über das Installationsprogramm der Konsole. Das dauert meist etwa 10 Sekunden, auf neuerer Firmware aber bis zu etwa 100 Sekunden. Der Ordner-Editor weist über seinen Schaltflächen darauf hin, das Menü zeigt **Ordner wird erstellt…** und wartet, und Home Screen Manager antwortet währenddessen weiter. Während der Installation bringt die Konsole die in Ordnern ausgeblendeten Spiele zurück; Home Screen Manager blendet jedes sofort wieder aus. Der neue oder geänderte Ordner erscheint ohne Neustart des Startbildschirms. Einen Ordner ohne Änderung zu speichern tut nichts und meldet **Es wurde nichts geändert**.
- Einen bestehenden Ordner zu bearbeiten (Name, Farbe, Spiele, Bild) wird, wann immer möglich, direkt in die Startbildschirm-Datenbank geschrieben, das dauert Sekunden. Einen Ordner zu erstellen, seinen Hintergrund zu ändern oder ein Ordner, dessen Kachel sich so nicht aktualisieren lässt, läuft über das Installationsprogramm.

<a name="wallpapers"></a>
## Hintergründe

Öffne **Hintergründe**, um vielen Spielen auf einmal denselben Hintergrund zu geben. Es zeigt zuerst, was es tun wird, legt eine Kopie der Startbildschirm-Datenbank an (`app.db.before-bulk`), bevor es etwas schreibt, und startet den Startbildschirm am Ende von selbst neu, mit einer Meldung und einem Zähler, solange es läuft.

Wähle ein Bild (von einem USB-Laufwerk, deinem Handy oder PC oder aus dem Bilderordner). Home Screen Manager schneidet es von der Mitte aus auf 16:9 zu, zeigt das Ergebnis mit Hinweisen, wenn es klein oder nicht 16:9 ist, und listet jedes Spiel mit einem Kästchen und den Schaltflächen **Alle auswählen** / **Keine auswählen**. Die Liste ist da, sobald du den Bereich öffnest, und anfangs ist nichts angehakt. Apps, Ordner und Systemkacheln, die einen Hintergrund haben können, stehen auch darin. Spiele ohne Hintergrund-Eintrag in der Datenbank können keinen bekommen und werden übersprungen, Ordner sind nicht dabei. **Hintergründe überschreiben, die ich schon gesetzt habe** ist anfangs aus, damit deine eigene Arbeit nie aus Versehen verloren geht.

Das Bild wird für jedes Dateiformat einmal umgewandelt und das Ergebnis zwischen den Spielen geteilt (verknüpft, wenn das Laufwerk es erlaubt, sonst kopiert), daher dauert eine große Bibliothek Sekunden bis Minuten statt Stunden. Das Log sagt, wie viele Dateien verknüpft und wie viele kopiert wurden. Wird der Speicher der Konsole fast voll, hält der Vorgang von selbst an und was erledigt ist, bleibt. **Original für alle verwenden** setzt jeden Originalhintergrund zurück, mit derselben Meldung und demselben Zähler.

**Spiele ohne Hintergrund-Eintrag.** Sie stehen wie die anderen in der normalen Liste und bekommen dein Bild ebenfalls, wenn du sie anhakst: HSM füllt ihre leeren Plätze in der Startbildschirm-Datenbank im Format, das die anderen Kacheln an derselben Stelle verwenden (das Log meldet, was es gefunden und gewählt hat). Sie tragen den Hinweis „Spiel ohne eigenen Hintergrund“, weil **Original verwenden** ihnen gar keinen Hintergrund zurückgibt. Systemkacheln (Spielebibliothek, Mediengalerie usw.) sind nicht dabei: Der Startbildschirm behält einen Hintergrund, den man ihnen gibt, nicht.

**Ordner.** Deine Ordner stehen als eigene Gruppe in der Liste und sind anfangs nicht angehakt (**Alle auswählen** schließt sie ein). Ein Bild kommt auf jeden angehakten Ordner, und alle Ordner werden auf einmal bei der Konsole angemeldet, daher geht es schnell. **Überschreiben** und **Original verwenden** funktionieren auch für Ordner.

**Systemkacheln.** PlayStation Plus, PlayStation Store, TV & Video, Musik, Alle Apps, Willkommen-Hub, Spielebibliothek, Mediengalerie, App-Bibliothek, Share Play, Disc-Player, Nicht unterstützte Disc und Remote Play (13 Kacheln) können ebenfalls einen Hintergrund bekommen, einzeln (**Bearbeiten** neben der Kachel) oder zusammen mit den übrigen. Die Konsole speichert diese Hintergründe als Dateien in `/system_ex/vsh_asset`, daher schreibt HSM sein Bild dort in dieselbe Art Datei. Beim ersten Ändern einer Kachel wird ihre Originaldatei nach `/data/homescreenmanager/sysbg` kopiert, und **Original verwenden** setzt diese Kopie Byte für Byte zurück (**Original für alle verwenden** deckt diese auch ab). Der Startbildschirm zeigt einen neuen Hintergrund nach seinem Neustart, und auf mancher Firmware braucht eine Änderung dieser Dateien einen Neustart der Konsole.

**Standardhintergrund.** Unter **Hintergründe überschreiben, die ich schon gesetzt habe** gibt es noch eine Option: **Standardhintergrund der PS5 ändern**. Das ist die Haupt-Hintergrunddatei der Konsole (`bg_hub_default.dds.zst`, neben denen der Systemkacheln), das Bild, das jedes Spiel und jede App ohne eigenen Hintergrund zeigt, auch die, deren Einträge HSM nicht füllen kann. Hake es an und drücke Anwenden, um dort dein Bild zu verwenden. Es funktioniert wie eine Systemkachel: Das Original wird aufbewahrt, **Original für die ausgewählten verwenden** (mit angehakter Option) oder **Original für alle verwenden** setzt es Byte für Byte zurück, und der Startbildschirm braucht eventuell einen Neustart, um es zu zeigen. Es erscheint nur, wenn die Konsole diese Datei hat.

**Bilder der Systemkacheln.** Das Bild von PlayStation Store, PlayStation Plus, Spielebibliothek, App-Bibliothek, Mediengalerie, Willkommen-Hub, TV & Video, Musik und Alle Apps kann im Editor wie das eines Spiels geändert werden (**Bearbeiten** neben der Kachel, nur dort, nicht beim Sammeländern). Diese Bilder sind Dateien der Konsole (`icon0.png` im eigenen Ordner der Kachel unter `/system_ex/rnps/apps` oder unter `/mnt/rnps/apps` auf Firmware, die eine Live-Kopie hält, die dann zuerst verwendet wird). Beim ersten Ändern einer Kachel wird ihre eigene Datei nach `/data/homescreenmanager/sysicon` kopiert, und **Original für die ausgewählten verwenden** (mit angehakter Option) oder **Original für alle verwenden** setzt sie Byte für Byte zurück (**Original für alle verwenden** deckt diese auch ab). Der Startbildschirm zeigt ein neues Bild nach seinem Neustart.

<a name="animated-backgrounds"></a>
## Animierte Hintergründe

**Animierte Hintergründe** spielt ein Video als Hintergrund des Startbildschirms ab. Es ist [LiveShell](https://github.com/ZiZc3/LiveShell) von ZiZc3, eingebaut in Home Screen Manager (nur die Teile, die es braucht, mit ein paar Änderungen, siehe `third_party/animated_backgrounds`), sodass kein eigener Payload nötig ist.

- **Videos.** Füge bis zu 20 MP4-Videos mit je bis zu 300 MB von einem PS5-USB-Laufwerk oder von deinem Handy oder PC hinzu. Jedes Video wird beim Hinzufügen geprüft: bis zu 1080p (1920x1080), H.264 bis Level 4.2 oder HEVC bis Level 4.1, 8 Bit 4:2:0, nicht fragmentiert und nicht abgeschnitten. Alles andere wird mit dem Grund abgelehnt. Nach einem Upload müssen mindestens 2 GB auf der Konsole frei bleiben. Die Videos liegen in `/data/homescreenmanager/animated_backgrounds/video`. Ein Ordner `/data/LiveShell` des echten LiveShell wird nie angefasst.
- **Start.** Setze bei mindestens einem Benutzer den Haken bei **Den animierten Hintergrund zeigen** und drücke **Anwenden und Hintergrund einschalten**. Wenn Home Screen Manager startet, startet der animierte Hintergrund im Startbildschirm nach der **Startverzögerung** (Keine, 1 bis 10 Sekunden in ganzen Sekunden, oder 15 Sekunden bis 5 Minuten; standardmäßig 1 Minute). Er wird wie ein Payload an den ELF-Loader auf Port 9021 übergeben.
- **Benutzer.** Jeder Benutzer hat ein Feld. Ohne Haken bei **Den animierten Hintergrund zeigen** sieht dieser Benutzer den normalen Hintergrund. Ist das zufällige Video aus, kann jeder Benutzer sein eigenes Video haben, das abgespielt wird, wenn er sich anmeldet.
- **Zufälliges Video** wählt beim Start von Home Screen Manager und bei jedem Neustart des Startbildschirms (auch nach dem Ruhemodus) ein zufälliges Video. Jeder Benutzer bekommt dann das zufällige Video.
- **Wenn ein Video endet:** erneut abspielen, das nächste Video der Reihe nach oder das nächste Video gemischt (jedes Video einmal, bevor eines wiederkommt).
- **In den Einstellungen ausblenden** (standardmäßig an) zeigt dort den normalen Hintergrund. **Ausblenden, solange ein Spiel im Hintergrund geöffnet ist** lässt das Video aus, solange ein Spiel pausiert ist. Während du spielst, stoppt das Video immer.
- **Videoton** (0 bis 100, standardmäßig 0): Bei 0 läuft deine Startbildschirm-Musik. Über 0 spielt ein Video mit Ton seinen eigenen Ton ab, und die Startbildschirm-Musik stoppt, solange es läuft.
- **Abdunkeln** (0 bis 80 %, standardmäßig 25 %) macht das Video dunkler. **Vignette** (0 bis 100 %, standardmäßig aus) dunkelt seine Ränder ab.
- **Hintergrundart:** **Video** oder **Zoom auf Spielhintergründe**. Beim Zoom läuft kein Video: Wenn du auf dem Startbildschirm eine Kachel markierst, zoomt ihr Hintergrundbild (auch eines, das Home Screen Manager gesetzt hat) langsam hinein und wieder heraus, immer wieder. Eine Kachel ohne Hintergrundbild zoomt nicht. **Zoomtiefe** (5 bis 30 %, standardmäßig 10 %) und **Zoomgeschwindigkeit** (1 am langsamsten bis 10 am schnellsten, standardmäßig 8) stehen in den Hintergrundeigenschaften und ändern sich sofort, während der Zoom läuft. Die Benutzer, die Startverzögerung, beide Ausblenden-Optionen, Abdunkeln und Vignette gelten auch für den Zoom.
- **Ken-Burns-Effekt** ist eine dritte Hintergrundart: derselbe Zoom, und das Bild bewegt sich dazu für jede markierte Kachel in eine zufällige Richtung, nie so weit, dass sein Rand zu sehen ist. **Schwenkweite** (50 bis 100 %, standardmäßig 50 %) legt fest, wie weit es schwenkt; **Bewegungsgeschwindigkeit** legt die Geschwindigkeit von Schwenk und Zoom fest (es ist die Zoomgeschwindigkeit des Zooms); die Zoomtiefe teilt er sich mit dem Zoom.
- **Dein eigenes Hintergrundbild für Zoom und Ken Burns:** Mit **Diesen Effekt auf deine Spiel- und App-Hintergründe anwenden** läuft der Effekt auf dem Bild der markierten Kachel; mit **Diesen Effekt auf deine eigenen hochgeladenen Hintergrundbilder anwenden** läuft er auf einem Bild von dir, egal welche Kachel markiert ist, und startet sofort (kein Kachelwechsel nötig). Füge bis zu 20 Hintergrundbilder mit **Vom USB-Laufwerk der PS5 wählen** oder **Auf diesem Gerät suchen** hinzu (wie bei den Sammel-Hintergründen auf 16:9 zugeschnitten, in voller Größe gespeichert); jeder Benutzer kann sein eigenes haben, oder setze den Haken bei **Ein zufälliges Hintergrundbild verwenden, alle**: bei jedem Start von Home Screen Manager und jedem Übernehmen, oder mit einer eingestellten Zeit (5 bis 120 Minuten) auch beim nächsten Spielstart, Spielende oder Öffnen eines Ordners, sobald die Zeit abgelaufen ist. **Original verwenden** setzt den Effekt wieder auf deine Spiel- und App-Hintergründe; deine Hintergrundbilder bleiben in der Liste (jedes wird mit seinem × entfernt).
- **Ein zufälliger Effekt, alle:** wählt bei jedem Start von Home Screen Manager und bei jedem Übernehmen einen der Effekte (Ken Burns, Video, Zoom), jeden einmal, bevor eine neue Runde beginnt, und nie zweimal denselben hintereinander. Mit einer eingestellten Zeit (5 bis 120 Minuten) bringt der nächste Spielstart, das nächste Schließen eines Spiels oder Öffnen eines Ordners nach dieser Zeit einen anderen Effekt. Ist das zufällige Hintergrundbild an, bringt ein neuer Effekt auch ein neues Hintergrundbild, und dessen Zeit beginnt von vorn.
- **Hintergrundeigenschaften** (Videoton, Abdunkeln und Vignette) ändern sich sofort, während das Video läuft, und werden von selbst gespeichert, ohne Knopfdruck. Solange kein Video läuft, lassen sie sich nicht bewegen.
- **Anwenden und Hintergrund einschalten** schaltet den animierten Hintergrund ein oder gibt geänderte Einstellungen an den laufenden weiter, ohne den Startbildschirm neu zu starten. **Hintergrund ausschalten** beendet ihn und startet den Startbildschirm einmal neu. Alle Einstellungen bleiben, sodass **Anwenden und Hintergrund einschalten** ihn wieder so einschaltet, wie er war.
- **Sicherheit.** Er läuft im Startbildschirm und ist damit der riskanteste Teil von Home Screen Manager. Stürzt der Startbildschirm zweimal direkt nach seinem Start ab, beendet er sich endgültig und du bekommst eine Benachrichtigung. Läuft das echte LiveShell bereits, startet Home Screen Manager seines nicht, und das Menü sagt es. Sein eigenes ausführliches Log ist `/data/homescreenmanager/animated_backgrounds/liveshell.log`. Das Log von Home Screen Manager bekommt nur ein paar Zeilen.

<a name="ps-store-ps-and-welcome-hub-tiles"></a>
## Kacheln für PS Store, PS+ und Willkommen-Hub

Im Menübereich **Kacheln für PS Store, PS+ und Willkommen-Hub** kannst du die Kacheln PlayStation Store, PlayStation Plus und Willkommen-Hub etwas anderes öffnen lassen: eine Verknüpfung aus der Liste, eine, die du eintippst (eine Webseite oder eine Konsolen-Verknüpfung), oder **Eine beliebige auf deiner Konsole installierte App oder ein Spiel öffnen**, das auflistet, was installiert ist, damit die Kachel das öffnet, was du auswählst. Eine App, die nur eine Webseite öffnet (zum Beispiel PS4Mount oder ShadowMount+), wird unter ihrer eigenen Adresse geöffnet. Die Kachel bekommt den Namen dessen, was sie öffnet, und das Menü zeigt **Öffnet …** mit diesem Namen. Drücke **Anwenden**, um sie anzuwenden; der Startbildschirm aktualisiert sich von selbst. In Ordner und Kacheln lassen sich bei diesen drei Kacheln nur Bild und Hintergrund ändern: Der Name kommt aus diesem Bereich, und sie lassen sich nicht auf einen anderen Tab verschieben. Eine umgeleitete Kachel steht dort mit ihrem eigenen Namen und dem, was sie öffnet, zum Beispiel „PlayStation Plus (öffnet Trophies)“.

- **Auch sein Bild verwenden** (neben der Liste der Apps und Spiele) setzt das Bild dieser App oder dieses Spiels ebenfalls auf die Kachel. Das Bild wird in die eigene Bilddatei der Kachel geschrieben, so wie du sie von Hand ersetzen würdest, daher kann die Konsole während einer Installation nicht ihr eigenes Bild zurücksetzen. Das eigene Bild der Kachel wird aufbewahrt und kommt zurück, wenn die Kachel etwas anderes öffnet oder ihre eigene Verknüpfung zurückbekommt.
- **Den Hintergrund des PlayStation Store bereinigen**, **Den Hintergrund von PlayStation Plus bereinigen** und **Den Hintergrund des Willkommen-Hubs bereinigen**: Jede Kachel hat ihr eigenes Kästchen, das die Anmeldemeldung und die Anmelden-Schaltfläche vom Bildschirm hinter dieser Kachel entfernt. Es funktioniert nur zusammen mit einer Verknüpfung: Wähle eine Verknüpfung, hake das Kästchen an und drücke **Anwenden**. Nimm den Haken weg und drücke **Anwenden**, um es auszuschalten.
- **Diese Kachel auf dem Startbildschirm anzeigen** (PlayStation Plus und Willkommen): Eine Konsole, die nie im PlayStation Network angemeldet war, hält diese beiden Kacheln versteckt. Die Kachel wird nur zusammen mit einer Verknüpfung angezeigt (Willkommen: oder mit den Widgets, siehe unten): Wählst du eine Verknüpfung, wird das Kästchen von selbst angehakt, und zurück auf keine Verknüpfung nimmt den Haken wieder weg. **Anwenden** zeigt die Kachel dann mit ihrer Verknüpfung für jeden Benutzer, für den die Konsole sie hat. Eine Kachel wird nie hinzugefügt. Hat jeder Benutzer die Kachel schon von der Konsole selbst, gibt es kein Kästchen und die Kachel funktioniert wie die Store-Kachel. Um eine angezeigte Kachel wieder wegzunehmen, drücke **Original verwenden**; das setzt alles zurück. Eine angezeigte Kachel steht wie die anderen in Ordner und Kacheln, im Editor und bei Hintergründe, ohne **Ausblenden**-Knopf. Hat die Konsole keinen Startlink für die Kachel, steht im Abschnitt nur **Diese Kachel kann auf deiner Konsole nicht angezeigt werden** (mit **Original verwenden**, wenn Home Screen Manager sie vorher angezeigt hat).
- **Willkommen** kann auf eine von zwei Arten genutzt werden, nicht beides: das Feld **Kachel umleiten** (eine Verknüpfung und die Bereinigung, wie oben) oder das Feld **Willkommen-Hub-Widgets (ab FW 10.00)** mit **Willkommen-Hub-Widgets anzeigen**, das die Kachel mit dem eigenen Inhalt des Willkommen-Hubs zeigt. Eine gewählte Verknüpfung graut das Widgets-Feld aus, und die angehakten Widgets grauen das Umleitungsfeld aus. Die Widgets brauchen einen Benutzer, der aktiviert und angemeldet ist (echt oder mit Fake-Anmeldung, siehe Konto offline aktivieren); bis dahin ist das Feld ausgegraut. Ein **Anwenden** und ein **Original verwenden** gelten für beide Felder. Solange die Widgets an sind, werden auch die Werte geschrieben, die der [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) schreibt, und die eigenen Werte der Kachel kommen zurück, wenn sie aus sind. Ändert die Konsole etwas davon, schreibt Home Screen Manager es wieder und das Log sagt es.

Beim ersten Ändern einer Kachel wird gespeichert, was sie hatte, und **Original verwenden** (oder Alles rückgängig machen) setzt Verknüpfung, Namen, Bild und Bereinigung zurück, selbst wenn die Kachel gar keine Verknüpfung hatte. Hat die Konsole ihre eigene Verknüpfung zurückgeschrieben, während Home Screen Manager nicht lief, setzt Home Screen Manager deine beim nächsten Start wieder ein. Das ändert die Datenbank der Konsole selbst: Wenn sich eine Kachel nicht mehr öffnen lässt, verwende das Original. Die Idee stammt aus [JailbreakStore]by maj0r (MIT-Lizenz).

<a name="offline-account-activation"></a>
## Konto offline aktivieren

In den **Erweiterten Einstellungen** hat **Konto offline aktivieren** ein Feld pro Benutzer, mit dem Profilbild des Benutzers (oder dem ersten Buchstaben des Namens) und dem Namen:

- **Konto aktivieren**: Angehakt zeigt es **Konto-ID:** mit der ID, die geschrieben wird: die eigene des Benutzers, wenn er eine hat, sonst eine aus dem Namen des Benutzers gebildete, so wie [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) es macht. Sie lässt sich ändern (16 Zeichen, 0-9 und a-f). **Aktivieren** schreibt drei Werte in die Registry der Konsole (die Kontonummer, den Typ und die Flags). Manche Spiele und Apps behandeln den Benutzer dann als aktiviertes Profil. Ist es aktiv, zeigt das Feld **Konto aktiv** mit einem gelben Haken, die ID ist ausgegraut und der Knopf heißt **Deaktivieren**; der setzt die eigenen Werte des Benutzers zurück. Ein Benutzer, den die Konsole selbst aktiviert hat, wird als aktiv gezeigt und in Ruhe gelassen.
- **Fake-Anmeldung** macht, was die Fake-Anmeldung von ProsperoMgr macht, aber nur in den eigenen Werten dieses Benutzers: die Anmeldewerte in der Registry und die beiden Dateien `config.dat` und `np/auth.dat` im Ordner des Benutzers. Sie braucht das aktivierte Konto, und danach muss die Konsole neu gestartet werden. Ist der Benutzer angemeldet, zeigt das Feld **Angemeldet** und der Knopf heißt **Fake-Anmeldung zurücknehmen**; der setzt alles zurück. Solange der Benutzer mit Fake-Anmeldung angemeldet ist, ist **Deaktivieren** ausgegraut. Sie funktioniert bei jedem aktiven Konto, auch bei einem, das außerhalb von Home Screen Manager aktiviert wurde.
- Ein Fenster sagt, was gemacht wurde, und **Alles rückgängig machen, was ich geändert habe** nimmt auch jede Aktivierung und Fake-Anmeldung zurück.

Das Aktivieren eines Benutzerkontos ändert die Konto-ID, und Spielstände, vor allem PS4-Spielstände, könnten mit der neuen ID unbrauchbar werden. Deaktivieren setzt die ursprüngliche ID zurück, oder ein Speicherstand-Tool kann die Spielstände auf die neue ID umschreiben.

<a name="home-screen-music"></a>
## Startbildschirm-Musik

Spielt dein eigenes Lied auf dem Startbildschirm. Wähle im Menübereich **Startbildschirm-Musik** ein WAV- oder MP3-Lied von einem USB-Laufwerk oder lade eines von dem Gerät hoch, das du gerade benutzt (bis 100 MB). Home Screen Manager wandelt es selbst in das Musikformat der Konsole (ATRAC9) um, du musst also keine `.at9`-Datei erstellen:

- die Lautheit wird automatisch an die eigene Musik der Konsole angepasst, und ein Regler für die **Lautstärke** (etwa -12 dB bis +12 dB, Vorgabe 0) verschiebt sie von dort aus. Die Lautstärke zu ändern heißt, das Lied neu umzuwandeln;
- Lieder über 5 Minuten werden bei 5 Minuten gekürzt, dann wiederholt sich die Musik (die Grenze ist eine Zahl, `MUSIC_MAX_SECONDS`, in `src/audioin.h`);
- Mono- und Stereolieder werden so verwendet, wie sie sind; ein Lied mit mehr Kanälen wird auf Stereo heruntergemischt (die anderen Lautsprecher bleiben still);
- die Enden werden kurz ein- und ausgeblendet, damit die Wiederholung nicht klickt, ein Player **Vorschau** spielt das gewählte Lied im Menü ab (wenn der Browser es abspielen kann), und das Menü zeigt Namen, Länge, ob gekürzt wurde, und den gewählten Pegel, mit einem Fortschrittsbalken und einer Schaltfläche **Abbrechen**;
- das Ergebnis wird erneut dekodiert und mit dem Lied verglichen, bevor etwas ersetzt wird; schlägt die Prüfung fehl, geht die Konsole während des Vorgangs in den Ruhemodus oder wird er abgebrochen, bleibt die Datei der Konsole, wie sie war.

Nur `/system_ex/vsh_asset/bgm_home.at9` wird angefasst, keine andere Musik und kein anderer Ton. Beim ersten Mal wird die Datei der Konsole nach `/data/homescreenmanager/music` kopiert, und **Originalmusik verwenden** (und **Alles rückgängig machen, was ich geändert habe**) setzt sie Byte für Byte zurück. Wurde die Datei in der Zwischenzeit von etwas anderem geändert (einem Firmware-Update, einem anderen Tool), wird sie in Ruhe gelassen und das Menü sagt es dir. Hat ein anderes Tool wie Prospero Themes die Musik vorher geändert, ist das „Original“, das HSM aufbewahrt, die Datei dieses Tools; HSM kann das nicht erkennen. Die neue Musik spielt eventuell erst, nachdem der Startbildschirm oder die Konsole neu gestartet wurde. Ein Spiel oder eine App mit eigener Musik spielt diese, wenn du es markierst; die Startbildschirm-Musik spielt nur auf Kacheln ohne eigene (so verhält sich die Konsole, dafür gibt es keine Einstellung). Getestet mit Firmware 13.60; andere Firmware-Versionen können abweichen.

<a name="system-font"></a>
## Systemschrift

Ändere im Bereich *Systemschrift* des Menüs die Schrift, mit der die ganze Konsole ihre Texte zeichnet.

- **Mitgelieferte Schriften.** Zehn Schriften sind dabei: Copperplate Gothic Bold, Black Ops One, Batman Forever Alternate, Mortal Kombat 4, Angry Birds, Shojumaru, Firecat, Distant Galaxy, God of War und Homoarakhn. Sie sind von A bis Z sortiert, und jede wird in ihrer eigenen Schrift gezeigt.
- **Schriften der Konsole.** Sony System Font Italic und Sony System Font Typewriter erscheinen in derselben Liste, wenn alle ihre Dateien auf der Konsole sind.
- **Deine eigene Schrift.** Füge eine `.ttf`- oder `.otf`-Datei hinzu, indem du sie von einem USB-Laufwerk der PS5 wählst oder von diesem Gerät hochlädst (das Hochladen ist im Browser der PS5 ausgeblendet). *Eine Schriftsammlung herunterladen* holt [font_collection.zip](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/assets/font_collection.zip) aus dem HSM-Repository auf GitHub. Deine eigenen Schriften bleiben in der Liste, bis du sie entfernst.
- **Eine Schrift verwenden.** Wähle eine Schrift und drücke *Diese Schrift verwenden*. Die verwendete Schrift ist golden markiert mit „Gerade in Verwendung“. Der Startbildschirm aktualisiert sich danach von selbst oder wartet, wenn „Mehrere Änderungen machen, bevor der Startbildschirm manuell aktualisiert wird“ an ist.
- **Zurück.** *Originalschrift verwenden* setzt die eigenen Schriften der Konsole zurück. *Alles rückgängig machen, was ich geändert habe* tut das auch.
- **Sicherheit.**
  - Vor der ersten Änderung kopiert HSM die vier eigenen Schriften der Konsole (SST-Light, -Roman, -Medium, -Bold) und überschreibt diese Kopien nie.
  - Die vier neuen Dateien werden vollständig unter vorläufigen Namen geschrieben und erst an ihren Platz umbenannt, wenn alle vollständig sind, daher ändert ein fehlgeschlagenes Schreiben nichts.
  - Das Schrift-Laufwerk ist nur in diesem Moment beschreibbar.
  - Nach einer Änderung beobachtet HSM den Startbildschirm 30 Sekunden lang. Startet er immer wieder neu oder bleibt er weg, werden die Originalschriften automatisch zurückgesetzt und das Menü sagt warum.
  - Hat ein Systemupdate die Originalschriften schon wiederhergestellt, werden ältere Kopien nicht darübergelegt.
- **Grenzen.** Die mitgelieferten Schriften wurden nur auf einer Konsole mit englischer Sprache getestet. Eine Schrift ohne die Zeichen, die deine Sprache braucht, kann Zeichen fehlen lassen oder gar keinen Text zeigen; *Originalschrift verwenden* behebt das. Schriftdateien dürfen bis zu 6 MB groß sein.
- **Lizenzen.** Nur Black Ops One und Shojumaru (SIL Open Font License 1.1) und Firecat (gemeinfrei) sind eindeutig frei. Was jede Datei sagt, steht in `third_party/fonts/NOTICE.txt`.

<a name="profile-pictures"></a>
## Profilbilder

Der Bereich **Profilbilder** ändert das Bild jedes Benutzers auf der Konsole. Wähle den Benutzer, such ein Bild aus (hochladen oder von einem USB-Laufwerk), schneide es quadratisch zu und speichere. Home Screen Manager schreibt die vier `avatar`-Dateien, die die Konsole für das Bild hält (`avatar64.dds` bis `avatar440.dds`), in den Ordner dieses Benutzers unter `/system_data/priv/cache/profile/`, und eine `online.json` mit dem Benutzernamen, falls es keine gibt (die anderen Bilddateien in diesem Ordner werden nur gesichert und von **Original verwenden** zurückgesetzt, nie geändert). Die eigenen Dateien der Konsole werden beim ersten Mal aufbewahrt; **Original verwenden** setzt sie genau zurück, und **Alles rückgängig machen** tut das für jeden Benutzer. Die Konsole zeigt das neue Bild, wenn der Startbildschirm zurückkommt (die PlayStation-Taste in einem Spiel, ein Spiel schließen); eine Aktualisierung oder ein Neustart tut es auch. Bei einem Benutzer, der bei PSN angemeldet ist, kann die Konsole das Bild wieder überschreiben.

**Playlist mit mehreren Profilbildern.** Der untere Teil des Bereichs **Profilbilder** (**Playlist mit mehreren Profilbildern**, im selben Aufbau wie das einzelne Bild darüber) ist dafür da: **Zur Liste hinzufügen** sammelt bis zu 12 Bilder für einen Benutzer (ein zugeschnittenes Bild kommt sofort in die Liste; das × nimmt eines heraus). Drücke **Diese Playlist verwenden** und, mit zwei oder mehr Bildern in der Liste, wählt Home Screen Manager sofort ein zufälliges und schreibt ab dann still ein anderes (zufällig gewählt: jedes Bild der Liste kommt einmal dran, bevor eines wiederkommt), wenn Home Screen Manager startet und wenn ein Spiel startet. Die Konsole zeigt das neue Bild, wenn der Startbildschirm zurückkommt: die PlayStation-Taste im Spiel oder beim Schließen. Ein Neustart ist nicht nötig. **Diese Liste nicht mehr verwenden und das Originalbild verwenden** (oder **Originalbild verwenden** darüber) schaltet das aus, setzt das eigene Bild der Konsole zurück und behält die Liste.

<a name="clean-up-game-names"></a>
## Spielnamen bereinigen

Öffne **Spielnamen bereinigen**, um viele Namen auf einmal aufzuräumen. Hake die Regeln an, die du willst: &trade;, &reg; und &copy; entfernen, Plattform-Kennzeichen wie (PS4) und (PS5) entfernen, Leerzeichen bereinigen und **Großbuchstaben korrigieren**. Füge eigene Wörter und Sätze zum Entfernen hinzu, etwa „Remastered“, in jeder Sprache, oder füge einen der Vorschläge mit einem Tippen hinzu.

**Großbuchstaben korrigieren** ändert Namen, die ganz in Groß- oder ganz in Kleinbuchstaben sind, so wird GOD OF WAR zu God of War. In einem Namen mit beidem korrigiert es nur Wörter mit vier oder mehr Großbuchstaben (RESIDENT EVIL requiem wird zu Resident Evil Requiem); kürzere großgeschriebene Wörter wie GTA oder NBA bleiben unverändert. Kleine Wörter (a, an, and, as, at, but, by, for, in, nor, of, on, or, the, to, up, vs) bleiben klein, außer als erstes oder letztes Wort oder direkt nach einem Doppelpunkt oder Gedankenstrich. Römische Zahlen bleiben großgeschrieben, und Wörter mit Ziffern bleiben, wie sie geschrieben sind. Es ist aus, bis du es anhakst. Unter **Namen so lassen, wie er gemeint ist** listest du Wörter, die die Großbuchstaben behalten sollen, die du schreibst, etwa FIFA, NBA oder inFAMOUS (Vorschläge sind ein Tippen entfernt, und du kannst eigene eintippen); die Schreibweise in deiner Liste gewinnt. Die Liste zeigt jeden Namen, der sich ändern würde, alt neben neu, mit **Alle auswählen** und **Keine auswählen**. Würden zwei Spiele denselben Namen bekommen, erhältst du eine Warnung und sie sind nicht angehakt. Namen, die leer oder länger als 64 Zeichen würden, werden übersprungen.

**Namen, die du geändert hast** listet jedes Spiel, dessen Name geändert ist, mit dem Original, einer Angabe, ob die Bereinigung oder du (von Hand) die Änderung gemacht hat, und einer Schaltfläche **Original verwenden** bei jedem (diese geht immer zum eigenen Namen der Konsole zurück). In der Vorschau zeigt ein Spiel, das du vorher von Hand umbenannt hast, „Vorher von Hand umbenannt“, und es ist trotzdem angehakt, damit du den Haken entfernen kannst.

**Originalnamen verwenden** macht nur rückgängig, was die Bereinigung geändert hat. Hatte die Bereinigung einen Namen aufgeräumt, den du von Hand vergeben hast, bekommst du deinen eigenen Namen zurück. Hake **Auch Namen, die ich selbst geändert habe** neben der Schaltfläche an, um jeden Namen auf das Original zurückzusetzen. Eine Zeile unter der Schaltfläche sagt, wie viele Namen sie zurücksetzt. Vorher wird eine Kopie der Datenbank angelegt, und der Startbildschirm startet von selbst neu, wenn die Namen gespeichert sind.

Eigene Namen, Bilder und Hintergründe bleiben bestehen: Wenn die PS5 den eigenen Namen eines Spiels zurückschreibt (das tut sie, wenn du das Spiel startest), setzt Home Screen Manager deinen innerhalb eines Augenblicks wieder ein.

<a name="start-up-options"></a>
## Startoptionen

**Startoptionen** legt fest, was Home Screen Manager beim Start tut: ob sich das Menü im Browser der PS5 öffnet oder es nur im Hintergrund läuft. Wähle eine von drei Möglichkeiten. Das Menü zeigt unter der gewählten eine kurze Erklärung.

| Auswahl | Was passiert |
|---|---|
| **Menü öffnen** | Das Menü öffnet sich jedes Mal im Browser der PS5, wenn Home Screen Manager startet. |
| **Still beim Start über Autoload** | Der erste Start nach dem Einschalten der PS5 (gestartet von Autoload) läuft still im Hintergrund. Wenn du Home Screen Manager erneut über Payload Manager oder seine Kachel startest, öffnet sich das Menü. |
| **Menü nie öffnen** | Home Screen Manager läuft immer still. Öffne das Menü von einem Handy oder PC unter `http://<PS5-IP>:9797` oder im Browser der PS5 unter `http://127.0.0.1:9797`. |

Unter den drei Möglichkeiten schaltet das Kästchen **Die Benachrichtigung beim Start von Home Screen Manager nicht zeigen** die Meldung „Home Screen Manager läuft“ aus, die die PS5 bei jedem Start zeigt, auch beim Start mit dem Jailbreak. Andere Meldungen (etwa ein Update-Hinweis) sind nicht betroffen.

**Still beim Start über Autoload** ist die beste Wahl, wenn Home Screen Manager in deiner Autoload-Liste ist. Deine Ordner, ausgeblendeten Kacheln, Namen und Bilder werden ohnehin bei jedem Start angewendet, daher muss die Konsole nicht bei jedem Einschalten einen Browser öffnen.

<a name="export--import"></a>
## Export & Import

Öffne **Export & Import** im Menü, um alles, was Home Screen Manager verwaltet, in einer Datei zu speichern: deine Ordner (mit ihren Bildern und Hintergründen), die Kacheln, die du ausgeblendet hast, eigene Namen, Bilder und Hintergründe, die Reihenfolge des Startbildschirms und die Einstellungen. Deine Spiele sind nicht enthalten.

- **Auf USB-Laufwerk exportieren** schreibt `HomeScreenManager-backup-<Datum>.zip` in die oberste Ebene eines Laufwerks. **Auf dieses Handy oder diesen PC herunterladen** speichert dieselbe Datei dort.
- **Importieren** liest eine Sicherung von einem USB-Laufwerk oder von deinem Handy oder PC, zeigt, was darin ist, und ändert erst etwas, nachdem du bestätigt hast. Ordner werden neben deinen vorhandenen hinzugefügt, die ausgeblendeten Kacheln und eigenen Namen, Bilder und Hintergründe werden wiederhergestellt, und deine gespeicherte Reihenfolge und Einstellungen werden durch die der Sicherung ersetzt. Spiele, die nicht installiert sind, werden übersprungen.
- Ordner zu erstellen nutzt das Installationsprogramm der Konsole, daher kann ein Import je nach Firmware bis zu etwa 10 Minuten dauern. Das Menü zeigt einen Zähler und bei welchem Ordner es gerade ist, und der Startbildschirm aktualisiert sich am Ende von selbst.

<a name="playstation-5-app"></a>
## PlayStation 5 App

Der Ordner `ps5app/` enthält eine kleine PS5-App (Title ID PPSA97979), die Home Screen Manager startet und sein Menü öffnet, damit es eine eigene Kachel auf dem Startbildschirm hat. Es ist ein Quellpaket: Baue es unter Linux oder WSL mit `ps5app/build.sh` (siehe `ps5app/README.txt`). Um die App zu aktualisieren, baue und installiere eine neue Version davon.

<a name="names-pictures-and-backgrounds"></a>
## Namen, Bilder und Hintergründe

Drücke **Bearbeiten** neben einem beliebigen Spiel, einer App oder einer Systemkachel:

- **Name:** Gib einen neuen Namen ein, bis zu 64 Zeichen.
- **Bild:** Wähle ein Bild. Hake **Durchsichtige Teile transparent lassen** an, um die transparenten Bereiche eines PNG zu behalten. Sonst bekommen sie einen dunklen Hintergrund.
- **Hintergrund:** Wähle ein breites Bild. Home Screen Manager speichert es in derselben Größe und im selben Format wie den eigenen Hintergrund des Spiels, damit der Startbildschirm es genauso liest. Das Speichern dauert bis zu 10 Sekunden.

Jeder Teil hat eine Schaltfläche **Original verwenden**. Die eigenen Dateien des Spiels werden nie angefasst: Home Screen Manager ändert nur, was der Startbildschirm zeigt, und speichert vorher jedes Original.

<details>
<summary><b>Bilder-Anleitung</b></summary>

<br>

**Woher Bilder kommen.** Home Screen Manager kopiert das Bild, das es verwendet, daher kannst du das Laufwerk danach abziehen.

- **USB-Laufwerk:** Lege Bilder irgendwo auf das Laufwerk (bis zu vier Ordner tief) und drücke dann **Vom USB-Laufwerk der PS5 wählen**. PS5-Screenshots erscheinen auch.
- **Handy oder PC:** Öffne das Menü unter `http://<PS5-IP>:9797` und verwende die Dateiauswahl.
- **FTP:** Lege Bilder in `/data/homescreenmanager/pictures`.

| | |
|---|---|
| Formate | PNG, JPG, BMP, GIF, TGA (bis 32 MB). Wandle HEIC und WebP vorher in JPG um. |
| Symbole | Quadratisch, 512&times;512 oder größer. Andere Formen werden von der Mitte aus zugeschnitten. |
| Hintergründe | Breit, 16:9, am besten 3840&times;2160. Andere Formen werden von der Mitte aus zugeschnitten. |
| Handyfotos | Werden automatisch aufrecht gedreht. |
| GIFs | Das erste Bild wird verwendet. Kacheln auf dem Startbildschirm können keine Animation abspielen. |

</details>

<a name="rearrange-tiles-and-folders"></a>
## Kacheln und Ordner neu anordnen

Die PS5 sortiert jeden Tab nach zuletzt gespielt und kennt keine manuelle Reihenfolge. Die Startbildschirm-Liste zeigt deine Kacheln in genau dieser Reihenfolge und lässt dich stattdessen deine eigene festlegen.

1. Verwende die Pfeile **▲ / ▼** an einer Kachel, um sie in ihrem Tab nach vorne oder hinten zu schieben (ausgeblendete Kacheln bleiben ausgegraut am Ende).
2. Drücke **Reihenfolge speichern** und dann **Startbildschirm jetzt aktualisieren**.
3. **Automatische Reihenfolge** geht zurück zur Sortierung der PS5 nach zuletzt gespielt.

Weil die PS5 nach zuletzt gespielt neu sortiert, wendet Home Screen Manager deine Reihenfolge bei jedem Lauf erneut an, also **füge es zu Autoload hinzu**, um sie zu behalten. Alles wird gespeichert und lässt sich vollständig rückgängig machen.

<a name="keep-folders-first"></a>
## Ordner zuerst lassen

Schalte **Ordner zuerst lassen** (in den **Ordner- und Kacheloptionen**) ein, und deine Ordner bleiben auf den ersten Plätzen ihres Tabs, vor allen Spielen und Apps, auch nachdem du etwas anderes gespielt hast. Die Ordner ordnen sich trotzdem untereinander um: Der, den du öffnest, rückt an die Spitze der Ordner (wenn du auch eine gespeicherte Reihenfolge hast, rückt er einen Moment später nach vorne, wenn Home Screen Manager das nächste Mal nachsieht). Ein laufendes Spiel bleibt vor den Ordnern, bis du es schließt. Ein ausgeblendetes Spiel (etwa eines in einem Ordner) bleibt ebenfalls sichtbar, solange es läuft, damit du es aus der Startleiste schließen kannst, und wird nach dem Schließen wieder ausgeblendet (**Ein laufendes Spiel zeigen** in den **Optionen zum Ausblenden von Kacheln** schaltet das aus). Home Screen Manager hält das aufrecht, solange es läuft, also **füge es zu Autoload hinzu**. Schaltest du es aus, kommt die eigene Reihenfolge der PS5 zurück. Drücke **Startbildschirm jetzt aktualisieren** (oder öffne und schließe ein beliebiges Spiel), um eine Änderung zu sehen.

**Andere Apps, die den Startbildschirm ändern.** Apps wie PS4 Mount oder ShadowMountPlus melden Spiele neu an, und die Konsole ordnet dann während ihrer Arbeit Kacheln um: Ordner können im Tab Medien auftauchen und ausgeblendete Spiele kurz erscheinen. Home Screen Manager wartet, bis die andere App fertig ist (eine fehlende Ordnerkachel wird erst neu installiert, wenn sie 45 Sekunden gefehlt hat und die Startbildschirm-Datenbank 30 Sekunden ruhig war), und stellt dann alles von selbst wieder her. Es startet den Startbildschirm nicht neu, also öffne und schließe ein beliebiges Spiel oder einen Ordner, um ihn früher neu zu zeichnen.

<a name="renamed-from-home-hider"></a>
## Früher Home Hider

Dieses Projekt hieß früher **Home Hider**. Beim ersten Start der umbenannten Version verschiebt es seinen Datenordner von `/data/homehider` nach `/data/homescreenmanager`: Es kopiert alles (Einstellungen, ursprüngliche Datenbanksicherung, Bilder, Log), prüft jede Datei und entfernt erst dann den alten Ordner. Geht dabei etwas schief, arbeitet es mit dem alten Ordner weiter und sagt das im Log. Deine Ordner, ausgeblendeten Kacheln und Update-Einstellungen funktionieren weiter. Die IDs deiner Ordnerkacheln (`HHFD…`) und die internen Codenamen haben sich nicht geändert. Ein Eintrag im Payload Manager oder in Autoload, der noch `HomeHider.elf` heißt, funktioniert weiter und wird an Ort und Stelle aktualisiert.

<a name="updating"></a>
## Aktualisieren

Home Screen Manager aktualisiert sich nicht selbst. **Update-Einstellungen** im Menü kann auf GitHub nachsehen (wenn du diesen Bereich öffnest, und beim Start, wenn der Start-Schalter an ist) und zeigt einen Hinweis, wenn es eine neuere Version gibt. Zum Aktualisieren lade die neue Version von GitHub herunter und lade sie so, wie du die erste geladen hast (Payload Manager oder die App aus `ps5app/`).

<a name="undo"></a>
## Rückgängig machen

| Um rückgängig zu machen | Mach das |
|---|---|
| Eine Kachel | **Zeigen** oder **Bearbeiten > Original verwenden…** |
| Alles, was du ausgeblendet hast | **Erweiterte Einstellungen > Alles zeigen, was ich ausgeblendet habe** |
| Alles, was Home Screen Manager geändert hat | **Erweiterte Einstellungen > Alles rückgängig machen, was ich geändert habe**. Nimmt Ordner, verschobene Kacheln, Reihenfolge, ausgeblendete Kacheln, Bilder, Hintergründe und Namen zurück und lässt den Rest der Datenbank in Ruhe |
| Die ganze Datenbank (letzter Ausweg) | **Erweiterte Einstellungen > Ursprüngliche Sicherung wiederherstellen**, dann die PS5 neu starten. Seit der Sicherung gelöschte Spiele können als leere Kacheln zurückkommen, die nur Abgesicherter Modus > Datenbank neu aufbauen entfernt |
| Ohne Jailbreak | Abgesicherter Modus > **Datenbank neu aufbauen** |

Die Sicherung der Startbildschirm-Datenbank vom ersten Start liegt in `/data/homescreenmanager/backup/app.db.original`.

<details>
<summary><b>Fehlerbehebung</b></summary>

<br>

| Problem | Lösung |
|---|---|
| Eine Änderung ist nicht zu sehen | Ausblenden und Ordner: Öffne und schließe ein beliebiges Spiel oder starte neu. Namen, Bilder und Hintergründe: **Startbildschirm jetzt aktualisieren**. |
| Ein Ordner zeigt „Verbindung nicht möglich“ | Home Screen Manager läuft nicht. Starte es oder füge es zu Autoload hinzu. |
| Eine Web-App in einem Ordner zeigt „Verbindung nicht möglich“ | Der Payload dahinter (zum Beispiel der Payload Manager) läuft nicht. |
| Das Menü öffnet sich bei Autoload | **Startoptionen > Still beim Start über Autoload**. |
| „Vom USB-Laufwerk der PS5 wählen“ findet nichts | Verwende exFAT oder FAT32, lege Bilder höchstens vier Ordner tief ab und drücke **Aktualisieren**. |
| Ein Hintergrund „kann noch nicht geschrieben werden“ | Dieses Spiel verwendet ein ungewöhnliches Texturformat. |
| „Port 9797 ist belegt“ | Starte die PS5 neu und starte Home Screen Manager erneut. |
| Alles andere | **Erweiterte Einstellungen > Diagnose** zeigt ein Log aller Schritte sowie Listen der Kacheln und Ordner, die keine Spiele sind, und **Log herunterladen** speichert es als Textdatei. Bitte füge es bei, wenn du ein Issue eröffnest. |

</details>

<details>
<summary><b>Fragen</b></summary>

<br>

**Löscht es etwas?** Nein. Ausgeblendete Spiele bleiben installiert, und jeder ursprüngliche Wert wird gespeichert, damit er zurückgesetzt werden kann.

**Bleiben Änderungen ohne Jailbreak bestehen?** Ja. Nur ein Systemupdate oder Datenbank neu aufbauen kann sie rückgängig machen, und Home Screen Manager stellt sie beim nächsten Lauf wieder her.

**Können GIFs oder Hintergründe animiert sein?** Nein. Kachelbilder und Hintergründe sind Standbilder.

**Warum lassen sich Spielebibliothek und App-Bibliothek nicht ausblenden?** Diese beiden Kacheln fügt der Startbildschirm selbst hinzu.

**Kann ich es vom Handy aus benutzen?** Ja. Öffne `http://<PS5-IP>:9797` auf einem beliebigen Gerät im selben Netzwerk.

</details>

<a name="building-from-source"></a>
## Aus dem Quellcode bauen

Siehe [BUILDING.md](../BUILDING.md) (auf Englisch). Dort stehen der PS5-Build, die Testsuite für den Desktop (`make test`) und wie die Änderungen am Startbildschirm funktionieren.

<a name="credits"></a>
## Danksagungen

- [HomeHider](https://github.com/Euphoric-Dev/HomeHider) von Euphoric-Dev: Entwickler des ursprünglichen HomeHider, auf dem dieses Projekt aufbaut
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) von John Törnblom
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) von itsPLK
- Forschung zum Startbildschirm: [PS5-TabShifter](https://github.com/xvvulcanvx/PS5-TabShifter), [psgfx](https://github.com/elripalda/psgfx), [PS5 Art Swap](https://github.com/griches/PS5_ArtSwap) und das [PS5 Developer Wiki](https://www.psdevwiki.com/ps5/Title_ID)
- [SQLite](https://sqlite.org) und [stb](https://github.com/nothings/stb) (gemeinfrei)
- Startbildschirm-Musik: Der ATRAC9-Encoder ist eine C-Portierung des Encoders aus [Prospero Themes](https://github.com/Darkatek7/ProsperoThemes) von Darkatek7 (GPL-3.0-or-later), selbst eine Portierung des Encoders von [Blaze414](https://github.com/Blaze414/ps5-theme) (GPL-3.0-or-later), der auf [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) von Alex Barney (MIT) aufbaut. MP3-Dateien werden mit [minimp3](https://github.com/lieff/minimp3) von Lieff (CC0) gelesen
- [JailbreakStore](https://github.com/notmaj0r/JailbreakStore) (MIT) und [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) (GPL-3.0) von notmaj0r
- [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) von ghost1372 (MIT) für die Werte der Willkommen-Kachel
- Animierte Hintergründe: [LiveShell](https://github.com/ZiZc3/LiveShell) von ZiZc3 (GPL-3.0), gebaut mit Teilen von [OnionHEN](https://github.com/aydencharles/onionHEN) (GPL-3.0)
- [PS5 Custom Tool Manager](https://github.com/NikoBellikJR31/PS5-Custom-Tool-Manager-) von NikoBellikJR31 dafür, dass er gezeigt hat, dass sich das Schrift-Laufwerk ändern lässt
- [PS3 Ultimate Toolbox](https://github.com/DeViL303/PS3_Ultimate_Toolbox) von DeViL303 für die Schriftsammlung

<a name="license"></a>
## Lizenz

Copyright © 2026 lazyboy6791. Home Screen Manager ist eine veränderte Version von [HomeHider](https://github.com/Euphoric-Dev/HomeHider) von Euphoric-Dev (GPL-3.0), 2026 geändert und umbenannt.

Home Screen Manager ist freie Software unter der **GNU General Public License v3.0** (siehe [LICENSE](../LICENSE)).

<div align="center">
<sub>Nutzung auf eigenes Risiko. Home Screen Manager ändert nur das Layout des Startbildschirms, legt Sicherungen an und kann alles rückgängig machen, was es tut.</sub>
</div>
