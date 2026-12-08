# Security policy

## Supported versions

The port of CapitalBe to NewGUI (branch `newgui`) has no release yet. Security fixes go into `newgui`. From the first release on, only the latest release receives fixes. The Haiku version is maintained by the original repository [HaikuArchives/CapitalBe](https://github.com/HaikuArchives/CapitalBe).

## Reporting a vulnerability

Please do **not** report vulnerabilities as public issues. Report them privately through
[GitHub Security Advisories](https://github.com/dirkjink/CapitalBe/security/advisories/new).

Helpful details:

- a description of the vulnerability and its impact
- the affected version or commit
- steps to reproduce, or a proof of concept if there is one; please with made-up rather than real account data

You will get an acknowledgment within a few days. Please allow reasonable time for a fix before you disclose the vulnerability.

## Scope

CapitalBe manages personal financial data and reads files that need not come from CapitalBe itself: **account files** (SQLite databases) and **QIF files** on import. Reports are explicitly welcome about memory errors (overflows, use-after-free, undefined behavior) while reading such files, and about ways in which account data leaks out unintentionally.

The user interface is provided by [NewGUI](https://github.com/dirkjink/NewGUI). Please report vulnerabilities in NewGUI to the NewGUI project.

## Measures in place

- **The code is analyzed statically.** The CodeQL workflow analyzes CapitalBe's own code (C++) and the workflow definitions on every change and weekly. Results are listed under Security → Code scanning.
- **Dependencies are checked continuously.** The Build workflow generates an SBOM (SPDX 2.3) of the shipped vcpkg dependencies and of NewGUI, and fails when one of them is affected by an advisory known to [OSV](https://osv.dev/), on every change and weekly. The SBOM is attached to every run as an artifact. Exceptions are listed with a reason and an expiry date in `osv-scanner.toml`. Dependabot proposes updates of the vcpkg baseline, of NewGUI and of the SHA-pinned actions.
- **What comes from outside is fuzzed.** Two libFuzzer targets cover the two inputs from outside: `capitalbe/capitalbe/Import.fuzz.cpp` feeds arbitrary bytes to the QIF import, `capitalbe/capitalbe/Database.fuzz.cpp` opens account files with hostile content (a valid SQLite file whose values, tables and version number a fuzz input has changed) and reads them as the application does. The Fuzz workflow explores both every night with AddressSanitizer and UndefinedBehaviorSanitizer; every test run replays the checked-in inputs.
- **The build is reproducible.** The same sources with the same compiler give a byte-identical program, wherever the sources are checked out. The Build workflow checks this on every change.
- **Sanitizers and clang-tidy run along.** On every change the Build workflow also runs the tests under AddressSanitizer and UndefinedBehaviorSanitizer (preset `asan`) and checks every compiled file with clang-tidy (preset `tidy`); compiler warnings are errors there.
- **Release assets carry SLSA provenance.** The Release workflow builds the source archive (with NewGUI), the Linux program and the SBOM from the release tag, attaches them to the GitHub release and adds an SLSA provenance signed via Sigstore (`*.intoto.jsonl`), verifiable with [slsa-verifier](https://github.com/slsa-framework/slsa-verifier). The source archive is reproducible, so the provenance holds for every rebuilt copy (`docs/RELEASE.md`).
- **The repository setup is assessed publicly** (OpenSSF Scorecard, workflow `scorecard.yml`). It is an indicator of the setup, not a grade: some checks assume several maintainers and required reviews and score low for a single maintainer.
