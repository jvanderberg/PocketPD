#!/bin/bash
# Deploy firmware to device

# Check if target was provided as argument
if [ -n "$1" ]; then
    TARGET=$1
else
    # Show menu to select target
    echo "Select deployment target:"
    echo "  1) HW1_0 (Hardware v1.0)"
    echo "  2) HW1_1 (Hardware v1.1)"
    echo "  3) HW1_1_test (Hardware v1.1 - Test Mode)"
    echo ""
    read -p "Enter choice [1-3]: " choice

    case $choice in
        1)
            TARGET="HW1_0"
            ;;
        2)
            TARGET="HW1_1"
            ;;
        3)
            TARGET="HW1_1_test"
            ;;
        *)
            echo "Invalid choice"
            exit 1
            ;;
    esac
fi

echo ""
echo "Deploying to $TARGET..."
echo ""

pio run -e $TARGET -t upload

echo ""
echo "✅ Deployment to $TARGET completed successfully!"
