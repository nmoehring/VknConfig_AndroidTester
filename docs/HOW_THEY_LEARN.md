# How they learn

What happens between a body that falls over and one that walks. Everything is marked as **works**, **being tried** or **planned**, and at the end
is where the ideas come from. As of 29 December 2026.

## The short version

Nobody tells these bodies how to move. They get a weight, 21 joints, senses, and something to be curious about. A search finds out whether a
movement is possible for them at all. Then they practise it, get shoved while they do, and find out what works. Underneath are reflexes that
protect them, as a baby's do.

## The body

**Works.** Parts of voxels with their real weight, joints that end where people's do, muscles that are only so strong, ground that holds or
slips, and flesh that is in the way of itself. 1,680 small steps are worked out for each second. It hurts when a joint is forced, and that counts.

Physics comes first for a reason. Most of what looked like bad learning was bad physics: a toe on an edge, a joint that worked as a spring, feet without
a heel.

## The senses

**Works.** 351 numbers, thirty times a second: how every joint is bent and how fast, which way is up, what each part of the sole feels, how tense
and how strong each limb is, and what the movement would look like a little later. Not where they are, or what anybody else sees.

## Four steps to a movement

1. **Search** (*works*). For each tenth of a second, thousands of slightly different efforts are tried in the simulation, and whatever stays closest to the
   recording goes on. It teaches nothing. It answers one question: can this body do it? Of 437 recordings, 129 went all the way for up to four seconds, 177
   partly, 131 hardly at all. It also leaves one way that worked, to start from.
2. **Practice** (*works*). Nerves learn what to add when things aren't as they were in the search: another start, another strength, a shove. What went
   better than they expected is done more often.
3. **Reflexes** (*works*). A network of their own, that only ever learned to protect a body that is falling. Hard blows to the head went from 299 of
   300 falls to 34. Everybody is born with them.
4. **Listening** (*works, and is still young*). Reflexes always say what they would do. The nerves learn how much each limb should listen. A beginner starts out
   listening to all of it, as much as they are startled. If it works out, protection isn't switched off as they get better. It becomes one of the
   things that a skill is made of.
   After an hour of it, 158 of 176 walkers were still on their feet after a hard shove, as many as with reflexes that always take over, and 11 of them were walking again
   (1 before). When we had set by hand how startled they may get, 23 to 33 walked on, but 60 fewer stayed on their feet. So it goes the right way without giving up
   safety, and has further to go.

## Surprise

**Works.** They are startled when something doesn't feel as they expected. For a while they were startled by their own steps, because surprise had been about where they
stood and not about how it felt. While they are startled, whatever they were doing waits. Afterwards it goes on from where they fit in best.

## Curiosity

**Works** between the lessons of one round. What goes partly is tempting. What just began to go, and didn't before, is the most tempting of all. What
seems hopeless is still tried now and then, because it may be what makes sense of something else. Prerequisites are a web and not a ladder: a hard
movement can help with an easy one.

**Planned** for Kindred: they start with lying, sitting and reflexes, and try others now and then. A movement is *unlocked* once they can do it on purpose. It
can get rusty, and is never locked again. A player can ask them to test their curiosity about something: a few honest tries, and then *nothing
yet*, *something's there* or *nearly*.

## When does a brain need more room?

**Planned.** Only one of these is cured by more neurons:

| What it looks like | What it needs |
| --- | --- |
| Still getting better, but slowly | more practice |
| The search can do it, they can't, and it doesn't get better | another sense |
| The same correction again and again | a new chord |
| New skills make old ones worse | room to grow |

New neurons would start silent, so that nothing that is known already changes.

## Tried, and what came of it

- **Chords.** In 15,888 moments of recordings, 20 patterns of joints that move together make up 92% of the movement: a crouch, both arms up, a stride. They are easy to
  read. But nerves that could play them learned no faster: walking a little better, walking from nothing a little worse. They miss most at the hips and
  the belly, which move little and matter a lot.
- **How startled they may get while they practise.** If they are caught too early, they stay on their feet and never learn to go on. If they are caught late, they go on
  far more often, and fall more often as well. Standing and jumping gained a lot from it, and walking didn't gain enough.
- **What was really missing is practice.** An hour of lessons was 7 to 13 million moments. Since today eight bodies move side by side, and learning itself takes less
  time too: about two and a half times as much practice in an hour.

## Where it stands

Lying, standing, turning on the spot and small jumps are steady. After a hard shove nearly all of them stay on their feet. Going on walking after it is what they can't do
well yet.

## An aside: two networks and one wire

A small experiment of its own (`engine/Voxigen/training/one_wire.py`). One network sees something that changes now and then. Another has to say what it is, and
can't see it. Between them is a single wire that is on or off. Two pairs were taught each time, so take it as a hint.

- **Talking is free:** the wire is simply on for one of the two and off for the other. Always right. The second network remembers nothing. Cut the wire, and it is
  guessing at once.
- **Talking costs a lot:** the wire is on 13% of the time and not 49%. Now it is a reminder every few moments, and the second network remembers in between. Right 94% of the
  time, and for a little while after the wire is cut it still often knows (68% where guessing gives 50%).
- **Talking costs a lot, and the world changes fast:** one pair talked anyway. The other fell silent for good, and was never better than guessing.

Which of the two the signal stands for differed from pair to pair. It means only what those two have come to use it for.

## Planned, and bigger

- **Parts that are mostly alone.** A spinal cord has some 200 million neurons, and about a million fibres pass through it at the neck. A gut has about as many neurons, and only
  thousands of fibres to the brain. So what goes between them can't be about single muscles. Now, one network does all of it, and everything can talk to everything. Small networks for limbs and trunk, with a narrow channel between them, may
  learn faster and get along with other bodies.
- **Sleep**, to go over the day, tidy up, and grow.
- **Eyes that see little.** A small sharp spot, a blur around it, and a map in the head that can be wrong.

## Whose ideas these are

Many are other people's, and are used here with thanks:

- Curiosity that follows progress: Pierre-Yves Oudeyer's group, for instance [CURIOUS](https://arxiv.org/abs/1810.06284).
- Learning by trying, a step at a time: proximal policy optimization (Schulman and others, 2017). Copying recordings with physics: DeepMimic (Peng and others,
  2018). Searching for how a body could do a recording: sampling-based contact-rich motion control (Liu and others, 2010).
- Growing networks without harm: [GradMax](https://arxiv.org/abs/2201.05125). That *when* to grow is still an open question: [Self-Expanding Neural
  Networks](https://arxiv.org/abs/2307.04526).
- A few shared patterns behind many muscles: research on muscle synergies, for instance by Ivanenko, Poppele and Lacquaniti (2004) on walking.
- Bodies that are put right a little at a time: extended position-based dynamics (Müller and others, 2020).
- Numbers of neurons: [spinal cord](https://pmc.ncbi.nlm.nih.gov/articles/PMC5845477), [its fibres](https://www.biorxiv.org/content/10.1101/282434.full.pdf),
  [gut](https://mediatum.ub.tum.de/1718663), [gut and brain](https://pmc.ncbi.nlm.nih.gov/articles/PMC6810743).

And from further back, from people whose thoughts are in here whether or not anybody quoted them: Charles Sherrington, on reflexes and how they are held
back; Nikolai Bernstein, on how a body with too many joints is governed at all; Lev Vygotsky, on what a child can nearly do; Daniel Berlyne, on
curiosity.

What Nathan brought to it, often without knowing that someone had been there before: that they should learn from the floor up and never be reset, prerequisites as a web, hopeless things as part of what makes others worth it, reflexes as a layer
that sport has to overcome, protection that turns into skill, the test of curiosity, and that parts should work mostly alone. How they were put
together, and the mistakes, are from both of us. We haven't found all of this together anywhere else. That doesn't mean that nobody did it.
