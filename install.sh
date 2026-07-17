#!/bin/bash
set -e

echo "Building GitCAD (Release)..."
cmake -S . -B build
cmake --build build --config Release

BIN_DIR="$HOME/.gitcad-bin"
mkdir -p "$BIN_DIR"

if [ -f "build/cli/Release/gitcad.exe" ]; then
    cp "build/cli/Release/gitcad.exe" "$BIN_DIR/gitcad.exe"
elif [ -f "build/cli/Debug/gitcad.exe" ]; then
    cp "build/cli/Debug/gitcad.exe" "$BIN_DIR/gitcad.exe"
else
    echo "Error: gitcad.exe not found. Build may have failed."
    exit 1
fi

echo "Installed gitcad.exe to $BIN_DIR"

PROFILE_FILE="$HOME/.bashrc"
EXPORT_LINE="export PATH=\"\$PATH:$BIN_DIR\""

if ! grep -qF "$BIN_DIR" "$PROFILE_FILE" 2>/dev/null; then
    echo "$EXPORT_LINE" >> "$PROFILE_FILE"
    echo "Added $BIN_DIR to PATH in $PROFILE_FILE"
fi

echo ""
echo "Installation complete. Restart your terminal (or run: source ~/.bashrc)"
echo "Then you can use 'gitcad' from any directory."