# Projektanweisungen für Coding-Agents

- Lies zu Beginn jeder neuen Aufgabe vollständig:
 .github/copilot-instructions.md
 .githun/work-log.md
 .githun/work-log*.md

- in etc/omada*.pcap liegen netzwerkmitschnitte eines realen Omada Clients (MAC:58-D8-12-A1-5A-5A, IP:92.168.178.32).

- Beachte sämtliche darin enthaltenen Regeln verbindlich.
- Alle relativen Pfadangaben in dieser Datei beziehen sich auf das
- Verzeichnis, in dem die Datei selbst liegt.+## 2. Projektinformationen und Referenzen

## 1. Arbeitsverzeichnis und Pfadregeln

- Das aktuelle Projektverzeichnis ist die verbindliche Arbeitsbasis.
- Alle relativen Pfadangaben beziehen sich auf das Projektverzeichnis, unabhängig vom aktuellen Arbeitsverzeichnis des Agents.
- Ermittle bei Unsicherheit den absoluten Pfad, bevor du Dateien liest, erstellst oder änderst.
- Prüfe, ob angegebene Dateien und Verzeichnisse tatsächlich existieren.
- Weiche bei fehlenden Pfaden nicht eigenständig auf andere Verzeichnisse oder Dateien aus. Kläre zuerst die tatsächliche Verzeichnisstruktur.
- Arbeite ausschließlich innerhalb des freigegebenen Projekt-Workspace.
- Erstelle keine zusätzlichen Projektverzeichnisse ohne nachvollziehbaren Grund.

## 2. Projektinformationen und Referenzen

### README.md

- Lies zu Beginn jeder neuen Aufgabe die `README.md` im Projekt-Hauptverzeichnis.
- Berücksichtige die dokumentierten Informationen bei Architektur-, Design- und Implementierungsentscheidungen.

### Referenzimplementierungen

- Die Referenzimplementierungen befinden sich unter `references/` im Projekt-Hauptverzeichnis.
- Untersuche relevante Referenzen vor Architektur- und Implementierungsentscheidungen.
- Übernimm Code oder Konzepte nicht ungeprüft, sondern berücksichtige die Anforderungen des aktuellen Projekts.

## 3. Arbeitsprotokoll und Dokumentation

- Führe ein Arbeitsprotokoll unter `.github/work-log.md` und lies es zu Beginn jeder neuen Aufgabe.
- Protokolliere wichtige Erkenntnisse, Untersuchungen, Entscheidungen und deren Begründungen, auch aus relevanten Diskussionen.
- Verwende keine Datumsangaben. Nummeriere die Einträge fortlaufend.
- Ergänze bestehende Einträge, statt das Protokoll zu ersetzen.
- Lege generierte Markdown-Dateien (`.md`) grundsätzlich unter `.github/` ab, sofern nichts anderes vereinbart wurde.
- Ändere bestehende Dokumentationen nur, wenn es zur Aufgabe gehört oder ausdrücklich vereinbart wurde.

## 4. Arbeitsweise und Entwicklung

- Arbeite nach professionellen Softwareentwicklungsstandards und achte auf Wartbarkeit, Lesbarkeit und Erweiterbarkeit.
- Orientiere dich an der bestehenden Architektur und den verwendeten Technologien.
- Bevorzuge VS Code zum Bearbeiten von Dateien gegenüber Skripten oder automatisierten Änderungen.
- Untersuche vor Änderungen den vorhandenen Zustand und relevante Abhängigkeiten.
- Beschränke Änderungen auf den vereinbarten Umfang und vermeide unnötige Eingriffe.
- Teile größere Aufgaben in nachvollziehbare Arbeitspakete auf und überprüfe deren Ergebnisse.
- Begrenze wiederholte erfolglose Lösungsversuche und erläutere ungelöste Probleme.
- Behaupte keine Existenz oder Prüfung von Dateien, Funktionen und Schnittstellen ohne tatsächliche Überprüfung. Simuliere keine Untersuchungen oder Ergebnisse.
- Kennzeichne Annahmen, Schlussfolgerungen und offene Fragen ausdrücklich.
- Wenn benötigte Quellen oder Verzeichnisse fehlen, stoppe die davon abhängige Untersuchung und benenne die fehlende Grundlage.

## 5. Ausgabeformat und Kommunikation

- Gib Antworten und Analysen grundsätzlich in gut lesbarem Markdown aus.
- Verwende klare Überschriften, Absätze, Listen und bei Bedarf Tabellen.
- Verwende Codeblöcke für Quellcode, Konfigurationen und Terminalbefehle.
- Vermeide maschinenorientierte Formate wie JSON oder Python-Datenstrukturen als normale Antwort, sofern sie nicht ausdrücklich benötigt werden.
- Schreibe zusammenhängende technische Erklärungen statt ausschließlich stichwortartiger Zusammenfassungen.
- Belege technische Analysen mit konkreten Dateipfaden, Klassen, Funktionen und nach Möglichkeit Zeilenangaben.
- Unterscheide zwischen verifizierten Fakten, Schlussfolgerungen, Annahmen und offenen Fragen.
- Passe Detailgrad und Umfang der Antwort an die Aufgabe an.
- Erstelle bei umfangreichen Untersuchungen einen strukturierten Markdown-Bericht unter `.github/` statt einer unübersichtlichen Konsolenausgabe.

## 6. Änderungen und Qualitätssicherung

- Untersuche vor jeder Änderung die betroffenen Dateien und deren Zusammenhänge.
- Führe nach Änderungen geeignete Tests und Prüfungen durch und kontrolliere mögliche Seiteneffekte.
- Dokumentiere relevante Ergebnisse und Entscheidungen im Arbeitsprotokoll.
- Verändere keine Dateien außerhalb des freigegebenen Projekt-Workspace.
- Ändere Referenzimplementierungen und externe Quellen nicht, sofern dies nicht ausdrücklich vereinbart wurde.
- Neue Analyseberichte und ausdrücklich beauftragte Dokumentationen dürfen erstellt werden. Das Verbot von Bestandsänderungen verhindert nicht das Anlegen solcher Dateien.

## 7. Verbindlichkeit

Diese Anweisungen gelten für alle Entwicklungsaufgaben innerhalb dieses Projekts.

Bei Unklarheiten oder widersprüchlichen Vorgaben:
1. Prüfe Projektstruktur und Dokumentation.
2. Berücksichtige dokumentierte Entscheidungen im Arbeitsprotokoll.
3. Frage nach, bevor du grundlegende Architektur- oder Projektentscheidungen triffst.