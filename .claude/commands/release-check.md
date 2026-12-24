---
description: Release-readiness per TESTING/DEPLOYMENT: green CI, security scan, clean package + install + rollback proof, known-issues review.
argument-hint: [optional scope]
---

# /release-check

Release-readiness per TESTING/DEPLOYMENT: green CI, security scan, clean package + install + rollback proof, known-issues review. Verdict: READY or NOT READY with blockers.

Arguments: $ARGUMENTS

Always: inspect current repo state first, cite evidence (files, commands, outputs), and update CURRENT_STATUS.md if status/blockers changed. Never claim completion without verification.
