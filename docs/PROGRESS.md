# Active batch: Progressive Career compatibility

Phase: PC2
Status: PC2 is implemented and verified locally on `codex/pc2-lineup-verification`.
Next action: PC3 can now design isolated reconciliation for previously misidentified markets. In-game market acceptance remains open in PC6.

## PC2 lineup readiness

At idle Team HQ, Silly Season compares each current race seat with its expected occupant for the active slot, season and round. The 2017 round-three acceptance case keeps the market pending while Giovinazzi occupies Sauber's second seat. Wehrlein's return opens the market only when the rest of the field also matches. [Implementation plan](PLAN.md#pc2--independently-verify-the-active-lineup)

The verifier uses the owner-reported year, the exact save-slot ID and a fresh snapshot of every occupied seat. It checks the historical team, seat index, resolved driver stat, driver-key domain and appearance. A custom driver or chosen-team lineup whose placement cannot be established stays pending. A tracker ID shared by several saves also stays pending until the core identifies the slot. A correctly attributed final-season market records its verified handoff so subsequent ordinary market transfers survive reload.

For seasons with scheduled changes, the verifier reads the active championship's weekend list and progress. Progressive 0.8.12 matches nearby circuits to historical dates, scales unmatched rounds to the live calendar, and caps stand-in duration. The synthetic fixtures exercise the return on full-length, reordered and shortened calendars. The reconstruction used the provider's calendar reader at RVA `0x7a790`, round mapping at `0x6ae60` and interval construction at `0x6a780`. Static REA evidence: `ev_6350db4138bbab2dec8ede0eb9c38ca72e67c6d556badde875937fcebe439464` and `ev_4c19b287143c8d3fdc213a4fd7892e9280ce256ddc39a3cd2b945043156280e3`.

A legacy save with a conflicting market year or mode keeps its saved data and historical display. PC3 owns reconciliation. PC6 owns live acceptance of the market gate.

**Verification on November 30, 2026.** The focused `plugin_test.exe data/baseline.json swofty.json pc2-grid` run passed all 66 assertions. The round-three reload preserved both save copies through HQ, saving and unload with the wrong stand-in. Returning Wehrlein while HQ stayed open advanced the second result once. The fixtures also cover an invalidated grid at profile save, corrupt save copies, and a legitimate post-handoff transfer on reload.

Both `native\build.bat quick` and `native\build.bat test` passed simulation, grid, history and plugin checks with the installed 0.8.12 catalogue available read-only. The framework validator and all 13 harness tests passed. The whitespace check passed. Independent review identified the missing handoff marker, season setup overwriting a verified stand-in, and an incomplete catalogue allowing an early handoff. Each now has a runtime guard or correction and regression coverage.

### Provider query investigation, November 30, 2026

The installed `swofty.swofty-seasons-progressive` 0.8.12 package ships a manifest, README and season catalogue. Its README documents lineup repair and midseason year reporting. The package supplies no consumer header or description of a read-only grid verdict. PC1 observed registration of `swofty-progressive.history` v1 and a cancellable season-apply hook. Neither registration documents the result of an owner check or how to retrieve it after missing a callback. [PC1 observations](PC1.md)

The bundled SDK exposes the active slot and year, and `current_round` supplies the season index and one-based round. The report from `apply_lineup` goes to the caller performing the writes. The public services example describes a different provider, `swofty.progressive`. These surfaces establish no query for the target provider’s verdict on fresh load or resume. [Bundled career operations](../native/include/swofty_api.h) · [Swofty services](https://launcher.swofty.net/std/services.html) · [Public career ABI](https://launcher.swofty.net/std/abi.html)

In the target catalogue, the 2017 stand-in change puts Giovinazzi in slot 9, seat 1 until round 3 at Bahrain. The focused synthetic test saves at round two and reopens the same slot at round three with Giovinazzi still seated. It then publishes Wehrlein at the same HQ round. It checks the driver and look read by the plugin in each case and compares the detected years. [Round-three characterization](../native/tests/plugin_test.cpp)

**Shipped binary evidence.** Static REA/Ghidra analysis of `swofty_progressive.dll` (SHA-256 `e98c542512f860b4881b5f4fc39388562f39e92699d22d6ace6931605f2c5ae7`) traced the post-apply call at RVA `0x19cde` to `0x208c0`. On a successful row read, the routine compares the live field with the plan, checks slot counts, duplicate drivers and planned driver placement, logs success or each problem, then frees its temporary results. Its caller receives no verdict. The success message identifies only the season. An earlier success cannot establish the state of a reopened slot.

The provider registers a 32-byte v1 history table with three callbacks. Their bodies query historical team, career year and follow mode. The season-apply hook lets a handler take over the apply operation. Neither path exposes the grid check. The PE export tables of the main DLL and all 12 companion DLLs contain no grid-verdict entry. This establishes the implementation limit for the inspected build. REA decompilation records: `ev_c6e4891532cb983974406ecd20d589319e20b8b183d269f68df8cc0ac1be946f`, `ev_2463fd8302c566e43e150e3ad2f0fc75f17cc669cbfa1deaa39da7b71d34dd66`, `ev_5e7dd0b8967b1fd438052ca014b0df7e6a61259cdf6f63f68edb28343ca1617c`.

Verification on November 30: `native\build.bat plugin pc2-grid` exited 0 with `all PC2 grid checks passed`. Both lineups matched 2017. `native\build.bat quick` exited 0 across simulation, grid, history and plugin suites. The framework validator and whitespace checks passed.

The provider-query investigation led to the independent lineup check above. PC1 describes the earlier production behavior.

## Fork integration on November 30, 2026

[PR #2](https://github.com/Troll-Phace/silly-season/pull/2) merged feature commit `278b92f` into `codex/pc1` as `32df1a7`. [PR #1](https://github.com/Troll-Phace/silly-season/pull/1) remains open from that branch into `codex/pc-baseline`. Its diff now includes the display fix and diagnostic alongside the original PC1 investigation. The fork's `main` remains at `1c36be1`.

The default-grid race is reproduced on the product baseline `7645765`, which includes the sprint standings and F2 prospects changes. The fork comparison branch `codex/pc-baseline` at `9d987cc` adds the project harness. PC1 changes only test code and the investigation records.

## Findings and handoff

The PC1 EA session showed the 2026 match before the career owner reported 2017 and applied its lineup. The synthetic career demonstrated why the wrong year persisted after the seats changed and the save reopened. That finding motivated the independent lineup check in PC2. [Evidence and reproduction](PC1.md) · [Deferred issues](ISSUES.md)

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
