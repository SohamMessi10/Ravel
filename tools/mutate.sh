#!/bin/zsh
# Proves tests can fail: applies one sed substitution to a source file, builds the debug preset,
# runs the CTest tests matching a regex, then restores the file byte for byte and rebuilds.
# Usage: zsh tools/mutate.sh <file> <sed-substitution> <ctest-regex>
# Prints MUTATION CAUGHT (exit 0) or MUTATION NOT CAUGHT / NOT APPLIED / DOES NOT COMPILE (exit 1).
if (( $# != 3 )); then print "usage: zsh tools/mutate.sh <file> <sed-substitution> <ctest-regex>"; exit 2; fi
cd "${0:A:h}/.."
file=$1 substitution=$2 tests=$3
backup=$(mktemp) || exit 2
cp "$file" "$backup" || exit 2
trap 'cp "$backup" "$file"; rm -f "$backup"' EXIT
# GNU Make 3.81 here compares file times to the second (#65): a source changed in the same second as
# its last build looks up to date and is not recompiled. Waiting a second before each change makes the
# mutant, and the restored file, strictly newer than every earlier build output.
sleep 1
sed -i '' "$substitution" "$file"
if cmp -s "$file" "$backup"; then print "MUTATION NOT APPLIED: the substitution matched nothing"; exit 1; fi
if ! cmake --build --preset debug > /dev/null 2>&1; then
    result="MUTANT DOES NOT COMPILE"; rc=1
else
    out=$(ctest --preset debug -R "$tests" --output-on-failure 2>&1)
    if (( $? != 0 )); then result="MUTATION CAUGHT"; rc=0; else result="MUTATION NOT CAUGHT"; rc=1; fi
fi
sleep 1
cp "$backup" "$file"
cmake --build --preset debug > /dev/null 2>&1 || { print "REBUILD AFTER RESTORE FAILED"; exit 2; }
print "$result"
[[ -n ${out:-} ]] && print -r -- "$out" | grep -E "FAIL:" | head -n 5
exit $rc
