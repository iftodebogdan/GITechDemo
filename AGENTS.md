# Instructions for AI agents

Synesthesia3D: a Direct3D 9 rendering engine (C++, Windows DLL) and its two asset tools. The demo application that uses it, GITechDemo, lives in a separate repository (the "client repo").

## Start here

1. Read [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) before reading sources: sections 1 to 3, then those your task touches.
2. For why things are the way they are, see the [work journal](docs/ai/journal/README.md).

## Keep the records current

- **Update `docs/ARCHITECTURE.md` in the same change** whenever files, structure, public API, build settings, file formats or behaviour change. If it disagrees with the code, the code wins: fix the document.
- Known defects are in [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md). Delete an entry when you fix it; add defects you find and do not fix.
- Journal entries are the **exception**, not the norm: add one (template in `docs/ai/journal/README.md`) only for a large or complex task. Not for builds, checks, commits or small fixes.
- This repository is public. No user names, email addresses or machine-specific paths in documents.

## Conventions

- Folder names are lowercase. No `S3D` prefix on file names.
- Public headers in `include/Synesthesia3D/`, private ones in `src/`. Vendored code in `external/`; do not restyle it.
- A new source file goes into the project **and** its `.filters` file (the engine's list is `Synesthesia3D.vcxitems`).
- Headers start with `#pragma once`.
- Keep CRLF line endings and UTF-8 BOMs. Git Bash `sed -i` strips CRLF: check after scripted edits.
- Warnings are errors.

## Build and verify

```text
MSBuild.exe Synesthesia3DTools.sln -m -p:Configuration=<Debug|Release> -p:Platform=<Windows_x64|Windows_x86>
```

- A change to project files, headers or folders needs a build on both platforms of `Debug` and `Release` here, and of all three configurations in the client repo. The engine's `Profile` configuration is only built through the client.
- There are no automated tests. A change in behaviour is verified by running the client.

## Git

No commits or pushes unless asked. No AI attribution in commit messages or pull request descriptions (no `Co-Authored-By` or "generated with" lines): the journal records what agents did.
