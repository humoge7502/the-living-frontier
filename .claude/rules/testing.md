# Rule: testing

Compile + relevant tests + evidence before 'done'. Never disable/hide failing tests. Gates in TESTING.md. A feature without acceptance criteria is not started.

Enforcement: hooks/CI where automatable (format, tests, secret scan); code review otherwise. Violations need a documented exception + ADR.
