# Code style
Follow existing MSVC C++ conventions, UTF-8, stable names and small functions. Validate data schema, year range, unique slot identity and unknown fields. Keep plugin lifecycle glue separate from pure market logic. No new dependencies without justification; no global mutation during unresolved readiness. Preserve English/Spanish localization and upstream license. Use explicit errors, capped diagnostics and deterministic fixtures.

