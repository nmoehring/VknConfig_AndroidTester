#!/bin/sh
# One task of job.json: practise.sh <what: person, rise or landing> <minutes> <soft>, with SEED. What was learned is printed
# at the end, packed, after what an exam says of it before and after.
set -e
cd "$(dirname "$0")"
if [ "$1" = compare ] # Whether how it is built makes any difference
then
    g++ --version | head -1
    cd ..
    try() {
        D=/tmp/c$1; shift; mkdir -p "$D"
        for f in VoxFollow VoxField VoxMotion VoxPosing VoxRig VoxJoints VoxShell VoxPerson VoxWorkshop VoxDag VoxGrowth VoxSculpt VoxBuild VoxRecipe VoxRuin VoxGrove VoxAlgebra VoxMesh VoxLand VoxMind VoxWalker; do echo $f; done | xargs -P4 -I{} "$@" -std=c++20 -Iinclude -include algorithm -include cstdint -w -c {}.cpp -o "$D/{}.o"
        "$@" -std=c++20 -Iinclude -include algorithm -w training/exam_follow.cpp "$D"/*.o -pthread -o "$D/exam"
        echo "RESULT built with $*"; (cd recipes; "$D/exam" | grep "breathe\|walk")
    }
    try 1 g++ -Ofast -march=native
    try 2 g++ -O2
    try 3 g++ -O1 -g -fsanitize=undefined -fno-sanitize-recover=null
    try 4 g++ -O3 -march=native
    try 5 g++ -O2 -march=native
    exit
fi
if [ "$1" = joints ] # All that people know but how to walk well, one after the other, with joints that stop. The third is how soft they are
then
    ALL="../VoxPerson.cpp ../VoxRig.cpp ../VoxJoints.cpp ../VoxShell.cpp ../VoxDag.cpp"
    FLAGS="-std=c++20 -Ofast -march=native -I../include -DPERSON_SOFT=$3 -DPERSON_STOPS=1 -pthread"
    g++ $FLAGS exam_person.cpp $ALL -o /tmp/exam; echo "before: $(/tmp/exam)"
    one() { # what, minutes, header
        g++ $FLAGS train_$1.cpp $ALL -o /tmp/train
        if [ "$1" = rise ]; then /tmp/train "$2" /tmp/learned.hpp ../include/$3 1 | awk 'NR % 10 == 1'; else /tmp/train "$2" /tmp/learned.hpp ../include/$3 | awk 'NR % 10 == 1'; fi
        [ -s /tmp/learned.hpp ] && cp /tmp/learned.hpp ../include/$3 && rm /tmp/learned.hpp
        g++ $FLAGS exam_person.cpp $ALL -o /tmp/exam; echo "after $1: $(/tmp/exam)"
        echo "LEARNED $3"; gzip -9c ../include/$3 | base64 -w 0; echo; echo "END"
    }
    one landing $(($2 * 12 / 100)) VoxLandingNetwork.hpp; one rise $(($2 * 38 / 100)) VoxRisePlan.hpp
    # And balance, while a learned walk takes over and gives back
    ALL="$(ls ../*.cpp | grep -v VoxRenderer)"
    FLAGS="$FLAGS -DHANDED -include algorithm -w"; GAIT=../recipes/motions/stroll.txt; export GAIT
    one person $(($2 * 42 / 100)) VoxPersonNetwork.hpp
    exit
fi
if [ "$1" = folk ] # How the people of the town walk. The third is how much what lies below may change
then
    cd ..
    mkdir -p /tmp/o; for f in *.cpp; do [ $f = VoxRenderer.cpp ] || echo "$f"; done | xargs -P4 -I{} sh -c 'g++ -std=c++20 -Ofast -march=native -Iinclude -DPERSON_STOPS=1 -include algorithm -include cstdint -w -c {} -o /tmp/o/{}.o'
    g++ -std=c++20 -Ofast -march=native -Iinclude -DPERSON_STOPS=1 -include algorithm -w training/train_folk.cpp /tmp/o/*.o -pthread -o /tmp/train_folk
    case $((SEED % 10)) in 1) NEW=8; MOST=16; export NEW MOST;; 2) MOST=16; export MOST;; esac # From what they know already
    FROM=recipes/motions/stroll.txt
    MINUTES=$2; export MINUTES
    /tmp/train_folk $FROM /tmp/folk.txt 100000 0.6 "$3"
    echo "LEARNED folk"; gzip -9c /tmp/folk.txt | base64 -w 0; echo; echo "END"
    exit
fi
if [ "$1" = beasts ]; then LEGS=4; export LEGS; set -- follow "$2" "$3"; fi
if [ "$1" = follow ] # What every body starts from, as letters
then
    ALL="../VoxFollow.cpp ../VoxField.cpp ../VoxMotion.cpp ../VoxPosing.cpp ../VoxRig.cpp ../VoxJoints.cpp ../VoxShell.cpp ../VoxPerson.cpp ../VoxWorkshop.cpp ../VoxDag.cpp ../VoxGrowth.cpp ../VoxSculpt.cpp ../VoxBuild.cpp ../VoxRecipe.cpp ../VoxRuin.cpp ../VoxGrove.cpp ../VoxAlgebra.cpp ../VoxMesh.cpp ../VoxLand.cpp ../VoxMind.cpp ../VoxWalker.cpp"
    mkdir -p /tmp/o; for f in $ALL; do echo "$f"; done | xargs -P4 -I{} sh -c 'g++ -std=c++20 -Ofast -march=native -I../include -include algorithm -include cstdint -c {} -o /tmp/o/$(basename {}).o'
    for w in exam_follow train_follow_all; do g++ -std=c++20 -Ofast -march=native -I../include -include algorithm $w.cpp /tmp/o/*.o -pthread -o /tmp/$w; done
    cd ../recipes
    grep "model name" /proc/cpuinfo | head -1; g++ --version | head -1
    echo "before:"; /tmp/exam_follow
    if [ "$2" = 0.2 ]; then g++ -std=c++20 -O2 -I../include -include algorithm -include cstdint -w ../training/exam_follow.cpp ../VoxFollow.cpp /tmp/o/[!V]*.o $(ls /tmp/o/V*.o | grep -v VoxFollow.cpp.o) -pthread -o /tmp/exam_o2 2>/dev/null || g++ -std=c++20 -O2 -I../include -include algorithm -include cstdint -w ../training/exam_follow.cpp ../VoxFollow.cpp $(ls /tmp/o/V*.o | grep -v VoxFollow.cpp.o) -pthread -o /tmp/exam_o2; echo "that one file without speed-ups:"; /tmp/exam_o2; fi
    /tmp/train_follow_all "$2" /tmp/letters - | awk 'NR % 5 == 1'
    echo "after:"; /tmp/exam_follow /tmp/letters
    echo "LEARNED follow"; gzip -9c /tmp/letters | base64 -w 0; echo; echo "END"
    exit
fi
case $1 in lesson-*) # The whole body's nerves: first a search finds how a body can do each recording, then nerves learn to hold on to that when things go wrong
    case $1 in
        *-born*) BORN=training/brains/reflex.brain; export BORN;; # With the reflexes underneath, and shoves now and then
    esac
    case $1 in *-chords*) CHORDS=1; export CHORDS;; esac # Joints that move together, and small corrections
    case $1 in *-listens*) LISTENS=1; export LISTENS;; esac # They learn how much to listen to their reflexes
    case $1 in *-fresh*) FRESH=1;; esac # From nothing
    case $1 in *-trust*) TRUST=$(echo "$1" | sed 's/.*-trust\([0-9]*\).*/\1/');; esac # How much they let happen while they practise, before reflexes take over
    case $1 in *-many*) LIVES=256; export LIVES;; esac
    case $1 in *-gentle*) LATE=1; export LATE;; esac # No shoves before a motion goes well
    case $1 in *-pushed*) PUSH=1; export PUSH;; esac # Nobody is pushed any more, unless somebody asks for it
    case $1 in *-anew*) ANEW=1;; esac
    case $1 in *-varied*) VARY=0.15; export VARY;; esac # Bodies a little unlike one another
    case $1 in *-ease*) PRICE=0.15; export PRICE;; esac # And only as tense as it takes, once it goes
    case $1 in *-weak*) WEAK=0.6; export WEAK;; esac # Weak to begin with, and stronger with use
    case $1 in *-smooth*) GOES_ON=0.8; export GOES_ON;; esac # What they try goes on for a tenth of a second
    case $1 in *-guided*) GUIDED=1; HURTS=1; GOES_ON=0.9; export GUIDED HURTS GOES_ON;; esac # The recording itself moves them at first, and lets go little by little
    case $1 in *-steadied*) GUIDED=1; HURTS=1; GOES_ON=0.9; WITHIN=1; export GUIDED HURTS GOES_ON WITHIN;; esac # Their own muscles do it all, and a hand steadies them, less and less
    case $1 in *-slow*) SLOW=0.035; export SLOW;; esac # Muscles need a moment to do what they are told, as anybody's do. Ways to do it are found again for them with -anew
    case $1 in *-held*) LATE=1; HOLD=1; export LATE HOLD;; esac # And a hand that holds them until then
    case $1 in
        lesson-ways-*) N=$(echo "$1" | sed 's/lesson-ways-\([0-9]*\).*/\1/') # Only ways to do some of the school's motions, without nerves
            IDS=$(sed -n 's/^ *lesson-born-school[^"]*IDS="\([^"]*\)".*/\1/p' practise.sh | tr ' ' '\n' | awk -v n="$N" 'NR % 5 == n');;
        lesson-more-*) N=$(echo "$1" | sed 's/lesson-more-\([0-9]*\).*/\1/') # And of more that may make them curious
            IDS=$(echo "69_37 91_10 36_12 07_05 20_06 113_09 132_41 142_02 137_39 104_42 54_26 54_19 90_35 127_31 13_30 75_16 124_01 64_03 06_14 126_04 13_15 76_01 143_03 09_02 32_06" | tr ' ' '\n' | awk -v n="$N" 'NR % 5 == n');;
        lesson-map-*) IDS=$(awk -v n="${1#lesson-map-}" 'NR % 3 == n' tries.txt);;
        lesson-born-run*) IDS="09_06 127_06 16_53 stroll.txt"; FROM=training/brains/walk.brain;;
        lesson-born-sit*) IDS="114_16 14_31 23_02"; FROM=training/brains/stand.brain;;
        lesson-born-jump*) IDS="118_05 105_41 83_49 118_01"; FROM=training/brains/jump.brain;;
        lesson-born-floor*) IDS="113_08 111_21 140_03 111_07"; FROM=training/brains/up.brain;;
        lesson-born-march*) IDS="113_09 20_06 142_22 105_07"; FROM=training/brains/walk.brain;;
        lesson-born-walk*) IDS="stroll.txt 35_01 104_19 07_01"; FROM=training/brains/walk.brain;;
        lesson-born-loop*) IDS="stroll.txt";;
        # From lying to walking, and then whatever makes them curious. The order counts: school begins with the first five
        lesson-born-school*|lesson-born-atonce*) IDS="111_21 140_03 113_08 111_07 111_03 140_01 139_16 77_17 77_02 69_18 stroll.txt 07_01 104_19 132_19 69_61 17_08 118_05 105_41 83_49 91_07 105_38 76_03 63_29 142_22 69_37 91_10 07_05 20_06 113_09 132_41 137_39 104_42 54_26 54_19 90_35 127_31 13_30 75_16 124_01 64_03 06_14 13_15 76_01 143_03 09_02 32_06"; FROM=; case $1 in *school*) SCHOOL=5; export SCHOOL;; esac; case $1 in *-wise*) FROM=training/brains/wide.brain;; esac;;
        lesson-born-onewalk*) IDS="17_08"; FROM=;; # One thing, and that well
        lesson-born-onejump*) IDS="118_05"; FROM=;;
        lesson-born-onetown*) IDS="stroll.txt"; FROM=;; # The walk of the town, that goes on and on
        lesson-born-onetwo*) IDS="stroll.txt 118_05"; FROM=;;
        lesson-born-strides*) IDS="stroll.txt 17_08 07_01 07_05 104_19 132_19 77_02 69_18 69_61 91_10 132_41 69_37"; FROM=;; # To stand, and to walk for long
        lesson-born-wide*) IDS="132_19 118_05 91_07 63_29 105_07 06_12 69_61 105_38 17_08 105_41 19_08 76_03 07_01 83_49 142_22 stroll.txt 69_18"; FROM=training/brains/walk.brain;; # Much to be curious about
        lesson-born-stand*) IDS="77_02 69_18 69_19"; FROM=training/brains/stand.brain;;
        lesson-born-turn*) IDS="69_18 69_19 77_02 stroll.txt 104_19"; FROM=training/brains/walk.brain;;
        lesson-born-up*) IDS="140_01 139_16 139_18 111_07 77_17 77_02 69_18"; FROM=training/brains/up.brain;;
        lesson-born-stumble*) IDS="91_59 91_09 104_13";;
        lesson-born-all*) IDS="stroll.txt 104_19 69_18 69_19 140_01 139_16 139_18"; FROM=training/brains/walk.brain;;
        lesson-walk) IDS="07_01 08_01 35_01 104_19";;
        lesson-stroll) IDS="82_08 105_29";;
        lesson-stand) IDS="77_02 69_18 69_19 111_28";;
        lesson-falls) IDS="90_16 90_17";;
        lesson-floor) IDS="111_21 111_12";;
        lesson-crawl) IDS="111_03";;
        lesson-up) IDS="140_01 139_16 139_18";;
        lesson-rise) IDS="111_07 77_17";;
        lesson-stumble) IDS="91_59 91_09";;
        lesson-reflex*) IDS="77_02 stroll.txt 07_01 69_18 104_19 140_01 111_03 77_17 132_19 118_05"; REFLEX=1; export REFLEX;;
    esac
    KEEPS=$(echo "$1" | sed "s/lesson-born-\\([a-z]*\\).*/\\1/"); case $KEEPS in atonce|strides|onewalk|onejump|onetown|onetwo) KEEPS=school;; esac
    OWN=$(echo "$1" | sed "s/lesson-born-\\([a-z]*\\).*/\\1/"); [ ! -f "../training/brains/$OWN.brain" ] || FROM=training/brains/$OWN.brain # What it knew of just that
    case $1 in *-liked*) FROM=training/brains/liked.brain;; esac # The ones Nathan liked: less able, but calm
    [ -z "$FRESH" ] || FROM=
    APP=$(cd -P ../../.. && pwd -P) # The recordings are with the app
    mkdir -p /tmp/bvh /tmp/o /tmp/plans
    for i in $IDS; do case $i in *.txt) echo "$(cd .. && pwd)/recipes/motions/$i" >> /tmp/list; continue;; esac; if node unpack.mjs "$APP"/web /tmp/bvh "$i"; then
        # Only the longest stretch without a jump in it
        echo "/tmp/bvh/$i.bvh $(awk -v i="$i" '$1 == i { for (k = 2; k <= NF; ++k) { split($k, a, "-"); if (a[2] - a[1] > most) { most = a[2] - a[1]; best = a[1] " " a[2] } } print best }' "$APP"/web/cmu/clean.txt)" >> /tmp/list; fi; done
    sed -i 's|\(/111_03.bvh\).*|\1 5.3 10.2|' /tmp/list # Only the crawling. Before it they drop onto their hands out of a crouch, which nobody could do and which spoiled all of it
    # Jumps had been cut off as they left the ground, or begun as they landed: a fast take-off had looked like a fault of the recording
    sed -i 's|\(/118_05.bvh\).*|\1 0.80 4.00|; s|\(/105_41.bvh\).*|\1 0.80 4.10|; s|\(/83_49.bvh\).*|\1 0.90 3.70|; s/\(\/\(75_16\|143_03\|06_14\)\.bvh\).*/\1/' /tmp/list
    case $1 in *-slow*) awk '{ if (NF > 2 && $3 - $2 > 12) $3 = $2 + 12; print }' /tmp/list > /tmp/short && mv /tmp/short /tmp/list;; esac # Ways were found for twelve seconds of any
    sed -i 's/^\(.*\/\(90_35\|13_30\|54_26\|54_19\|13_15\|137_39\|142_02\|132_41\|32_06\|69_37\|91_10\)\.bvh\)$/\1 0 9/' /tmp/list
    cat /tmp/list
    cd ..
    for f in *.cpp; do [ $f = VoxRenderer.cpp ] || echo "$f"; done | xargs -P4 -I{} sh -c 'g++ -std=c++20 -O3 -march=native -Iinclude -include algorithm -include cstdint -w -c {} -o /tmp/o/{}.o'
    g++ -std=c++20 -Ofast -march=native -Iinclude -include algorithm -include cstdint -w -c VoxFlock.cpp -o /tmp/o/VoxFlock.cpp.o
    for t in plan train; do g++ -std=c++20 -Ofast -march=native -Iinclude -include algorithm -w training/${t}_whole.cpp /tmp/o/*.o -pthread -o /tmp/teach_$t; done
    if [ -n "$REFLEX" ] # Reflexes copy nothing: they are only to protect whoever has them
    then
        for t in 1 -3; do echo "without any, as tense as $t:"; TENSE=$t EXAM=1 /tmp/teach_train /tmp/list none; done
        echo "before:"; EXAM=1 /tmp/teach_train /tmp/list training/brains/reflex.brain
        MINUTES=$2 SHAKE=$3 LEAST=0.06 RATE=0.0001 /tmp/teach_train /tmp/list /tmp/brain training/brains/reflex.brain | awk 'NR % 10 == 1'
        echo "after:"; EXAM=1 /tmp/teach_train /tmp/list /tmp/brain
        mkdir -p /tmp/plans; tar cf /tmp/all.tar -C /tmp brain plans
        echo "LEARNED $1"; gzip -9c /tmp/all.tar | base64 -w 4000; echo "END"
        exit
    fi
    case $1 in lesson-ways-*|lesson-more-*)
        awk '{ if (NF > 2 && $3 - $2 > 12) $3 = $2 + 12; print }' /tmp/list > /tmp/short && mv /tmp/short /tmp/list # Twelve seconds of any are enough
        sed -i 's/^\(.*\/\(90_35\|13_30\|54_26\|54_19\|13_15\|137_39\|142_02\|132_41\|32_06\|69_37\|91_10\)\.bvh\)$/\1 0 9/' /tmp/list # Nine seconds of the longest are enough
        TIPS=${TIPS:-0.03} TRIES=2400 KEEP=220 /tmp/teach_plan /tmp/list /tmp/plans
        : > /tmp/brain; tar cf /tmp/all.tar -C /tmp brain plans
        echo "LEARNED $1"; gzip -9c /tmp/all.tar | base64 -w 4000; echo "END"
        exit;;
    esac
    case $1 in lesson-map-*) # How far a body gets with each of many recordings, to know what to be curious about next
        awk '{ if (NF > 2 && $3 - $2 > 4) $3 = $2 + 4; else if (NF < 3) $0 = $1 " 0 4"; print }' /tmp/list > /tmp/short
        TIPS=0 TRIES=700 KEEP=70 AGAIN=1 LIMIT=20 timeout "$(($2 * 60))" /tmp/teach_plan /tmp/short /tmp/plans
        : > /tmp/brain; tar cf /tmp/all.tar -C /tmp brain plans
        echo "LEARNED $1"; gzip -9c /tmp/all.tar | base64 -w 4000; echo "END"
        exit;;
    esac
    BEGAN=$(date +%s)
    # What it goes on from has to be a brain. If it can't be read, practice would quietly begin from nothing
    [ -z "$FROM" ] || [ "$(head -c 4 "$FROM")" = VOXS ] || { echo "$FROM is not a brain"; exit 1; }
    # The ways to do it that it learned with, if they are kept: other ways would have to be learned again
    [ -z "$SLOW" ] || KEEPS=$KEEPS-slow # Slow muscles need ways of their own
    KEPT=training/brains/plans/$KEEPS; [ -d "$KEPT" ] && [ -z "$FRESH$ANEW" ] && cp "$KEPT"/* /tmp/plans/
    LACKS=; for i in $IDS; do case $i in *.txt) f=$i;; *) f=$i.bvh;; esac; [ -f "/tmp/plans/$f.plan" ] || { LACKS=1; grep -F "/$f" /tmp/list >> /tmp/lacks || true; }; done
    if [ -n "$LACKS" ] && [ -s /tmp/lacks ]; then TIPS=0 TRIES=2400 KEEP=220 /tmp/teach_plan /tmp/lacks /tmp/plans; else echo "PLAN kept: $(ls /tmp/plans | tr '\n' ' ')"; fi
    PLANS=/tmp/plans; export PLANS
    if [ -n "$BORN" ]
    then
        TEACH=/tmp/teach_train; echo "before:"; UP=1 $TEACH /tmp/list "${FROM:-none}"
        MINUTES=$(($2 - ($(date +%s) - BEGAN) / 60)) RATE=$([ -n "$FROM" ] && echo 0.00004 || echo 0.0003) ON=$([ -n "$GUIDED" ] && echo 0.2 || echo 0.4) SHAKE=$3 LEAST=$3 STARTLES=${TRUST:-1.5} $TEACH /tmp/list /tmp/brain $FROM | awk 'NR % 10 == 1 || /LESSON|SCHOOL|LOOK/ || /GUIDE/ && ++h % 6 == 1 || /GROWN/ && ++g % 8 == 1'
        echo "after:"; UP=1 $TEACH /tmp/list /tmp/brain
        [ -n "$TRUST" ] && { echo "after, trusting as in practice:"; STARTLES=$TRUST UP=1 $TEACH /tmp/list /tmp/brain; }
        tar cf /tmp/all.tar -C /tmp brain plans
        echo "LEARNED $1"; gzip -9c /tmp/all.tar | base64 -w 4000; echo "END"
        exit
    fi
    exams() { for s in 0 2 4; do echo "shoved $s"; SHOVE=$s EXAM=1 /tmp/teach_train /tmp/list "$1"; done; }
    echo "before:"; exams none
    MINUTES=$(($2 - ($(date +%s) - BEGAN) / 60)) ON=0.1 SHAKE=$3 LEAST=$3 /tmp/teach_train /tmp/list /tmp/brain | awk 'NR % 10 == 1 || /LESSON/'
    echo "after:"; exams /tmp/brain
    tar cf /tmp/all.tar -C /tmp brain plans
    echo "LEARNED $1"; gzip -9c /tmp/all.tar | base64 -w 4000; echo "END"
    exit;;
person) OWN=VoxPersonNetwork.hpp;; rise) OWN=VoxRisePlan.hpp;; tight) OWN=VoxTightPlan.hpp; TIGHT=1; export TIGHT; shift; set -- rise "$@";; landing) OWN=VoxLandingNetwork.hpp;; *) echo "unknown: $1"; exit 1;; esac
ALL="../VoxPerson.cpp ../VoxRig.cpp ../VoxJoints.cpp ../VoxShell.cpp ../VoxDag.cpp"
FLAGS="-std=c++20 -Ofast -march=native -I../include -DPERSON_SOFT=$3 -DPERSON_CALM=${CALM:-1} -pthread"
g++ $FLAGS exam_person.cpp $ALL -o /tmp/exam
echo "before: $(/tmp/exam)"
g++ $FLAGS train_$1.cpp $ALL -o /tmp/train
if [ "$1" = rise ]; then /tmp/train "$2" /tmp/learned.hpp ../include/$OWN 1 | awk 'NR % 5 == 1'; else /tmp/train "$2" /tmp/learned.hpp ../include/$OWN; fi
[ -s /tmp/learned.hpp ] || { echo 'Nothing was learned in that time.'; exit 1; }
rm -rf /tmp/new; mkdir -p /tmp/new && cp -r ../include /tmp/new/ && cp ../*.cpp /tmp/new/ && cp /tmp/learned.hpp /tmp/new/include/$OWN && cp exam_person.cpp /tmp/new/
cd /tmp/new
g++ $(echo "$FLAGS" | sed 's|-I../include|-Iinclude|') exam_person.cpp VoxPerson.cpp VoxRig.cpp VoxJoints.cpp VoxShell.cpp VoxDag.cpp -o /tmp/exam2
echo "after: $(/tmp/exam2)"
echo "LEARNED $OWN"; gzip -9c /tmp/learned.hpp | base64 -w 0; echo; echo "END"
