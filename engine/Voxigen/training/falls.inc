    const auto falls = [](Whole &b, std::mt19937 &r)
    {
        const auto u = [&](double a, double c) { return std::uniform_real_distribution<double>{a, c}(r); };
        b.alone(true), b.waits(true);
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
