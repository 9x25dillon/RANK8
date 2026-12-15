// RANK//8 — Telemetry capture and CSV export subsystem

#include "Replay/R8TelemetrySubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RANK8.h"

void UR8TelemetrySubsystem::BeginCapture(const FString& InRideId)
{
	RideId = InRideId.IsEmpty() ? TEXT("local-dev") : InRideId;
	Samples.Reset();
	Samples.Reserve(FMath::Clamp(MaxSamples, 1, 7200));
}

void UR8TelemetrySubsystem::RecordSample(const FR8TelemetrySample& Sample)
{
	if (Samples.Num() >= MaxSamples)
	{
		return;
	}

	Samples.Add(Sample);
}

bool UR8TelemetrySubsystem::ExportCsv(FString& OutFilePath) const
{
	const FString SafeId = FPaths::MakeValidFileName(RideId);
	const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Telemetry"));
	OutFilePath = FPaths::Combine(Directory, SafeId + TEXT(".csv"));

	FString Csv;
	Csv.Reserve(Samples.Num() * 144 + 200);
	Csv += TEXT("tick,sim_time_s,pelvis_lateral,pelvis_fore_aft,torso_twist,torso_extension,leg_squeeze,grip_request,bull_height_m,rider_lean_rad,rider_pitch_rad,rider_twist_rad,rider_free_arm_rad,grip_load_n,grip_capacity_n,hoof_contacts,bull_action,hand_attached\n");

	for (const FR8TelemetrySample& S : Samples)
	{
		Csv += FString::Printf(
			TEXT("%lld,%.6f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.6f,%.6f,%.6f,%.6f,%.6f,%.2f,%.2f,%d,%s,%d\n"),
			S.Tick,
			S.SimTimeSeconds,
			S.PelvisLateral,
			S.PelvisForeAft,
			S.TorsoTwist,
			S.TorsoExtension,
			S.LegSqueeze,
			S.GripRequest,
			S.BullHeightMeters,
			S.RiderLeanRad,
			S.RiderPitchRad,
			S.RiderTwistRad,
			S.RiderFreeArmRad,
			S.GripLoadN,
			S.GripCapacityN,
			S.HoofContactCount,
			*S.BullAction,
			S.bHandAttached ? 1 : 0);
	}

	const bool bSaved = FFileHelper::SaveStringToFile(Csv, *OutFilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	if (bSaved)
	{
		UE_LOG(LogRANK8, Log, TEXT("Telemetry exported %d samples to %s"), Samples.Num(), *OutFilePath);
	}
	else
	{
		UE_LOG(LogRANK8, Warning, TEXT("Telemetry export failed for %s"), *OutFilePath);
	}

	return bSaved;
}

void UR8TelemetrySubsystem::ClearCapture()
{
	Samples.Reset();
}
