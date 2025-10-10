#!/bin/bash
# Build all targets

set -e

echo "Building all targets..."
echo ""

echo "=== Building HW1_0 ==="
pio run -e HW1_0

echo ""
echo "=== Building HW1_1 ==="
pio run -e HW1_1

echo ""
echo "=== Building HW1_1_test ==="
pio run -e HW1_1_test

echo ""
echo "=== Running test_native tests ==="
pio test -e test_native

echo ""
echo "✅ All builds and tests completed successfully!"
