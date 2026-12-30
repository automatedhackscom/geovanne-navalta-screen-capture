#!/usr/bin/env bash
# Only builds/validates the optional face DLL. No downloads, no package installs.
set -u
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." || exit 1
mkdir -p logs dist || exit 1
log=logs/face_engine_build.log
main() {
    set -Eeuo pipefail
    stage=environment
    trap 'rc=$?; printf "[ERROR] Stage=%s, line=%s, exit=%s\n" "$stage" "$LINENO" "$rc" >&2; exit "$rc"' ERR
    fail() { echo "[ERROR] [$stage] $*" >&2; exit 1; }
    echo "[START] Geo Instant Screen Capture v1.5.4 face engine build"
    date
    echo "[PROJECT] $PWD"
    echo "[ENV] MSYSTEM=${MSYSTEM:-unset}"
    [[ "${MSYSTEM:-}" == UCRT64 ]] || fail "Use MSYS2 UCRT64 (not MINGW64/MSYS)."
    export PATH="/ucrt64/bin:$PATH"
    # Keep host custom package search paths from selecting another toolchain.
    unset PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
    export PKG_CONFIG_LIBDIR=/ucrt64/lib/pkgconfig:/ucrt64/share/pkgconfig
    [[ -x /ucrt64/bin/g++.exe ]] || fail "UCRT64 g++ missing."
    [[ -x /ucrt64/bin/pkg-config.exe ]] || fail "UCRT64 pkgconf missing."
    cxx=/ucrt64/bin/g++.exe
    pkg=/ucrt64/bin/pkg-config.exe
    "$cxx" --version
    "$pkg" --version
    [[ -f src/face_engine.cpp ]] || fail "Source missing."
    stage=opencv_detection
    selected=""
    for name in opencv5 opencv4 opencv; do
        if "$pkg" --exists "$name"; then selected=$name; break; fi
    done
    if [[ -z "$selected" ]]; then
        "$pkg" --list-all | grep -i opencv || true
        fail "No opencv5/opencv4/opencv package found in UCRT64. Run Install_Face_Tracking.cmd if missing."
    fi
    version=$("$pkg" --modversion "$selected")
    echo "[PASS] OpenCV package: $selected ($version)"
    echo "[PC DIR] $("$pkg" --variable=pcfiledir "$selected")"
    cflags=$("$pkg" --cflags "$selected")
    libs=$("$pkg" --libs "$selected")
    echo "[CFLAGS] $cflags"
    echo "[LIBS] $libs"
    # Parse pkgconf shell-escaped flags without eval; xargs supports quoted paths.
    tmp=$(mktemp -d dist/.face-build.XXXXXX)
    trap 'rm -rf -- "$tmp"' EXIT
    printf '%s\n' "$cflags" | xargs -r printf '%s\0' > "$tmp/cflags"
    printf '%s\n' "$libs" | xargs -r printf '%s\0' > "$tmp/libs"
    mapfile -d '' -t cv_cflags < "$tmp/cflags"
    mapfile -d '' -t cv_libs < "$tmp/libs"
    (( ${#cv_libs[@]} > 0 )) || fail "OpenCV linker flags empty."
    stage=compile_and_link
    echo "[BUILD] Compiling FaceDetectorYN / FaceRecognizerSF API and linking optional DLL"
    "$cxx" -std=c++20 -O2 -Wall -Wextra -shared "${cv_cflags[@]}" \
        -o "$tmp/GeoFaceEngine.dll" src/face_engine.cpp "${cv_libs[@]}" -Wl,--no-undefined
    [[ -s "$tmp/GeoFaceEngine.dll" ]] || fail "Compiler did not produce a DLL."
    echo "[PASS] DLL compile and link"
    stage=model_integrity
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Install_Face_Models.ps1 -VerifyOnly
    stage=smoke_build
    "$cxx" -std=c++20 -O2 -Wall -Wextra -static -D_WIN32_WINNT=0x0A00 -municode \
        tests/face_engine_smoke.cpp -o "$tmp/GeoFaceEngineSmoke.exe"
    stage=smoke_runtime
    runtime=$(cygpath -w /ucrt64/bin)
    echo "[RUNTIME] $runtime"
    # Match application loader behavior; Windows-native paths passed explicitly.
    MSYS2_ARG_CONV_EXCL='*' "$tmp/GeoFaceEngineSmoke.exe" "$(cygpath -aw "$tmp/GeoFaceEngine.dll")" "$runtime"
    echo "[PASS] Windows DLL, exports, ONNX models and detector inference"
    stage=publish
    printf '%s\r\n' "$runtime" > "$tmp/face_runtime_path.txt"
    # Replace the marker first; roll it back if DLL publication fails.
    had_marker=0
    if [[ -f dist/face_runtime_path.txt ]]; then
        cp -- dist/face_runtime_path.txt "$tmp/previous_marker"
        had_marker=1
    fi
    mv -f -- "$tmp/face_runtime_path.txt" dist/face_runtime_path.txt
    if ! mv -f -- "$tmp/GeoFaceEngine.dll" dist/GeoFaceEngine.dll; then
        if (( had_marker )); then
            mv -f -- "$tmp/previous_marker" dist/face_runtime_path.txt || echo "[ERROR] Restore runtime marker manually."
        else
            rm -f -- dist/face_runtime_path.txt || true
        fi
        fail "Cannot publish DLL. Close the application and retry."
    fi
    echo "[SUCCESS] dist/GeoFaceEngine.dll"
    echo "[SUCCESS] dist/face_runtime_path.txt"
}
# Keep compiler output live AND on disk; propagate the actual command/tee status.
set +e
( main ) 2>&1 | tee "$log"
statuses=("${PIPESTATUS[@]}")
if (( statuses[0] != 0 )); then exit "${statuses[0]}"; fi
exit "${statuses[1]}"
