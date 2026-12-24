#!/bin/bash
# Sends a signed bundle to Google Play's internal testers.
#   TOKEN=... release-to-play.sh <file.aab> <notes>
# If Google won't release it by itself, which it can refuse for an app that has never been public,
# it is left in Play Console as a draft, ready to be published with a tap.
set -euo pipefail
APP=com.chaoscake.graphilator
API=${API:-https://androidpublisher.googleapis.com}
FILE=$1 NOTES=${2:-}
ANSWER=$(mktemp)

ask() { # method, address, then anything else for curl. The answer is left in $ANSWER.
    local method=$1 url=$2 code
    shift 2
    code=$(curl -sS -o "$ANSWER" -w '%{http_code}' -X "$method" -H "Authorization: Bearer $TOKEN" --retry 3 --max-time 600 "$url" "$@") || code=000
    [[ $code == 2* ]]
}
why() { jq -r '.error.message // .' "$ANSWER" 2> /dev/null || cat "$ANSWER"; }
stop() { echo "::error::$1: $(why)"; exit 1; }

BASE="$API/androidpublisher/v3/applications/$APP/edits"
ask POST "$BASE" -H 'Content-Type: application/json' -d '{}' || stop "Google Play didn't let us in"
EDIT=$(jq -r .id "$ANSWER")
ask POST "$API/upload/androidpublisher/v3/applications/$APP/edits/$EDIT/bundles?uploadType=media" \
    -H 'Content-Type: application/octet-stream' --data-binary @"$FILE" || stop "The upload was refused"
VERSION=$(jq -r .versionCode "$ANSWER")
echo "Uploaded version $VERSION"

release() { # completed: testers get it. draft: it waits in Play Console.
    jq -n --arg v "$VERSION" --arg s "$1" --arg n "${NOTES:0:480}" \
        '{track: "internal", releases: [{name: "\($v) (0.1.\($v))", versionCodes: [$v], status: $s} + (if $n == "" then {} else {releaseNotes: [{language: "en-US", text: $n}]} end)]}' |
        ask PUT "$BASE/$EDIT/tracks/internal" -H 'Content-Type: application/json' -d @- && ask POST "$BASE/$EDIT:commit" -d ''
}
if release completed; then
    echo "::notice::Version $VERSION is on its way to the testers."
elif why | grep -qi 'status draft'; then
    release draft || stop "It couldn't be left as a draft either"
    echo "::warning::Version $VERSION is waiting in Play Console: Internal testing, then publish the draft. Google doesn't release a never-public app by itself."
else
    stop "The release was refused"
fi
