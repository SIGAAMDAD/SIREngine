#!/usr/bin/env bash
set -Eeuo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
manifest="$script_dir/Build/Bootstrap/dependencies.json"
profile="core"
preset=""
no_packages=0
skip_submodules=0
skip_cmake=0
no_configure=0
do_build=0
do_test=0
dry_run=0
with_x11=1
with_wayland=0
with_openal=0
with_mono=0
with_tbb=0
with_tools=0

usage() {
    cat <<'HELP'
Usage: ./Setup.sh [options]
  --profile core|development|all  Submodules; default core
  --preset NAME                   CMake configure/build/test preset
  --with-wayland                  Install Wayland headers and tooling
  --without-x11                   Skip X11 packages
  --with-openal | --with-mono | --with-tbb | --with-tools
  --no-system-packages            Do not run apt/dnf/pacman
  --skip-submodules               Do not initialize git submodules
  --skip-cmake-install            Require CMake >= manifest minimum already on PATH
  --no-configure                  Install/initialize only; no CMake configuration
  --build                         Configure and build with selected preset
  --test                          Configure, build and run CTest with selected preset
  --dry-run                       Show planned operations, make no changes
  --manifest PATH                 Project-specific dependency manifest
  -h | --help
For a complete submodule checkout, use --profile all (large download).
HELP
}
fail() { echo "ERROR: $*" >&2; exit 1; }
log() { printf '[setup] %s\n' "$*"; }
run() {
    if (( dry_run )); then
        printf '[dry-run]'; printf ' %q' "$@"; printf '\n'
    else
        "$@"
    fi
}

while (( $# > 0 )); do
    case "$1" in
        --profile) (( $# >= 2 )) || fail "--profile needs a value"; profile="$2"; shift 2 ;;
        --preset) (( $# >= 2 )) || fail "--preset needs a value"; preset="$2"; shift 2 ;;
        --manifest) (( $# >= 2 )) || fail "--manifest needs a value"; manifest="$2"; shift 2 ;;
        --with-wayland) with_wayland=1; shift ;;
        --without-x11) with_x11=0; shift ;;
        --with-openal) with_openal=1; shift ;;
        --with-mono) with_mono=1; shift ;;
        --with-tbb) with_tbb=1; shift ;;
        --with-tools) with_tools=1; shift ;;
        --no-system-packages) no_packages=1; shift ;;
        --skip-submodules) skip_submodules=1; shift ;;
        --skip-cmake-install) skip_cmake=1; shift ;;
        --no-configure) no_configure=1; shift ;;
        --build) do_build=1; shift ;;
        --test) do_test=1; do_build=1; shift ;;
        --dry-run) dry_run=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) fail "Unknown argument: $1" ;;
    esac
done
[[ -f "$manifest" ]] || fail "Missing manifest: $manifest"
[[ "$profile" =~ ^(core|development|all)$ ]] || fail "Invalid profile: $profile"
[[ "$(uname -s)" == Linux ]] || fail "This script is intended for Linux"

# A source checkout is expected to provide .gitmodules. The manifest makes
# this same bootstrap script reusable across projects.
manifest_query() {
    python3 - "$manifest" "$@" <<'PY'
import json, sys
from pathlib import Path
m = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
node = m
for part in sys.argv[2:]:
    node = node[part]
if isinstance(node, list):
    for value in node:
        print(value)
else:
    print(node)
PY
}

if ! command -v python3 >/dev/null 2>&1; then
    (( !no_packages )) || fail "Python 3 required to read the manifest; --no-system-packages cannot provide it"
    elevated=()
    if (( EUID != 0 )); then
        command -v sudo >/dev/null 2>&1 || (( dry_run )) || fail "sudo required to bootstrap Python 3"
        elevated=(sudo)
    fi
    if command -v apt-get >/dev/null 2>&1; then
        run "${elevated[@]}" apt-get update
        run "${elevated[@]}" apt-get install -y --no-install-recommends python3
    elif command -v dnf >/dev/null 2>&1; then
        run "${elevated[@]}" dnf install -y python3
    elif command -v pacman >/dev/null 2>&1; then
        run "${elevated[@]}" pacman -S --needed --noconfirm python
    else
        fail "Install Python 3 manually; no supported package manager detected"
    fi
    command -v python3 >/dev/null 2>&1 || (( dry_run )) || fail "Could not bootstrap Python 3"
fi

if [[ -z "$preset" ]]; then
    if command -v python3 >/dev/null 2>&1; then
        preset="$(manifest_query presets linux)"
    else
        preset="linux-clang"
    fi
fi

# Package installation uses the host package manager; no vcpkg required.
if (( !no_packages )); then
    if command -v apt-get >/dev/null 2>&1; then
        pm=apt
    elif command -v dnf >/dev/null 2>&1; then
        pm=dnf
    elif command -v pacman >/dev/null 2>&1; then
        pm=pacman
    else
        fail "Unsupported distribution; install packages manually and rerun --no-system-packages"
    fi
    groups=(base)
    (( with_x11 )) && groups+=(x11)
    (( with_wayland )) && groups+=(wayland)
    (( with_openal )) && groups+=(openal)
    (( with_mono )) && groups+=(mono)
    (( with_tbb )) && groups+=(tbb)
    (( with_tools )) && groups+=(tools)
    packages=()
    if command -v python3 >/dev/null 2>&1; then
        for g in "${groups[@]}"; do
            while IFS= read -r p; do packages+=("$p"); done < <(manifest_query linux_packages "$pm" "$g")
        done
    elif (( dry_run )); then
        log "Package list will be read from manifest after installing Python 3"
    fi
    if (( ${#packages[@]} )); then
        elevated=()
        if (( EUID != 0 )); then
            command -v sudo >/dev/null 2>&1 || (( dry_run )) || fail "sudo required for package installation"
            elevated=(sudo)
        fi
        case "$pm" in
            apt)
                run "${elevated[@]}" apt-get update
                run "${elevated[@]}" apt-get install -y --no-install-recommends "${packages[@]}"
                ;;
            dnf) run "${elevated[@]}" dnf install -y "${packages[@]}" ;;
            pacman) run "${elevated[@]}" pacman -S --needed --noconfirm "${packages[@]}" ;;
        esac
    fi
else
    log "System package installation disabled"
fi

if (( !skip_submodules )); then
    if [[ ! -f "$script_dir/.gitmodules" ]] || [[ ! -e "$script_dir/.git" ]]; then
        (( dry_run )) || fail "No Git checkout/.gitmodules found; use a clone --recurse-submodules or --skip-submodules"
        log "Git checkout with .gitmodules required for real submodule initialization"
    fi
    if [[ "$profile" == all ]]; then
        run git -C "$script_dir" submodule update --init --recursive
    else
        if command -v python3 >/dev/null 2>&1; then
            mapfile -t modules < <(manifest_query submodules core)
            if [[ "$profile" == development ]]; then
                mapfile -t extra < <(manifest_query submodules development)
                modules+=("${extra[@]}")
            fi
            # Only the project manifest defines these paths. Avoid unbounded URLs.
            run git -C "$script_dir" submodule update --init --recursive -- "${modules[@]}"
        else
            (( dry_run )) || fail "Python 3 is required for submodule selection"
        fi
    fi
fi

if (( no_configure )); then
    log "Bootstrap operations finished. Profile=$profile, preset=$preset, configure=0, build=0, test=0"
    exit 0
fi

cmake_minimum="$(command -v python3 >/dev/null 2>&1 && manifest_query cmake minimum || echo 4.4.5)"
cmake_version="$(command -v python3 >/dev/null 2>&1 && manifest_query cmake portable_version || echo 4.4.5)"
cmake_ok=0
if command -v cmake >/dev/null 2>&1; then
    version="$(cmake --version | head -1 | awk '{print $3}')"
    if command -v python3 >/dev/null 2>&1 && python3 -c 'import sys; a=tuple(map(int,sys.argv[1].split(".")[:3])); b=tuple(map(int,sys.argv[2].split(".")[:3])); sys.exit(0 if a>=b else 1)' "$version" "$cmake_minimum"; then
        cmake_ok=1
    fi
fi
if (( !cmake_ok )); then
    (( !skip_cmake )) || fail "CMake >= $cmake_minimum is required; see https://cmake.org/download/"
    arch="$(uname -m)"
    case "$arch" in
        x86_64) suffix=linux-x86_64; hash_key=linux_x86_64_sha256 ;;
        aarch64) suffix=linux-aarch64; hash_key=linux_aarch64_sha256 ;;
        *) fail "No pinned portable CMake artifact for Linux $arch" ;;
    esac
    tool_dir="$script_dir/out/bootstrap/tools/cmake-$cmake_version"
    cmake_bin="$tool_dir/bin/cmake"
    if [[ ! -x "$cmake_bin" ]]; then
        archive="$script_dir/out/bootstrap/downloads/cmake-$cmake_version-$suffix.tar.gz"
        url="https://github.com/Kitware/CMake/releases/download/v$cmake_version/cmake-$cmake_version-$suffix.tar.gz"
        hash="$(manifest_query cmake "$hash_key")"
        run mkdir -p "$(dirname "$archive")" "$tool_dir"
        run curl -fL --retry 3 "$url" -o "$archive"
        run bash -c 'printf "%s  %s\n" "$1" "$2" | sha256sum --check --status' _ "$hash" "$archive"
        run tar -xzf "$archive" -C "$tool_dir" --strip-components=1
    fi
    export PATH="$tool_dir/bin:$PATH"
fi

if (( !no_configure )); then
    [[ -f "$script_dir/CMakePresets.json" ]] || fail "Missing CMakePresets.json in project root"
    # The manifest's CMake preset remains the source of backend choices.
    run cmake --preset "$preset" -S "$script_dir"
    if (( do_build )); then run cmake --build --preset "$preset"; fi
    if (( do_test )); then run ctest --preset "$preset" --output-on-failure; fi
fi

log "Bootstrap operations finished. Profile=$profile, preset=$preset, configure=$((!no_configure)), build=$do_build, test=$do_test"
