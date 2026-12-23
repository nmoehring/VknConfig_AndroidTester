#!/bin/bash
# Installs the app on the connected device, switches scenes, leaves and returns.
set -u
APP=com.nathanielmoehring.vknconfigtester.debug
mkdir -p shots
adb install -r apk/*.apk || exit 1
adb logcat -c

# Prints the text the app shows on screen
screen_text() {
    adb shell uiautomator dump /sdcard/ui.xml > /dev/null 2>&1
    adb shell cat /sdcard/ui.xml | grep -oE 'text="[^"]+"' | sed 's/&#10;/ | /g'
}
tap() { # Taps the button with this label
    local bounds
    bounds=$(adb shell cat /sdcard/ui.xml | grep -oE "text=\"$1\"[^>]*bounds=\"\[[0-9]+,[0-9]+\]\[[0-9]+,[0-9]+\]" | grep -oE '[0-9]+' | tail -4 | tr '\n' ' ')
    read -r x1 y1 x2 y2 <<< "$bounds"
    adb shell input tap $(((x1 + x2) / 2)) $(((y1 + y2) / 2))
}
failed=0
check() { # Expects this scene to be drawing
    sleep 8
    local text
    text=$(screen_text)
    echo "== $2"; echo "$text"
    adb exec-out screencap -p > "shots/$2.png"
    echo "$text" | grep -qE "$1 on .*[1-9][0-9]* frames" || { echo "FAILED: $1 is not drawing"; failed=1; }
}

adb shell am start -W -n "$APP/com.nathanielmoehring.vknconfig.MainActivity"
sleep 10
check Voxels 1-voxels
tap Triangle
check Triangle 2-triangle
tap Voxels
check Voxels 3-voxels-again
adb shell input keyevent KEYCODE_HOME
sleep 3
adb shell am start -W -n "$APP/com.nathanielmoehring.vknconfig.MainActivity"
check Voxels 4-after-leaving

echo "== log"
adb logcat -d | grep -E 'VknConfigTestJNI|AndroidRuntime|DEBUG  *:|Fatal signal' | tail -40
for f in shots/1-voxels.png shots/2-triangle.png shots/4-after-leaving.png; do echo "B64 $f $(convert "$f" -resize 270x -quality 70 jpg:- | base64 -w0)"; done
exit $failed
