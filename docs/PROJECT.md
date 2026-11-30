# Silly Season: Progressive Career compatibility

This is a native C++ F1 25 addon for Swofty Launcher. The user-owned fork is Troll-Phace/silly-season. Its compatibility work is integrated on `codex/pc1` at `32df1a7`, including sprint standings, F2 prospects and the Progressive display-year fix. The tested branding package is `1.1.52+standings.2.f2.1.branding.1`. See [the ledger](PROGRESS.md) for PR destinations and verification.

The existing 2017 EA save displays historical team branding at Team HQ. PC2 independently checks the owner-reported season and live lineup before market activity. PC3 covers reconciliation of saves that already persisted the wrong market year. [Phase plan](PLAN.md)

Build: Visual Studio MSVC x64 via native/build.bat. quick builds DLL and four three-season suites, test builds DLL and full simulation/grid/history/plugin suite, tests omits DLL; plugin/history targets are narrow. Preview: native\build.bat preview native\build\progressive-preview en 6 (build.bat changes cwd to native; prefer an absolute output path). Existing fake_game.hpp, fake_career.hpp, core_stub.cpp. No separately configured lint command; git diff --check is whitespace only. Packaging and install are separate gates, not part of ordinary verification.
 
The project agent profiles set planning to GPT-6.2 Astra medium, implementation to GPT-6.2 Sol high, tests to GPT-6.2 Sol medium, and code and visual review to GPT-6.2 Astra low. Use these defaults unless Anthony requests an override. Native overlay is not React, Base UI not applicable; preserve existing visual grammar. Figma optional only if substantial redesign requested.


The historical hybrid tracks verified changes throughout the installed catalogue. Progressive supplies the scheduled lineup, and Silly Season can initiate eligible midseason replacements at the configured intensity.
