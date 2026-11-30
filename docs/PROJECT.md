# Silly Season: Progressive Career compatibility
Windows checkout. Native C++ F1 25 Swofty addon, MIT, upstream aleex0428/silly-season; current local line codex/f2-prospects, head 7645765 (includes sprint standings 7468708; upstream baseline 1c36be1). Manifest 1.1.52+standings.2.f2.1. User verified sprint totals; prior agent reported F2 prospects regression and installed package hash match.
 
User objective: make existing and new Progressive Career saves behave correctly, starting with the observed 2017 career rendered as 2026; not a UI redesign. The prior session found a 21/22 default-grid detection before Progressive applied the 2017 lineup, persisted year 2026/real=false, and baseline colors retained even after historical naming. Verify those findings against current checkout during Phase 1. No compatibility code has been written by this scaffold.
 
Build: Visual Studio MSVC x64 via native/build.bat. quick builds DLL and four three-season suites, test builds DLL and full simulation/grid/history/plugin suite, tests omits DLL; plugin/history targets are narrow. Preview: native\build.bat preview native\build\progressive-preview en 6 (build.bat changes cwd to native; prefer an absolute output path). Existing fake_game.hpp, fake_career.hpp, core_stub.cpp. No separately configured lint command; git diff --check is whitespace only. Packaging and install are separate gates, not part of ordinary verification.
 
Role selectors: planner locked 6.2 Astra medium; implementation/test/reviewer model and effort require user selection before dispatch. Native overlay is not React, Base UI not applicable; preserve existing visual grammar. Figma optional only if substantial redesign requested.

