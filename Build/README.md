# Building and editing

Use CMake 4.4.5 or newer and Ninja with GCC, Clang, or Visual Studio 2022
Build Tools (Desktop development with C++ and a Windows SDK). FASTBuild is
optional and only used by the `fastbuild-dev` preset.

For the usual build and test paths on Windows or Linux:

```sh
cmake --workflow --preset dev
cmake --workflow --preset test
```

The `dev` workflow builds without compiling tests. The `test` workflow enables,
builds, and runs the native suite in one build directory. Tests do not require
GoogleTest; to add the optional GoogleTest cases, initialize the pinned
`ThirdParty/GoogleTest` submodule and configure with
`-DSIR_WITH_GOOGLETEST=ON`:

```sh
cmake --preset test -DSIR_WITH_GOOGLETEST=ON
cmake --build --preset test
ctest --preset test --output-on-failure
```

To use a specific compiler, select it on the first configure of a clean preset
directory, for example `cmake --preset test -DCMAKE_C_COMPILER=clang
-DCMAKE_CXX_COMPILER=clang++`. Compiler and platform presets remain available
for qualification. The Clang toolchain uses the GCC runtime reported by `g++`;
override `SIR_CLANG_GCC_INSTALL_DIR` when using another GCC installation.
Optional SDKs remain opt-in.

On Windows, run the same workflows from an x64 Developer PowerShell to use the
active MSVC toolchain. For a Visual Studio solution instead of Ninja, configure
with `vs2022` and build with `cmake --build --preset vs2022 --config Debug`.
To include tests in that multi-config build, add `-DSIR_BUILD_TESTS=ON` during
configuration and run CTest with `ctest --test-dir out/Windows/vs2022 -C Debug`.
Visual Studio generators do not export `compile_commands.json`; use a Ninja
preset for clangd.

In VS Code, install the recommended CMake Tools, C/C++, and clangd extensions.
Run **CMake: Select Configure Preset**, select the host/compiler preset, then
configure and select the corresponding build preset. CMake Tools activates the
Visual Studio developer environment on Windows. Ctrl+Shift+B builds; the test
task runs CTest against the selected build directory and configuration. Select
a CMake launch target and the Linux/GDB or Windows/MSVC debug configuration.
GDB must be installed for Linux debugging.

clangd uses the selected CMake build directory. After switching compilers,
run **clangd: Restart language server**. Workspace analysis settings support
clangd 18 and newer. The Linux query-driver allowlist covers /usr/bin GCC and
Clang; add an explicit trusted compiler path when using another installation.
For Visual Studio generator IntelliSense, disable clangd and set
`C_Cpp.intelliSenseEngine` to `default`; CMake Tools supplies target settings.

The pinned LLVM 23 standards/coverage presets are separate from normal builds.
Successful configuration does not imply the current source tree compiles;
compiler errors and unbuilt test executables must be resolved before CTest can
run the complete suite. MSVC configurations require validation on Windows.
