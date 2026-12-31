#!/usr/bin/env bash
# Builds dist/TH02PSP/EBOOT.PBP. Run inside Ubuntu (WSL).
set -euo pipefail
cd "$(dirname "$0")"
export PSPDEV="${PSPDEV:-$HOME/pspdev}"
export PATH="$PATH:$PSPDEV/bin"
mkdir -p build dist/TH02PSP build/scripted build/menus build/extra

# Tests that run on the PC, with checks for memory mistakes.
test_flags=(-std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover)
build_test() {
	g++ "${test_flags[@]}" "tests/$1.cpp" "${@:2}" -o "build/$1"
}
jobs=()
build_test frame_pacer_test & jobs+=($!)
build_test button_gate_test & jobs+=($!)
build_test data_file_test src/data_file.cpp src/clip.cpp & jobs+=($!)
build_test game_test src/game/*.cpp & jobs+=($!)
build_test play_test src/data_file.cpp src/clip.cpp src/game/*.cpp & jobs+=($!)
build_test save_test src/save.cpp & jobs+=($!)
build_test mixer_test src/data_file.cpp src/clip.cpp src/mixer.cpp & jobs+=($!)
for job in "${jobs[@]}"; do wait "$job"; done
./build/frame_pacer_test
./build/button_gate_test
./build/data_file_test
./build/game_test
./build/save_test
./build/mixer_test dist/TH02PSP/TH02.DAT
# One run per difficulty (including Extra).
jobs=()
for rank in 0 1 2 3 4; do
	./build/play_test dist/TH02PSP/TH02.DAT $rank & jobs+=($!)
done
for job in "${jobs[@]}"; do wait "$job"; done

# The other builds are the same program playing by itself, for run_ppsspp.ps1.
build_psp() {
	psp-cmake -S . -B "build/$1" -DCMAKE_BUILD_TYPE=Release -DSCRIPTED_INPUT="$2" > "build/$1.log"
	cmake --build "build/$1" -j"$(($(nproc) / 3))" >> "build/$1.log" 2>&1
}
jobs=()
build_psp psp 0 & jobs+=($!)
build_psp psp_menus 2 & jobs+=($!)
build_psp psp_scripted 1 & jobs+=($!)
build_psp psp_extra 3 & jobs+=($!)
failed=0
for job in "${jobs[@]}"; do wait "$job" || failed=1; done
grep -h -A8 -E "warning|error" build/psp.log build/psp_scripted.log build/psp_menus.log build/psp_extra.log || true
[ "$failed" = 0 ]
cp build/psp/EBOOT.PBP dist/TH02PSP/
cp build/psp_scripted/EBOOT.PBP build/scripted/
cp build/psp_menus/EBOOT.PBP build/menus/
cp build/psp_extra/EBOOT.PBP build/extra/
if [ -f dist/TH02PSP/TH02.DAT ]; then
	cp dist/TH02PSP/TH02.DAT build/scripted/
	cp dist/TH02PSP/TH02.DAT build/menus/
	cp dist/TH02PSP/TH02.DAT build/extra/
fi
ls -l dist/TH02PSP/EBOOT.PBP
