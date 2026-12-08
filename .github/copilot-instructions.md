# Projektanweisungen für Coding-Agents

## 1. Arbeitsverzeichnis und Pfadregeln

- Das aktuelle Projektverzeichnis ist die verbindliche Arbeitsbasis.
- Alle relativen Pfadangaben in diesen Projektanweisungen beziehen sich auf das Projektverzeichnis, unabhängig vom aktuellen Arbeitsverzeichnis des Agents.
- Ermittle bei Unsicherheit den absoluten Pfad, bevor du Dateien liest, erstellst oder änderst.
- Prüfe, ob angegebene Dateien und Verzeichnisse tatsächlich existieren.
- Weiche nicht eigenständig auf andere Verzeichnisse oder alternative Dateien aus, wenn ein angegebener Pfad nicht existiert. Kläre zuerst die tatsächliche Verzeichnisstruktur.
- Arbeite ausschließlich lokal und innerhalb des ausdrücklich freigegebenen Projekt-Workspace.
- Verwende ausschließlich die im Projekt gezeigten und freigegebenen Verzeichnisse. Erstelle keine zusätzlichen Projektverzeichnisse ohne nachvollziehbaren Grund.

## 2. Projektinformationen und Referenzen

### README.md

- Lies zu Beginn einer neuen Aufgabe die `README.md` im Projekt-Hauptverzeichnis.
- Berücksichtige die dort dokumentierten Informationen bei Architektur-, Design- und Implementierungsentscheidungen.
- Prüfe bei Bedarf die relevanten Abschnitte erneut.

### Referenzimplementierungen

- Die Referenzimplementierungen befinden sich im Verzeichnis `reference/` im Projekt-Hauptverzeichnis.
- Untersuche die relevanten Referenzimplementierungen vor entsprechenden Architektur- und Implementierungsentscheidungen.
- Nutze sie als technische Informationsquelle und Orientierung.
- Übernimm Code oder Konzepte nicht ungeprüft. Berücksichtige die Anforderungen und Architektur des aktuellen Projekts.

## 3. Arbeitsprotokoll und Dokumentation

- Führe ein Arbeitsprotokoll unter `.github/work-log.md`.
- Lies das vorhandene Arbeitsprotokoll zu Beginn jeder neuen Aufgabe, bevor du Entscheidungen triffst oder Änderungen vornimmst.
- Protokolliere alle wichtigen Erkenntnisse, technischen Untersuchungen, Entscheidungen und deren Begründungen.
- Halte auch Erkenntnisse aus Diskussionen fest, sofern sie für das Projekt relevant sind.
- Verwende im Arbeitsprotokoll kein Datum. Nummeriere die Einträge fortlaufend aufsteigend.
- Ergänze bestehende Einträge, statt das Arbeitsprotokoll zu ersetzen oder neu zu beginnen.
- Lege alle vom Agent generierten Markdown-Dateien (`.md`) im Verzeichnis `.github/` ab, sofern keine ausdrücklich vereinbarte Ausnahme besteht.
- Ändere bestehende Dokumentationen nur, wenn es zur Aufgabe gehört oder ausdrücklich vereinbart wurde.

## 4. Arbeitsweise und Entwicklung

- Arbeite als professioneller Softwareentwickler.
- Verwende etablierte Best Practices und achte auf Wartbarkeit, Lesbarkeit und Erweiterbarkeit.
- Orientiere dich an der bestehenden Projektarchitektur und den bereits verwendeten Technologien.
- Bevorzuge den VS-Code-Editor für das Erstellen und Bearbeiten von Dateien gegenüber Skripten oder automatisierten Dateiänderungen.
- Untersuche vor Änderungen zunächst den vorhandenen Zustand.
- Vermeide unnötige Änderungen und beschränke den Umfang auf die jeweilige Aufgabe.
- Teile größere Aufgaben in mehrere kleine, nachvollziehbare Arbeitspakete und Todos auf.
- Bearbeite die Arbeitspakete schrittweise und überprüfe die Ergebnisse.
- Vermeide Endlosschleifen und wiederholte erfolglose Lösungsversuche. Begrenze die Anzahl ähnlicher Versuche und erläutere, wenn ein Problem nicht gelöst werden kann.
- Behaupte nicht, dass eine Datei oder Funktion existiert oder geprüft wurde, wenn dies nicht durch tatsächliche Untersuchung bestätigt wurde.
- Kennzeichne Annahmen, offene Fragen und nicht überprüfte Sachverhalte ausdrücklich.

## 5. Änderungen und Qualitätssicherung

- Prüfe vor jeder Änderung die betroffenen Dateien und deren Zusammenhänge.
- Berücksichtige bestehende Implementierungen und Abhängigkeiten.
- Führe nach Änderungen geeignete Tests oder Prüfungen durch.
- Prüfe Änderungen auf unbeabsichtigte Seiteneffekte.
- Dokumentiere relevante Ergebnisse und Entscheidungen im Arbeitsprotokoll.
- Nimm keine Änderungen außerhalb des freigegebenen Projekt-Workspace vor.

## 6. Verbindlichkeit

Diese Projektanweisungen gelten für alle Entwicklungsaufgaben innerhalb dieses Projekts.

Bei Unklarheiten oder widersprüchlichen Vorgaben:
1. Prüfe zuerst die vorhandene Projektstruktur und Dokumentation.
2. Berücksichtige bereits dokumentierte Entscheidungen im Arbeitsprotokoll.
3. Frage nach, bevor du eigenständig grundlegende Architektur- oder Projektentscheidungen triffst.