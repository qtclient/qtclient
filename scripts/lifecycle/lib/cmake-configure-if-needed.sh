#!/usr/bin/env bash
# Run a CMake configure only when the build tree is missing or the fingerprint changed.
# Ninja still reconfigures automatically when CMakeLists.txt / CONFIGURE_DEPENDS inputs change.
#
# Usage:
#   cmake-configure-if-needed.sh <build-dir> <fingerprint> -- <configure command...>
#
# Force: TIBIA_FORCE_CMAKE=1 (or FORCE_CMAKE=1)
#
# Apple Clang rejects a PCH built by a different compiler branch, and also
# rejects a PCH whose SDK headers changed mtime. Ninja does not notice an
# in-place Xcode/CLT upgrade, so a matching fingerprint still fails the next
# build. Drop *.pch when CMAKE_CXX_COMPILER's version or the active SDK
# libc++ header stamp changes.
set -euo pipefail

if [[ $# -lt 3 ]]; then
	echo "usage: $0 <build-dir> <fingerprint> -- <configure command...>" >&2
	exit 2
fi

BUILD_DIR="$1"
FINGERPRINT="$2"
shift 2
if [[ "${1:-}" != "--" ]]; then
	echo "$0: expected '--' before configure command" >&2
	exit 2
fi
shift

MARKER="$BUILD_DIR/.tibia-configure.sha"
FORCE=0
case "${TIBIA_FORCE_CMAKE:-${FORCE_CMAKE:-}}" in
	1 | true | TRUE | yes | YES | on | ON) FORCE=1 ;;
esac

current=""
if [[ -f "$MARKER" ]]; then
	current="$(cat "$MARKER")"
fi

need=0
if [[ "$FORCE" -eq 1 ]]; then
	need=1
	echo "[cmake] FORCE_CMAKE set — reconfigure"
elif [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
	need=1
elif [[ -z "$current" ]]; then
	need=1
elif [[ "$current" != "$FINGERPRINT" ]]; then
	need=1
	echo "[cmake] configure fingerprint changed — reconfigure"
fi

if [[ "$need" -eq 1 ]]; then
	# A toolchain file is written into CMakeSystem.cmake on the first configure
	# and is not replaced by a later -DCMAKE_TOOLCHAIN_FILE.
	if [[ -f "$BUILD_DIR/CMakeCache.txt" ]]; then
		echo "[cmake] clearing cached toolchain"
		rm -rf "$BUILD_DIR/CMakeCache.txt" "$BUILD_DIR/CMakeFiles"
	fi
	"$@"
	mkdir -p "$BUILD_DIR"
	printf '%s\n' "$FINGERPRINT" >"$MARKER"
else
	echo "[cmake] configure up to date — skipping (build only; FORCE_CMAKE=1 to reconfigure)"
fi

# Clang embeds its version in each PCH and refuses a mismatch. The compiler
# path in CMakeCache stays /usr/bin/c++ across Xcode updates, so compare
# `c++ --version` and delete PCH outputs when it changes. Ninja then rebuilds them.
# A Command Line Tools / SDK refresh can leave that version string unchanged
# while libc++ header mtimes move; Clang then fails with "has been modified
# since the precompiled header was built".
compiler_path() {
	local cache="$BUILD_DIR/CMakeCache.txt"
	local cxx=""
	if [[ -f "$cache" ]]; then
		cxx="$(sed -n 's/^CMAKE_CXX_COMPILER:[^=]*=//p' "$cache" | head -1)"
	fi
	if [[ -z "$cxx" ]]; then
		cxx="${CXX:-c++}"
	fi
	printf '%s\n' "$cxx"
}

compiler_version_line() {
	"$(compiler_path)" --version 2>/dev/null | head -1 || true
}

# Stamp the libc++ header Clang actually includes. Path covers an Xcode vs
# Command Line Tools SDK switch; mtime covers an in-place SDK refresh.
macos_sdk_stamp() {
	[[ "$(uname -s)" == Darwin ]] || return 0
	local cxx header
	cxx="$(compiler_path)"
	header="$(
		printf '#include <system_error>\n' | "$cxx" -E -x c++ - -H 2>&1 \
			| sed -n 's/^[. ]* \(.*error_category\.h\)$/\1/p' \
			| head -1
	)" || true
	if [[ -n "$header" && -f "$header" ]]; then
		printf '%s\n%s\n' "$header" "$(stat -f %m "$header")"
	fi
}

drop_precompiled_headers() {
	local reason="$1"
	local pch_list
	pch_list="$(find "$BUILD_DIR" -name '*.pch' -print 2>/dev/null || true)"
	if [[ -n "$pch_list" ]]; then
		echo "[cmake] ${reason} — dropping precompiled headers"
		find "$BUILD_DIR" -name '*.pch' -delete
	fi
}

CXX_MARKER="$BUILD_DIR/.tibia-cxx-version"
cxx_now="$(compiler_version_line)"
if [[ -n "$cxx_now" ]]; then
	cxx_prev=""
	if [[ -f "$CXX_MARKER" ]]; then
		cxx_prev="$(cat "$CXX_MARKER")"
	fi
	if [[ "$cxx_prev" != "$cxx_now" ]]; then
		drop_precompiled_headers "C++ compiler is ${cxx_now}"
		printf '%s\n' "$cxx_now" >"$CXX_MARKER"
	fi
fi

SDK_MARKER="$BUILD_DIR/.tibia-sdk-stamp"
sdk_now="$(macos_sdk_stamp)"
if [[ -n "$sdk_now" ]]; then
	sdk_prev=""
	if [[ -f "$SDK_MARKER" ]]; then
		sdk_prev="$(cat "$SDK_MARKER")"
	fi
	if [[ "$sdk_prev" != "$sdk_now" ]]; then
		drop_precompiled_headers "macOS SDK headers changed"
		printf '%s\n' "$sdk_now" >"$SDK_MARKER"
	fi
fi
