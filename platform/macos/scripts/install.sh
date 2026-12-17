#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/../../.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"
APP_SRC="$BUILD_DIR/platform/macos/OSVNKey.app"
APP_DST="/Applications/OSVNKey.app"
BUNDLE_ID="org.osvnkey.OSVNKey"
DEFAULT_CERT_NAME="OSVNKey Local Dev"
PLIST_PATH="$HOME/Library/LaunchAgents/$BUNDLE_ID.plist"

SIGN_ID=""
AUTOSTART_MODE="keep" # keep | enable | disable
LAUNCH_AFTER=true

usage() {
    cat <<EOF
Usage: $(basename "$0") [options]
  --sign <identity>   Code signing identity (default: "$DEFAULT_CERT_NAME" if available, else ad-hoc "-")
  --autostart         Install and enable LaunchAgent to start OSVNKey at login
  --no-autostart      Remove LaunchAgent autostart if installed
  --no-launch         Do not open OSVNKey.app after installing
  -h, --help          Show this help
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --sign)
            if [[ $# -lt 2 ]]; then
                echo "Error: --sign requires an argument" >&2
                exit 1
            fi
            SIGN_ID="$2"
            shift 2
            ;;
        --autostart)
            AUTOSTART_MODE="enable"
            shift
            ;;
        --no-autostart)
            AUTOSTART_MODE="disable"
            shift
            ;;
        --no-launch)
            LAUNCH_AFTER=false
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage
            exit 1
            ;;
    esac
done

if [[ -z "$SIGN_ID" ]]; then
    if security find-identity -v -p codesigning 2>/dev/null | grep -F "\"$DEFAULT_CERT_NAME\"" >/dev/null; then
        SIGN_ID="$DEFAULT_CERT_NAME"
    else
        SIGN_ID="-"
        echo "Note: '$DEFAULT_CERT_NAME' not found; falling back to ad-hoc signing ('-')."
        echo "Tip: Run ./platform/macos/scripts/setup_cert.sh once so Accessibility permission persists across rebuilds."
    fi
fi

echo "Building OSVNKey (Release)..."
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" --target OSVNKey

if [[ ! -d "$APP_SRC" ]]; then
    echo "Error: Built bundle not found at $APP_SRC" >&2
    exit 1
fi

UID_NUM="$(id -u)"
launchctl bootout "gui/$UID_NUM/$BUNDLE_ID" 2>/dev/null || true
pkill -x OSVNKey 2>/dev/null || true

echo "Installing to $APP_DST..."
if ! rm -rf "$APP_DST" 2>/dev/null || ! cp -R "$APP_SRC" "$APP_DST" 2>/dev/null; then
    echo "Permission denied writing to /Applications; retrying with sudo..."
    sudo rm -rf "$APP_DST"
    sudo cp -R "$APP_SRC" "$APP_DST"
    sudo chown -R "$(id -un):$(id -gn)" "$APP_DST"
fi

echo "Signing $APP_DST with identity '$SIGN_ID'..."
codesign --force --deep --sign "$SIGN_ID" --identifier "$BUNDLE_ID" "$APP_DST"

set_config_launch_at_login() {
    local value="$1"
    local config_dir="${XDG_CONFIG_HOME:-$HOME/.config}/osvnkey"
    local config_file="$config_dir/config.ini"

    if [[ ! -f "$config_file" ]]; then
        if [[ "$value" == "true" ]]; then
            mkdir -p "$config_dir"
            printf '[general]\nlaunch_at_login = true\n' >"$config_file"
        fi
        return
    fi

    if grep -Eq '^[[:space:]]*launch_at_login[[:space:]]*=' "$config_file"; then
        local tmp_file
        tmp_file="$(mktemp)"
        awk -v val="$value" '
            /^[[:space:]]*launch_at_login[[:space:]]*=/ { print "launch_at_login = " val; next }
            { print }
        ' "$config_file" >"$tmp_file"
        mv "$tmp_file" "$config_file"
    else
        printf '\n# Start OSVNKey automatically at login (macOS; true / false)\nlaunch_at_login = %s\n' "$value" >>"$config_file"
    fi
}

if [[ "$AUTOSTART_MODE" == "enable" ]]; then
    mkdir -p "$HOME/Library/LaunchAgents"
    cat >"$PLIST_PATH" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN"
  "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key>
    <string>$BUNDLE_ID</string>
    <key>ProgramArguments</key>
    <array>
        <string>$APP_DST/Contents/MacOS/OSVNKey</string>
    </array>
    <key>RunAtLoad</key>
    <true/>
    <key>KeepAlive</key>
    <false/>
    <key>ProcessType</key>
    <string>Interactive</string>
</dict>
</plist>
EOF
    set_config_launch_at_login "true"
    launchctl bootstrap "gui/$UID_NUM" "$PLIST_PATH"
    echo "Enabled autostart via $PLIST_PATH"
elif [[ "$AUTOSTART_MODE" == "disable" ]]; then
    rm -f "$PLIST_PATH"
    set_config_launch_at_login "false"
    echo "Removed autostart LaunchAgent ($PLIST_PATH)"
fi

if [[ "$LAUNCH_AFTER" == true && "$AUTOSTART_MODE" != "enable" ]]; then
    open "$APP_DST"
fi

echo "Done! Installed $APP_DST."
