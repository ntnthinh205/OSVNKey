#!/usr/bin/env bash
set -euo pipefail

CERT_NAME="OSVNKey Local Dev"
KEYCHAIN="$HOME/Library/Keychains/login.keychain-db"

if security find-identity -v -p codesigning "$KEYCHAIN" 2>/dev/null | grep -F "\"$CERT_NAME\"" >/dev/null; then
    echo "Certificate '$CERT_NAME' is already installed in $KEYCHAIN."
    exit 0
fi

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

cat >"$TMP_DIR/cert.cnf" <<EOF
[ req ]
default_bits       = 2048
distinguished_name = req_distinguished_name
x509_extensions    = codesign_ext
prompt             = no

[ req_distinguished_name ]
CN = $CERT_NAME

[ codesign_ext ]
keyUsage         = critical,digitalSignature
extendedKeyUsage = critical,codeSigning
basicConstraints = critical,CA:false
EOF

openssl req -x509 -newkey rsa:2048 -nodes \
    -keyout "$TMP_DIR/key.pem" \
    -out "$TMP_DIR/cert.pem" \
    -days 3650 \
    -config "$TMP_DIR/cert.cnf" >/dev/null 2>&1

openssl pkcs12 -export \
    -inkey "$TMP_DIR/key.pem" \
    -in "$TMP_DIR/cert.pem" \
    -out "$TMP_DIR/osvnkey.p12" \
    -passout pass:osvnkey \
    -name "$CERT_NAME" \
    -certpbe PBE-SHA1-3DES \
    -keypbe PBE-SHA1-3DES \
    -macalg sha1 >/dev/null 2>&1

security import "$TMP_DIR/osvnkey.p12" \
    -k "$KEYCHAIN" \
    -P osvnkey \
    -T /usr/bin/codesign >/dev/null

# Mark certificate trusted for Code Signing in the user keychain (macOS may prompt once).
security add-trusted-cert -p codeSign -k "$KEYCHAIN" "$TMP_DIR/cert.pem"

echo "Created and trusted '$CERT_NAME' in $KEYCHAIN."
echo "You can now run ./platform/macos/scripts/install.sh to sign and install /Applications/OSVNKey.app."
