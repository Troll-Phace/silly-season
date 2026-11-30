# Local backlog
No write authority to the upstream repository; issue_repository is null. Keep verified deferred findings here with evidence, severity, type, done criteria and disposition. Deduplicate, classify critical/high/medium/low, resolve blockers before close. Only publish to an explicitly approved user-owned fork and verify remote identity.
 
- PC-01 high bug: early default-grid year detection; prior log showed default grid 21/22 then delayed 2017 lineup. Done: deterministic delayed-ready fixture refuses premature year commit, then confirms one correct year. Phase PC2.
- PC-02 high bug: persisted misidentified year and real flag on existing save. Done: isolated migration idempotently preserves completed rounds/points and confirms historical rules. Phase PC3.
- PC-03 medium bug: team names and codes/colors not consistently era-aware. Done: synthetic historical mappings and overlay previews pass. Phase PC4.
- PC-04 high test: year transitions and final historical-year handoff. Done: boundary fixtures and non-Progressive suite pass. Phase PC5.


PC1 triage evidence for PC-01 through PC-03 is in [the readiness investigation](PC1.md). PC-01 is reproduced and its PC2 fix is blocked pending a verified provider completion or snapshot contract covering resume and slot changes. PC-02 is reproduced in both synthetic save copies and on synthetic reload. PC-03 has two causes: a stale year selects modern team labels, and historical setup retains the baseline colors even when the year is correct. The existing PC3 and PC4 acceptance criteria still apply.
