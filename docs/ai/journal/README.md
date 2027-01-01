# AI work journal

A record of the large or complex work done in this repository by AI agents: one file per such task, oldest first. It holds decisions and lessons, not command logs. How things work now is in the architecture documents of [GITechDemo](../../ARCHITECTURE.md) and the [framework](https://github.com/iftodebogdan/SynesthesiaFramework/blob/main/docs/ARCHITECTURE.md).

Entries describe the state **at the time they were written**. Where a later entry disagrees with an earlier one, the later one wins.

## Entries

| Date | Entry | Agent |
|---|---|---|
| 2026-12-23 | [Reorganize the client and extract the framework](2026-12-23-framework.md) | Claude |
| 2026-12-27 | [Replace gainput and the Win32 window code with SDL3](2026-12-27-sdl3.md) | Claude |
| 2026-12-27 | [Give the framework and the graphics layer their own repositories](2026-12-27-three-repositories.md) | Claude |
| 2026-12-28 | [Generate the projects with Sharpmake](2026-12-28-sharpmake.md) | Claude |
| 2026-12-29 | [Get external libraries from vcpkg](2026-12-29-vcpkg.md) | Claude |
| 2027-01-01 | [Replace GMTL with GLM](2027-01-01-glm.md) | Claude |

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
