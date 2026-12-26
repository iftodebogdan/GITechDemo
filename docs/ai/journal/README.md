# AI work journal

A record of the large or complex work done in this repository by AI agents: one file per such task, oldest first. It holds decisions and lessons, not command logs. How the engine works now is in [ARCHITECTURE.md](../../ARCHITECTURE.md).

Entries describe the state **at the time they were written**. Where a later entry disagrees with an earlier one, the later one wins.

## Entries

| Date | Entry | Agent |
|---|---|---|
| 2026-12-15 | [Split the repository into engine and client](2026-12-15-repo-split.md) | local Qwen model |
| 2026-12-20 | [Reorganize the engine folders](2026-12-20-engine-reorganization.md) | local Qwen model, Claude |
| 2026-12-20 | [Architecture document, journal and agent rules](2026-12-20-ai-docs.md) | Claude |
| 2026-12-26 | [Typed resource handles](2026-12-26-resource-handles.md) | Claude |

## Adding an entry

Most tasks do not get one. Write an entry only for large or complex work, such as a restructuring or a new subsystem, where the reasoning would help a later agent. Builds, checks, commits and small fixes do not qualify; when in doubt, leave it out.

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
