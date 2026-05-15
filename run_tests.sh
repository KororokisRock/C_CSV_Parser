#!/bin/bash

echo "CSV Reader Test Suite"
echo ""

if [ ! -d "tests" ]; then
    echo "Error: tests/ directory not found"
    exit 1
fi

if [ ! -f "./csvreader" ]; then
    echo "Error: csvreader executable not found. Please compile first."
    exit 1
fi

passed=0
failed=0

for f in tests/*.csv; do
    if [ -f "$f" ]; then
        filename=$(basename "$f")
        echo "Test: $filename"
        ./csvreader "$f"
        exit_code=$?
        
        if [ $exit_code -eq 0 ]; then
            passed=$((passed + 1))
        else
            failed=$((failed + 1))
            echo "WARNING: Program exited with code $exit_code"
        fi
        echo ""
    fi
done

echo "Test Summary"
echo "Passed: $passed"
echo "Failed: $failed"
echo "Total: $((passed + failed))"

if [ $failed -eq 0 ]; then
    echo "All tests completed successfully!"
    exit 0
else
    echo "Some tests failed or returned errors."
    exit 1
fi