// Copyright Stephen Dubois. All Rights Reserved.

#include "Player/CataclysmGameUserSettings.h"
#include "Interface/CataclysmHudScale.h"
#include "Engine/Engine.h"

TFunction<void()> UCataclysmGameUserSettings::SaveHookForTests;

TConstArrayView<int32> UCataclysmGameUserSettings::InterfaceSizeSteps()
{
	static const int32 Steps[] = {80, 90, 100, 115, 130, 150};
	return Steps;
}

UCataclysmGameUserSettings* UCataclysmGameUserSettings::Get()
{
	return GEngine ? Cast<UCataclysmGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

int32 UCataclysmGameUserSettings::SetInterfaceSizePercent(const int32 Percent)
{
	// THE NEAREST STEP, so a hand-edited or out-of-date figure in the file still lands on one the row can show.
	const TConstArrayView<int32> Steps = InterfaceSizeSteps();
	int32 Nearest = Steps[0];
	for (const int32 Step : Steps)
	{
		if (FMath::Abs(Step - Percent) < FMath::Abs(Nearest - Percent))
		{
			Nearest = Step;
		}
	}
	InterfaceSizePercent = Nearest;
	return InterfaceSizePercent;
}

int32 UCataclysmGameUserSettings::StepInterfaceSize(const int32 Direction)
{
	const TConstArrayView<int32> Steps = InterfaceSizeSteps();
	const int32 At = Steps.IndexOfByKey(SetInterfaceSizePercent(InterfaceSizePercent));
	const int32 To = FMath::Clamp(At + FMath::Sign(Direction), 0, Steps.Num() - 1);
	InterfaceSizePercent = Steps[To];
	return InterfaceSizePercent;
}

void UCataclysmGameUserSettings::ApplyInterfaceSize() const
{
	UCataclysmHudScale::SetPlayerScale(static_cast<float>(InterfaceSizePercent) / 100.0f);
}

int32 UCataclysmGameUserSettings::GetVolumePercent(const ECataclysmVolume Volume) const
{
	const int32 Percent = Volume == ECataclysmVolume::Master ? MasterVolumePercent
		: Volume == ECataclysmVolume::Combat				 ? CombatVolumePercent
															 : VoicesVolumePercent;
	return FMath::Clamp(Percent, 0, 100);
}

int32 UCataclysmGameUserSettings::StepVolume(const ECataclysmVolume Volume, const int32 Direction)
{
	int32& Percent = Volume == ECataclysmVolume::Master ? MasterVolumePercent
		: Volume == ECataclysmVolume::Combat			? CombatVolumePercent
														: VoicesVolumePercent;
	Percent = FMath::Clamp(GetVolumePercent(Volume) + 10 * FMath::Sign(Direction), 0, 100);
	return Percent;
}

void UCataclysmGameUserSettings::SaveInterfaceSize()
{
	if (SaveHookForTests)
	{
		SaveHookForTests();
		return;
	}
	SaveSettings();
}

void UCataclysmGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	InterfaceSizePercent = DefaultInterfaceSizePercent;
	MasterVolumePercent = 100;
	CombatVolumePercent = 100;
	VoicesVolumePercent = 100;
}
