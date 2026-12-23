#!/bin/bash
# Run once, e.g. in Google Cloud Shell. Makes the key that signs uploads to Google Play and
# stores it as two secrets on GitHub. Nothing secret is printed or added to the repository.
#
# Google holds the key that signs what users install. This one only proves an upload came
# from you, so if it is ever lost, Play Console can replace it.
set -euo pipefail
REPO=nmoehring/VknConfig_AndroidTester
DIR="$HOME/chaoscake-upload-key"
umask 077

if ! command -v keytool > /dev/null; then
    echo "This needs Java (keytool), which isn't installed here."; exit 1
fi
if ! command -v gh > /dev/null; then
    echo "Fetching GitHub's command-line tool..."
    VERSION=$(curl -fsSLI -o /dev/null -w '%{url_effective}' https://github.com/cli/cli/releases/latest | sed 's#.*/v##')
    TOOLS=$(mktemp -d)
    curl -fsSL "https://github.com/cli/cli/releases/download/v$VERSION/gh_${VERSION}_linux_amd64.tar.gz" | tar xz -C "$TOOLS"
    PATH="$TOOLS/gh_${VERSION}_linux_amd64/bin:$PATH"
fi
gh auth status > /dev/null 2>&1 || gh auth login --hostname github.com --git-protocol https --web

mkdir -p "$DIR"
if [ -f "$DIR/upload.p12" ]; then
    echo "Using the key already in $DIR"
else
    openssl rand -hex 24 | tr -d '\n' > "$DIR/password"
    keytool -genkeypair -storetype PKCS12 -keystore "$DIR/upload.p12" -alias upload \
        -keyalg RSA -keysize 4096 -validity 10000 -dname "CN=Chaos Cake" \
        -storepass:file "$DIR/password" 2> /dev/null
fi
base64 -w0 "$DIR/upload.p12" | gh secret set UPLOAD_KEY_BASE64 --repo "$REPO"
gh secret set UPLOAD_KEY_PASSWORD --repo "$REPO" < "$DIR/password"
echo
echo "Done. The key is saved on GitHub, with a copy in $DIR"
