# Active batch: Progressive Career compatibility

Phase: PC1

The default-grid race is reproduced on the product baseline `7645765`, which includes the sprint standings and F2 prospects changes. The fork comparison branch `codex/pc-baseline` at `9d987cc` adds the project harness. PC1 changes only test code and the investigation records.

## Findings and handoff

The EA session shows the 2026 match before the career owner reported 2017 and applied its lineup. The synthetic career then demonstrates why the wrong year persists after the seats change and the save reopens. Independent review found no blocking issue. The owner supplies the season year, but successful seat application for the active slot and index has no verified consumer contract in the inspected materials. PC2 remains blocked on that contract, including resumed careers. [Evidence and reproduction](PC1.md) · [Deferred issues](ISSUES.md)

## Verification

- `native\build.bat plugin pc1` printed `all PC1 checks passed`. The focused `plugin_test.exe data/baseline.json swofty.json pc1-oracle` returned 1 with exactly five expected failures across initialization, late grid publication and reload. A future readiness test must also supply a verified owner signal.
- `native\build.bat history` printed `all history checks passed`, using the installed Progressive catalogue read-only.
- `native\build.bat plugin` printed `all plugin checks passed`, including the 9-to-39 constructor sprint weekend and the round-seven to round-eight F2 transition.
- `native\build.bat quick` passed simulation, grid, history and plugin checks.
- `python -X utf8 scripts/framework/validate.py --configured` passed. `python -X utf8 -m unittest discover -s tests/framework -v` passed all 13 tests with process-local temporary directories.
- `native\build.bat test` returned 0 and printed `all checks passed`, `all grid checks passed`, `all history checks passed` and `all plugin checks passed`. The focused characterization also passed with LOCALAPPDATA pointed at an empty location.
- The staged whitespace check covers all five PC1 files. The project has no separately configured linter.

PC1 is complete for review on the user-owned fork. The comparison is `codex/pc-baseline...codex/pc1`. Live verification of a compatibility fix belongs to a later phase.
