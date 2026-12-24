# Rule: cpp-standards

UE5 C++: PascalCase types, reflection macros correct, no gameplay logic in constructors, RAII/smart pointers, clang-format clean, compile with zero new warnings. Small functions, server checks in authority paths.

Enforcement: hooks/CI where automatable (format, tests, secret scan); code review otherwise. Violations need a documented exception + ADR.
