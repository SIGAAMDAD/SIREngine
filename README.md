# SIREngine

[![Native CI (develop)](https://github.com/SIGAAMDAD/SIREngine/actions/workflows/ci.yml/badge.svg?branch=develop)](https://github.com/SIGAAMDAD/SIREngine/actions/workflows/ci.yml?query=branch%3Adevelop)
[![Native CI (main)](https://github.com/SIGAAMDAD/SIREngine/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/SIGAAMDAD/SIREngine/actions/workflows/ci.yml?query=branch%3Amain)
[![Qualification and nightly](https://github.com/SIGAAMDAD/SIREngine/actions/workflows/qualification.yml/badge.svg?branch=develop)](https://github.com/SIGAAMDAD/SIREngine/actions/workflows/qualification.yml)
[![Codecov (develop)](https://codecov.io/gh/SIGAAMDAD/SIREngine/branch/develop/graph/badge.svg)](https://app.codecov.io/gh/SIGAAMDAD/SIREngine/tree/develop)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C.svg)](https://en.cppreference.com/w/cpp/17.html)
[![License: MPL 2.0](https://img.shields.io/badge/License-MPL%202.0-blue.svg)](LICENSE)

SIREngine is an open-source, general-purpose engine for building 2D and 3D games and interactive applications. Originating from Godot, the project is developing an independent native codebase while retaining a focus on accessible editing, flexible workflows, and cross-platform development.

The engine is designed to support projects of different scales and technical requirements. Its engineering priorities are predictable performance, efficient resource management, well-defined subsystem boundaries, and practical tools for creating, testing, and shipping content. No specific game, genre, or resource budget defines the engine's public architecture.

## Direction

SIREngine's development is organized around a small set of enduring goals:

- **An integrated authoring environment:** scene editing, asset importing, scripting, inspection, and debugging available from a coherent set of tools.
- **A configurable native runtime:** rendering, physics, audio, networking, and other systems with explicit dependencies and platform implementations.
- **Efficient resource use:** traceable memory ownership, reusable asset data, streaming, and instrumentation that makes runtime costs visible.
- **An open, extensible architecture:** clear interfaces for contributors and games to build specialized capabilities without changing unrelated engine systems.
- **Reliable engineering:** reproducible builds, compiler and runtime tests, versioned dependencies, and automated development checks.

These are design goals, not a claim that all of the corresponding systems have been implemented.

## Development status

The `develop` branch is a C++17 and CMake foundation with a minimal native application and unit tests. The complete editor and runtime are being developed as SIREngine-owned systems. Terrain is a built-in runtime subsystem alongside rendering, physics, audio and resource management; the terrain runtime and editor tools are still under development.

Development issues and milestones are tracked on [GitHub](https://github.com/SIGAAMDAD/SIREngine/issues). Stable architectural details are available in [Docs](Docs/README.md).

## Building

Requirements: CMake 4.4.5 or newer, Ninja, Git, and a supported Windows or Linux C/C++ toolchain. C++23 is selected when available; C++17 is supported as a fallback. FASTBuild is only needed for the optional `fastbuild-dev` preset. The native build has no mandatory external SDK or scripting runtime.

```sh
git clone --branch develop https://github.com/SIGAAMDAD/SIREngine.git
cd SIREngine
cmake --workflow --preset dev
cmake --workflow --preset test
```

`dev` performs a fast build without tests. `test` builds and runs the native test suite in one command. `release` builds an optimized executable; use `cmake --build --preset release --target package` to package it. To include the optional pinned GoogleTest cases, initialize `ThirdParty/GoogleTest` and configure with `-DSIR_WITH_GOOGLETEST=ON` before building. The current CMake configuration supports Windows and Linux; macOS is not yet supported. Optional SDKs are enabled separately when needed.

## Source organization

| Directory | Purpose |
| --- | --- |
| `Source/Core/` | Portable foundation and common engine services |
| `Source/Renderer/`, `Source/Terrain/`, `Source/Resources/` | Built-in graphics, terrain and resource ownership |
| `Source/World/`, `Source/Streaming/`, `Source/Mesh/` | World partition, streaming and geometry systems |
| `Source/Audio/`, `Source/Scripting/` | Audio and script-runtime integration |
| `Source/Editor/`, `Source/Terrain/Editor/` | Shared editor and terrain-specific authoring |
| `Source/Core/Platform/` | Operating-system services and platform integration |
| `Source/Main.cpp` | Native application entrypoint |
| `Build/` | CMake, toolchain and automation infrastructure |
| `ThirdParty/` | Pinned dependencies |
| `Tests/` | Native unit and integration tests |
| `Docs/` | Architecture, standards, decisions and milestones |

## Contributing and licensing

See [Contributing](CONTRIBUTING.md), [coding standards](Docs/Standards/cpp.md), and [governance](GOVERNANCE.md). SIREngine-owned source is licensed under the [Mozilla Public License 2.0](LICENSE); third-party components retain their own terms, as documented in [third-party notices](THIRD_PARTY_NOTICES.md).
