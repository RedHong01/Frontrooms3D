#pragma once

#include "FrontRoomsExitChainGeometry.hpp"

namespace frontrooms::migration::exitChain
{
    enum class FallCue { RunFromBar, HaulThroughStaple, PadlockTap, PadlockKnock, ChainSway, ChainFloor, ChainClink };

    struct FallContact
    {
        FallCue cue = FallCue::RunFromBar;
        Vector point;
        float clock = 0.f;
    };

    struct FallPicture
    {
        std::vector<Vector> nodes;
        Pose padlock;
        float staplePin = 0.f, barWrap = 0.f, twist = 0.f;
    };

    namespace fallMath
    {
        inline float Share(float n) { return std::clamp(n, 0.f, 1.f); }
        inline float Smooth(float n) { n = Share(n); return n * n * (3.f - 2.f * n); }
        inline float Sign(float n) { return n < 0.f ? -1.f : 1.f; }

        inline Rotation Normalized(Rotation value)
        {
            const float inverse = 1.f / std::sqrt(Dot(value.xyz, value.xyz) + value.w * value.w);
            return {value.xyz * inverse, value.w * inverse};
        }

        inline Rotation Slerp(Rotation a, Rotation b, float share)
        {
            float cosine = Dot(a.xyz, b.xyz) + a.w * b.w;
            if (cosine < 0.f)
            {
                cosine = -cosine;
                b = {-b.xyz, -b.w};
            }
            if (cosine > .9995f)
                return Normalized({Lerp(a.xyz, b.xyz, share), std::lerp(a.w, b.w, share)});
            const float angle = std::acos(std::clamp(cosine, 0.f, 1.f));
            const float inverse = 1.f / std::sin(angle);
            const float left = std::sin((1.f - share) * angle) * inverse;
            const float right = std::sin(share * angle) * inverse;
            return {a.xyz * left + b.xyz * right, a.w * left + b.w * right};
        }

        inline Rotation FromTo(Vector a, Vector b)
        {
            a = Unit(a);
            b = Unit(b);
            const float cosine = Dot(a, b);
            if (cosine < -.99999f)
            {
                const Vector reference = std::abs(a.x) < .9f ? Right : Up;
                return {Unit(Cross(a, reference)), 0.f};
            }
            return Normalized({Cross(a, b), 1.f + cosine});
        }

        inline Vector InversePoint(const Pose& pose, Vector point)
        {
            return Rotate({-pose.rotation.xyz, pose.rotation.w}, point - pose.position);
        }

        struct SlipState
        {
            std::array<Vector, 64> path;
            Pose padlock;
        };

        inline void Follow(std::span<Vector> path, Vector to, int end, int stride, float lockedLength)
        {
            const Vector delta = to - path[end];
            if (Dot(delta, delta) < 1.e-12f) return;
            const int reach = std::max(2, static_cast<int>(std::nearbyint(.12f / lockedLength * (path.size() - 1))));
            for (int k = 0; k <= reach && k < static_cast<int>(path.size()); ++k)
            {
                const float share = 1.f - k / static_cast<float>(reach);
                path[end + k * stride] = path[end + k * stride] + delta * (share * share);
            }
        }

        inline SlipState AtSlip(const LockedLine& locked, float slip)
        {
            constexpr float t1 = .86f + .033f;
            const float rebound = .0015f * std::exp(-(slip - t1) / .015f)
                * std::abs(std::sin(Pi * (slip - t1) / .028f));
            const auto body = LockedBody();
            SlipState result;
            result.padlock = {body.Point(Up * (.0015f * .55f - PopTravel + rebound)), body.rotation};
            for (std::size_t i = 0; i < result.path.size(); ++i)
                result.path[i] = PointAt(locked.raw, locked.length * static_cast<float>(i) / static_cast<float>(result.path.size() - 1));
            const auto shackle = Shackle(PopTravel - rebound, Swivel);
            Follow(result.path, BowPin(result.padlock, shackle, HeelPin).centre, 0, 1, locked.length);
            Follow(result.path, BowPin(result.padlock, shackle, -85.f).centre, static_cast<int>(result.path.size()) - 1, -1, locked.length);
            return result;
        }
    }

    // FrontRoomsExitChainFall. The solver runs in the immutable shut frame, including while the leaf opens.
    class Fall
    {
    public:
        static constexpr float Slip = .93f;
        static constexpr float Step = 1.f / 240.f;

        explicit Fall(Pose leaf = {}, bool close = true) : Fall(MakeLockedLine(), leaf, close) {}

        void Advance(float cutClock, Pose leaf)
        {
            if (finished) return;
            const Pose previousLeaf = currentLeaf;
            currentLeaf = leaf;
            if (cutClock <= lastCut) return;
            const float oldTarget = target;
            target += cutClock - lastCut;
            lastCut = cutClock;
            int steps = 0;
            while (clock + Step <= target + 1.e-6f && steps < 64)
            {
                if (sleep < 0.f)
                {
                    const float share = fallMath::Share((clock + Step - oldTarget) / std::max(1.e-6f, target - oldTarget));
                    leafStep = {Lerp(previousLeaf.position, leaf.position, share),
                        fallMath::Slerp(previousLeaf.rotation, leaf.rotation, share)};
                    Integrate(cutClock);
                }
                clock += Step;
                ++steps;
            }
            if (steps >= 64) clock = target;
            if (sleep >= 0.f && (!closeOntoRest || clock >= sleep + CloseSeconds))
            {
                finished = true;
                endCut = cutClock;
            }
        }

        bool Done() const { return finished; }
        bool Jammed() const { return jammed; }
        float EndClock() const { return endCut; }
        float JamClock() const { return jamCut; }
        float SleepClock() const { return sleepCut; }
        float StapleSigma() const { return sigma; }
        Vector PadlockCentre() const { return lock.point; }
        std::span<const FallContact> Contacts() const { return {events.data(), eventCount}; }
        void ClearContacts() { eventCount = 0; }

        void Sample(FallPicture& output) const
        {
            if (finished && closeOntoRest)
            {
                output.nodes.assign(RestNodes.begin(), RestNodes.end());
                output.padlock = ReleasedBody();
                output.staplePin = output.twist = 1.f;
                output.barWrap = 0.f;
                return;
            }
            const auto rod = lock.point - links[0].point;
            const Vector direction = Dot(rod, rod) > 1.e-10f ? Unit(rod) : -Up;
            const float haul = jammed ? 1.f : fallMath::Share((sigmaStart - sigma) / std::max(.5f, sigmaStart - 1.f));
            const Rotation ref = fallMath::Slerp(slipRotation, openRotation, haul * haul);
            const Rotation rotation = Compose(fallMath::FromTo(Rotate(ref, rodDirection), direction), ref);
            output.padlock = {links[0].point - Rotate(rotation, heelLocal), rotation};
            output.nodes.resize(links.size());
            const float close = sleep >= 0.f && closeOntoRest
                ? (finished ? 1.f : fallMath::Smooth((clock - sleep) / CloseSeconds))
                : 0.f;
            for (std::size_t i = 0; i < links.size(); ++i)
            {
                if (close <= 0.f) output.nodes[i] = links[i].point;
                else output.nodes[i] = Lerp(links[i].asleep, RestNodes[i], close);
            }
            if (close > 0.f)
            {
                const auto rest = ReleasedBody();
                output.padlock.position = Lerp(output.padlock.position, rest.position, close);
                output.padlock.rotation = fallMath::Slerp(rotation, rest.rotation, close);
            }
            output.staplePin = jammed ? fallMath::Share((clock - jam) / .15f)
                : 1.f - fallMath::Smooth(std::abs(sigma - sigmaStart) / .3f);
            if (finished) output.staplePin = 1.f;
            output.barWrap = 1.f - fallMath::Share((clock - Slip) / CheatSeconds);
            output.twist = finished ? 1.f : fallMath::Smooth((clock - 1.f) / .6f);
        }

    private:
        static constexpr int Iterations = 12;
        static constexpr float Gravity = 9.81f, LinkMass = .07f, LockMass = .38f;
        static constexpr float LinkRadius = .011f, LockRadius = .021f;
        static constexpr float WallMu = .3f, FloorMu = 1.f, BarMu = .25f;
        static constexpr float CasingZ0 = .995f, CasingZ1 = 1.075f, CasingX = .105f;
        static constexpr float LeafX = .025f, LeafZ1 = .99f, LeafY1 = 2.1f;
        static constexpr float LatchX1 = .12f, LatchY0 = .92f, LatchY1 = 1.08f, LatchZ0 = .8525f, LatchZ1 = .955f;
        static constexpr float CheatSeconds = .10f, CloseSeconds = .4f, LongestFall = 5.5f;
        static constexpr Vector LockMassPoint{0.f, -.023f, 0.f};

        struct Particle
        {
            Vector point, previous, start, before, atSlip, asleep, normal;
            float inverseMass = 0.f, depth = 0.f, friction = 0.f;
            bool ghost = false;

            void Contact(Vector contactNormal, float penetration, float mu)
            {
                normal = contactNormal;
                depth = std::max(depth, penetration);
                friction = std::max(friction, mu);
            }
            void Push(Vector contactNormal, float penetration, float mu)
            {
                point = point + contactNormal * penetration;
                Contact(contactNormal, penetration, mu);
            }
            void BeginStep()
            {
                before = previous;
                start = previous = point;
                depth = friction = 0.f;
                normal = {};
            }
        };

        struct PullHistory { Vector velocity, acceleration; };

        std::vector<Particle> links;
        Particle lock;
        Vector heelLocal, rodDirection, lockVelocity;
        Pose currentLeaf, leafStep;
        Rotation slipRotation, openRotation;
        PullHistory longSide, shortSide;
        std::array<FallContact, 16> events{};
        std::size_t eventCount = 0;
        bool closeOntoRest = true, jammed = false, sawFloor = false, ranFromBar = false, sawHaul = false, finished = false;
        float pitch = 0.f, rodLength = 0.f, sigmaStart = 0.f, sigma = 0.f, speed = 0.f, assist = 0.f;
        float clock = Slip, target = Slip, lastCut = Slip, jam = -1.f, sleep = -1.f, jamCut = -1.f, sleepCut = -1.f, endCut = -1.f;
        float lastTap = -1.f, lastClink = -1.f, still = 0.f;
        int wrapStart = 0, wrapEnd = 0, clinks = 0;

        Fall(const LockedLine& line, Pose leaf, bool close)
            : links(std::max(2, static_cast<int>(std::floor(line.length / LinkPitch)) + 1)),
              currentLeaf(leaf), leafStep(leaf), closeOntoRest(close)
        {
            const auto slip = fallMath::AtSlip(line, Slip);
            const int n = Count();
            pitch = PathLength(slip.path) / static_cast<float>(n - 1);
            wrapStart = static_cast<int>(std::floor(LengthTo(line.raw, line.wrapStart) / line.length * (n - 1)));
            wrapEnd = static_cast<int>(std::floor(LengthTo(line.raw, line.wrapEnd) / line.length * (n - 1))) + 1;
            sigmaStart = sigma = LengthTo(line.raw, line.staple) / line.length * (n - 1);
            const Pose shackle = Shackle(PopTravel, Swivel);
            heelLocal = BowPin({}, shackle, HeelPin).centre;
            const auto rod = LockMassPoint - heelLocal;
            rodLength = Length(rod);
            rodDirection = rod * (1.f / rodLength);
            slipRotation = slip.padlock.rotation;
            const auto hangStart = AngleAxis(100.f, Up);
            const float angle = HeelPin * (Pi / 180.f);
            const Vector bow = shackle.Point(Vector{ShackleHalf, ShackleBowCentre, 0.f}
                + Vector{-std::sin(angle), std::cos(angle), 0.f} * ShackleHalf);
            openRotation = Compose(fallMath::FromTo(Rotate(hangStart, LockMassPoint - bow), -Up), hangStart);

            for (int i = 0; i < n; ++i)
            {
                auto& link = links[i];
                link.point = i == 0 ? slip.padlock.Point(heelLocal) : PointAt(slip.path, i * pitch);
                link.previous = link.atSlip = link.point;
                link.inverseMass = 1.f / LinkMass;
                link.ghost = i > wrapStart;
            }
            lock.point = lock.previous = links[0].point + Rotate(slipRotation, rodDirection) * rodLength;
            lock.inverseMass = 1.f / LockMass;
        }

        int Count() const { return static_cast<int>(links.size()); }

        static void Distance(Particle& a, Particle& b, float minimum, float maximum)
        {
            const Vector delta = b.point - a.point;
            const float length = Length(delta);
            const float weights = a.inverseMass + b.inverseMass;
            if (length < 1.e-7f || weights <= 0.f) return;
            const float bound = std::clamp(length, minimum, maximum);
            if (length == bound) return;
            const float correction = (length - bound) / (length * weights);
            a.point = a.point + delta * (correction * a.inverseMass);
            b.point = b.point - delta * (correction * b.inverseMass);
        }

        void Integrate(float cut)
        {
            const float time = clock + Step;
            if (!ranFromBar && time >= Slip + .02f)
            {
                ranFromBar = true;
                Emit(FallCue::RunFromBar, links[wrapStart].atSlip, time);
            }
            const float rest = jammed ? fallMath::Share((time - jam) / .3f) : 0.f;
            const float damp = 1.f - std::lerp(.45f, 2.f, rest) * Step;
            const float stick = jammed ? fallMath::Share((time - jam - .3f) / .3f) : 0.f;
            constexpr Vector gravity{0.f, -Gravity * Step * Step, 0.f};
            const float stickThreshold = .08f * Step;
            for (auto& link : links)
            {
                Vector motion = (link.point - link.previous) * damp;
                if (stick > 0.f && Dot(motion, motion) < stickThreshold * stickThreshold)
                    motion = motion * (1.f - stick * 20.f * Step);
                link.BeginStep();
                if (link.inverseMass > 0.f) link.point = link.point + motion + gravity;
            }
            lockVelocity = (lock.point - lock.previous) * ((1.f - std::lerp(.45f, 6.f, rest) * Step) / Step);
            if (stick > 0.f && Dot(lockVelocity, lockVelocity) < .08f * .08f)
                lockVelocity = lockVelocity * (1.f - stick * 20.f * Step);
            lock.BeginStep();
            lock.point = lock.point + lockVelocity * Step + gravity;

            PeelFromBar(time);
            const float sigmaBefore = sigma;
            if (!jammed && time > Slip + CheatSeconds) Slide(time);
            else speed = 0.f;

            const int n = Count();
            for (int iteration = 0; iteration < Iterations; ++iteration)
            {
                for (int k = 0; k < n - 1; ++k)
                {
                    const int i = (iteration & 1) == 0 ? k : n - 2 - k;
                    Distance(links[i], links[i + 1], pitch * .5f, pitch);
                }
                Distance(links[0], lock, rodLength, rodLength);
                if (jammed) HangOnStaple(fallMath::Smooth((time - jam) / .25f));
                else
                {
                    ThreadStaple();
                    for (int i = 0; i < n; ++i) Reach(links[i], StapleApex, std::abs(i - sigma) * pitch + .002f);
                }
                for (auto& link : links)
                    if (link.inverseMass > 0.f) Collide(link, true);
                Collide(lock, false);
            }
            for (auto& link : links) Friction(link, link.friction, link.friction == FloorMu ? 1.4f : link.friction * 1.3f);
            Friction(lock, .4f, 0.f);
            Bounce();
            TriggerContacts(time, cut, sigmaBefore);
            TrySleep(time, cut);
        }

        void PeelFromBar(float time)
        {
            if (time >= Slip + CheatSeconds) return;
            const float share = fallMath::Share((time - Slip) / CheatSeconds);
            const float ease = 1.f - std::exp(-Step / .012f);
            for (int i = wrapStart + 1; i <= wrapEnd && i < Count(); ++i)
            {
                const float lead = (wrapEnd - i) / static_cast<float>(std::max(1, wrapEnd - wrapStart));
                const float u = fallMath::Share((share - lead * .35f) / .65f);
                if (u <= 0.f) continue;
                const Vector toward = links[i].atSlip + Vector{.04f, -.075f, 0.f} * u;
                links[i].point = Lerp(links[i].point, toward, ease);
            }
        }

        float Pull(int from, int to, bool includeLock, PullHistory& history)
        {
            float mass = 0.f;
            Vector centre{}, velocity{};
            for (int i = from; i <= to; ++i)
            {
                const auto& link = links[i];
                if (link.point.y <= FloorLinkHeight + .003f) continue;
                mass += LinkMass;
                centre = centre + link.point * LinkMass;
                velocity = velocity + (link.point - link.previous) * LinkMass;
            }
            if (includeLock)
            {
                mass += LockMass;
                centre = centre + lock.point * LockMass;
                velocity = velocity + (lock.point - lock.previous) * LockMass;
            }
            if (mass <= 0.f) return 0.f;
            centre = centre * (1.f / mass);
            velocity = velocity * (1.f / (mass * Step));
            const Vector acceleration = (velocity - history.velocity) * (1.f / Step);
            history.velocity = velocity;
            history.acceleration = Lerp(history.acceleration, acceleration, .25f);
            const Vector toStaple = StapleApex - centre;
            const float length = Length(toStaple);
            if (length < 1.e-5f) return 0.f;
            const Vector force = (history.acceleration + Up * Gravity) * mass;
            return std::max(0.f, Dot(force, toStaple * (1.f / length)));
        }

        void Slide(float time)
        {
            const int at = std::clamp(static_cast<int>(sigma), 0, Count() - 1);
            const float a = Pull(at + 1, Count() - 1, false, longSide);
            const float b = Pull(0, at, true, shortSide);
            const float net = a - b, load = a + b;
            if (std::abs(speed) < .004f && std::abs(net) <= .12f * load) speed = 0.f;
            else
            {
                const bool sliding = std::abs(speed) >= .004f;
                const float dir = fallMath::Sign(sliding ? speed : net);
                const float force = net - dir * .08f * load;
                const float next = speed + force / (Count() * LinkMass + LockMass) * Step;
                speed = sliding && fallMath::Sign(next) != dir ? 0.f : next;
            }
            if (time >= 1.8f)
            {
                assist = std::min(.45f, assist + Step * 1.2f);
                if (speed < assist) speed = std::min(assist, speed + Step * 2.5f);
            }
            sigma = std::clamp(sigma - speed * Step / pitch, 1.f, Count() - 1.5f);
        }

        void ThreadStaple()
        {
            const int i = std::clamp(static_cast<int>(sigma), 0, Count() - 2);
            const float share = fallMath::Share(sigma - i);
            auto& a = links[i];
            auto& b = links[i + 1];
            const Vector separation = b.point - a.point;
            if (Dot(separation, separation) < 1.e-12f) return;
            const Vector delta = StapleApex - (a.point * (1.f - share) + b.point * share);
            const float wa = a.inverseMass * (1.f - share), wb = b.inverseMass * share;
            const float weight = wa * (1.f - share) + wb * share;
            if (weight < 1.e-9f) return;
            a.point = a.point + delta * (wa / weight);
            b.point = b.point + delta * (wb / weight);
        }

        static void Reach(Particle& link, Vector from, float limit)
        {
            const Vector delta = link.point - from;
            const float length = Length(delta);
            if (length > limit) link.point = from + delta * (limit / length);
        }

        void HangOnStaple(float ease)
        {
            links[1].point = StapleApex;
            const float reach = std::lerp(pitch, .01275f, ease);
            Reach(links[0], StapleApex - Forward * (.02225f * ease), reach);
            Reach(links[2], StapleApex + Forward * (.02225f * ease), reach);
            for (int i = 3; i < Count(); ++i) Reach(links[i], links[2].point, (i - 2) * pitch + .002f);
        }

        static void StationaryContacts(Particle& body, float radius, float floor)
        {
            auto p = body.point;
            if (p.y < floor) body.Push(Up, floor - p.y, FloorMu);
            p = body.point;
            if (p.z > CasingZ1)
            {
                const bool plate = std::abs(p.y - StapleAnchor.y) < .0635f + radius
                    && std::abs(p.z - StapleAnchor.z) < .038f + radius;
                const float face = plate ? .086f : .08f;
                if (p.x < face + radius) body.Push(Right, face + radius - p.x, WallMu);
            }
            p = body.point;
            if (p.x < CasingX + radius && p.z > CasingZ0 - radius && p.z < CasingZ1 + radius && p.x > -.2f)
            {
                const float dx = CasingX + radius - p.x, dz0 = p.z - (CasingZ0 - radius), dz1 = CasingZ1 + radius - p.z;
                if (dx <= dz0 && dx <= dz1) body.Push(Right, dx, WallMu);
                else if (dz0 < dz1) body.Push(-Forward, dz0, WallMu);
                else body.Push(Forward, dz1, WallMu);
            }
        }

        static float LatchContact(Vector& q, Vector& normal, float radius, bool link)
        {
            if (!(q.x < LatchX1 + radius && q.x > LeafX && q.y > LatchY0 - radius && q.y < LatchY1 + radius
                && q.z > LatchZ0 - radius && q.z < LatchZ1 + radius)) return 0.f;
            const float dx = LatchX1 + radius - q.x, dy0 = q.y - (LatchY0 - radius), dy1 = LatchY1 + radius - q.y;
            const float dz0 = q.z - (LatchZ0 - radius), dz1 = LatchZ1 + radius - q.z;
            const float depth = link ? std::min({dx, dy0, dy1, dz0, dz1}) : std::min({dx, dy0, dz0, dz1});
            if (depth == dx) normal = Right;
            else if (link && depth == dy1) normal = Up;
            else if (depth == dy0) normal = -Up;
            else if (depth == dz1) normal = Forward;
            else normal = -Forward;
            q = q + normal * depth;
            return depth;
        }

        void Collide(Particle& body, bool link)
        {
            const float radius = link ? LinkRadius : LockRadius;
            StationaryContacts(body, radius, link ? FloorLinkHeight : radius);
            Vector q = fallMath::InversePoint(leafStep, body.point);
            Vector normal{};
            float depth = 0.f;
            float friction = WallMu;

            if (q.z > 0.f && q.z < LeafZ1 && q.y > 0.f && q.y < LeafY1 && q.x < LeafX + radius && q.x > -LeafX)
            {
                depth = LeafX + radius - q.x;
                q.x = LeafX + radius;
                normal = Right;
                if (!link) body.Contact(Rotate(leafStep.rotation, normal), depth, friction);
            }
            const float latch = LatchContact(q, normal, radius, link);
            if (link)
            {
                depth += latch;
                constexpr float contact = .029f;
                const Vector radial = q - Vector{BarLatch.x, BarLatch.y, std::clamp(q.z, .25f, BarLatch.z)};
                const float distance = Length(radial);
                if (body.ghost)
                {
                    if (distance > contact + .004f && clock > Slip + CheatSeconds) body.ghost = false;
                }
                else if (distance < contact && distance > 1.e-6f)
                {
                    normal = radial * (1.f / distance);
                    q = q + normal * (contact - distance);
                    depth += contact - distance;
                    friction = BarMu;
                }
                if (depth > 0.f) body.Contact(Rotate(leafStep.rotation, normal), depth, friction);
            }
            else if (latch > 0.f) body.Contact(Rotate(leafStep.rotation, normal), latch, friction);
            if (depth > 0.f || latch > 0.f) body.point = leafStep.Point(q);
        }

        static void Friction(Particle& body, float kinetic, float statik)
        {
            if (body.depth <= 0.f) return;
            const Vector tangent = Project(body.point - body.start, body.normal);
            const float distance = Length(tangent);
            if (distance <= 1.e-9f) return;
            const float fraction = distance < statik * body.depth ? 1.f : std::min(1.f, kinetic * body.depth / distance);
            body.point = body.point - tangent * fraction;
        }

        void Bounce()
        {
            if (lock.depth <= 0.f) return;
            const float incoming = Dot(lockVelocity, lock.normal);
            if (incoming >= -.05f) return;
            const Vector lateral = Project((lock.point - lock.previous) * (1.f / Step), lock.normal);
            lock.previous = lock.point - (lateral + lock.normal * (-incoming * .2f)) * Step;
            if (!jammed && -incoming > .2f && clock - lastTap > .12f)
            {
                lastTap = clock;
                Emit(FallCue::PadlockTap, lock.point, clock);
            }
        }

        void TriggerContacts(float time, float cut, float sigmaBefore)
        {
            const float velocity = (sigmaBefore - sigma) * pitch / Step;
            if (!sawHaul && velocity > .12f && time > Slip + CheatSeconds)
            {
                sawHaul = true;
                Emit(FallCue::HaulThroughStaple, StapleApex, time);
            }
            if (!jammed && sigma <= 1.f + 1.e-3f && time > Slip + CheatSeconds)
            {
                jammed = true;
                jam = time;
                jamCut = cut;
                sigma = 1.f;
                links[1].inverseMass = 0.f;
                links[1].point = links[1].previous = StapleApex;
                lock.previous = Lerp(lock.previous, lock.point, .7f);
                for (int i = 0; i < 4 && i < Count(); ++i)
                    links[i].previous = Lerp(links[i].previous, links[i].point, .7f);
                Emit(FallCue::PadlockKnock, StapleApex, time);
                Emit(FallCue::ChainSway, StapleApex, time);
            }
            if (!sawFloor)
            {
                for (const auto& link : links)
                    if (link.point.y <= FloorLinkHeight + 1.e-4f)
                    {
                        sawFloor = true;
                        Emit(FallCue::ChainFloor, link.point, time);
                        break;
                    }
            }
            if (jammed && clinks < 6 && time - lastClink > .2f)
            {
                for (int i = 2; i < Count(); ++i)
                {
                    const auto& link = links[i];
                    if (link.depth <= 0.f || link.friction != WallMu || Length(link.before - link.previous) / Step < .3f) continue;
                    lastClink = time;
                    ++clinks;
                    Emit(FallCue::ChainClink, link.point, time);
                    break;
                }
            }
        }

        void TrySleep(float time, float cut)
        {
            if (sleep >= 0.f || (!jammed && time < Slip + LongestFall)) return;
            constexpr float limit = .004f * Step;
            const auto quiet = [](const Particle& body)
            {
                const Vector delta = body.point - body.start;
                return Dot(delta, delta) < limit * limit;
            };
            still = quiet(lock) && std::all_of(links.begin(), links.end(), quiet) ? still + Step : 0.f;
            if (still < .25f && time < Slip + LongestFall) return;
            sleep = time;
            sleepCut = cut;
            for (auto& link : links) link.asleep = link.point;
        }

        void Emit(FallCue cue, Vector point, float time)
        {
            if (eventCount < events.size()) events[eventCount++] = {cue, point, time};
        }
    };
}
