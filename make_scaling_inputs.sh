#!/bin/bash
# make_scaling_inputs.sh - creates random test inputs of growing size and times the program.
# Usage:  bash make_scaling_inputs.sh
# Needs:  the compiled program ./exhaustive_text_reconstruction (run run_tests.sh first).
#
# Each input is N random fragments of length 6 over the alphabet {a,b,c}.
# A small alphabet makes overlaps likely, which is the interesting case.
# The results (time and search nodes) are what you use for the empirical section.

alphabet=(a b c)
len=6
RANDOM=2026          # fixed seed so results can be repeated

for N in 4 6 8 9 10 11 12; do
    file="scale_$N.txt"
    : > "$file"
    for ((i=0; i<N; i++)); do
        frag=""
        for ((k=0; k<len; k++)); do
            frag="$frag${alphabet[RANDOM % 3]}"
        done
        echo "$frag" >> "$file"
    done
    echo "=== N = $N fragments ==="
    start=$(date +%s.%N)
    timeout 120 ./exhaustive_text_reconstruction "$file" > /dev/null
    status=$?
    end=$(date +%s.%N)
    if [ $status -eq 124 ]; then
        echo "stopped after 120 seconds (too slow)"
    else
        printf "wall time: %.3f seconds\n" "$(echo "$end - $start" | bc)"
    fi
    echo
done
