# Silly Season: Progressive Career compatibility

This is a native C++ F1 25 addon for Swofty Launcher. The user-owned fork is Troll-Phace/silly-season. Its compatibility work is integrated on `codex/pc1` at `32df1a7`, including sprint standings, F2 prospects and the Progressive display-year fix. The tested branding package is `1.1.52+standings.2.f2.1.branding.1`. See [the ledger](PROGRESS.md) for PR destinations and verification.

The existing 2017 EA save now displays historical team branding at Team HQ. The next compatibility question is when the market can safely initialize or advance after Progressive applies the lineup. Existing-save reconciliation depends on answering that question.

Build: Visual Studio MSVC x64 via native/build.bat. quick builds DLL and four three-season suites, test builds DLL and full simulation/grid/history/plugin suite, tests omits DLL; plugin/history targets are narrow. Preview: native\build.bat preview native\build\progressive-preview en 6 (build.bat changes cwd to native; prefer an absolute output path). Existing fake_game.hpp, fake_career.hpp, core_stub.cpp. No separately configured lint command; git diff --check is whitespace only. Packaging and install are separate gates, not part of ordinary verification.
 
Role selectors: planner locked 6.2 Astra medium; implementation/test/reviewer model and effort require user selection before dispatch. Native overlay is not React, Base UI not applicable; preserve existing visual grammar. Figma optional only if substantial redesign requested.

