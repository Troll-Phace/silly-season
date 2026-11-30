# Active batch: Progressive Career compatibility

Phase: PC2
Status: Market readiness is blocked. PC1 research is complete and the 2017 display fix is merged.
Next action: Revisit PC2 when Progressive exposes its current grid-check result for the loaded career and round. Version 0.8.12 consumes that result internally.

## PC2 lineup readiness

- Verify that a read-only query can return Progressive’s check result for the active career slot, season index, year and round. On reload, Silly Season must be able to obtain the current result even if it missed an earlier event.
- Use the 2017 round-three reload as the acceptance case. Readiness must stay pending while Giovinazzi occupies Sauber’s second seat. It may become ready only after Wehrlein returns and Progressive verifies the corrected grid for that same slot and round.

### Provider query investigation, November 30, 2026

The installed `swofty.swofty-seasons-progressive` 0.8.12 package ships a manifest, README and season catalogue. Its README documents lineup repair and midseason year reporting. The package supplies no consumer header or description of a read-only grid verdict. PC1 observed registration of `swofty-progressive.history` v1 and a cancellable season-apply hook. Neither registration documents the result of an owner check or how to retrieve it after missing a callback. [PC1 observations](PC1.md)

The bundled SDK exposes the active slot and year, and `current_round` supplies the season index and one-based round. The report from `apply_lineup` goes to the caller performing the writes. The public services example describes a different provider, `swofty.progressive`. These surfaces establish no query for the target provider’s verdict on fresh load or resume. [Bundled career operations](../native/include/swofty_api.h) · [Swofty services](https://launcher.swofty.net/std/services.html) · [Public career ABI](https://launcher.swofty.net/std/abi.html)

In the target catalogue, the 2017 stand-in change puts Giovinazzi in slot 9, seat 1 until round 3 at Bahrain. The focused synthetic test saves at round two and reopens the same slot at round three with Giovinazzi still seated. It then publishes Wehrlein at the same HQ round. It checks the driver and look read by the plugin in each case and compares the detected years. [Round-three characterization](../native/tests/plugin_test.cpp)

**Shipped binary evidence.** Static REA/Ghidra analysis of `swofty_progressive.dll` (SHA-256 `e98c542512f860b4881b5f4fc39388562f39e92699d22d6ace6931605f2c5ae7`) traced the post-apply call at RVA `0x19cde` to `0x208c0`. On a successful row read, the routine compares the live field with the plan, checks slot counts, duplicate drivers and planned driver placement, logs success or each problem, then frees its temporary results. Its caller receives no verdict. The success message identifies only the season. An earlier success cannot establish the state of a reopened slot.

The provider registers a 32-byte v1 history table with three callbacks. Their bodies query historical team, career year and follow mode. The season-apply hook lets a handler take over the apply operation. Neither path exposes the grid check. The PE export tables of the main DLL and all 12 companion DLLs contain no grid-verdict entry. This establishes the implementation limit for the inspected build. REA decompilation records: `ev_c6e4891532cb983974406ecd20d589319e20b8b183d269f68df8cc0ac1be946f`, `ev_2463fd8302c566e43e150e3ad2f0fc75f17cc669cbfa1deaa39da7b71d34dd66`, `ev_5e7dd0b8967b1fd438052ca014b0df7e6a61259cdf6f63f68edb28343ca1617c`.

Verification on November 30: `native\build.bat plugin pc2-grid` exited 0 with `all PC2 grid checks passed`. Both lineups matched 2017. `native\build.bat quick` exited 0 across simulation, grid, history and plugin suites. The framework validator and whitespace checks passed.

PC2.1–PC2.3 depend on a provider result with documented freshness. Once available, validate the slot, season index, year and round on fresh load and resume. Test a missed event, a stale positive after switching slots or rounds, and repeated HQ visits. Only a current positive may initialize or advance the market, once. The existing production market still has the PC1 timing defect.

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
