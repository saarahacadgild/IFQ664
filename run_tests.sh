#!/bin/bash
# run_tests.sh - builds the exhaustive search program and runs the hand-checked tests.
# Usage:  bash run_tests.sh
# Needs:  gcc, and exhaustive_text_reconstruction.c in the same folder.

set -e
gcc -O2 -Wall -Wextra -o exhaustive_text_reconstruction exhaustive_text_reconstruction.c
echo "Compiled OK"
echo

pass=0
fail=0

# run_test <name> <expected output (use \n between lines)> <fragments (use \n between lines)>
run_test () {
    name="$1"
    expected="$(printf "$2")"
    printf "$3" > "test_$name.txt"
    actual="$(./exhaustive_text_reconstruction "test_$name.txt" 2>/dev/null)"
    if [ "$actual" == "$expected" ]; then
        echo "PASS  $name"
        pass=$((pass+1))
    else
        echo "FAIL  $name"
        echo "   expected: $(echo "$expected" | tr '\n' ' ')"
        echo "   actual:   $(echo "$actual" | tr '\n' ' ')"
        fail=$((fail+1))
    fi
}

run_test provided_example "abac"        "a\nb\nc\nac\nab\nba\n"
run_test single_fragment  "hello"       "hello\n"
run_test chain            "abcd"        "ab\nbc\ncd\n"
run_test duplicates       "abc"         "abc\nabc\nabc\n"
run_test contained        "abcd"        "abcd\nbc\n"
run_test two_way_tie      "abcd\ncdab"  "ab\ncd\n"
run_test blank_lines      "abc"         "ab\n\nbc\n\n"
run_test windows_endings  "abc"         "ab\r\nbc\r\n"

echo
echo "Passed: $pass   Failed: $fail"
