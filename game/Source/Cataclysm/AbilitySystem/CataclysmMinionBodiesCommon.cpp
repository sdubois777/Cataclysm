// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodyRows.h"

// `tools/import_machines.py` makes these files. Places and turns are the models' own (`hand_devices/device_parts.json`).
#define CATACLYSM_DEVICE(Name) TEXT("/Game/Models/Devices/SM_Device_" Name ".SM_Device_" Name)

TConstArrayView<FCataclysmMinionBody> CataclysmMinionBodyRows::Common()
{
	using EJob = ECataclysmBodyPartJob;
	using EOpens = ECataclysmBodyPartOpens;
	using ESetOff = ECataclysmBodyPartSetOff;

	// THE JAWS STAND SHUT UNTIL THE TRAP IS ARMED, and fall open then.
	static const FCataclysmBodyPart IronJaw[] = {
		{.Mesh = CATACLYSM_DEVICE("IronJaw_frame"), .ClosedSize = 0.4f, .Lasts = 0.12f},
		{.Mesh = CATACLYSM_DEVICE("IronJaw_plate"), .OpenAt = FVector(0.0f, 0.0f, 3.0f), .ClosedSize = 0.4f, .Lasts = 0.12f,
		 .bLightOfTheSkill = true},
		{.Mesh = CATACLYSM_DEVICE("IronJaw_jaw_left"), .OpenAt = FVector(0.0f, 0.0f, 4.0f), .OpenTurned = FRotator(0.0f, 0.0f, 6.0f),
		 .ClosedTurned = FRotator(0.0f, 0.0f, 78.0f), .Lasts = 0.3f, .Opens = EOpens::AsArmed, .SetOff = ESetOff::Closes},
		{.Mesh = CATACLYSM_DEVICE("IronJaw_jaw_right"), .OpenAt = FVector(0.0f, 0.0f, 4.0f), .OpenTurned = FRotator(0.0f, 0.0f, -6.0f),
		 .ClosedTurned = FRotator(0.0f, 0.0f, -78.0f), .Lasts = 0.3f, .Opens = EOpens::AsArmed, .SetOff = ESetOff::Closes},
	};
	static const FCataclysmBodyPart LanternStaff[] = {
		{.Mesh = CATACLYSM_DEVICE("LanternStaff_staff"), .ClosedMoved = FVector(0.0f, 0.0f, -130.0f), .Lasts = 0.25f},
		{.Mesh = CATACLYSM_DEVICE("LanternStaff_cage"), .OpenAt = FVector(38.0f, 0.0f, 128.0f), .ClosedMoved = FVector(0.0f, 0.0f, -130.0f),
		 .Lasts = 0.25f, .Job = EJob::Head, .bLightOfTheSkill = true},
	};
	static const FCataclysmMinionBody Rows[] = {
		{.TypeName = TEXT("SkillTrap"), .Parts = IronJaw},
		{.TypeName = TEXT("SkillGadget"), .Parts = LanternStaff, .SwingsToPitch = 42.0f},
	};
	return Rows;
}

#undef CATACLYSM_DEVICE
