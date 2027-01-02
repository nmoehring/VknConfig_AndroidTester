# Programs, worlds and models

A recipe is a short text that a whole place is grown from. If it also says what keys do, it is a program.
One with `walk`, `stand` or a `person` in it, or wider than 128, is a world that you go into. Any other is shown on the
calculator's own screen. The same text and the same seed grow
the same place on every device, voxel for voxel. Anyone can write one, by hand or by thinking of
one and letting someone else write it down.

Each line is one step. Later lines paint over earlier ones. Everything after a `#` is a note.
Small and capital letters are the same.

## Where things are

`x` goes away from you, `y` goes up, `z` goes to your right. All numbers are whole. A voxel is about
6 cm: people are 28 tall, and to walk through a door they need it 31 tall and 9 wide.

    name Burger shop          what it is called
    world 128                 how many voxels wide it is: 16, 32, 64, 128, 256, 512 or 1024
    world 256 fine 2          with voxels half as long, for detail. Then all lengths here are twice as many.
    world 1024 fine 2 tall 320    and how high, up to 384. Air costs nothing.
    origin 0 4 0              count from here from now on, so that y 0 can be the floor

## Painting

A place is `from:to`, which leaves out the last one, so `0:4` is 0, 1, 2, 3. One number is one voxel.

    box 0:128 0:4 0:128 wood                         x, y, z, and what it is made of
    carve 10:20 0:31 5                               makes it empty again
    ball 40 20 40 9                                  its middle, and how wide it is
    tube 40 0:12 40 9 steel                          a standing one: x, from:to, z, how wide
    box 0:128 3 0:128 stone if x%8==0 | z%8==0       only the voxels where this is so
    box 0:9 0:9 0:9 pick((x+z)%2, cream, red)        a different material for each voxel

Materials: air amber butter berry rose teal mint cream icing red plate ink matcha chocolate stone
paper crystal1 to crystal7 (yellow, orange, coral, pink, purple, blue, teal) skin umber bronze hair denim steel wood
glass leather canvas timber (weathered) plank (pale) shingle brick brass iron white

## Numbers

`+ - * / %` with division always rounding down, `< > <= >= == !=`, `&` and, `|` or, `!` not, brackets,
`min(a,b)`, `max(a,b)`, `abs(a)`, `pick(which, a, b, c...)`, which counts from 0 and starts again at the end.
Inside a painting step, `x y z` are the voxel being painted, counted from the origin.
For what is round: `far(x,z)` is how far that is, `bearing(x,z)` its direction from 0 to 359, 0 along x and 90 along z,
and `sin(degrees, much)` and `cos(degrees, much)` are that part of much. A name just before a bracket is taken for one
of these, so write `5 0+(a*b)` for two numbers.
Several numbers on a line are apart by spaces, so write `5-w` or `(5 - w)` to take away: ` -w` starts a new number.

    let tall 34 + h*37%29     a name for a number. seed is one that is always there.
    slider steps 14 2:40      # How many steps      the same, but whoever opens the recipe gets a slider for it, here from
                              2 to 40, with the note as its name. 0:1 is a switch, and 1:39 a choice of materials.

## Things that grow

    grow dust 44              blots: noise, 44% full, that follows its neighbours until it settles
    grow dust 44 3 6          the same with its own number (3), so it differs from others, for 6 steps
    rule cloth 90             one of the 256 elementary automata, a row at a time
    rule cloth 90 wide 64 after 100 if x==32     the same on a ring of 64 cells, from a first row where this is so, and
                              without its first 100 rows. All three can be left out.

    rooms lots 0:16 0:16 12 4 if z<5     a ground plan: 12 seeds that spread until they are 4 wide or meet.
                              on(lots,x,z) is then 0, or the number of the room.
    map wall edge(lots, x/8, z/8)>0      a map worked out from a formula of x and z, 0 to 255

All of these are flat, 128 by 128, and start again at their edges. Use them with `on(dust, x, z)`. This is what
makes a place look old, worn, lived in. Every seed grows different ones. `edge(lots, x, z)` is how many of the four
sides belong to someone else, which is where walls go. `any(6, i, 3)` is a chance from 0 to 5. The same numbers
in it always give the same chance, so `any(6, on(lots,x,z))` is one choice for a whole house.

## Plants

A plant is made of living tips. Each grows on, bends to the light, and leaves buds behind, which are tips
themselves. Wood and leaves make shade, and a tip left in the dark dies. That is all, and the numbers do the rest.

    kind oak life 46 bare 14 split 5 angle 58 share 92 leaves 7 thick 6
    sprout 40 0 64 oak            one at x y z
    sprout 80 0 64 oak life 30    one that differs from its kind

life: how many voxels the stem can grow. bare: before its first bud. split: from one bud to the next.
angle: between a bud and its stem. around: round the stem from bud to bud (137 is what most plants do).
share: the percent of the strength left that a bud gets. Low makes a pine, high an oak.
up, light, wander: how much it bends upwards (or down, if negative), to the light, and by chance, 0 to 40.
leaves: how wide a bunch is, 0 to 15. thick: a twig in tenths of a voxel. wood, leaf: materials.
Those sown one after the other grow at the same time, and compete.

## Rules of your own: a cellular automaton in space

    live 0:128 0:50 0:128 40      in this box, for 40 steps
      become wood if here==air & at(0,-1,0)==wood & y<30
      become glass if here==wood & near(air)>20
    end

In every step each voxel looks at its neighbours, and then all change at once. The first rule that holds decides.
`here` is what it is now. `at(0,-1,0)` is the one below, and each of the three is -1, 0 or 1. `near(wood)` is how many
of the 26 around it are wood, and `side(wood)` how many of the 6 that touch it. `step` counts from 0.
Air with nothing around it stays air, so start from something: a line of wood on the ground can become a wall.

## Again and again

    repeat i 0:5              does the lines up to its end with i as 0, 1, 2, 3, 4
      box i*20 0:9 4 wood
    end
    if any(3,i)==0            does the lines up to its end only if this is so
      box 0 0 0 wood
    end
    make table w              a shape, with any numbers it needs. Its own middle or corner is 0 0 0.
      tube 0 0:8 0 1 chocolate
      tube 0 8 0 w wood
    end
    put table 24 0 26  9      puts one there: x y z, then its numbers. Shapes must be made first.
    put table 24 0 26  9 turn 1         the same, a quarter turn round. 2 is the other way about.
    write 40 30 -1 2 ink SALOON         letters 2 voxels thick, 10 high, as read from in front, from -z.
                              Its middle is at x, its foot at y. Turn it by putting it in a shape.

## Being there

    walk 8 64 0               you start at x z, facing this way in degrees (0 is along x), and can walk
    stand 4 30 64 0           or you stay at x y z, and only look around. y is the height of your eyes.
                              Without either, a world is walked into from the middle of the near side.
    person cowboy 46 60       someone at x z: manager, trucker, student or cowboy. Up to 8.
    person cowboy 46 60  24:100 54:74       and where they may go, x and z. Keep it clear of furniture.
    spot 1 60 40              somewhere they may want to be, at x z: 1 has water, 2 is worth a look, and 0 is a
                              trough that is dry. They have to find out which is which. With spots, people decide
                              for themselves where to go.
    lamp 40 30 8 butter 60    a voxel that shines when it gets dark, in the colour of that material, and how far its light
                              reaches. 40 if you don't say. It is a flame, and flickers a little.
    lamp 40 30 8 cream 60 bulb    a bulb is steady, but it needs power
    power 10 4 90             power comes from the voxel here. Paint something around it that looks like it.
    wire 10 4 90  40 30 8 12  a wire from there to there, that hangs down 12 in the middle. What is within 2 voxels of its
                              ends is joined to it: bulbs, power, other wires. A wire that is broken carries nothing,
                              and whatever hangs on it goes dark. Up to 64 lamps and 96 wires.
    grill 23 15 65            a hot plate with patties on it, on top of what is at x y z
    model cat 60 0 40 turn 1  a model of yours from the library, its middle at x z and its foot at y, a quarter turn
                              round. Its name is written with a to z, 0 to 9 and _ only. A model isn't part of
                              the text: where there is none of that name, its place stays empty.
    gravity 40                how strong gravity is, 5 to 300 percent of what it is otherwise
    wind 45                   it blows in gusts, 0 to 100 percent of a storm. Whoever learned to move by itself feels it
    sway 60                   everything tips about like a ship, 0 to 100. It is felt and not seen
    grip glass 12             how well that material holds a foot, in percent of what is usual. 12 is ice
    start 60 40               someone can start to practise here, x and z. Up to 200 of them, or places are chosen for you
    hour 14 30                what time it is when you arrive, 0 to 23, and minutes. This is what decides the light.
    day 120                   how many seconds a whole day takes, from 10. Without it, or with 0, time stands still.

How it looks belongs to it as well. Whoever is there can still change light and pixels while they are, but not for the next one:

    look fog mist             far, near, mist or clear
    look light dusk           day, dusk, purple, blue or plain. With day, the hour decides.
    look motion held          glide, held (like drawings, 8 a second) or smooth: how people and animals move
    look detail blocky        natural, or blocky: what is far away gets coarse sooner
    look style cartoon        how it is all drawn: voxels, pixels, bits8 and bits16 (like old games, but right from every
                              side), mosaic (flat Voronoi cells), cells (the same with depth) or cartoon. Without it,
                              it is drawn in the style that is chosen in the settings.
    look people own           everybody in a style of their own, or the same, like their world
    look cowboy bits8         or say it for a kind of person: manager, trucker, student, cowboy, or model for a model
    look pixels on            off, or on, for an old screen. From before there were styles
    look shape octahedra      on the calculator: cubes, octahedra, dodecahedra, spheres or none
    look see through          and there: solid, or through, where jelly says how much
    look shape form           a number, counted from 0, works for all of them. So a key can change it, with again.

You and they can step up 3 voxels. Leave 31 voxels of room above any floor. There can be
floors over floors, up to three, with stairs between them.

## Programs: keys, and what happens when

Nothing in these is done while it grows. It is done every time it happens, and it can paint with all of the above.

    value score 0             a number that can change. Sliders can, too. Both are written like any other name.
    key f1 more               what F1 does, up to its end, and what is written on it
      set score score+1       changes a value or a slider. A slider that changes grows the picture again from the
                              start, without what was painted since. A slider stays within its limits.
      say You have {score}.   says it on the bottom line. Anything between { } is worked out.
      if score==10
        ball 32 9 32 9 red
        buzz                  a small tick in the hand
      end
    end
    lit f1 score>9            the key is lit as long as this is so

Keys: f1 to f5, up, down, left, right, draw, next, prev, flip, and number, for the keys 0 to 9 as they are pressed.
`typed` is the number that was typed before draw, or the one that was pressed, and -1 if there is none. Arrows and draw do
what they always do if they aren't given anything else. In a world there are only f1, f2 and f3.

    when tap                  a finger on a voxel. tapx tapy tapz is that voxel, and besidex besidey besidez the empty
      box besidex besidey besidez mint                        one in front of it.
    end
    when start                once, as soon as it has grown
    when every 500            every 500 thousandths of a second
    when score==10            whenever this becomes so: once, until it has stopped being so
    when near 40 60 12        in a world: you come within 12 voxels of x z. youx and youz are where you are.
    go 40 60 90               in a world: puts you at x z, facing this way
    again                     grows it all again, with the values as they are now
    open town                 goes to another program or world
    jelly cream 5             lets light through, if the calculator is set to see-through: 0 hardly there, 100 solid

`key`, `when`, `lit`, `slider`, `value` stand by themselves, not inside of anything. A `live` in one of these is best with one
step at a time: put it in a `when every`, and it is something that moves. In two languages: `say はい / Yes`, and the same
for names, sliders and keys.

    name Counter
    world 32
    value many 0
    box 0:32 0 0:32 cream
    key f1 add
      box many%32 1:3 many/32*3 amber+many%8
      set many many+1
      say {many}
    end
    key f2 clear
      carve 0:32 1:32 0:32
      set many 0
    end

## Limits

24,000 characters, 20,000 steps, 32 maps, 64 automata, 64 things that can happen, 400 plants, 8 people, 64 lamps, and an end to how
much work a recipe, or each thing that happens in it, can ask for. It can't do anything but fill its own cube.

## Models

A recipe with `world` 16, 32, 64 or 128 can be opened as a model in Create, with its sliders. It is then moved to the
middle of the floor of the smallest box it fits in. Make whatever could be different a slider: a staircase is a step,
a repeat, and how many, how deep, how steep and how wide.

    name Stairs
    world 64
    slider steps 10 2:20      # Steps
    slider deep 4 2:8         # How deep a step is
    slider rise 3 1:8         # How high a step is
    slider stuff 27 1:39      # Material
    repeat i 0:steps
      box i*deep:i*deep+deep 0:i*rise+rise 20:44 stuff
    end

## Motions: how a skeleton moves

A motion is a text of its own, not a part of a place. It doesn't say which model it is for: anything with a thigh can follow it.

    motion Walk               its name comes first
    seconds 1.05              how long it takes
    loop                      and then again, or: once
    go 135                    how fast it goes ahead: percent of the height of the hips, in a second
    flies                     it leaves the ground. Without this, whatever is lowest is always on it.
    side 60                   how far it goes sideways, to its right, as go
    turn 80                   how far it turns, in degrees a second
    practice flat hills 40 gravity 60 to 150 shoves 100     what it is practised on: flat, hills, steps, rubble or slope, any of them, how rough
                              they are, and the rest in percent of what they are otherwise. After that, any of these:
        yield 50              what a push means: 0 resists it, 100 goes wherever it leads
        urge 30               how much it throws itself where it wants to go, head and shoulders first
        match 50              0: only to stay up, get there and be comfortable. 100: to look like the motion
        grip 60               how well the ground holds a foot
        sway 40               how much the ground tips, like a ship
        dizzy 40              how wrong its sense of up is
        wind 40               how hard it blows, in gusts, from another side every time
        carry 20              the most it holds in its hands, in percent of its own weight
        pack 30               and the most it has on its back
        energy 140            what it gets to spend, in percent of what the motion takes. Moving, lifting and holding a limb out
                              all cost some, and so does rubbing. A try ends when none is left. 400 is as much as it likes.
        pain 50               how much it bears, from joints bent too far, chafing and hard landings, before it gives up. 100 is anything.
        pace 12               how far its speed may be from the motion's, in percent, before that counts against it. Four times as far, for
                              longer than a moment, ends a try. 100 is any speed.
        fidget 40             how much it moves about while it stands, as joints and legs get stiff. 0 is not at all.
        hold 60               there is a wall within reach: always at first, and later in so many of a hundred tries. It puts a hand on
                              it when it can't stand well. Without this there is none.
        limp 50               how weak one of its legs gets, in percent, another one every time
    in ice                    it practises in that world instead, on its ground and with its wind, sway, grip and gravity
    bend shin swing rest -55 easy -110 2 can -138 3 most -150 6     how far a joint of this body goes, in degrees: where it rests, where it
                              moves easily, what it can do with effort, and where it ends. In between, it hurts. One line for each way,
                              which are swing, lean and twist. Without these it is as people are.
    free                      nobody shows it how: it finds its own way to go. Bones aren't needed then.
    learned ^<CX^DebT...      what a body learned by practising it: its nerves, one letter for each number. Leave
                              it out, and the motion is only shown. With it, whoever follows it has weight and can fall.
    skill sidestep 6 links 3 9 ...  more nerves on top of that: its name, how many neurons it has, which of those below it listens to, and its letters
    move side 0 4 90          the hips: ahead or side, in percent of their height. And move up, for what flies: how far
                              its lowest part is off the ground then.
    keys thigh.l %&Q...       instead of all the waves: a recording, as it was. For each bone, the moments that matter and how it is
                              turned then, within half a degree, and keys path for where the hips go. Too long to write by hand.
    bone thigh.l swing 4 24 90 4 30       a bone, and how it turns: swing, turn or lean, in degrees

After that come a middle, and then waves in pairs: how much, and from where in the wave, 0 to 360. The first wave takes the
whole time, the second goes twice in it, the third three times. So the thigh above swings around 4 degrees, 24 to each side,
starting (90) from the furthest ahead. With `once` there are no pairs: middle, and then how much of half a wave, of a
whole one, of one and a half, all of them starting at their most.

Bones: hips belly spine chest neck nape head (a body with fewer has some of these: it needs hips, chest and head), tail1 to tail8, and with .l or .r for left and right: collar upperarm forearm hand thigh
shin foot toes, and fingers from the hand outwards: thumb1 thumb2 thumb3, index1, middle1, ring1, pinky1 and so on. Animals have arms for front legs, and a snake has head, bone1, bone2 and so on. Every bone is told where it points in the world, not next to
the one it hangs on. At 0 arms and legs hang straight down and the rest stands up straight. `swing` takes what hangs
down ahead, and what stands up back. `turn` is to the left. `lean` takes what hangs down to the left, and what stands up to the right.
Bones that aren't in it go along with the one they hang on.

    motion Nod
    seconds 1
    loop
    bone head swing -6 10 0

## A whole one

    name Pond
    world 64
    grow reeds 47
    origin 0 6 0
    box 0:64 -6:0 0:64 matcha
    ball 32 0 32 31 wood
    ball 32 0 32 27 glass
    carve 0:64 0:20 0:64
    repeat i 0:40
      box i*23%64 0:3+i*7%5 i*37%64 mint if on(reeds,x,z)
    end
