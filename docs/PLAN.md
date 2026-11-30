# Batch PC: Progressive Career compatibility
The market work proceeds through PC2, PC3 and PC5. The 2017 display work from PC4 was delivered independently after EA verification of the reported year. Live installs and save migration require separate user approval.

| Phase | Current disposition |
| --- | --- |
| PC1 | Research and synthetic reproduction complete. The owner supplies the year. A verifiable lineup-completion signal remains open. |
| PC2 | Market implementation blocked. Establish readiness for the active slot, season index and round on both fresh load and resume. |
| PC3 | Deferred until PC2. Design and test migration against isolated copies before considering a live save. |
| PC4 | 2017 F7 and banner branding delivered in fork PR #2. Broader era, slot-switch and post-history coverage remains. |
| PC5 | Pending multi-season progression and final-year market handoff tests. |
| PC6 | Branding package verified and existing 2017 EA display confirmed. Full market compatibility acceptance remains open. |

The tasks below preserve the batch's original scope. [Verification and merge history](PROGRESS.md)

## PC1 — Reproduce and establish authoritative input (research + fixtures)
- PC1.1 (compatibility): inspect native/src/history.inl, plugin.cpp HQ lifecycle, data/years.json schema and documented Progressive/Swofty integration surfaces. Record source/version, career identity, season index, year, readiness semantics, event ordering. Confirm or refute default-grid then historical-grid race. No game changes, no undocumented memory probing.
- PC1.2 (tests): construct original synthetic 2026-like initial grid followed by confirmed 2017 fixture using native/tests/fake_game.hpp, fake_career.hpp, plugin_test.cpp. Capture before/after states, save metadata, market mode; fixture should demonstrate the bug on baseline. Include ambiguous/reordered/partial/missing data and career switching.
- Acceptance: documented readiness source (or explicit blocked decision), isolated reproducible failing test and inventory of serialization, branding and market effects. Existing sprint/F2 checks remain green. No production logic edits. Deliver evidence in docs/PROGRESS.md and a local checkpoint.

## PC2 — Reliable year detection and readiness lifecycle
- PC2.1: implement a pure validated readiness result (unknown/waiting/confirmed) in history.inl and appropriate market declarations; bind year to career+season index, handle missing/invalid/duplicate inputs, no default year fallback for Progressive.
- PC2.2: integrate plugin.cpp HQ lifecycle, gate initialization and market advancement until confirmed, repeat safely, refresh on career/season change. Confirmed year at final dataset boundary is not equivalent to an earlier stale default grid. If PC1 has no trusted source, leave this blocked rather than guess.
- PC2.3: test engineer adds independent delayed, partial, ambiguous and same-event repeat scenarios in plugin_test.cpp. Existing normal career initialization unaffected. 
- Acceptance: synthetic first default grid cannot persist wrong year or trigger market actions; later confirmed 2017 initializes once; invalid/missing signal remains pending, non-Progressive and prior standings tests pass. Run native\build.bat plugin and history; quick at close.

## PC3 — Preserve and reconcile existing misidentified careers
- PC3.1: map save serialization/state in market.hpp/.cpp and plugin.cpp; design a narrow versioned or explicit idempotent reconciliation for proven Progressive mismatch. Specify untouched fields: career ID, completed rounds, points (incl sprint), player identity, results/history, settings. Identify irreversible prior market side effects; defer ambiguous cases and report rather than silently reset.
- PC3.2: implement isolated migration with validation before persistence; use copy/rollback and repeated reload tests. Never run migration against actual save in development. Recompute only proven stale historical metadata, historical rule flag and future moves; no replay of completed rounds or duplicate news.
- PC3.3: independent fixture simulates 2017 save persisted as 2026/real=false, completed rounds and points; test correct/no-op, mismatch, missing data, malformed input, repeat and retention of sprint and F2 behavior.
- Acceptance: fixture preserves all protected fields, corrects year/mode and survives roundtrip; corrupt/unconfirmed cases fail closed, no writes on unresolved uncertainty. Run plugin/history/quick. Review before any real-save trial.

## PC4 — Historical display identity across F7 and banners
- PC4.1: inspect RealSeason, Team and existing data/years schema; define season-specific name/code/color mapping for stable slot IDs in history.inl and market.hpp/.cpp. Use validated available era metadata; if color not supplied, use an attributed local map or explicit neutral fallback, not 2026 masquerading as historical.
- PC4.2: audit hub.inl, overlays.inl and report/text consumers for consistent mapped identity; preserve stable internal IDs, localization and existing layout. Do not redesign or add logo assets.
- PC4.3: update native/tests/history_test.cpp and overlay_preview.cpp with original era fixtures and verify English/Spanish at 720p/1080p. Test 2017 Force India/Sauber and later renamed teams, unknown slots and post-history behavior.
- Acceptance: historical names/codes/colors consistent across validated views, baseline modern mode unchanged, preview images reviewed, no layout regression. Run history/plugin plus preview and quick. The user confirmed the existing 2017 EA display. A different-year EA slot round trip and post-history branding still need verification.

## PC5 — Multi-year progression and compatibility regression
- PC5.1: integrate year transition, midseason changes and calendar length; test historical → historical and final historical → normal market once, including a skipped/unsupported year, reopened save, multiple career IDs and user-created driver stat-ID collision.
- PC5.2: verify history-only mode never overrides Progressive-owned seat changes; final handoff is explicit, no duplicate results, notifications or transfers. Use synthetic multi-season driver/constructor totals, sprint fixtures and F2 prospect threshold (round 7→8 on 16 rounds).
- Acceptance: independent plugin/history/grid/sim tests pass including existing Driver Career, My Team/observer and modern careers. Run full native\build.bat test, record exact output. Document known limits and compatibility versions; bounded reviewer on integrated diff.

## PC6 — Package and manual acceptance
- PC6.1: build and validate manifest/package with existing documented toolchain; compare packaged DLL hash and artifact contents. Do not install until Anthony authorizes.
- PC6.2: provide manual script for backed-up existing 2017 save and fresh historical save, reopening Team HQ after Progressive ready; verify F7 year/name/code/color/standings, preserved rounds and sprint points, F2, season transition if practicable. Record separate outcomes; no destructive live repair without approval.
- PC6.3: update README/CHANGELOG compatibility details with observed rather than claimed coverage; record package version, test evidence, rollback instructions (restore previous addon package and save backup). Local commit only; user decides whether to fork/publish.
- Acceptance: full automated suite green, package verification, manual criteria either verified or explicitly unverified with remaining blockers. No claim of full live compatibility without user confirmation.

