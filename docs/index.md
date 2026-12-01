# CapitalBe

Eine Haushaltsbuch- und Finanzverwaltung, ursprünglich für [Haiku](https://www.haiku-os.org/) geschrieben ([HaikuArchives/CapitalBe](https://github.com/HaikuArchives/CapitalBe)). Diese Site gehört zur Portierung auf [NewGUI](https://github.com/dirkjink/NewGUI), ein plattformübergreifendes UI-Toolkit für Linux, Windows und macOS nach dem Vorbild des Interface Kit von Haiku. Gebaut und getestet wird die Portierung bisher unter Linux.

**Status:** Die Anwendung ist vollständig portiert, es gibt aber noch keine Freigabe.

## Inhalt dieser Site

| Seite | Inhalt |
|---|---|
| [Portierung auf NewGUI](newgui-port.md) | Build, Test-Konvention, Regeln der Portierung und die dabei gefundenen Lücken in NewGUI |
| [Sicherheitsrichtlinie](project/SECURITY.md) | wie man Schwachstellen meldet, was in den Umfang fällt, welche Maßnahmen es gibt |
| [Test-Nachweis](tests/test-evidence.md) | jeder Test des letzten Laufs auf `newgui`, mit Begründung |
| [Coverage-Bericht](https://dirkjink.github.io/CapitalBe/coverage/) | Zeilen- und Zweig-Coverage von CapitalBes eigenem Code (ohne NewGUI) |

Test-Nachweis und Coverage-Bericht erzeugt der Docs-Workflow bei jeder Änderung auf `newgui` aus einem echten Lauf. Keine dieser Zahlen ist von Hand eingetragen.

Quellcode und Lizenz: [github.com/dirkjink/CapitalBe](https://github.com/dirkjink/CapitalBe)
