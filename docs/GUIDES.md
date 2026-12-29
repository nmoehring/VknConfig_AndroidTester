# Making things

Words in **bold** are what is written on the keys and menus. All texts here can be copied as they are. LANGUAGE.md explains every word.

## 1. A program with a key

**menu → library → Programs**, open one to see its words, or make a new one, and put this in:

```recipe
name Dice
world 32
value rolled 1
box 0:32 0 0:32 cream
key f1 roll
  set rolled 1+any(6, rolled, tick)
  set tick tick+1
  carve 0:32 1:32 0:32
  box 10:22 1:13 10:22 white
  repeat i 0:rolled
    box 12+i%3*3 13 12+i/3*3 ink
  end
  say {rolled}
end
value tick 0
```

`value` is a number that changes, `key` says what a key does, `any(6, …)` is a chance that is the same for the same numbers, which
is why `tick` goes up every time.

## 2. A place to walk in

A voxel is about 6 cm. People are 28 tall; a door is 31 high and 9 wide, or more.

```recipe
name Hut
world 128
hour 17
gravity 100
origin 0 4 0
grow worn 45
box 0:128 -4:0 0:128 matcha
box 0:128 -1 0:128 wood if on(worn,x,z)
# Walls, a floor and a roof. Then the inside is made empty.
box 40:90 0:40 40:90 plank
box 40:90 40:42 40:90 shingle
carve 42:88 1:40 42:88
carve 40:42 1:33 58:70            # A door
carve 60:72 14:28 88:90           # A window
kind birch life 40 bare 12 split 5 angle 50 share 80 leaves 6 thick 6
sprout 20 0 24 birch
person cowboy 30 64
spot 1 60 60
walk 8 64 0
```

1. Say how large it is, and where the floor is: `origin 0 4 0` makes `y 0` the top of the ground.
2. Paint from large to small. Later lines paint over earlier ones, so walls come first and then `carve` for rooms and doors.
3. Make it look lived in with something grown (`grow`, `on`), and not by hand.
4. Put people where there is room, and `spot`s where they could want to go.
5. Walk around it once and look behind everything.

By looking instead of writing: **menu → develop**. Choose what to put, tap where it goes. **words** shows the text that it wrote.

## 3. A model with sliders

Any recipe up to `world 128` opens in **create**. Make what could be different a slider:

```recipe
name Lamp post
world 64
slider tall 40 20:60      # How tall
slider stuff 27 1:39      # Material
tube 32 0:tall 32 1 stuff
tube 32 0:3 32 4 stuff
ball 32 tall 32 5 butter
```

By hand: tap to put the cube there, drag to turn. The keys choose how large the cube is, whether it adds or takes away, and how deep it goes.
**tools** has the rest: cutting with another shape, bones, and letting it go to see what its weight does.

## 4. A motion

**menu → animate**. Take somebody, and then **Make a new one by hand**, or write it:

```motion
motion Bow
seconds 3
loop
bone hips swing 0
bone belly swing -8 8 90
bone chest swing -22 22 90
bone head swing -28 26 90
bone thigh.l swing 0
bone thigh.r swing 0
```

After a bone and a way (`swing`, `lean`, `turn`) come its middle, in degrees, and then waves in pairs: how much, and from where in the wave.
90 begins at the most, 270 at the least. What stands up, like a back, goes ahead when `swing` is below 0.

From a recording: **Choose another motion → Motion capture, from CMU**, search for a word, and look at its bones before you use it.
**Find where it goes round best** finds a part that can be repeated.

## 5. Nerves

With a motion open, go to **Practise**. It tries, falls, and keeps what went better. A few minutes are enough for something easy. If it
doesn't get there:

- Practise standing first, and put the harder thing on top (**Teach it step by step, from standing on**).
- Take a shorter part of the motion, and then go on to the whole.
- Let it be less exact (`match`), and give it more `energy`.
- Make the ground flat and leave out the shoves until it goes well.

Then make it harder, one thing at a time: `hills`, `shoves`, a weak leg, a world of your own (`in`). What it learned stays with the motion, and
**Save it as a character** keeps the body and its nerves together.

## 6. Keys, a mouse, a controller

Everything can be done with fingers. On a computer this is quicker. `?` says it on the screen as well.

| | On the calculator | Out in a world |
| --- | --- | --- |
| W A S D | `S` an integral, `D` a derivative | walk |
| Arrows | move in the formula, and in the menu | walk ahead and back, turn |
| Space | | push what is in the middle, or throw at it |
| B | | take the iron ball, or put it away |
| Enter, Esc, M | draw, back, menu | Esc leaves, M is the menu |
| F1 to F5 | the keys under the screen | the buttons at the edge |
| Mouse | drag to turn, wheel to zoom | drag to look, or hold the right button; wheel for the telescope |
| Left stick | arrows | walk |
| Right stick, triggers | turn, zoom | look, telescope |
| A, B, X, Y | draw or choose, back, F1, menu | push or throw, leave, iron ball, menu |
