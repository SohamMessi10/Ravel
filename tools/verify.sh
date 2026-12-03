#!/bin/zsh
# Clean-builds and tests each preset, printing one summary line per preset and only the
# warning, error and failure lines. Exits non-zero if anything failed or warned.
# Usage: zsh tools/verify.sh [preset ...]    (default: debug release asan)
cd "${0:A:h}/.."
if (( $# )); then presets=("$@"); else presets=(debug release asan); fi
failed=0
for p in $presets; do
    if [[ ! -d build/$p ]] && ! cmake --preset $p > /dev/null; then
        print "$p: CONFIGURE FAILED"; failed=1; continue
    fi
    build_log=$(cmake --build --preset $p --clean-first 2>&1)
    build_rc=$?
    warnings=$(print -r -- "$build_log" | grep -E "warning:|error:")
    if (( build_rc != 0 )); then
        print "$p: BUILD FAILED"; print -r -- "$warnings" | head -n 20; failed=1; continue
    fi
    test_log=$(ctest --preset $p --output-on-failure 2>&1)
    test_rc=$?
    print "$p: $(print -r -- "$warnings" | grep -c .) warning lines | $(print -r -- "$test_log" | grep -E 'tests passed')"
    if [[ -n $warnings ]]; then print -r -- "$warnings" | head -n 20; failed=1; fi
    if (( test_rc != 0 )); then print -r -- "$test_log" | grep -E "FAIL:|\(Failed\)" | head -n 20; failed=1; fi
done
if (( failed )); then print "VERIFY FAILED"; else print "VERIFY OK"; fi
exit $failed
