# Instructions for AI agents

GITechDemo: a global illumination demo (C++, Direct3D 12, Direct3D 11, Vulkan and Direct3D 9, Windows). It is built from three layers, each in a repository of its own:

| Layer | Folder | Its own rules |
|---|---|---|
| the application | `src/`, `shaders/`, `assets/` | this file |
| the application framework, [SynesthesiaFramework](https://github.com/iftodebogdan/SynesthesiaFramework) | `framework/`, a git submodule | `framework/AGENTS.md` |
| the graphics layer, [Synesthesia3D](https://github.com/iftodebogdan/Synesthesia3D) | `framework/graphics/`, a submodule of the framework | its own `AGENTS.md` |

## Start here

1. Read [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) before reading sources: sections 1 to 3, then those your task touches.
2. If the task touches `framework/`, read its architecture document (`framework/docs/ARCHITECTURE.md`) too. Startup, the main loop, resources, shader constants and render passes are explained there.
3. For why things are the way they are, see the [work journal](docs/ai/journal/README.md).

## Keep the records current

- **Update the architecture document of the layer you change, in the same change**, whenever files, structure, build settings or behaviour change. If it disagrees with the code, the code wins: fix the document.
- Known defects are in [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md). The framework and the graphics layer have their own lists. Delete an entry when you fix it; add defects you find and do not fix.
- Journal entries are the **exception**, not the norm: add one (template in `docs/ai/journal/README.md`) only for a large or complex task. Not for builds, checks, commits or small fixes.
- This repository is public. No user names, email addresses or machine-specific paths in documents.

## Rules

- **Do not work around problems of the framework or the graphics layer in this repository.** Change them there when a clean solution needs that, and ask first if the change is large or touches their public API.
- Rendering techniques, the pipeline and the user interface's content belong to the application. What a second application would also need belongs to the framework, which must not know about GITechDemo.

## Conventions

- Folder names are lowercase.
- The projects are generated from the `*.sharpmake.cs` files, which take every source and shader in their folders. Run `generate.bat` after adding, moving or deleting one. Never edit a generated project.
- C++ headers start with `#pragma once`. Files that shaders include (`.hlsli`) need include guards, because `fxc` ignores it.
- Keep CRLF line endings and UTF-8 BOMs. Git Bash `sed -i` strips CRLF: check after scripted edits.
- Warnings are errors.

## Build and verify

```text
generate.bat
MSBuild.exe GITechDemo.sln -m -p:Configuration=<Debug|Profile|Release>
```

- After cloning, run `setup.bat` instead of `generate.bat` once. It also fetches the submodules and sets git options for them. On a PC that has not built the external libraries yet, both take about 10 minutes.
- Build configurations one after another, not at the same time: they write the same compiled assets and shaders.
- A change to the scripts, headers or folders needs all three configurations. A change in `framework/` also needs a build of its sample HelloShader, which has its own `generate.bat` and is not part of `GITechDemo.sln`.
- After a change that can affect the rendered image, build Release and run the render test, `tests\render_test.bat`. If the image is meant to change, run `tests\update_references.bat`, and show the user the new references. Other changes in behaviour are verified by running the application.

## Changes in more than one repository

- GITechDemo pins a commit of the framework, and the framework pins a commit of Synesthesia3D. A change in either of them only arrives here when the pins are moved.
- Commit and push from the bottom up: Synesthesia3D, SynesthesiaFramework, GITechDemo. A pinned commit has to be on GitHub before the commit that pins it.
- Open one pull request per repository, each pinning the newest commit of the branch below it. The check "Pinned commit" waits until the pull request below is merged.
- Never rewrite published history in any of the three, because a pinned commit must not disappear.
- After switching to another commit, run `git submodule update --init --recursive`, then `generate.bat`.
- Links from one repository to another are full GitHub links. Relative ones do not work across submodules there.

## Git

- No commits or pushes unless asked. No AI attribution in commit messages or pull request descriptions (no `Co-Authored-By` or "generated with" lines): the journal records what agents did.
- `main` only takes pull requests that GitHub has built successfully (`.github/workflows/build.yml`).
- The label `merge` means "merge this as soon as the build has passed" (`gh pr create --label merge`). `.github/workflows/merge.yml` then moves `main` forward to the pull request's last commit, unchanged, and starts a build of `main`. Without the label, a pull request is only built and stays open, for example because it is not finished. The label can be added later, and removing it in time stops the merge.
- Do not use GitHub's merge button or its auto-merge: they create new commits, and a pin in another repository would then point at one that is not on `main`. Only pull requests from forks need it, because the job leaves those alone.
- If `main` has moved on in the meantime, that job fails. Rebase the branch, push it with `--force-with-lease`, and move the pins that point to its old commits. `main` takes no merge commits.
