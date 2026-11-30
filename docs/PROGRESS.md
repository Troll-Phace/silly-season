# Active batch: Progressive Career compatibility

Phase: PC2
Status: Market readiness is blocked. PC1 research is complete and the 2017 display fix is merged.
Next action: Review the expanded parent PR, then establish how a consumer can verify the active lineup on fresh load and resume before changing market initialization.

## Fork integration on November 30, 2026

[PR #2](https://github.com/Troll-Phace/silly-season/pull/2) merged feature commit `278b92f` into `codex/pc1` as `32df1a7`. [PR #1](https://github.com/Troll-Phace/silly-season/pull/1) remains open from that branch into `codex/pc-baseline`. Its diff now includes the display fix and diagnostic alongside the original PC1 investigation. The fork's `main` remains at `1c36be1`.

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

These checks were recorded for the PC1 research checkpoint at `0c766f0`. The later EA check below covers the display fix.

## EA year diagnostic

`native\build.bat year-probe` builds the optional companion addon `local.silly-season-year-probe`. Its six event observers log the SDK career context and current slot. The season-start observer also logs the payload year and index. The probe keeps no previous slot or year. The compiled DLL passed a fake-core callback check for a fresh load, reload without another start event, absent context and a switch to another year with zero storage or seat writes. The packaged DLL matched the build output. On EA, both the existing 2017 career and the fresh 2017 career supplied 2017 at Team HQ. The fresh slot initially supplied zero. A different-year round trip still needs an EA observation. This diagnostic does not change the market or overlay.

## Progressive display year

The overlay reads the active Progressive slot's year from the loaded/HQ context or the season-start payload. A delayed report invalidates the display for the next HQ frame. Historical team slots resolve to the enabled season pack's effective team identity, including its localized name, badge code and menu color. When a historical identity is unavailable, the display uses the catalogue label and code with a neutral badge. Market initialization, persisted team records and GP accounting continue on their existing paths.

The synthetic plugin tests exercise a 2017 display over a saved 2026 market, a late report, slot switching, team cards and banner text. The full simulation, grid, history and plugin suites passed. Host SVG previews using the installed 2017 season and Real companion metadata showed Force India (FOR, #F596C8) and Sauber (SAU, #0066B3) at 720p and 1080p in English and Spanish. The user confirmed the updated branding looked correct in-game on their existing 2017 EA save.
