# Rule: architecture

Modules depend downward only (LFGameplay->LFCore). Nakama = control plane, not simulator (ADR-0002). Modular monolith first; services only on measured need. ADRs in Documentation/DECISIONS/ for hard-to-reverse choices.

Enforcement: hooks/CI where automatable (format, tests, secret scan); code review otherwise. Violations need a documented exception + ADR.
