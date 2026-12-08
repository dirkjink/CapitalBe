# Sicherheitsrichtlinie

## Unterstützte Versionen

Die Portierung von CapitalBe auf NewGUI (Branch `newgui`) hat noch keine Freigabe. Sicherheitskorrekturen fließen in `newgui` ein. Ab der ersten Freigabe erhält nur die jeweils neueste Version Korrekturen. Die Haiku-Version betreut das Original-Repository [HaikuArchives/CapitalBe](https://github.com/HaikuArchives/CapitalBe).

## Eine Schwachstelle melden

Schwachstellen bitte **nicht** als öffentliches Issue melden, sondern vertraulich über
[GitHub Security Advisories](https://github.com/dirkjink/CapitalBe/security/advisories/new).

Hilfreich sind:

- eine Beschreibung der Schwachstelle und ihrer Auswirkung
- die betroffene Version bzw. der Commit
- Schritte zur Reproduktion oder ein Proof of Concept, falls vorhanden; bitte mit erfundenen statt echten Kontodaten

Eine Eingangsbestätigung kommt innerhalb weniger Tage. Bitte vor einer Veröffentlichung angemessen Zeit für eine Korrektur lassen.

## Hinweise zum Umfang

CapitalBe verwaltet persönliche Finanzdaten und liest Dateien, die nicht von ihm selbst stammen müssen: **Kontodateien** (SQLite-Datenbanken) und **QIF-Dateien** beim Import. Ausdrücklich willkommen sind Meldungen über Speicherfehler (Überläufe, Use-after-free, undefiniertes Verhalten) beim Einlesen solcher Dateien und über Wege, auf denen Kontodaten unbeabsichtigt nach außen gelangen.

Die Oberfläche stellt [NewGUI](https://github.com/dirkjink/NewGUI) bereit. Schwachstellen dort bitte bei NewGUI melden.

Bereits umgesetzte Maßnahmen:

- **Der Code wird statisch analysiert.** Der Workflow CodeQL untersucht CapitalBes eigenen Code (C++) und die Workflow-Definitionen bei jeder Änderung und wöchentlich. Die Ergebnisse stehen unter Security → Code scanning.
- **Abhängigkeiten werden laufend geprüft.** Der Build-Workflow erzeugt eine SBOM (SPDX 2.3) der ausgelieferten vcpkg-Abhängigkeiten und von NewGUI und schlägt fehl, wenn eine davon von einer in [OSV](https://osv.dev/) bekannten Schwachstelle betroffen ist, bei jeder Änderung und wöchentlich. Die SBOM liegt jedem Lauf als Artefakt bei. Ausnahmen stehen mit Begründung und Ablaufdatum in `osv-scanner.toml`. Dependabot schlägt Aktualisierungen der vcpkg-Baseline, von NewGUI und der per SHA gepinnten Actions vor.
- **Was von außen kommt, wird gefuzzt.** Zwei libFuzzer-Ziele prüfen die beiden Eingaben von außen: `capitalbe/capitalbe/Import.fuzz.cpp` füttert den QIF-Import mit beliebigen Bytes, `capitalbe/capitalbe/Database.fuzz.cpp` öffnet Kontodateien mit feindlichem Inhalt (eine gültige SQLite-Datei, deren Werte, Tabellen und Versionsnummer eine Fuzz-Eingabe verändert hat) und liest sie wie die Anwendung. Der Workflow Fuzz untersucht beide jede Nacht mit AddressSanitizer und UndefinedBehaviorSanitizer, jeder Testlauf spielt die eingecheckten Eingaben erneut ab.
- **Der Build ist reproduzierbar.** Gleiche Quellen und gleicher Compiler ergeben ein byte-identisches Programm, egal wo die Quellen liegen. Der Build-Workflow prüft das bei jeder Änderung.
- **Sanitizer und clang-tidy laufen mit.** Der Build-Workflow führt die Tests bei jeder Änderung auch unter AddressSanitizer und UndefinedBehaviorSanitizer aus (Preset `asan`) und prüft jede übersetzte Datei mit clang-tidy (Preset `tidy`); Compiler-Warnungen sind dort Fehler.
- **Release-Assets tragen eine SLSA-Provenance.** Der Release-Workflow baut Quellarchiv (mit NewGUI), das Linux-Programm und SBOM aus dem Release-Tag, hängt sie an das GitHub-Release und ergänzt eine mit Sigstore signierte SLSA-Provenance (`*.intoto.jsonl`), prüfbar mit [slsa-verifier](https://github.com/slsa-framework/slsa-verifier). Das Quellarchiv ist reproduzierbar, die Provenance gilt also für jede nachgebaute Kopie (`docs/RELEASE.md`).
- **Die Aufstellung des Repositorys wird öffentlich bewertet** (OpenSSF Scorecard, Workflow `scorecard.yml`). Sie ist ein Hinweis auf die Aufstellung, keine Note: Einige Prüfungen setzen ein Projekt mit mehreren Maintainern und Pflicht-Reviews voraus und fallen bei einem einzelnen Maintainer zwangsläufig niedrig aus.
