#pragma once

#include "FrontRoomsPhoneTouch.hpp"
#include "FrontRoomsPlayerMovement.hpp"

#include <limits>

namespace frontrooms::migration::touchGameplay
{
    using phoneTouch::Point;
    using phoneTouch::Rect;

    enum class GyroMode { Off, WhileTouching, Always };
    enum class ScreenRotation { Natural, CounterClockwise, UpsideDown, Clockwise };

    // Unity Input System's CompensateDirection rotates the raw sensor vector into the current display axes.
    constexpr Point ScreenAngularVelocity(Point rate, ScreenRotation rotation)
    {
        switch (rotation)
        {
            case ScreenRotation::CounterClockwise: return {-rate.y, rate.x};
            case ScreenRotation::Clockwise: return {rate.y, -rate.x};
            case ScreenRotation::UpsideDown: return {-rate.x, -rate.y};
            default: return rate;
        }
    }

    constexpr bool AppliesGyro(GyroMode mode, bool playing, bool lookHeld, bool useHeld, bool moveHeld)
    {
        return playing && (mode == GyroMode::Always ||
            (mode == GyroMode::WhileTouching && (lookHeld || useHeld || moveHeld)));
    }

    constexpr Point GyroLookDegrees(Point screenRate, float realDeltaSeconds, bool invertPitch)
    {
        constexpr float DegreesPerRadian = 57.29577951308232f;
        const float scale = DegreesPerRadian * realDeltaSeconds;
        return {-screenRate.y * scale, (invertPitch ? -screenRate.x : screenRate.x) * scale};
    }

    inline float LengthSquared(Point p) { return p.x * p.x + p.y * p.y; }

    inline Point ToTouchPoints(Point topLeftPixels, float pixelHeight, float pointScale)
    {
        const float density = std::max(.01f, pointScale);
        return {topLeftPixels.x / density, (pixelHeight - topLeftPixels.y) / density};
    }

    inline float LayoutScale(float percent, bool tablet)
    {
        return std::clamp(percent / 100.f, .8f, 1.4f) * (tablet ? 1.4f : 1.f);
    }

    struct DisplayShape
    {
        Point frame;
        Rect safe;
        std::array<float, 4> corners{}; // Bottom left, bottom right, top left, top right.
        std::span<const Rect> cutouts;
    };

    // FrontRoomsHandheld.ClearCircle. The caller supplies the occluding elements and the bleed safe area.
    inline Point ClearCircle(const DisplayShape& shape, Point centre, float radius,
        float cutoutGap = 12.f, float cornerGap = 4.f)
    {
        const float reach = radius + cornerGap;
        for (std::size_t i = 0; i < shape.corners.size(); ++i)
        {
            const float round = shape.corners[i];
            if (round <= reach) continue;
            const bool left = i == 0 || i == 2, bottom = i < 2;
            const Point corner{left ? round : shape.frame.x - round, bottom ? round : shape.frame.y - round};
            const bool inZone = (left ? centre.x < corner.x : centre.x > corner.x) &&
                (bottom ? centre.y < corner.y : centre.y > corner.y);
            const float room = round - reach;
            const Point offset = centre - corner;
            if (inZone && LengthSquared(offset) > room * room)
            {
                const float length = offset.Magnitude();
                centre = {corner.x + offset.x / length * room, corner.y + offset.y / length * room};
            }
        }

        for (const auto& cutout : shape.cutouts)
        {
            const float grow = radius + cutoutGap;
            const Rect keep{cutout.left - grow, cutout.bottom - grow,
                (cutout.left - grow) + ((cutout.right - cutout.left) + grow * 2.f),
                (cutout.bottom - grow) + ((cutout.top - cutout.bottom) + grow * 2.f)};
            if (!keep.Contains(centre)) continue;
            const std::array<Point, 4> candidates{{
                {keep.left, centre.y}, {keep.right, centre.y}, {centre.x, keep.bottom}, {centre.x, keep.top}}};
            Point best = centre;
            float bestDistance = std::numeric_limits<float>::max();
            for (const auto candidate : candidates)
            {
                if (candidate.x < radius || candidate.x > shape.frame.x - radius ||
                    candidate.y < radius || candidate.y > shape.frame.y - radius) continue;
                const float distance = LengthSquared(candidate - centre);
                if (distance < bestDistance)
                {
                    best = candidate;
                    bestDistance = distance;
                }
            }
            centre = best;
        }
        return centre;
    }

    inline bool InCircle(Point centre, float radius, Point p)
    {
        return LengthSquared(p - centre) <= radius * radius;
    }

    inline bool InSquare(Point centre, float size, Point p)
    {
        return std::abs(p.x - centre.x) <= size * .5f && std::abs(p.y - centre.y) <= size * .5f;
    }

    // FrontRoomsTouchLayout, in display points. Native clients supply the effective platform shape.
    class Layout
    {
    public:
        explicit Layout(DisplayShape shape, float scale = 1.f, float edgeGuard = 0.f, Rect raisedGlass = {})
            : Shape(shape), Scale(std::clamp(scale, .6f, 2.2f)), EdgeGuard(edgeGuard), RaisedGlass(raisedGlass),
              SafeLeft(std::max(0.f, shape.safe.left)), SafeRight(std::max(0.f, shape.frame.x - shape.safe.right)),
              SafeBottom(std::max(0.f, shape.safe.bottom)), SafeTop(std::max(0.f, shape.frame.y - shape.safe.top)) {}

        Point Frame() const { return Shape.frame; }
        float BottomInset() const { return SafeBottom; }
        float RightInset() const { return SafeRight; }
        float TopBandBottom() const { return Shape.frame.y - SafeTop - 64.f; }
        float StickRadius() const { return 60.f * Scale; }
        float StickDeadZone() const { return .12f * StickRadius(); }
        float SlowRadius() const { return 36.f * Scale; }
        float SlowHysteresis() const { return 2.f * Scale; }
        float RunLineRadius() const { return 84.f * Scale; }
        float RunThumbReach() const { return 88.f * Scale; }
        float ShotBackDepth() const { return .55f * StickRadius(); }
        float RunHitRadius() const { return std::max(22.f, 40.f * Scale); }
        float UseHitRadius() const { return std::max(22.f, 44.f * Scale); }
        static constexpr float PauseHitSize = 44.f;
        static constexpr float ButtonCancelSlop = 18.f;

        bool InMoveZone(Point p) const
        {
            return p.y < TopBandBottom() && p.y >= SafeBottom &&
                p.x >= EdgeGuard && p.x <= Shape.frame.x - EdgeGuard && p.x < Shape.frame.x * .5f;
        }

        bool InLookZone(Point p) const { return p.y < TopBandBottom() && p.x >= Shape.frame.x * .5f; }

        Point FloatingOrigin(Point p) const
        {
            return ClearCircle(Shape, KeepInsideSafe(p, StickRadius()), StickRadius());
        }

        Point StickRest() const { return ClearCircle(Shape, StickRestBase(), StickRadius()); }

        Point RunCentre() const
        {
            const auto base = StickRestBase();
            return ClearCircle(Shape, KeepInsideSafe({base.x, base.y + 104.f * Scale}, RunHitRadius()), RunHitRadius());
        }

        Point UseCentre() const
        {
            const float clearance = std::max(UseHitRadius(), 46.f * Scale);
            return ClearCircle(Shape, UseCentreBase(), clearance);
        }

        Point InspectBackCentre() const
        {
            const auto base = UseCentreBase();
            return ClearCircle(Shape, KeepInsideSafe({base.x + 28.f * Scale, SafeBottom + 44.f * Scale}, UseHitRadius()),
                UseHitRadius());
        }

        bool MeetsRaisedGlass(Point centre, float radius) const
        {
            if (!HasRaisedGlass()) return false;
            const auto keep = GrowGlass();
            const Point near{std::clamp(centre.x, keep.left, keep.right), std::clamp(centre.y, keep.bottom, keep.top)};
            return LengthSquared(near - centre) < radius * radius;
        }

        Point PauseCentre() const
        {
            constexpr float half = PauseHitSize * .5f;
            const Point base{Shape.frame.x - 28.f, ClampCentre(Shape.frame.y - SafeTop - 34.f,
                SafeBottom + half, Shape.frame.y - SafeTop - half)};
            const auto drawn = ClearCircle(Shape, base, half, 12.f, 16.f);
            if (!HasRaisedGlass()) return drawn;
            const auto keep = GrowGlass();
            if (!PauseMeets(drawn, keep)) return drawn;
            const float round = Shape.corners[3];
            const float y = round > half + 16.f ? std::min(base.y, Shape.frame.y - round) : base.y;
            const float x = std::max(base.x, keep.right + half);
            if (x + half <= Shape.frame.x + 6.f && !PauseMeets({x, y}, keep)) return {x, y};
            return {base.x, keep.top + half};
        }

    private:
        DisplayShape Shape;
        float Scale, EdgeGuard;
        Rect RaisedGlass;
        float SafeLeft, SafeRight, SafeBottom, SafeTop;

        static float ClampCentre(float value, float min, float max)
        {
            return min <= max ? std::clamp(value, min, max) : (min + max) * .5f;
        }

        Point KeepInsideSafe(Point p, float radius) const
        {
            return {ClampCentre(p.x, SafeLeft + radius, Shape.frame.x - SafeRight - radius),
                ClampCentre(p.y, SafeBottom + radius, Shape.frame.y - SafeTop - radius)};
        }

        Point StickRestBase() const
        {
            return KeepInsideSafe({SafeLeft + (28.f + StickRadius()), SafeBottom + 31.f + StickRadius()}, StickRadius());
        }

        Point UseCentreBase() const
        {
            const float inset = 28.f + 44.f * Scale;
            return KeepInsideSafe({Shape.frame.x - SafeRight - inset, SafeBottom + 75.f + 44.f * Scale},
                std::max(UseHitRadius(), 46.f * Scale));
        }

        bool HasRaisedGlass() const { return RaisedGlass.right > RaisedGlass.left && RaisedGlass.top > RaisedGlass.bottom; }
        Rect GrowGlass() const { return {RaisedGlass.left - 8.f, RaisedGlass.bottom - 8.f,
            RaisedGlass.right + 8.f, RaisedGlass.top + 8.f}; }

        static bool PauseMeets(Point centre, Rect keep)
        {
            constexpr float half = PauseHitSize * .5f;
            const float width = std::min(centre.x + half, keep.right) - std::max(centre.x - half, keep.left);
            const float height = std::min(centre.y + half, keep.top) - std::max(centre.y - half, keep.bottom);
            return width > .001f && height > .001f;
        }
    };

    struct StickFrame
    {
        Point move, thumb, origin;
        PlayerGait gait = PlayerGait::Still;
        float runReach = 0.f;
        bool sprintHeld = false, shotBack = false, windedRunPress = false, running = false;
    };

    // FrontRoomsTouchControls.UpdateStick. Read sprint before movement because it can lower the phone in the same frame.
    class Stick
    {
    public:
        void SetWinded(bool value)
        {
            if (Winded == value) return;
            Winded = value;
            if (Winded) Running = false;
        }

        void SetRunByStick(bool value)
        {
            if (RunByStick == value) return;
            RunByStick = value;
            Running = false;
        }

        void Begin(const Layout& layout, Point position, bool floating, bool inspect)
        {
            Captured = true;
            Origin = floating || inspect ? layout.FloatingOrigin(position) : layout.StickRest();
            Position = position;
            ShotBackArmed = false;
        }

        Point ContactOrigin() const { return Origin; }

        void Move(Point position) { Position = position; }

        void End()
        {
            Captured = false;
            ShotBackArmed = false;
            Running = false;
        }

        void Cancel()
        {
            End();
            Gait = PlayerGait::Still;
            LineSpent = WindedPastLine = false;
            RunBegan = WindedRunFrame = -1;
        }

        void RunButtonReleased(std::int64_t frame, bool phoneRaised)
        {
            if (RunByStick) return;
            if (!Winded) SetRunning(!Running, frame);
            else if (phoneRaised) WindedRunFrame = frame;
        }

        StickFrame Update(const Layout& layout, std::int64_t frame, bool phoneRaised, bool floating, bool inspect)
        {
            if (phoneRaised && Running && RunBegan != frame)
            {
                Running = false;
                LineSpent = true;
            }
            if (!phoneRaised) LineSpent = false;
            if (!Winded) WindedPastLine = false;

            StickFrame out;
            if (!Captured)
            {
                LineSpent = WindedPastLine = false;
                if (!floating) Origin = layout.StickRest();
                Gait = PlayerGait::Still;
                out.thumb = Origin;
                return Finish(out, frame);
            }

            const auto offset = Position - Origin;
            out.thumb = Origin;
            if (inspect)
            {
                out.shotBack = BackPressed(offset, layout);
                Gait = PlayerGait::Still;
                return Finish(out, frame);
            }

            constexpr float radiansToDegrees = 57.29578f;
            const float radius = layout.StickRadius(), magnitude = offset.Magnitude();
            const bool ahead = magnitude > .001f &&
                std::acos(std::clamp(offset.y / magnitude, -1.f, 1.f)) * radiansToDegrees <= 70.f;
            const bool insideOrBack = magnitude < radius || offset.y < 0.f;
            if (insideOrBack) LineSpent = WindedPastLine = false;
            const bool canRun = RunByStick && !Winded && !LineSpent;
            if (RunByStick && Winded && !LineSpent && !Running && !WindedPastLine &&
                ahead && magnitude >= layout.RunLineRadius())
            {
                WindedPastLine = true;
                if (phoneRaised) WindedRunFrame = frame;
            }
            if (canRun)
            {
                if (!Running && ahead && magnitude >= layout.RunLineRadius()) SetRunning(true, frame);
                else if (Running && insideOrBack) Running = false;
            }
            else if (!RunByStick && Running && offset.y <= 0.f && magnitude > layout.StickDeadZone())
                Running = false;

            out.runReach = Running ? 1.f : canRun && ahead ?
                std::clamp((magnitude - radius) / std::max(1.f, layout.RunLineRadius() - radius), 0.f, 1.f) : 0.f;
            out.shotBack = BackPressed(offset, layout);
            if (magnitude <= layout.StickDeadZone()) Gait = PlayerGait::Still;
            else if (Running) Gait = PlayerGait::Run;
            else
            {
                const bool wasWalking = Gait == PlayerGait::Walk || Gait == PlayerGait::Run;
                const float edge = layout.SlowRadius() + (wasWalking ? -layout.SlowHysteresis() : layout.SlowHysteresis());
                Gait = magnitude >= edge ? PlayerGait::Walk : PlayerGait::Slow;
            }
            if (phoneRaised && !Running && WindedRunFrame != frame && Gait != PlayerGait::Still) Gait = PlayerGait::Slow;
            if (Gait != PlayerGait::Still)
            {
                const float speed = Gait == PlayerGait::Slow ? .45f : 1.f;
                out.move = {offset.x / magnitude * speed, offset.y / magnitude * speed};
            }

            const float reach = canRun && (ahead || Running) ? layout.RunThumbReach() : radius;
            const Point thumb = LengthSquared(offset) > reach * reach ?
                Point{offset.x / magnitude * reach, offset.y / magnitude * reach} : offset;
            out.thumb = {Origin.x + thumb.x, Origin.y + thumb.y};
            return Finish(out, frame);
        }

    private:
        Point Origin, Position;
        PlayerGait Gait = PlayerGait::Still;
        std::int64_t RunBegan = -1, WindedRunFrame = -1;
        bool Captured = false, Running = false, Winded = false, RunByStick = true;
        bool LineSpent = false, WindedPastLine = false, ShotBackArmed = false;

        void SetRunning(bool value, std::int64_t frame)
        {
            if (Running == value) return;
            Running = value;
            if (value) RunBegan = frame;
        }

        bool BackPressed(Point offset, const Layout& layout)
        {
            const bool back = offset.y < -layout.ShotBackDepth();
            const bool pressed = back && !ShotBackArmed;
            ShotBackArmed = back;
            return pressed;
        }

        StickFrame Finish(StickFrame out, std::int64_t frame) const
        {
            out.gait = Gait;
            out.origin = Origin;
            out.running = Running;
            out.windedRunPress = WindedRunFrame == frame;
            out.sprintHeld = (Running && !Winded) || out.windedRunPress;
            return out;
        }
    };

    inline Point LookDegrees(Point delta, float speedPercent, bool inverted)
    {
        const float rate = .20f * speedPercent / 100.f;
        return {delta.x * rate, delta.y * rate * (inverted ? -1.f : 1.f)};
    }

    inline bool IsLookTap(Point start, Point end, float seconds, bool moved, bool cancelled)
    {
        return !cancelled && seconds <= .22f && !moved && LengthSquared(end - start) <= 8.f * 8.f;
    }

    // A USE finger is live as soon as it presses. Crossing the slop starts the look on the following move.
    class UseHold
    {
    public:
        bool Begin(Point p, bool allowsPress)
        {
            if (Held || !allowsPress) return false;
            Start = Last = p;
            Held = true;
            Dragging = false;
            return true;
        }

        Point Move(Point p, float speedPercent, bool inverted)
        {
            if (!Held) return {};
            const auto delta = p - Last;
            Last = p;
            if (Dragging) return LookDegrees(delta, speedPercent, inverted);
            if (LengthSquared(p - Start) > 12.f * 12.f) Dragging = true;
            return {};
        }

        bool End()
        {
            if (!Held) return false;
            Held = false;
            return true;
        }

        bool PromptChanged(bool allowsPress) { return !allowsPress && End(); }
        bool IsHeld() const { return Held; }

    private:
        Point Start, Last;
        bool Held = false, Dragging = false;
    };
}
