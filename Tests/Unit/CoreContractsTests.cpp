#include "Core/R8CoordinateAdapters.h"
#include "Core/R8RideClock.h"
#include "Core/RideEvent.h"
#include "Core/RideInputCommand.h"

#include <cmath>
#include <iostream>

namespace
{

int failures = 0;

void Expect(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

bool Near(double lhs, double rhs, double tolerance = 1.0e-12)
{
    return std::abs(lhs - rhs) <= tolerance;
}

void TestUnitsAndCoordinates()
{
    using namespace R8::Core;

    const auto ue_position = ToUnreal(PositionM{{1.0, 2.0, 3.0}});
    Expect(Near(ue_position.x, 100.0), "one SI meter maps to 100 UE centimeters");
    Expect(Near(ue_position.y, -200.0), "SI left maps to negative UE right");
    Expect(Near(ue_position.z, 300.0), "up remains positive during conversion");

    const auto round_trip = FromUnrealPosition(ue_position);
    Expect(round_trip.value == Vector3{1.0, 2.0, 3.0}, "position conversion round trips");

    const auto ue_force = ToUnreal(ForceN{{1.0, 2.0, 3.0}});
    Expect(Near(ue_force.x, 100.0) && Near(ue_force.y, -200.0) && Near(ue_force.z, 300.0),
        "SI force maps to UE kilogram-centimeter units with polar-vector signs");
    Expect(FromUnrealForce(ue_force).value == Vector3{1.0, 2.0, 3.0},
        "force conversion round trips");

    const auto ue_torque = ToUnreal(TorqueNm{{1.0, 2.0, 3.0}});
    Expect(Near(ue_torque.x, -10000.0) && Near(ue_torque.y, 20000.0) && Near(ue_torque.z, -30000.0),
        "SI torque maps to UE kilogram-centimeter-squared units with axial-vector signs");
    Expect(FromUnrealTorque(ue_torque).value == Vector3{1.0, 2.0, 3.0},
        "torque conversion round trips");

    const Quaternion orientation{0.1, 0.2, 0.3, 0.9};
    Expect(FromUnreal(ToUnreal(orientation)) == orientation, "quaternion conversion round trips");
}

void TestClock()
{
    using namespace R8::Core;

    R8RideClock clock;
    Expect(clock.QualificationTick() == 960, "120 Hz clock qualifies at tick 960");
    Expect(clock.QualificationTime().tick == 960 && clock.QualificationTime().sub_tick_fraction == 0,
        "exact eight-second threshold has no sub-tick remainder");
    Expect(clock.QualificationIsTickExact(), "eight seconds is exact at 120 Hz");
    clock.Advance(959);
    Expect(!clock.HasReachedQualification(), "tick 959 has not qualified");
    clock.Advance();
    Expect(clock.HasReachedQualification(), "tick 960 has qualified");
    Expect(Near(clock.TimeSeconds(), 8.0), "tick 960 reports exactly eight seconds");

    R8RideClock inexact({3, 10, 8});
    Expect(inexact.QualificationTick() == 27, "inexact threshold rounds toward the first tick at or after eight seconds");
    Expect(!inexact.QualificationIsTickExact(), "3/10 second steps cannot represent eight seconds exactly");
    Expect(inexact.QualificationTime().tick == 26 && inexact.QualificationTime().sub_tick_fraction != 0,
        "inexact threshold retains its theoretical sub-tick time");
    Expect(RideEventTime{26, 0} < inexact.QualificationTime()
            && inexact.QualificationTime() < RideEventTime{27, 0},
        "exact threshold can be ordered directly against measured event times");
    Expect(inexact.TimeSecondsAt(26) < 8.0 && inexact.TimeSecondsAt(27) > 8.0,
        "inexact threshold brackets eight seconds");
}

void TestCommandsAndEventOrder()
{
    using namespace R8::Core;

    RideInputCommand command{};
    command.pelvis_lateral = 2.0F;
    command.torso_twist = -2.0F;
    command.leg_squeeze = -1.0F;
    command.grip_request = 3.0F;
    const auto clamped = command.Clamped();
    Expect(clamped.pelvis_lateral == 1.0F && clamped.torso_twist == -1.0F,
        "signed commands clamp to [-1, 1]");
    Expect(clamped.leg_squeeze == 0.0F && clamped.grip_request == 1.0F,
        "unsigned commands clamp to [0, 1]");

    RideEvent early{};
    early.event_id = 9;
    early.time = {100, 20};
    early.sub_tick_order = 2;
    RideEvent late = early;
    late.event_id = 1;
    late.sub_tick_order = 3;
    Expect(EventOccursBefore(early, late), "sub-tick order breaks equal-time ties");

    RideEvent final_tie = early;
    final_tie.event_id = 10;
    Expect(EventOccursBefore(early, final_tie), "event ID provides a total deterministic tie break");
}

} // namespace

int main()
{
    TestUnitsAndCoordinates();
    TestClock();
    TestCommandsAndEventOrder();

    if (failures == 0)
    {
        std::cout << "CoreContractsTests: all checks passed\n";
    }
    return failures == 0 ? 0 : 1;
}
