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
echo "=== Building test_native ==="
pio run -e test_native

echo ""
echo "✅ All builds completed successfully!"
