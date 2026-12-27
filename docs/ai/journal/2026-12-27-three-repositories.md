# Give the framework and the graphics layer their own repositories

- **Date:** 2026-12-27
- **Agent:** Claude

## Request

Publish the reorganized demo, its framework and its graphics layer as three repositories, and split the history between them.

## Changes

- [SynesthesiaFramework](https://github.com/iftodebogdan/SynesthesiaFramework) is the former `framework/` folder. It is a submodule in the same place.
- [Synesthesia3D](https://github.com/iftodebogdan/Synesthesia3D) is a submodule of the framework, as before. It used to be called an engine, but it only handles graphics, so the documents now call it a graphics layer. Older journal entries and commit messages keep the old word.
- GITechDemo stays in its old repository. Its history continues from the last commit of the undivided one, so old versions, tags and releases are unaffected.

## Decisions

- **The demo keeps the old repository**, because the stars, forks, releases and links are about the demo.
- **The framework and the graphics layer got filtered histories.** They contain the earlier versions of their files under their old paths, back to 2015. Commits that changed nothing in them were dropped, so many old messages also mention changes that are not there. Those are in this repository.
- **Every commit since 2026-12-20 pins the commits of the framework and of Synesthesia3D that belong to it**, so it can still be checked out and built. The first one is an exception: it expected Synesthesia3D in a separate folder. Older commits contain it themselves.
- The commits since then were made in a private repository. They got new hashes here, and hashes mentioned in messages were translated.
- The history of Synesthesia3D leaves out the DirectX help files, which made up most of its size.

## Verification

- Every commit since 2026-12-20 was compared with its original, file by file, across all three repositories. Only the submodule settings and the help files differ. Authors, dates and messages are unchanged.
- Fresh clones of the demo and of the framework build in all configurations, and the demo renders the same pictures as before.

## Open items

- Builds on GitHub for every change.
