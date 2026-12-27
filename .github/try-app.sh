#!/bin/bash
# Installs the app on the connected device, opens the Graphilator and its games, and then the engine
# by itself, where it switches scenes, leaves and returns.
set -u
APP=com.chaoscake.graphilator.debug
mkdir -p shots
adb install -r apk/*.apk || exit 1
# Android explains full screen once, over the app, and that takes the first press of back
adb shell settings put secure immersive_mode_confirmations confirmed
# This emulated phone is slow enough that its own home screen can be reported as stuck, over the app
adb shell settings put global hide_error_dialogs 1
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

said() { adb logcat -d -s Graphilator | grep -o 'says .*' | tail -1; }
page() { # Opens the page, presses keys, and expects this on its screen
    adb shell pm clear "$APP" > /dev/null # As when it was just installed
    sleep 3 # Clearing closes the app a moment later, too
    adb logcat -c
    adb shell am start -W -n "$APP/com.nathanielmoehring.vknconfig.MainActivity" --es keys "'$1'" > /dev/null
    for _ in $(seq 90); do sleep 3; said | grep -qE "$2" && break; done
    sleep 6
    # The emulator's Play services sometimes restart, and close whatever uses them. That says nothing about the app.
    if [ -z "${4:-}" ] && adb logcat -d | grep -q "Killing.*$APP.*depends on provider com.google.android.gms"; then
        echo "Play services closed the app. Once more."
        page "$1" "$2" "$3" again
        return
    fi
    echo "== $3"; said
    adb exec-out screencap -p > "shots/$3.png"
    said | grep -qE "$2" || { echo "FAILED: $3"; failed=1; adb logcat -d | grep -E 'AndroidRuntime: |FATAL|chromium|Graphilator|Killing|has died' | tail -40; }
    adb logcat -d -s Graphilator:E | tail -5
}
page "words" 'Chaos Cake|cake|カオスケーキ' 0-graphilator
page "words menu 1" 'Graph \|' 0-graph
page "words menu 6 1" 'Shop \| His weight' 0-shop
front() { adb shell dumpsys window | grep mCurrentFocus | grep -q "$APP"; }
for _ in $(seq 20); do front && break; sleep 3; done # This phone is slow to notice what is in front
adb shell input keyevent KEYCODE_BACK
sleep 15
echo "== after going back"; said
adb exec-out screencap -p > shots/0-back.png
said | grep -q 'playing' && { echo "FAILED: the back button did not leave the shop"; failed=1; }
adb shell input keyevent KEYCODE_BACK
for _ in $(seq 10); do sleep 3; front || break; done
front && { echo "FAILED: back at the calculator did not leave the app"; failed=1; }
adb shell am start -W -n "$APP/com.nathanielmoehring.vknconfig.MainActivity" > /dev/null
sleep 12
adb exec-out screencap -p > shots/0-return.png
page "words menu 6 2" 'Town \|.*(triangles|fps\. [A-Z])' 0-town
page "words menu 6 3" 'Woods \|.*triangles' 0-woods
page "words menu 6 5" 'Cake land \|.*triangles' 0-world
page "words menu 6 4" 'Cabin \|.*triangles' 0-cabin
page "words menu 9 next" 'Rule 687' 0-crystal
page "words menu 3 f4 9 f3 6" 'bones move' 0-motions
adb shell am force-stop "$APP"

adb root > /dev/null; sleep 3; adb wait-for-device
adb shell am start -W -n "$APP/com.nathanielmoehring.vknconfig.EngineActivity"
sleep 10
check Voxels 1-voxels
tap Triangle
check Triangle 2-triangle
tap Voxels
check Voxels 3-voxels-again
adb shell input keyevent KEYCODE_HOME
sleep 3
adb shell am start -W -n "$APP/com.nathanielmoehring.vknconfig.EngineActivity"
check Voxels 4-after-leaving

echo "== log"
adb logcat -d | grep -E 'Graphilator|VknConfigTestJNI|AndroidRuntime|DEBUG  *:|Fatal signal' | tail -40
pip install -q --break-system-packages pillow; python3 -c "
import base64, glob, io
from PIL import Image
for f in sorted(glob.glob('shots/0-*.png')):
    i = Image.open(f).convert('RGB'); i.thumbnail((300, 700)); o = io.BytesIO(); i.save(o, 'JPEG', quality=72)
    print('B64', f, base64.b64encode(o.getvalue()).decode())"
exit $failed
