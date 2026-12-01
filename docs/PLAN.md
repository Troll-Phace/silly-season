# Batch PC: Progressive Career compatibility
PC4 has merged. PC5 covers the Progressive 0.9.0 lineup-verification regression and multi-year market progression. Live installs and save migration require separate user approval.

| Phase | Current disposition |
| --- | --- |
| PC1 | Research and synthetic reproduction complete. The owner supplies the year. Progressive 0.8.12 provides no exposed completion verdict. PC2 independently verifies the lineup. |
| PC2 | PC2.9 is on fork main. Implementation delivered. Fresh 2017 play reached six classified GPs and the scheduled return was confirmed. Remaining live checks are tracked under PC6. |
| PC3 | Complete on fork main at `a972201` via [PR #10](https://github.com/Troll-Phace/silly-season/pull/10). The isolated fixture covers 2017 saved as 2026, two reloads and the following GP. [Recovery evidence](PROGRESS.md#pc3-legacy-market-recovery) |
| PC4 | Merged at `5acd2fe` via [PR #11](https://github.com/Troll-Phace/silly-season/pull/11). Live display checks remain in PC6. [Branding evidence](PROGRESS.md#pc4-historical-team-identity) |
| PC5 | PC5.1 fixes the 0.9.0 round-six hold. PC5.2 verifies historical rollover, the final handoff and continued ordinary play through reloads. [Progression evidence](PROGRESS.md#pc5-multi-year-progression) |
| PC6 | PC3.1 was the installed build in the December 1 session. Packaging the PC5.2 release and live confirmation of legacy recovery, signing persistence and season transitions remain open. |

The tasks below preserve the batch's original scope. [Verification and merge history](PROGRESS.md)

## PC1 — Reproduce and establish authoritative input (research + fixtures)
- PC1.1 (compatibility): inspect native/src/history.inl, plugin.cpp HQ lifecycle, data/years.json schema and documented Progressive/Swofty integration surfaces. Record source/version, career identity, season index, year, readiness semantics, event ordering. Confirm or refute default-grid then historical-grid race. No game changes, no undocumented memory probing.
- PC1.2 (tests): construct original synthetic 2026-like initial grid followed by confirmed 2017 fixture using native/tests/fake_game.hpp, fake_career.hpp, plugin_test.cpp. Capture before/after states, save metadata, market mode; fixture should demonstrate the bug on baseline. Include ambiguous/reordered/partial/missing data and career switching.
- Acceptance: documented readiness source (or explicit blocked decision), isolated reproducible failing test and inventory of serialization, branding and market effects. Existing sprint/F2 checks remain green. No production logic edits. Deliver evidence in docs/PROGRESS.md and a local checkpoint.

## PC2 — Independently verify the active lineup

### Career lifecycle acceptance

1. Bind each loaded Progressive career to its own runtime observations. A new load invalidates the previous career even when the launcher recycles its temporary ID. Year, player, roster, calendar and classification must describe the active career before historical play can advance.
2. A verified historical career can run in memory while the launcher supplies a temporary ID. Durable storage, career attachments and game-facing changes require an independently verified permanent destination. A temporary ID is never a save key for Progressive market data.
3. Reconcile identity on normal event and idle-HQ paths. If a permanent destination appears for the same uninterrupted career, preserve verified in-memory progress for an empty destination. Existing durable data is authoritative. Preserve unreadable or contradictory copies. Re-evaluate the grid on a round or season change and before a profile write.
4. Exercise the complete sequence from an existing round-three career to a fresh year-zero report, late year/lineup, verified provisional play, promotion, reload and another reused temporary slot. Vary callback order. Assert once-only results and news, unchanged unrelated saves, and recovery when missing evidence arrives. Keep simulated-GP handovers, changed seats, season boundaries and ordinary careers under regression coverage.
5. Enumerate all years in the installed provider catalogue. Verify opening HQ and all scheduled race lineups with named and created drivers, and test the last historical season crossing into the ordinary market. Record the source of each calendar and the limits of fake SDK evidence.
6. Ship a verified local package after independent review and the full native suites. Record what passed in synthetic careers and what was observed in game separately.

7. Verify observed unscheduled lineups, protected scripted participants, intensity and per-season limits, rejected and confirmed seat writes, and repeated HQ visits across durable and provisional careers.

The PC2.4 follow-up covers the two holds reproduced on EA. For an identified historical career, verify the one created driver's full key and team against career state, and independently verify the other race seats. For a provisional or conflicting market, build a read-only roster from current HQ observations. Persist market activity only after slot, season and full-lineup verification. Test both load paths, a changed AI seat, an unconfirmed player, stale rows and unchanged save copies while held.

1. **PC2.1 · Expected lineup.** Read the target catalogue for the owner-reported year. Resolve each active team's two seats and their expected drivers for this weekend, including stand-ins, returns and moves. Require a unique, complete match to freshly read rows. A custom driver, team choice, calendar or identity that cannot be reconstructed from read-only inputs keeps the market pending.
2. **PC2.2 · Market lifecycle.** Bind verification to the exact loaded slot, entity, season index, year and weekend. Verify before synchronizing or advancing the market. Retry at idle Team HQ, including a reload that missed season start. Protect both save copies while pending. A legacy market whose year or mode conflicts with the report goes to PC3. A verified final-year handoff can continue to run its ordinary market.
3. **PC2.3 · Acceptance.** Exercise a temporary stock grid, late 2017 rows, a same-slot round-three reload with Giovinazzi at Sauber, then Wehrlein's return. Check missing, duplicate and displaced seats, unresolved player identity, repeated HQ and slot switching. Verify zero persistent changes while pending and one initialization or advance after correction. Run the focused plugin, history and full quick suites, then independent review.

## PC3 — Preserve and reconcile existing misidentified careers
- PC3.1: map save serialization/state in market.hpp/.cpp and plugin.cpp; design a narrow versioned or explicit idempotent reconciliation for proven Progressive mismatch. Specify untouched fields: career ID, completed rounds, points (incl sprint), player identity, results/history, settings. Identify irreversible prior market side effects; defer ambiguous cases and report rather than silently reset.
- PC3.2: implement isolated migration with validation before persistence; use copy/rollback and repeated reload tests. Never run migration against actual save in development. Recompute only proven stale historical metadata, historical rule flag and future moves; no replay of completed rounds or duplicate news.
- PC3.3: independent fixture simulates 2017 save persisted as 2026/real=false, completed rounds and points; test correct/no-op, mismatch, missing data, malformed input, repeat and retention of sprint and F2 behavior.
- Acceptance: fixture preserves all protected fields, corrects year/mode and survives roundtrip; corrupt/unconfirmed cases fail closed, no writes on unresolved uncertainty. Run plugin/history/quick. Review before any real-save trial.

The recovery checkpoint belongs at idle Team HQ on a resumed, permanent slot. Bind the saved market to the active entity, season index, weekend, reported year, full scheduled lineup and human driver. Build the candidate from persisted data and use the historical catalogue to derive season metadata and future moves. Preserve classified results, constructor and sprint points, contracts, F2 data, history, news and settings. A saved seat action or contradiction that prevents reliable attribution keeps the market on hold.

Exercise recovery through the normal plugin callbacks with two save copies. Check a valid repair, two reloads, an already correct market, missing or conflicting evidence and a partial persistence failure. Verify the focused fixtures and the native and framework suites before delivering one fork PR for review.

## PC4 — Historical display identity across F7 and banners
- **PC4.1 · Resolve identity.** In `history.inl`, map the Progressive catalogue year and slot to the stable team ID. Read the enabled team registry and locale for its effective name, code and menu color. Use the season catalogue name and code when needed. Use neutral gray when the historical color is unavailable, with an explicit stock-team reference eligible for its own baseline color.
- **PC4.2 · Present identity.** In `plugin.cpp` and the report formatters, resolve current team cards in the active year, forecast rows in the projected year, and archives and news in their recorded year. Use the same presentation for F7, the ticker, banners, Team HQ reports and mail. Handle uppercase headlines and mixed-case bodies. Preserve team IDs, stored market data, existing layout and ordinary career branding.
- **PC4.3 · Verify.** Exercise pack-only and Real Liveries versions of the 2017 story, Force India and Sauber, a renamed team in a later era, malformed or unknown slots, a slot round trip, and the ordinary market after handoff. Review native preview images in English and Spanish at 720p and 1080p. Run the focused native suites, quick and full native builds, and the framework checks before opening one fork PR for review.
- **Live acceptance.** The earlier 2017 display was confirmed in EA. A different-year slot round trip and post-history branding remain manual checks under PC6, with separate authorization for installation or live save work.

## PC5 — Multi-year progression and compatibility regression
- **Progressive 0.9.0 regression.** Fix the 2017 round-six reload by validating dormant slots separately from the occupied field. Resolve active provider-managed teams by their stable catalogue label and the SDK's current stat ID. Exercise later provider labels, stat reassignment, conflicting IDs, invalid schedules, unsupported schemas, and the 0.9.0 catalogue matrix. Verify that only corroborated lineups can resume or change a saved market.
- **PC5.1 · Verify the season boundary.** Drive a saved career through the last historical season, the verified final catalogue year and the following ordinary year. Try a skipped season index, unsupported owner year and a stale opening grid before supplying the correct evidence. Check both save copies, the new calendar at opening HQ, a second career ID and a created driver sharing a stock driver's stat ID.
- **PC5.2 · Verify results and ownership.** Check driver and constructor GP and sprint points across years, the saved handoff marker, repeated callbacks and reload. Verify that the historical market follows provider-owned seats, including scheduled changes. With Mid-season changes enabled, retain the existing protection for scheduled seats and participants. Verify the F2 prospect-to-standings switch at rounds seven and eight on a 16-round calendar.
- **Acceptance.** Run focused PC5 and PC2 grid checks, the provider catalogue matrix, history, the quick and full native builds, and the framework checks. Record the provider version and catalogue hash. Complete independent review and open one PR to fork `main` for Anthony's review. Installation and live trials belong to PC6.

## PC6 — Package and manual acceptance
- PC6.1: build and validate manifest/package with existing documented toolchain; compare packaged DLL hash and artifact contents. Do not install until Anthony authorizes.
- PC6.2: provide manual script for backed-up existing 2017 save and fresh historical save, reopening Team HQ after Progressive ready; verify F7 year/name/code/color/standings, preserved rounds and sprint points, F2, season transition if practicable. Record separate outcomes; no destructive live repair without approval.
- PC6.3: update README/CHANGELOG compatibility details with observed rather than claimed coverage; record package version, test evidence, rollback instructions (restore previous addon package and save backup). Local commit only; user decides whether to fork/publish.
- Acceptance: full automated suite green, package verification, manual criteria either verified or explicitly unverified with remaining blockers. No claim of full live compatibility without user confirmation.

