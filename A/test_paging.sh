#!/bin/bash
# Quick test script for xv6 demand paging
# Run from xv6-risv directory

echo "=========================================="
echo "xv6 Demand Paging - Quick Test Guide"
echo "=========================================="
echo ""

# Check if mkfs exists
if [ ! -f "mkfs/mkfs.c" ]; then
    echo "⚠️  WARNING: mkfs/mkfs.c not found!"
    echo ""
    echo "To fix, run ONE of these:"
    echo "  1. Clone official xv6-riscv:"
    echo "     git clone https://github.com/mit-pdos/xv6-riscv.git /tmp/xv6-riscv"
    echo "     cp -r /tmp/xv6-riscv/mkfs ./mkfs"
    echo ""
    echo "  2. Or get from your course repository"
    echo ""
    exit 1
fi

echo "✅ mkfs found"
echo ""

# Clean build
echo "🔨 Cleaning previous build..."
make clean > /dev/null 2>&1

echo "🔨 Building kernel..."
if ! make kernel/kernel 2>&1 | grep -q "kernel/kernel"; then
    echo "❌ Kernel build failed!"
    echo "Check compilation errors above"
    exit 1
fi

echo "✅ Kernel compiled successfully"
echo ""

# Build user programs
echo "🔨 Building user programs..."
if ! make fs.img 2>&1 | tail -1 | grep -q "mkfs"; then
    echo "❌ User programs build failed!"
    exit 1
fi

echo "✅ User programs built"
echo ""

echo "=========================================="
echo "Ready to test! Run:"
echo "  make qemu"
echo ""
echo "Then in xv6 shell, run:"
echo "  $ test           # Basic lazy allocation test"
echo "  $ ls | grep swap # Check for swap files"
echo ""
echo "Expected console output:"
echo "  page fault: va=3000 pid=3"
echo "  page fault: va=4000 pid=3"
echo "  ..."
echo "  .swap.3    (in ls output)"
echo ""
echo "For more comprehensive testing:"
echo "  Read TESTING.md for detailed instructions"
echo "=========================================="
