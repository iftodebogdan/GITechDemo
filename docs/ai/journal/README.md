# AI work journal

A record of work done in this repository by AI agents: one file per task, oldest first. It holds decisions and lessons, not command logs. How the engine works now is in [ARCHITECTURE.md](../../ARCHITECTURE.md).

Entries describe the state **at the time they were written**. Where a later entry disagrees with an earlier one, the later one wins.

## Entries

| Date | Entry | Agent |
|---|---|---|
| 2026-12-15 | [Split the repository into engine and client](2026-12-15-repo-split.md) | local Qwen model |
| 2026-12-16 | [Flatten the engine repository](2026-12-16-flatten-engine-repo.md) | local Qwen model |
| 2026-12-20 | [Reorganize the engine folders](2026-12-20-engine-reorganization.md) | Claude |
| 2026-12-20 | [Architecture document, journal and agent rules](2026-12-20-ai-docs.md) | Claude |
| 2026-12-20 | [Fix command line rebuild of the tools solution](2026-12-20-rebuild-fix.md) | Claude |
| 2026-12-20 | [Commit the split, audit the reorganization, new README](2026-12-20-split-commit-and-readme.md) | Claude |

## Adding an entry

Create `YYYY-MM-DD-short-slug.md` in this folder and add a row at the bottom of the table. Keep user names, email addresses and machine-specific paths out: this repository is public.

```markdown
# <Title>

- **Date:** YYYY-MM-DD
- **Agent:** <model or tool>

## Request
What was asked, in a sentence or two.

## Changes
What is different now.

## Decisions
What was chosen, and why.

## Verification
What was actually run or checked, and what was not.

## Open items
What is left, including problems found but not fixed.
```
