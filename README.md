# DefGame

DefGame is a Windows C++ prototype for AI-assisted graphics modernization in older PC games. The repository contains the application code, configs, helper scripts, and smoke tests needed to build and iterate on the tool from GitHub.

## What belongs in Git

- `src/`, `tests/`, `cmake/`, `config/`, `docs/`, `scripts/`
- `CMakeLists.txt` and other source-controlled project files

## What stays local

These paths are intentionally ignored and should not be pushed:

- `Game/` for installed game files and wrappers
- `sd-turbo-src/` for local model exports and weights
- `build/` for generated binaries, caches, and reports
- `.planning/` for local workflow notes and planning artifacts
- `kernel.errors.txt` and other machine-specific logs

## Local setup notes

- Update `config/games.ini` with the executable path for the game installed on your machine.
- Keep model assets outside Git and reference them through local config values such as `%LOCALAPPDATA%\\DefGame\\models\\...`.
- Python helper scripts live in `scripts/` and may create `__pycache__/`, which is ignored.

## Build

```powershell
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build --output-on-failure
```

## Publishing to GitHub

1. Create an empty repository on GitHub.
2. Add it as a remote:

```powershell
git remote add origin <YOUR_GITHUB_URL>
```

3. Commit the prepared files and push:

```powershell
git add .
git commit -m "Prepare DefGame for GitHub"
git push -u origin master
```
