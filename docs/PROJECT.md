# Silly Season: Progressive Career compatibility

This is a native C++ F1 25 addon for Swofty Launcher. The user-owned fork is Troll-Phace/silly-season. The fork's `main` includes sprint standings, F2 prospects and Progressive compatibility through `1.1.52+standings.2.f2.1.branding.1.pc4.1`. [Merge and verification ledger](PROGRESS.md)

The existing 2017 EA save displays historical team branding at Team HQ. PC2 independently checks the owner-reported season and live lineup before market activity. PC3 recovers a verifiable legacy market with historical mode off, including the 2017-as-2026 case. Live recovery acceptance belongs to PC6. [Phase plan](PLAN.md)

PC4.1 merged on December 1, 2026. The in-game 2017 market hold occurred on installed PC3.1 with Progressive 0.9.0. PC5.1 supports runtime-assigned slots. The PC5.2 branch verifies multi-year progression with synthetic careers. Live confirmation belongs to PC6. [PC5 evidence](PROGRESS.md#pc5-multi-year-progression)

Build: Visual Studio MSVC x64 via native/build.bat. quick builds DLL and four three-season suites, test builds DLL and full simulation/grid/history/plugin suite, tests omits DLL; plugin/history targets are narrow. Preview: native\build.bat preview native\build\progressive-preview en 6 (build.bat changes cwd to native; prefer an absolute output path). Existing fake_game.hpp, fake_career.hpp, core_stub.cpp. No separately configured lint command; git diff --check is whitespace only. Packaging and install are separate gates, not part of ordinary verification.
 
The project agent profiles set planning to GPT-6.2 Astra medium, implementation to GPT-6.2 Sol high, tests to GPT-6.2 Sol medium, and code and visual review to GPT-6.2 Astra low. Use these defaults unless Anthony requests an override. Native overlay is not React, Base UI not applicable; preserve existing visual grammar. Figma optional only if substantial redesign requested.


The historical hybrid tracks verified changes throughout the installed catalogue. Progressive supplies the scheduled lineup, and Silly Season can initiate eligible midseason replacements at the configured intensity.
