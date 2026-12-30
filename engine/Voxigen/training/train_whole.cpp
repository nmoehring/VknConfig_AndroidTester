// The school: one set of nerves for the whole body learns whatever is on a list of recordings, by finding out which way to change every link (PPO).
//   ./train_whole <list: lines of "path [from to]" in seconds> <brain to write> [brain to go on from]
// MINUTES, WIDE (neurons in a layer), LIVES (how many at a time), SEED. RESULT lines say how it goes: how long tries last of what they could, how well.
#include "net.hpp"
#include "VoxFlock.hpp"
#include "VoxTurns.hpp"

// How much a body trembles: speed that is taken back right after it came, there and back again. Going faster or slower is none of it
static double trembles(const Whole &w, std::vector<Vec3> &was, std::vector<double> *where = nullptr)
{
    const auto &parts = w.rig().parts;
    const size_t n = parts.size();
    double sum = 0;
    const bool knew = was.size() == 2 * n;
    if (!knew) was.assign(2 * n, Vec3{});
    for (size_t p = 0; p < n; ++p)
    {
        const Vec3 now = parts[p].speed, change = now - was[p];
        if (const double much = knew ? std::sqrt(std::max(0.0, -dot(change, was[n + p]))) : 0; much > 0) { sum += much / static_cast<double>(n); if (where) (*where)[p] += much / 10; }
        was[p] = now, was[n + p] = knew ? change : Vec3{};
    }
    return sum / 10;
}
// People recorded while they moved have 0.045 of that. What is above it is no good match for a motion, however close it is otherwise
static double steady(double trembling) { return std::exp(-4 * std::max(0.0, trembling - 0.06)); }
constexpr double GIVES = 4; // Whoever is this far from a motion for some time doesn't find back to it
constexpr double SUSPECT = 0.12; // From here on it is to be looked into
int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    std::mt19937 random{static_cast<uint32_t>(env("SEED", 1))};
    std::vector<Lesson> lessons = lessonsOf(args[1]);
    std::shared_ptr<Brain> born; // What everybody is born with
    if (const char *at = std::getenv("BORN")) { born = std::make_shared<Brain>(); if (!read(*born, at)) born = nullptr; }
    const int LIVES = static_cast<int>(env("LIVES", 64)), LONG = static_cast<int>(env("LONG", 64)), hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    Crew crew{hands};
    const std::array<Puppet, 4> LOOKS{Puppet::whole(0), Puppet::whole(1), Puppet::whole(2), Puppet::whole(3)}; // Reflexes are for all bodies
    const Puppet &who = LOOKS[3];
    struct Life { bool held{false}; double from{0}; std::unique_ptr<Whole> body; size_t lesson{0}; int lasts{0}, could{1}, waited{0};
        bool waits{false}; double well{0}; std::mt19937 random; std::vector<float> senses; std::vector<Vec3> speeds; int rested{0}; std::vector<float> tries;
        std::array<double, Whole::LIMBS> limbs{}; double hand{0}; int help{4}; double near{0}; }; // How firmly the recording holds each limb, and a hand hips and chest, from 0 to 1
    std::vector<std::vector<std::unique_ptr<Whole>>> bodies(static_cast<size_t>(LIVES)); // Every life has a body for each lesson, once it needs it
    for (auto &b : bodies) b.resize(lessons.size());
    std::vector<Life> lives(static_cast<size_t>(LIVES));
    const Whole sample{who, lessons[0].motion};
    const int S = sample.senses(), CHORDED = env("CHORDS", 0) > 0, LISTENS = env("LISTENS", 0) > 0, M = sample.muscles() + (CHORDED ? Whole::chords() : 0) + (LISTENS ? Whole::LIMBS : 0), wide = static_cast<int>(env("WIDE", 256));
    constexpr int HELP = Whole::LIMBS + 1; // Whoever guesses how a try will go knows how much it is helped. They themselves aren't told
    const int H = S + HELP;
    Net acts, hopes;
    acts.begin({S, wide, wide, M}, random, 0.01f), hopes.begin({H, wide, wide, 1}, random, 0.1f);
    double seen = 1e-3;
    int settles = 0;
    std::vector<double> mean(static_cast<size_t>(S), 0), square(static_cast<size_t>(S), 1e-3);
    const auto fits = [&](Brain &b) // Who knew no chords says the same as before, only louder, and is silent on them
    {
        if (b.sizes.back() < M && (b.sizes.back() == sample.muscles() || (CHORDED && b.sizes.back() == sample.muscles() + Whole::chords())))
        {
            const auto from = static_cast<size_t>(b.sizes[b.sizes.size() - 2]), to = static_cast<size_t>(b.sizes.back()), more = static_cast<size_t>(M) - to;
            const size_t at = b.weights.size() - to * (from + 1), joints = CHORDED && b.sizes.back() == sample.muscles() ? to - Whole::LIMBS : 0;
            std::vector<float> own(b.weights.end() - static_cast<std::ptrdiff_t>(to), b.weights.end());
            for (size_t i = 0; i < joints; ++i) { const float a = sample.alone(i / 3 + 1); own[i] /= a; for (size_t k = 0; k < from; ++k) b.weights[at + i * from + k] /= a; }
            b.weights.resize(at + to * from), b.weights.resize(at + (to + more) * from, 0.0f);
            b.weights.insert(b.weights.end(), own.begin(), own.end()), b.weights.resize(b.weights.size() + more, 0.0f);
            b.sizes.back() = M;
        }
        return b.sizes == acts.sizes;
    };
    Brain old;
    if (count > 3 && read(old, args[3]) && fits(old))
    {
        acts.weights = old.weights, seen = 2e5, settles = static_cast<int>(1e5 / (LIVES * LONG)) + 2;
        for (int i = 0; i < S; ++i) mean[static_cast<size_t>(i)] = old.mean[static_cast<size_t>(i)], square[static_cast<size_t>(i)] = seen * old.wide[static_cast<size_t>(i)] * old.wide[static_cast<size_t>(i)];
    }
    std::mutex counts;
    const bool REFLEX = env("REFLEX", 0) > 0; // Only to protect themselves, from whatever is done to them
    const bool ALONE = !(env("PUSH", 0) > 0); // Nobody is pushed. What is new to them comes from curiosity, and from going on out of one motion into another
    const auto falls = [ALONE](Whole &b, std::mt19937 &r)
    {
        const auto u = [&](double a, double c) { return std::uniform_real_distribution<double>{a, c}(r); };
        b.alone(true), b.waits(true);
        if (ALONE) return; // Reflexes learn from standing and walking as recordings have it, with nobody to tell them how. That is out of balance enough
        const Vec3 mid = b.rig().parts[0].at;
        const double way = u(0, 6.283), hard = u(0, 1) < 0.3 ? u(3, 12) : u(12, 45), lever = u(0, 1);
        const bool tumbles = u(0, 1) < 0.2;
        const double high = tumbles ? u(0, 14) : 0, angle = tumbles ? u(-3, 3) : 0;
        const Vec3 axis = turns::unit(Vec3{u(-1, 1), u(-1, 1), u(-1, 1)} + Vec3{0.01, 0, 0});
        const Quat q = about(axis, angle);
        double low = 1e9;
        for (Rig::Part &p : b.rig().parts) p.at = mid + turned(q, p.at - mid), p.turn = turns::straight(q * p.turn), low = std::min(low, p.at.y);
        for (Rig::Part &p : b.rig().parts)
        {
            if (tumbles) p.at.y += high + std::max(0.0, 3 - low);
            const double much = 1 + lever * (p.at.y - mid.y) / 13;
            p.speed = p.speed + Vec3{std::cos(way) * hard * much, u(-1, 1), std::sin(way) * hard * much};
        }
    };
    const bool LATE = env("LATE", 0) > 0;  // Shoves only once a motion goes well
    // The recording itself moves them at first, and lets go little by little: every motion on its own, for as long as they keep up. Now and then
    // they try without it, or without the hand, or without both, and often some limbs are on their own and have to pick up the slack. What
    // they do counts for as much as they do by themselves (Nathan)
    const double GUIDED = env("GUIDED", 0), HURTS = env("HURTS", 0); // How firmly it begins, and how much it hurts to come down hard
    const double LETS = env("LETS", 0.002), KEEPS = env("KEEPS", 0.85);
    std::vector<double> most(lessons.size(), 0.8); // How near a motion they are when it is as good as played: not every recording fits a body
    std::vector<double> firm(lessons.size(), GUIDED);
    struct Tests { double lasts{0}; int n{0}; };
    std::array<Tests, 5> tests{}; // All of it, some limbs, no recording, no hand, nothing
    const bool WITHIN = env("WITHIN", 0) > 0; // Played on the nerves only: it bends them, but it can't carry them. That is what the hand is for
    const auto held = [WITHIN](const Life &l) { return l.waits ? 0.0 : WITHIN ? 0.9 * l.hand : 0.4 * std::max(l.limbs[0], l.hand) + 0.15 * (l.limbs[1] + l.limbs[2] + l.limbs[3] + l.limbs[4]); };
    const auto helps = [](double level) { return 0.5 * level * level * level; }; // Half of the way in each sixtieth of a second is as good as playing it
    const double HOLD = env("HOLD", 0);     // How firmly they are held in the beginning
    const double VARY = env("VARY", 0);      // How much looser or tighter, stronger or weaker they are than one another
    const double WEAK = env("WEAK", 0);      // As strong as that they begin, and grow with what they use
    std::array<double, Whole::LIMBS> grown;
    grown.fill(WEAK > 0 ? WEAK : 1);
    const double PRICE = env("PRICE", 0);    // What tension costs once a motion goes well
    const bool ALL_STRENGTHS = env("STRENGTHS", 0) > 0;
    const bool ONE = env("ONE", 0) > 0 || REFLEX; // Bodies one by one. Reflexes are for all four of them, which are not built alike
    const double ON = env("ON", 0.25); // How often they go on from wherever they are, instead of from somewhere in the motion
    const auto starts = [&](Life &l, size_t k, bool first = false)
    {
        if (REFLEX)
        {
            l.lesson = l.random() % lessons.size(), l.lasts = 0, l.well = 0, l.waits = false, l.could = static_cast<int>(2.2 / Whole::TICK);
            auto &b = bodies[k][l.lesson];
            if (!b) b = std::make_unique<Whole>(LOOKS[k % 4], lessons[l.lesson].motion);
            b->place(0, 0, 0, std::uniform_real_distribution<double>{0, b->seconds()}(l.random));
            std::array<double, Whole::LIMBS> how;
            for (double &h : how) h = std::exp(std::uniform_real_distribution<double>{-0.4, 0.4}(l.random));
            b->strong(how), falls(*b, l.random);
            return;
        }
        const Whole *was = first ? nullptr : bodies[k][l.lesson].get();
        const auto u = [&](double a, double b) { return std::uniform_real_distribution<double>{a, b}(l.random); };
        const auto pick = [&]
        // Mostly what goes partly: that is what they are curious about
        {
            const std::lock_guard lock{counts};
            double all = 0;
            for (const Lesson &x : lessons) all += x.tempts();
            double at = std::uniform_real_distribution<double>{0, all}(l.random);
            for (l.lesson = 0; l.lesson + 1 < lessons.size() && (at -= lessons[l.lesson].tempts()) > 0;) ++l.lesson;
        };
        const auto makes = [&](size_t which) -> Whole & { auto &b = bodies[k][which]; if (!b) b = std::make_unique<Whole>(who, lessons[which].motion), b->chorded(CHORDED), b->listens(LISTENS), b->follows(lessons[which].plan), b->born(REFLEX ? nullptr : born); return *b; };
        l.limbs.fill(0), l.hand = 0, l.help = -1, l.near = 0;
        l.lasts = l.waited = 0, l.well = 0, l.waits = false, l.held = false, l.rested = 0, l.speeds.clear();
        if (was && u(0, 1) < ON && std::isfinite(was->off()))
        {
            // From how they lie or stand, whichever of a few begins the most like that. It waits until they are there.
            const Whole now = *was;
            double least = 1e9;
            size_t best = 0;
            for (int i = 0; i < 4; ++i)
            {
                pick();
                Whole &b = makes(l.lesson);
                b.goesOnFrom(now), b.begins();
                if (const double o = b.off(); o < least) least = o, best = l.lesson;
            }
            l.lesson = best;
            Whole &b = makes(best);
            b.goesOnFrom(now), b.begins(), b.waits(true);
            l.waits = true, l.could = std::min(static_cast<int>(8 / Whole::TICK), static_cast<int>((std::min(b.seconds(), lessons[l.lesson].ends) + 0.5) / Whole::TICK));
            return;
        }
        pick();
        Whole *body = &makes(l.lesson);
        // Everyone is as strong as anybody, or stronger and weaker here and there, as a story needs it
        std::array<double, Whole::LIMBS> how;
        const double all = u(0, 1) < 0.5 ? 0 : 0.5;
        const double most = u(-all, all);
        for (double &h : how) h = std::exp(most + (all > 0 ? u(-0.25, 0.25) : 0));
        body->waits(false);
        const Lesson &lesson = lessons[l.lesson];
        const double ends = std::min(body->seconds(), lesson.ends);
        if (GUIDED > 0)
        {
            const double level = firm[l.lesson], how_ = u(0, 1);
            l.help = how_ < 0.1 ? 2 : how_ < 0.2 ? 3 : how_ < 0.32 ? 4 : how_ < 0.7 ? 1 : 0;
            l.hand = l.help > 2 ? 0 : level, l.limbs.fill(l.help == 2 || l.help == 4 ? 0 : level);
            if (l.help == 3) l.limbs[0] = 0;
            if (l.help == 1) for (double &g : l.limbs) if (u(0, 1) < 0.4) g = 0;
            if (WITHIN) l.limbs.fill(0), l.help = how_ < 0.25 ? 4 : 2, l.hand = l.help == 4 ? 0 : level; // Their own muscles do all of it, and a hand steadies them
        }
        double when = u(0, 1) < 0.25 ? 0 : u(0, std::max(0.0, ends - 0.5));
        if (lesson.plan)
        {
            const auto k = std::min(lesson.plan->does.size() - 1, static_cast<size_t>(when / Whole::TICK / lesson.plan->window));
            when = static_cast<double>(k) * lesson.plan->window * Whole::TICK, body->place(lesson.plan->states[k], when), l.held = true, l.from = when;
            if (all > 0 && !ALL_STRENGTHS) how.fill(1);
            if (VARY > 0) { const double o = u(-VARY, VARY); for (double &h : how) h = std::exp(o + u(-0.4 * VARY, 0.4 * VARY)); body->firm(std::exp(u(-VARY, VARY))); } // Nobody is quite like anybody else
            if (WEAK > 0) for (size_t i = 0; i < how.size(); ++i) how[i] *= grown[i];
        }
        else body->place(0, 0, u(-3, 3), when);
        body->strong(how);
        if (!ALONE) for (Rig::Part &p : body->rig().parts) p.speed = p.speed + Vec3{u(-2, 2), 0, u(-2, 2)}, p.spin = p.spin + Vec3{u(-0.5, 0.5), u(-0.5, 0.5), u(-0.5, 0.5)};
        l.could = std::min(static_cast<int>(8 / Whole::TICK), static_cast<int>((ends - when + (lesson.plan && lesson.ends < body->seconds() - 0.2 ? 0 : 0.7)) / Whole::TICK));
    };
    for (size_t k = 0; k < lives.size(); ++k) lives[k].random.seed(static_cast<uint32_t>(random())), starts(lives[k], k, true);

    const size_t ALL = static_cast<size_t>(LIVES * LONG);
    std::vector<float> xs(ALL * static_cast<size_t>(S)), helped(ALL * HELP), as(ALL * static_cast<size_t>(M)), before(ALL), gets(ALL), hoped(ALL + static_cast<size_t>(LIVES)), gain(ALL), target(ALL);
    std::vector<char> over(ALL);
    const float GOES_ON = static_cast<float>(env("GOES_ON", 0));
    float shake = static_cast<float>(env("SHAKE", 0.2)), rate = static_cast<float>(env("RATE", 3e-4));
    const auto began = std::chrono::steady_clock::now();
    const auto passed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() / 60; };
    std::array<double, Whole::LIMBS> used{};
    double grownAt = 0;
    double lasted = 0, went = 0, tries = 0, good = 0, frames = 0, hurt = 0, came = 0, left = 0;
    long thoughts = 0;
    std::vector<Brain> now(static_cast<size_t>(LIVES));
    if (std::getenv("EXAM") && REFLEX) // The same falls for everybody
    {
        Brain b;
        const bool has = read(b, args[2]) && fits(b);
        const int many = 300;
        std::vector<std::array<double, 5>> got(many);
        crew.each(many, [&](int i)
        {
            std::mt19937 r{static_cast<uint32_t>(i + 5000)};
            Whole w{LOOKS[static_cast<size_t>(i / 7) % 4], lessons[static_cast<size_t>(i) % lessons.size()].motion};
            w.chorded(CHORDED), w.listens(LISTENS);
            w.place(0, 0, 0, std::uniform_real_distribution<double>{0, w.seconds()}(r)), falls(w, r);
            std::vector<float> x, y(static_cast<size_t>(M), 0);
            if (!has) for (size_t k = static_cast<size_t>(sample.muscles()) - Whole::LIMBS; k < static_cast<size_t>(sample.muscles()); ++k) y[k] = static_cast<float>(env("TENSE", 0));
            double head = 0, trunk = 0, hands_ = 0, harm = 0;
            for (int t = 0; t < 75; ++t)
            {
                w.feel(x);
                if (has) b.think(x.data(), y.data());
                w.act(y.data()), harm += w.harm();
                for (size_t p = 0; p < w.hits().size(); ++p) { const std::string &n = w.name(p); double &to = n == "head" || n == "neck" || n == "nape" ? head : n == "hips" || n == "belly" || n == "spine" || n == "chest" ? trunk : hands_; to = std::max(to, w.hits()[p]); }
            }
            got[static_cast<size_t>(i)] = {head, trunk, hands_, harm, w.rig().parts[0].at.y > 9 ? 1.0 : 0.0};
        });
        std::array<double, 5> all{};
        int hard = 0;
        for (const auto &g : got) { for (size_t k = 0; k < 5; ++k) all[k] += g[k] / many; hard += g[0] > 15; }
        std::printf("REFLEX: the head hits the ground at %.1f on average, and hard in %d of %d falls. Back and hips %.1f, limbs %.1f, harm %.2f. Still up %.2f\n", all[0], hard, many, all[1], all[2], all[3], all[4]);
        return 0;
    }
    if (std::getenv("UP")) // Undisturbed, from everywhere in each motion: who is still doing it five seconds later, and how do those come to rest who aren't?
    {
        Brain b;
        const bool has = read(b, args[2]) && fits(b), reflexes = born && !std::getenv("NOREFLEX");
        int all = 0, all_ = 0, begun = 0;
        double rests = 0, bumps = 0, stiff = 0;
        int gave = 0;
        for (const Lesson &l : lessons)
        {
            if (!l.plan) continue;
            const double ends = std::min(l.motion.loops ? 12.0 : l.motion.seconds, l.ends);
            const int many = std::max(4, static_cast<int>(ends * 2));
            int kept = 0, gives = 0;
            bool first = false;
            double peace = 0, bump = 0, still = 0;
            std::mutex lock;
            crew.each(many, [&](int i)
            {
                Whole w{who, l.motion};
                w.chorded(CHORDED), w.listens(LISTENS), w.follows(l.plan);
                const auto k = std::min(l.plan->does.size() - 1, l.plan->does.size() * static_cast<size_t>(i) / static_cast<size_t>(many));
                w.place(l.plan->states[k], static_cast<double>(k) * l.plan->window * Whole::TICK);
                if (reflexes) w.born(born);
                std::vector<float> x, y(static_cast<size_t>(M), 0);
                int rested = -1, turning = 0, stuck = 0;
                double harm = 0, calm = 0;
                for (int t = 0; t < (rested < 0 ? 150 : 1000) && rested < 90; ++t)
                {
                    if (rested < 0 && w.off() > GIVES) rested = 0;
                    else if (rested > 0 && w.off() < 2) rested = -1; // Found back
                    w.waits(w.time() >= ends - 1e-6);
                    w.feel(x);
                    if (has) b.think(x.data(), y.data());
                    w.act(y.data());
                    if (rested < 0) continue;
                    ++rested, harm += w.harm();
                    if (rested > 60) calm += w.peace() / 30;
                    double limbs = 0;
                    const auto &r = w.rig();
                    for (size_t p = 1; p < r.parts.size(); ++p) limbs += length(r.parts[p].spin - r.parts[static_cast<size_t>(r.joints[p].above)].spin) / static_cast<double>(r.parts.size() - 1);
                    if (length(r.parts[0].spin) > 1) ++turning, stuck += limbs < 0.35 * length(r.parts[0].spin);
                }
                const std::lock_guard g{lock};
                first |= !i && rested < 0;
                if (rested < 0) ++kept; else ++gives, peace += calm, bump += harm, still += turning ? static_cast<double>(stuck) / turning : 0;
            });
            std::printf("DOES %s: %d of %d still at it%s", l.name.c_str(), kept, many, first ? ", from the beginning too" : "");
            if (gives) std::printf(", the others rest %.2f well, bump %.2f, stiff as a board %.0f%% of the time they tip", peace / gives, bump / gives, 100 * still / gives);
            std::puts(gives && still / gives > 0.6 ? "  LOOK INTO: freezes" : "");
            begun += first, all += many, all_ += kept, gave += gives, rests += peace, bumps += bump, stiff += still;
        }
        std::printf("DOES all: %d of %d still at it, %d of %zu from the beginning, the others rest %.2f well, bump %.2f, stiff %.0f%%\n", all_, all, begun, lessons.size(), rests / std::max(1, gave), bumps / std::max(1, gave), 100 * stiff / std::max(1, gave)), std::fflush(stdout);
    }
    if (std::getenv("UP")) // Shoved to all sides in every half second: who is still on their feet three seconds later, and who has gone on to the end?
    {
        Brain b;
        const bool has = read(b, args[2]) && fits(b);
        const bool reflexes = born && !std::getenv("NOREFLEX");
        for (const double hard : {0.0, 2.0, 4.0, 8.0, 14.0, 22.0})
        {
            if (hard > 0 && ALONE) break;
            std::atomic<int> up{0}, ended{0}, all{0}, calm{0};
            std::mutex lock;
            double most = 0, trembled = 0;
            for (const Lesson &l : lessons)
            {
                if (!l.plan) continue;
                const double ends = std::min(l.motion.loops ? 12.0 : l.motion.seconds, l.ends);
                const int many = std::max(1, static_cast<int>(ends * 2)) * (hard > 0 ? 4 : 1);
                double mine = 0;
                std::vector<double> where(sample.rig().parts.size(), 0);
                crew.each(many, [&](int i)
                {
                    Whole w{who, l.motion};
            w.chorded(CHORDED), w.listens(LISTENS);
                    w.chorded(CHORDED), w.listens(LISTENS), w.follows(l.plan);
                    const int dirs = hard > 0 ? 4 : 1;
                    const auto k = std::min(l.plan->does.size() - 1, static_cast<size_t>(i / dirs * 0.5 / Whole::TICK / l.plan->window));
                    w.place(l.plan->states[k], static_cast<double>(k) * l.plan->window * Whole::TICK);
                    if (reflexes) w.born(born);
                    const double way = (i % dirs) * 1.5708 + 0.4;
                    for (Rig::Part &p : w.rig().parts) p.speed = p.speed + Vec3{std::cos(way) * hard, 0, std::sin(way) * hard} * (0.6 + 0.4 * p.at.y / 13);
                    std::vector<float> x, y(static_cast<size_t>(M), 0);
                    double tips = 0, startled = 0, shakes = 0;
                    int went = 0;
                    std::vector<double> there(where.size(), 0);
                    std::vector<Vec3> speeds;
                    for (int t = 0; t < 150; ++t)
                    {
                        w.waits(w.time() >= ends - 1e-6), w.feel(x);
                        if (has) b.think(x.data(), y.data());
                        w.act(y.data()), tips = std::max(tips, w.time() < ends ? w.tips() : 0), startled = std::max(startled, w.surprised()), shakes += trembles(w, speeds, &there), ++went;
                        if (!w.up()) break;
                    }
                    ++all, up += w.up(), ended += w.up() && w.surprised() < 0.1, calm += startled == 0;
                    const std::lock_guard g{lock};
                    most += tips, trembled += shakes / went, mine += shakes / went / many;
                    for (size_t p = 0; p < where.size(); ++p) where[p] += there[p] / went / many;
                });
                if (hard == 0 && mine > SUSPECT)
                {
                    std::printf("LOOK INTO %s: trembles %.2f, most of all", l.name.c_str(), mine);
                    for (int i = 0; i < 3; ++i) { const auto p = std::max_element(where.begin(), where.end()); std::printf("%s %s %.2f", i ? "," : "", sample.name(static_cast<size_t>(p - where.begin())).c_str(), *p), *p = -1; }
                    std::puts("");
                }
            }
            std::printf("UP shoved %.0f: %d of %d on their feet, %d of them doing it again, %d never surprised. Tipped %.1f at most, on average. Trembling %.3f\n", hard, up.load(), all.load(), ended.load(), calm.load(), most / all, trembled / all), std::fflush(stdout);
        }
        return 0;
    }
    if (std::getenv("EXAM")) // Without any shaking, from every second of each: how long it lasts and what goes wrong then
    {
        Brain b;
        const bool has = read(b, args[2]) && fits(b);
        std::vector<float> x, y(static_cast<size_t>(M), 0);
        for (const Lesson &l : lessons)
        {
            Whole w{who, l.motion};
            w.chorded(CHORDED), w.listens(LISTENS);
            w.follows(l.plan);
            for (double at = 0; at < std::min(l.ends, w.seconds()) - 0.5; at += 1)
            {
                if (l.plan) { const auto k = static_cast<size_t>(std::lround(at / Whole::TICK / l.plan->window)); w.place(l.plan->states[k], static_cast<double>(k) * l.plan->window * Whole::TICK); }
                else w.place(0, 0, 0, at);
                if (const double shove = env("SHOVE", 0)) for (Rig::Part &p : w.rig().parts) p.speed.z += shove;
                double well = 0;
                int n = 0;
                for (; n < 240 && w.off() < 7 && !w.ended() && w.time() < l.ends; ++n) { w.feel(x); if (has) b.think(x.data(), y.data()); w.act(y.data()); well += w.well(); }
                std::printf("EXAM %s from %.0f: %.1f s, well %.2f, at the end %s\n", l.name.c_str(), at, n * Whole::TICK, well / n, w.why().c_str());
            }
        }
        return 0;
    }
    double living = 0, learning = 0;
    // School: begin with the first few on the list. When all of them have turned the corner where practice brings less and less, taste
    // everything else for a moment, and go on with what made them most curious, next to what they know
    const int SCHOOL = static_cast<int>(env("SCHOOL", 0));
    const double CURIOUS = env("CURIOUS", 1.1); // Whatever makes them this curious is taken up, however much that is. Or else the one that does most
    if (SCHOOL) for (size_t i = 0; i < lessons.size(); ++i) lessons[i].school = true, lessons[i].open = static_cast<int>(i) < SCHOOL;
    const auto school = [&]
    {
        if (!SCHOOL) return;
        const std::lock_guard lock{counts};
        static std::vector<char> told(lessons.size(), 0);
        bool tasting = false, climbing = false, rest = false;
        for (size_t i = 0; i < lessons.size(); ++i)
        {
            Lesson &x = lessons[i];
            if (x.corner && !told[i]) told[i] = 1, std::printf("SCHOOL %.1f min: %s turned its corner after %d tries, goes %.2f\n", passed(), x.name.c_str(), x.since, x.goes);
            tasting |= x.tasting && x.open, climbing |= x.open && !x.tasting && !x.corner, rest |= !x.open && !x.tasting;
        }
        if (tasting) return;
        std::vector<Lesson *> tasted;
        for (Lesson &x : lessons) if (x.tasting) tasted.push_back(&x);
        if (!tasted.empty())
        {
            std::sort(tasted.begin(), tasted.end(), [](Lesson *a, Lesson *b) { return a->curious() > b->curious(); });
            std::printf("SCHOOL %.1f min: tasted", passed());
            for (size_t i = 0; i < tasted.size(); ++i) { std::printf(" %s%s %.2f>%.2f", !i || tasted[i]->curious() > CURIOUS ? "+" : "", tasted[i]->name.c_str(), tasted[i]->early, tasted[i]->late); if (!i || tasted[i]->curious() > CURIOUS) tasted[i]->opens(); else tasted[i]->tasting = false; }
            std::printf("\n"), std::fflush(stdout);
        }
        else if (!climbing && rest) for (Lesson &x : lessons) if (!x.open) x.tastes();
    };
    for (int round = 1; passed() < env("MINUTES", 5); ++round)
    {
        school();
        acts.mean.resize(static_cast<size_t>(S)), acts.wide.resize(static_cast<size_t>(S));
        for (size_t i = 0; i < mean.size(); ++i) acts.mean[i] = static_cast<float>(mean[i]), acts.wide[i] = static_cast<float>(std::max(0.02, std::sqrt(square[i] / seen)));
        const auto usual = [&](const std::vector<float> &from, float *to) { for (int i = 0; i < S; ++i) to[i] = std::clamp((from[static_cast<size_t>(i)] - acts.mean[static_cast<size_t>(i)]) / acts.wide[static_cast<size_t>(i)], -5.0f, 5.0f); };
        std::vector<std::vector<double>> sums(static_cast<size_t>(LIVES), std::vector<double>(static_cast<size_t>(2 * S), 0));
        const auto hope = [&](const Life &l, const std::vector<float> &x, Net::Layers &a)
        {
            std::vector<float> y(x.begin(), x.begin() + S);
            for (double g : l.limbs) y.push_back(static_cast<float>(l.waits ? 0 : 2 * g));
            y.push_back(static_cast<float>(l.waits ? 0 : 2 * l.hand)), hopes.forward(y.data(), 1, a);
            return y;
        };
        const double t0 = passed();
        // Eight lives at a time: all of them feel and think, then their bodies move together, and then it is seen what came of it
        struct Lane { std::normal_distribution<float> n; Net::Layers a; std::vector<float> x, does; double lasted{0}, went{0}, tries{0}, good{0}, hurt{0}, came{0}, left{0}; std::array<double, Whole::LIMBS> used{}; };
        const auto thinks = [&](int k, int t, Lane &lane)
        {
            Life &l = lives[static_cast<size_t>(k)];
            auto &[n, a, x, does_, lasted_, went_, tries_, good_, hurt_, came_, left_, used_] = lane;
            {
                const size_t i = static_cast<size_t>(k * LONG + t);
                Whole &b = *bodies[static_cast<size_t>(k)][l.lesson];
                b.feel(l.senses);
                for (int s = 0; s < S; ++s) sums[static_cast<size_t>(k)][static_cast<size_t>(s)] += l.senses[static_cast<size_t>(s)], sums[static_cast<size_t>(k)][static_cast<size_t>(S + s)] += static_cast<double>(l.senses[static_cast<size_t>(s)]) * l.senses[static_cast<size_t>(s)];
                usual(l.senses, x.data());
                std::copy(x.begin(), x.end(), xs.begin() + static_cast<std::ptrdiff_t>(i) * S);
                { const auto y = hope(l, x, a); std::copy(y.begin() + S, y.end(), helped.begin() + static_cast<std::ptrdiff_t>(i) * HELP); }
                hoped[i] = a.back()[0];
                acts.forward(x.data(), 1, a);
                float p = 0;
                std::vector<float> &does = lane.does;
                does.assign(static_cast<size_t>(M), 0);
                l.tries.resize(static_cast<size_t>(M), 0);
                for (int m = 0; m < M; ++m)
                {
                    // What they try goes on for a little, and is not something else thirty times a second: that would only be trembling
                    float &e = l.tries[static_cast<size_t>(m)];
                    e = GOES_ON * e + std::sqrt(1 - GOES_ON * GOES_ON) * n(l.random); does[static_cast<size_t>(m)] = a.back()[static_cast<size_t>(m)] + shake * e, p -= 0.5f * e * e; }
                std::copy(does.begin(), does.end(), as.begin() + static_cast<std::ptrdiff_t>(i) * M);
                before[i] = p;
                if (!l.waits && !REFLEX) b.waits(b.ended());
                if (GUIDED > 0) { std::array<double, Whole::LIMBS> g{}; if (!l.waits) for (size_t m = 0; m < g.size(); ++m) g[m] = helps(l.limbs[m]); b.guide(g, l.waits ? 0 : (WITHIN ? 0.6 : 1) * helps(l.hand)), b.within(WITHIN); }
                // A hand that holds them at hips and chest, as one holds a child, near where they would be. It lets go as they get better
                if (const auto &plan = lessons[l.lesson].plan; HOLD > 0 && l.held && !l.waits && plan && l.from + l.lasts * Whole::TICK < lessons[l.lesson].ends - 0.1) // Its own time: that of a loop begins again and again
                    if (const double firm = HOLD * std::clamp((0.85 - lessons[l.lesson].goes) / 0.35, 0.0, 1.0); firm > 0.01)
                    {
                        const double at = (l.from + (l.lasts + 1) * Whole::TICK) / Whole::TICK / plan->window;
                        const size_t w0 = std::min(plan->states.size() - 2, static_cast<size_t>(at));
                        const double f = std::clamp(at - static_cast<double>(w0), 0.0, 1.0);
                        for (size_t p = 0; p < b.rig().parts.size(); ++p)
                        {
                            if (p != 0 && b.name(p) != "chest") continue;
                            const auto near = [&](size_t o) { return Vec3{plan->states[w0][p * 13 + o] * (1 - f) + plan->states[w0 + 1][p * 13 + o] * f, plan->states[w0][p * 13 + o + 1] * (1 - f) + plan->states[w0 + 1][p * 13 + o + 1] * f, plan->states[w0][p * 13 + o + 2] * (1 - f) + plan->states[w0 + 1][p * 13 + o + 2] * f}; };
                            Rig::Part &x = b.rig().parts[p];
                            x.speed = x.speed + ((near(0) - x.at) * 2.0 + (near(7) - x.speed) * 0.4) * firm;
                        }
                    }
                if (born && !REFLEX && !ALONE && l.random() % 75 == 0) // Something shoves them, now and then
                {
                    std::uniform_real_distribution<double> u{0, 1};
                    const double way = u(l.random) * 6.283, hard = 12 * u(l.random) * u(l.random) * (LATE ? std::clamp((lessons[l.lesson].goes - 0.8) / 0.15, 0.0, 1.0) : 1); // Or not before it looks good
                    for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{std::cos(way) * hard, 0, std::sin(way) * hard} * (0.6 + 0.4 * p.at.y / 13);
                }
            }
        };
        const auto comes = [&](int k, int t, Lane &lane)
        {
            Life &l = lives[static_cast<size_t>(k)];
            auto &[n, a, x, does_, lasted_, went_, tries_, good_, hurt_, came_, left_, used_] = lane;
            {
                const size_t i = static_cast<size_t>(k * LONG + t);
                Whole &b = *bodies[static_cast<size_t>(k)][l.lesson];
                const std::vector<float> &does = lane.does;
                float big = 0;
                for (float d : does) big += d * d / static_cast<float>(M);
                double well = REFLEX ? b.well() : b.well() * steady(trembles(b, l.speeds));
                const double fair = well, off = REFLEX ? 0 : b.off();
                if (REFLEX)
                {
                    const Vec3 hips = b.rig().parts[0].at;
                    size_t h = 0;
                    while (b.name(h) != "head") ++h;
                    double flails = 0;
                    for (const Rig::Part &p : b.rig().parts) flails += std::min(30.0, length(p.spin)) / 30 / static_cast<double>(b.rig().parts.size());
                    const Rig::Part &head = b.rig().parts[h];
                    well = 0.25 * std::clamp(hips.y / 13, 0.0, 1.0) - 0.4 * b.harm() - 0.15 * std::max(0.0, 2.5 - head.at.y) - 0.1 * flails - 0.004 * std::max(0.0, -head.speed.y) * std::clamp((12 - head.at.y) / 8, 0.0, 1.0);
                }
                gets[i] = static_cast<float>(well - 0.02 * std::min(1.0, b.pain()) - 0.01 * std::min(3.0, b.effort()) - 0.004 * std::min(9.0f, big) - 0.03 * b.tense());
                if (born && !REFLEX) well = !LISTENS && b.surprised() > 0.5 ? 0.3 * b.up() : well + 0.15 * std::exp(-1.0 * b.startle()), gets[i] += static_cast<float>(0.5 * (well - fair));
                if (PRICE > 0 && !REFLEX) // Arms first. Legs and back have more to do
                {
                    const double ripe = std::clamp((lessons[l.lesson].goes - 0.25) / 0.3, 0.0, 1.0);
                    gets[i] -= static_cast<float>(PRICE * ripe * (0.35 * (b.tense(3) + b.tense(4)) + 0.1 * (b.tense(0) + b.tense(1) + b.tense(2))));
                }
                if (WEAK > 0 && !REFLEX) for (size_t m = 0; m < Whole::LIMBS; ++m) lane.used[m] += b.works(m);
                if (LISTENS && b.caught()) gets[i] -= static_cast<float>(0.25 * well); // Waiting is fine, but going on is better, or nobody ever would
                good_ += well, hurt_ += b.pain();
                bool lost = !std::isfinite(off), done = false;
                if (!REFLEX && !l.waits && b.loose() > 0) // Off course they go on trying, with whatever strength they like. It counts less, and to end up lying hurt or on their head least of all
                {
                    const double was = well;
                    well = (1 - b.loose()) * well + b.loose() * (0.3 * well + 0.4 * b.peace());
                    gets[i] += static_cast<float>(well - was - (HURTS > 0 ? 0 : 0.3) * b.loose() * b.harm());
                }
                if (GUIDED > 0) gets[i] *= static_cast<float>(1 - held(l)); // Being played is no merit
                if (HURTS > 0 && !REFLEX) gets[i] -= static_cast<float>(HURTS * std::min(2.0, b.harm())); // Falling hurts, whoever's fault it was
                l.rested = off > GIVES ? l.rested + 1 : 0;
                if (l.waits)
                {
                    if (off < 1.6) l.waits = false, b.waits(false), ++came_;
                    else if (++l.waited > static_cast<int>(3 / Whole::TICK)) { ++left_; over[i] = 1; b.feel(l.senses), usual(l.senses, x.data()), hope(l, x, a); gets[i] += 0.97f * a.back()[0]; const bool was = l.waits; starts(l, static_cast<size_t>(k), was); return; } // Somebody picks them up
                }
                else ++l.lasts, l.well += well, l.near += b.well(), lost = lost || (REFLEX ? off > 7 : l.rested > static_cast<int>(2.5 / Whole::TICK)), done = l.lasts >= l.could;
                over[i] = lost ? 2 : done ? 1 : 0;
                if (done && !lost) // Nothing went wrong there. It would have gone on like that.
                {
                    b.feel(l.senses), usual(l.senses, x.data()), hope(l, x, a);
                    gets[i] += 0.97f * a.back()[0];
                }
                if (lost || done)
                {
                    const double share = static_cast<double>(l.lasts) / l.could;
                    lasted_ += share, went_ += l.well / l.could, ++tries_;
                    { const std::lock_guard lock{counts}; Lesson &x_ = lessons[l.lesson]; if (GUIDED <= 0 || l.help == 4) x_.went(l.well / l.could);
                        if (l.help >= 0) tests[static_cast<size_t>(l.help)].lasts += share, ++tests[static_cast<size_t>(l.help)].n;
                        // It lets go while they keep up with what help they have, however much they tremble, and holds a little tighter when they don't
                        if (GUIDED > 0 && l.help >= 0 && l.help < (WITHIN ? 3 : 4)) { double &g = firm[l.lesson]; const double well_ = l.near / l.could; if (l.help == (WITHIN ? 2 : 0) && g > 0.8 * GUIDED) most[l.lesson] += 0.1 * (well_ - most[l.lesson]); g = std::clamp(g + (done && !lost && well_ > KEEPS * most[l.lesson] ? -LETS : LETS * 1.5), 0.0, GUIDED); } }
                    starts(l, static_cast<size_t>(k));
                }
            }
        };
        const auto ends = [&](int k, Lane &lane)
        {
            Life &l = lives[static_cast<size_t>(k)];
            auto &[n, a, x, does_, lasted_, went_, tries_, good_, hurt_, came_, left_, used_] = lane;
            Whole &b = *bodies[static_cast<size_t>(k)][l.lesson];
            b.feel(l.senses), usual(l.senses, x.data()), hope(l, x, a), hoped[ALL + static_cast<size_t>(k)] = a.back()[0];
            for (int t = LONG - 1; t >= 0; --t)
            {
                const size_t i = static_cast<size_t>(k * LONG + t);
                const float next = over[i] ? 0 : t + 1 < LONG ? hoped[i + 1] : hoped[ALL + static_cast<size_t>(k)], later = over[i] || t + 1 == LONG ? 0 : gain[i + 1];
                gain[i] = gets[i] + 0.97f * next - hoped[i] + 0.97f * 0.95f * later;
                target[i] = gain[i] + hoped[i];
            }
            const std::lock_guard lock{counts};
            lasted += lasted_, went += went_, tries += tries_, good += good_, hurt += hurt_, came += came_, left += left_, frames += LONG;
            for (size_t m = 0; m < used.size(); ++m) used[m] += used_[m] / static_cast<double>(LIVES * LONG), used_[m] = 0;
        };
        crew.each(LIVES / 8, [&](int g)
        {
            thread_local Flock flock;
            std::array<Lane, 8> lanes;
            for (Lane &lane : lanes) lane.x.resize(static_cast<size_t>(S));
            for (int t = 0; t < LONG; ++t)
            {
                std::array<Whole *, 8> who;
                std::array<const float *, 8> does;
                for (int i = 0; i < 8; ++i) { const auto q = static_cast<size_t>(i); thinks(g * 8 + i, t, lanes[q]), who[q] = bodies[static_cast<size_t>(g * 8 + i)][lives[static_cast<size_t>(g * 8 + i)].lesson].get(), does[q] = lanes[q].does.data(); }
                if (ONE) for (size_t q = 0; q < 8; ++q) who[q]->act(does[q]);
                else Whole::act(who, does, flock);
                for (int i = 0; i < 8; ++i) comes(g * 8 + i, t, lanes[static_cast<size_t>(i)]);
            }
            for (int i = 0; i < 8; ++i) ends(g * 8 + i, lanes[static_cast<size_t>(i)]);
        });
        thoughts += static_cast<long>(ALL);
        const double t1 = passed();
        for (const auto &s : sums) // How their senses usually are
            for (size_t i = 0; i < mean.size(); ++i)
            {
                const double n = LONG, m = s[i] / n, d = m - mean[i], all = seen + n;
                square[i] += std::max(0.0, s[i + static_cast<size_t>(S)] - n * m * m) + d * d * seen * n / all, mean[i] += d * n / all;
                if (i + 1 == mean.size()) seen = all;
            }
        if (seen > 3e6) { const double k = 3e6 / seen; for (double &s : square) s *= k; seen *= k; }
        double m = 0, d = 0;
        for (float g : gain) m += g / static_cast<double>(ALL);
        for (float g : gain) d += (g - m) * (g - m) / static_cast<double>(ALL);
        for (float &g : gain) g = static_cast<float>((g - m) / (std::sqrt(d) + 1e-6));
        if (round > 2) // The first rounds are only for getting used to the senses
        {
            std::vector<int> order(ALL);
            std::iota(order.begin(), order.end(), 0);
            const int BATCH = std::max(1024, static_cast<int>(ALL / 4)) / 256 * 256;
            constexpr int PART = 256;
            double moved = 0;
            int parts = 0;
            for (int pass = 0; pass < 4; ++pass)
            {
                std::shuffle(order.begin(), order.end(), random);
                for (size_t at = 0; at + static_cast<size_t>(BATCH) <= ALL; at += static_cast<size_t>(BATCH))
                {
                    const auto pieces = static_cast<size_t>(BATCH / PART);
                    std::vector<std::vector<float>> ga(pieces), gh(pieces);
                    std::vector<double> kl(pieces, 0);
                    crew.each(BATCH / PART, [&](int c)
                    {
                        std::vector<float> y(static_cast<size_t>(PART * H)), x(static_cast<size_t>(PART * S)), da(static_cast<size_t>(PART * M)), dh(PART);
                        for (int r = 0; r < PART; ++r) std::copy_n(xs.begin() + static_cast<std::ptrdiff_t>(order[at + static_cast<size_t>(c * PART + r)]) * S, S, x.begin() + static_cast<std::ptrdiff_t>(r) * S);
                        for (int r = 0; r < PART; ++r) { const auto i = static_cast<std::ptrdiff_t>(order[at + static_cast<size_t>(c * PART + r)]); std::copy_n(xs.begin() + i * S, S, y.begin() + static_cast<std::ptrdiff_t>(r) * H), std::copy_n(helped.begin() + i * HELP, HELP, y.begin() + static_cast<std::ptrdiff_t>(r) * H + S); }
                        Net::Layers a, h;
                        acts.forward(x.data(), PART, a), hopes.forward(y.data(), PART, h);
                        for (int r = 0; r < PART; ++r)
                        {
                            const auto i = static_cast<size_t>(order[at + static_cast<size_t>(c * PART + r)]);
                            float p = 0;
                            for (int k = 0; k < M; ++k) { const float e = (as[i * static_cast<size_t>(M) + static_cast<size_t>(k)] - a.back()[static_cast<size_t>(r * M + k)]) / shake; p -= 0.5f * e * e; }
                            const float ratio = std::exp(std::clamp(p - before[i], -8.0f, 8.0f)), g = gain[i];
                            kl[static_cast<size_t>(c)] += (ratio - 1) - (p - before[i]);
                            const bool stays = (g > 0 && ratio > 1.2f) || (g < 0 && ratio < 0.8f);
                            for (int k = 0; k < M; ++k)
                            {
                                const float mean_ = a.back()[static_cast<size_t>(r * M + k)], e = as[i * static_cast<size_t>(M) + static_cast<size_t>(k)] - mean_;
                                da[static_cast<size_t>(r * M + k)] = ((stays ? 0 : -ratio * g * e / (shake * shake)) + 0.002f * mean_) / BATCH;
                            }
                            dh[static_cast<size_t>(r)] = std::clamp(h.back()[static_cast<size_t>(r)] - target[i], -5.0f, 5.0f) / BATCH;
                        }
                        ga[static_cast<size_t>(c)].assign(acts.weights.size(), 0), gh[static_cast<size_t>(c)].assign(hopes.weights.size(), 0);
                        acts.backward(a, std::move(da), PART, ga[static_cast<size_t>(c)]), hopes.backward(h, std::move(dh), PART, gh[static_cast<size_t>(c)]);
                    });
                    for (size_t c = 1; c < ga.size(); ++c) { for (size_t i = 0; i < ga[0].size(); ++i) ga[0][i] += ga[c][i]; for (size_t i = 0; i < gh[0].size(); ++i) gh[0][i] += gh[c][i]; }
                    for (double k : kl) moved += k / BATCH;
                    ++parts;
                    double far = 0;
                    for (double k : kl) far += k / BATCH;
                    if (round > settles && far < 0.06) acts.change(ga[0], rate); // What to hope for is learned first, and nothing is changed too much at once
                    hopes.change(gh[0], 1e-3f);
                }
            }
            const double kl = moved / std::max(1, parts);
            rate = std::clamp(kl > 0.04 ? rate * 0.7f : kl < 0.015 ? rate * 1.3f : rate, 2e-5f, 1e-3f);
        }
        living += t1 - t0, learning += passed() - t1;
        shake = std::max(static_cast<float>(env("LEAST", 0.05)), shake * 0.9997f);
        if (WEAK > 0) // What is used grows, by what it does, and shrinks if it has nothing to do
        {
            const double past = passed() - grownAt;
            for (size_t m = 0; m < grown.size(); ++m) grown[m] = std::clamp(grown[m] + past * (0.013 * used[m] / 0.2 - 0.037 * (grown[m] - 0.4)), 0.4, 1.25);
            if (round % 10 == 0) std::printf("GROWN %.1f min: back %.2f, legs %.2f %.2f, arms %.2f %.2f, using %.2f %.2f %.2f %.2f %.2f\n", passed(), grown[0], grown[1], grown[2], grown[3], grown[4], used[0], used[1], used[2], used[3], used[4]);
            grownAt = passed();
        }
        used.fill(0);
        if (round % 10 == 0)
        {
            std::printf("RESULT %.1f min, %ld thoughts: lasts %.3f, well %.3f of all, %.3f while it lasts, pain %.2f, rate %.5f shakes %.2f, living %.0f%%, got ready by themselves %.0f of %.0f\n", passed(), thoughts, lasted / std::max(1.0, tries), went / std::max(1.0, tries), good / frames, hurt / frames, rate, shake, 100 * living / (living + learning), came, came + left);
            std::fflush(stdout), lasted = went = tries = good = frames = hurt = came = left = 0;
            if (GUIDED > 0)
            {
                double all = 0; int free = 0;
                for (double g : firm) all += g / static_cast<double>(firm.size()), free += g < 0.05;
                std::printf("GUIDE %.1f min: holds %.2f on average, %d of %zu let go. They last, held %.2f, with some limbs free %.2f, only by the hand %.2f, without the hand %.2f, alone %.2f\n", passed(), all, free, firm.size(), tests[0].lasts / std::max(1, tests[0].n), tests[1].lasts / std::max(1, tests[1].n), tests[2].lasts / std::max(1, tests[2].n), tests[3].lasts / std::max(1, tests[3].n), tests[4].lasts / std::max(1, tests[4].n));
                tests = {};
            }
            write(acts, args[2]);
        }
    }
    write(acts, args[2]);
    for (size_t i = 0; i < lessons.size(); ++i) { const Lesson &l = lessons[i]; std::printf("LESSON %s %.1f s goes %.3f in %d tries, held %.2f\n", l.name.c_str(), l.motion.seconds, l.goes, l.tries, firm[i]); }
}
