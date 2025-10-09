#!/bin/bash
# Run all tests

set -e

echo "Running all tests..."
echo ""

pio test -e test_native

echo ""
echo "✅ All tests passed!"
