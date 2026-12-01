# Uploaded Stage 22 source archive inventory

Reviewed the user-supplied `TU24_Windows_Combined.zip`.

## Archive checks

- ZIP opens successfully.
- 1,411 entries total, including directory entries.
- 1,364 files.
- 767 files outside the local `build/` directory.
- The archive includes the CMake project, Windows app entry points, runtime source, headers, tests, reports, build scripts, and generated PPC translation units.
- `generated_cpp/` contains 165 source files, approximately 129.83 MiB uncompressed.
- `third_party/` contains 472 files, approximately 8.6 MiB uncompressed.
- The archive also contains local build outputs under `build/`; these should not be committed.

## Stage 22 scope

The included `README_STAGE22.md` describes a loader that reserves a 4 GiB guest address space, maps the Xbox 360 PowerPC PE image, and installs the PPC function lookup table. Its stated validation is an image-mapping smoke test. It explicitly does not start `_xstart` or establish a playable Windows game.

## Repository import status

This inventory documents the inspected upload; it does not claim that the 767 source files have been imported into this repository yet. The source archive is substantially larger than a practical set of individual GitHub contents-API edits, especially the generated PPC sources. A bulk Git push or GitHub Actions artifact/release upload is the appropriate way to import the full source tree.

## Proprietary game files

The user's Library contains `default.xex` and `default.xexp`, but those are game files, not project source. They must remain outside this public source repository. The user should keep their own legally obtained copies locally for testing.
