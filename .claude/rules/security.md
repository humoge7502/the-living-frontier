# Rule: security

No secrets in git. Parameterized SQL. Validate all inputs. Rate-limit auth/economy. Generic errors, redacted logs. Unreal MCP localhost-only. See SECURITY.md.

Enforcement: hooks/CI where automatable (format, tests, secret scan); code review otherwise. Violations need a documented exception + ADR.
