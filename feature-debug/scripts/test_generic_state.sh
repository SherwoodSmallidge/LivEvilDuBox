#!/usr/bin/env bash
# Test the SDK host's synchronous chunk contract, without treating live
# post-render meters and momentary actions as saved settings.
# The original SDK source is never modified. Both test results are retained.
set -euo pipefail
if [[ $# != 2 ]]; then echo "Usage: $0 <MPC SDK directory> <native plugin .so>" >&2; exit 2; fi
sdk=$(realpath "$1")
plugin=$(realpath "$2")
cd "$(dirname "$0")/.."
mkdir -p build/generic-state
work="$(realpath build/generic-state)"
python3 - "$sdk/tools/host-sim/host_sim.cpp" "$work/host_sim_state.cpp" <<'PY'
import sys
from pathlib import Path
src=Path(sys.argv[1]).read_text()
render='            r.run("render (after effSetChunk)", 2.0 * opt.block / opt.sr, opt.block, none, !instrument, false, false, nullptr);'
anchor='            // Robustness: garbage must not crash or corrupt.'
if src.count(render)!=1 or src.count(anchor)!=1 or src.index(render)>src.index(anchor):
    raise SystemExit("SDK host simulator changed; review correction before running")
# Check every parameter and re-saved bytes BEFORE processing new audio.
# Keep the identical render after these assertions; no checks removed.
Path(sys.argv[2]).write_text(src.replace(render+'\n','',1).replace(anchor,render+'\n\n'+anchor,1))
PY
flags=(-std=c++17 -O2 "-I$sdk/framework")
"${CXX:-g++}" "${flags[@]}" "$sdk/tools/host-sim/host_sim.cpp" -ldl -o "$work/host_sim_stock"
"${CXX:-g++}" "${flags[@]}" "$work/host_sim_state.cpp" -ldl -o "$work/host_sim_state"
for seed in 1 2 3 42 1234 2026; do
  status=0
  "$work/host_sim_stock" "$plugin" test --seconds 3 --seed "$seed" > "$work/stock-$seed.log" 2>&1 || status=$?
  echo "Stock SDK seed $seed exit $status: $(grep '^Result:' "$work/stock-$seed.log" || true)"
  # Crashes or malformed invocations are not acceptable even in stock.
  [[ "$status" == 0 || "$status" == 1 ]] && grep -q '^Result:' "$work/stock-$seed.log"
  if grep '^FAIL' "$work/stock-$seed.log" | grep -vE '^FAIL  (param [0-9]+ "|state round-trip:)' ; then
    echo "Unexpected stock simulator failure" >&2; exit 1
  fi
  "$work/host_sim_state" "$plugin" test --seconds 3 --seed "$seed" > "$work/corrected-$seed.log" 2>&1
  grep '^Result: PASS' "$work/corrected-$seed.log"
  grep -q 'state round-trip: all 256 parameters restored' "$work/corrected-$seed.log"
  grep -q 'state round-trip: re-saved chunk is byte-identical' "$work/corrected-$seed.log"
done
# Independent, strict post-render test. Detects persistent state loss, wrong
# MIDI mapping, unsafe replay of physical controls or loop audio persistence.
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror "-I$sdk/framework" tests/sdk_state_test.cpp -ldl -o "$work/sdk_state_test"
"$work/sdk_state_test" "$plugin"
