#!/usr/bin/env bash

SCRIPTS_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPTS_DIR/.." && pwd)"
BUILD_ACTION="$1"

set -e

BOLD=""
RED=""
RESET=""
if [ -t 1 ] && [ -z "${NO_COLOR:-}" ]; then
    BOLD="\033[1m"
    RED="\033[31m"
    RESET="\033[0m"
fi

log_error() {
    echo -e "${BOLD}${RED}❌ Error: $1${RESET}" >&2
    exit 1
}

VERBOSE=0
for arg in "$@"; do
    case "$arg" in
        -v|--verbose|verbose=1|verbose=true)
            VERBOSE=1
            ;;
    esac
done

# Detect OS
if [ "$OS" = "Windows_NT" ]; then
    VENV_SRC="Scripts"
    PYTHON_NAME="python"
else
    VENV_SRC="bin"
    PYTHON_NAME="python3"
fi

cd "$ROOT_DIR"

# Check Python
if ! command -v "$PYTHON_NAME" &> /dev/null; then
    log_error "Python not found. Please install $PYTHON_NAME"
fi

# Set up virtual environment
VENV_DIR="$ROOT_DIR/.venv"
VENV_PYTHON="$VENV_DIR/$VENV_SRC/$PYTHON_NAME"
if [ ! -d "$VENV_DIR" ]; then
    echo "Creating .venv..."
    "$PYTHON_NAME" -m venv "$VENV_DIR" || log_error "Failed to create virtual environment"
    "$VENV_PYTHON" -m pip install --upgrade pip || log_error "Failed to upgrade pip"
    if [ -f "$ROOT_DIR/scripts/requirements.txt" ]; then
        "$VENV_PYTHON" -m pip install -r "$ROOT_DIR/scripts/requirements.txt" || log_error "Failed to install dependencies"
    fi
elif [ "$VERBOSE" = "1" ]; then
    echo "Using existing .venv ($( "$VENV_PYTHON" --version 2>&1 ))"
fi

# Update git submodules (skip for clean — no sources needed)
if [ "$BUILD_ACTION" != "clean" ]; then
    if [ "$VERBOSE" = "1" ]; then
        echo "Updating submodules..."
        git submodule sync || log_error "Failed to sync submodules"
        git submodule update --init --recursive --depth=1 || log_error "Failed to update submodules"
    else
        git submodule sync --quiet || log_error "Failed to sync submodules"
        git submodule update --init --recursive --depth=1 --quiet || log_error "Failed to update submodules"
    fi
fi

FW_BUILDER="$SCRIPTS_DIR/fw_builder.py"
exec "$VENV_PYTHON" "$FW_BUILDER" "$@"
