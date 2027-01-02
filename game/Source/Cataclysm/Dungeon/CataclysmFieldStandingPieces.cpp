// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldStandingPieces.h"

#include "Dungeon/CataclysmCommandersField.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Math/RandomStream.h"

namespace CataclysmFieldStandingPieces
{
	using EKind = ECataclysmFieldPieceKind;
	using ECell = ECataclysmFieldCell;

	constexpr double CellCm = 400.0;
	constexpr int32 PiecesSalt = 5281;

	/** Behind a trench's middle: where the crest of its bank lies. */
	constexpr double CrestBehindTheMiddleCm = 122.0;

	bool IsNamed(const FCataclysmFieldPieceRow& Row, const TCHAR* Name)
	{
		return FCString::Stricmp(Row.Name, Name) == 0;
	}

	struct FSetter
	{
		const FCataclysmFloorPlan& Plan;
		FCataclysmFieldStanding& Made;
		FRandomStream Luck;
		const TConstArrayView<FCataclysmFieldPieceRow> Rows = CataclysmFieldPieces::All();

		FSetter(const FCataclysmFloorPlan& InPlan, FCataclysmFieldStanding& InMade)
			: Plan(InPlan), Made(InMade), Luck(FCataclysmFloorGenerator::SeedForFloor(InPlan.Seed, PiecesSalt))
		{
		}

		/** A place counted in cells from the grid's corner. */
		FVector At(double X, double Y) const { return FVector((X - 0.5 * Plan.Width) * CellCm, (Y - 0.5 * Plan.Height) * CellCm, 0.0); }

		ECell KindAt(const FIntPoint& Cell) const
		{
			const int32 Index = Plan.IndexOf(Cell);
			return Index == INDEX_NONE ? ECell::Plain : Plan.Field.Cells[Index];
		}

		/** Whether a group on the open mud is this piece already. */
		bool IsAGroup(int32 Row) const { return Made.Groups.ContainsByPredicate([Row](const FCataclysmFieldPlaced& One) { return One.Row == Row; }); }

		bool Chance(float Of) { return Luck.FRand() < Of; }

		/** One of the pieces of a kind that take just these cells. */
		int32 OneOf(EKind Kind, int32 Deep, int32 Across)
		{
			const TArray<const FCataclysmFieldPieceRow*> Found = CataclysmFieldPieces::Fitting(Kind, FIntPoint(Deep, Across));
			return Found.IsEmpty() ? INDEX_NONE : static_cast<int32>(Found[Luck.RandRange(0, Found.Num() - 1)] - &Rows[0]);
		}

		int32 Named(const TCHAR* Name) const
		{
			const FCataclysmFieldPieceRow* const Found = CataclysmFieldPieces::Find(Name);
			return Found ? static_cast<int32>(Found - &Rows[0]) : INDEX_NONE;
		}

		void Put(int32 Row, const FVector& Where, double Yaw, bool bOnABank = false, double Scale = 1.0)
		{
			if (Row != INDEX_NONE)
			{
				FCataclysmFieldStood One;
				One.Row = Row;
				One.Place = FTransform(FRotator(0.0, Yaw, 0.0), Where, FVector(Scale, Scale, Scale));
				One.bOnABank = bOnABank;
				Made.Pieces.Add(One);
			}
		}

		/** And what of it stops a body. */
		void PutSolid(int32 Row, const FVector& Where, double Yaw, ECell Kind)
		{
			if (Row == INDEX_NONE)
			{
				return;
			}
			Put(Row, Where, Yaw);
			const double Turned = FMath::DegreesToRadians(Yaw), Cos = FMath::Cos(Turned), Sin = FMath::Sin(Turned);
			for (const FCataclysmFieldPieceStop& Stop : Rows[Row].Stops)
			{
				FCataclysmFieldSolid Solid;
				Solid.Kind = Kind;
				Solid.Foot = FVector(Where.X + Stop.Middle.X * Cos - Stop.Middle.Y * Sin, Where.Y + Stop.Middle.X * Sin + Stop.Middle.Y * Cos, 0.0);
				// A ROW'S BLOCK IS NEVER LOWER THAN A WALL: whether a shot passes is for how high the piece is.
				Solid.Size = FVector(2.0 * Stop.Half.X, 2.0 * Stop.Half.Y, FMath::Min(static_cast<double>(Stop.HighCm), Rows[Row].High.Z < FCataclysmGroundSolid::ShotsPassBelowCm ? Rows[Row].High.Z : 1.0e4));
				Solid.YawDegrees = static_cast<float>(Yaw + Stop.YawDegrees);
				Solid.bOnWalkedGround = Kind == ECell::Mud;
				Made.Blocked.Add(Solid);
			}
		}

		/** A block that is no piece's own. */
		void Block(const FIntRect& Cells, ECell Kind, double High)
		{
			FCataclysmFieldSolid Solid;
			Solid.Kind = Kind;
			Solid.Foot = At(0.5 * (Cells.Min.X + Cells.Max.X), 0.5 * (Cells.Min.Y + Cells.Max.Y));
			Solid.Size = FVector(Cells.Width() * CellCm, Cells.Height() * CellCm, High);
			Made.Blocked.Add(Solid);
		}

		void LineTheTrenches()
		{
			for (const FCataclysmFieldTrench& Trench : Plan.Field.Trenches)
			{
				const double X = Trench.X + 0.5;
				const auto IsOpen = [&](int32 Y) { const ECell Kind = KindAt(FIntPoint(Trench.X, Y)); return Kind == ECell::Trench || Kind == ECell::Boards; };
				bool bWicker = Chance(0.4f);
				int32 Stretch = Luck.RandRange(2, 5), OnTheBank = Luck.RandRange(0, 2), Bare = 0;
				bool bStakes = Chance(0.3f);
				for (int32 Y = 1; Y + 1 < Plan.Height; ++Y)
				{
					if (!IsOpen(Y))
					{
						continue;
					}
					const FVector Middle = At(X, Y + 0.5);
					// BOARDS FOR A STRETCH and then wicker, and here and there a piece has slid.
					if (--Stretch < 0)
					{
						bWicker = !bWicker;
						Stretch = Luck.RandRange(2, 5);
					}
					const TCHAR* const Boards[3] = {TEXT("side_boards_1"), TEXT("side_boards_2"), TEXT("side_boards_3")};
					const TCHAR* const Wicker[2] = {TEXT("side_wicker_1"), TEXT("side_wicker_2")};
					Put(Named(Chance(0.10f) ? TEXT("side_slid") : bWicker ? Wicker[Luck.RandRange(0, 1)] : Boards[Luck.RandRange(0, 2)]), Middle, 0.0);
					if (Chance(0.85f))
					{
						Put(OneOf(EKind::TrenchFloor, 1, 1), Middle, 0.0);
					}
					const bool bTrench = KindAt(FIntPoint(Trench.X, Y)) == ECell::Trench;
					if (bTrench && KindAt(FIntPoint(Trench.X, Y - 1)) == ECell::Trench && Chance(0.45f))
					{
						Put(OneOf(EKind::TrenchStrut, 0, 0), At(X, Y + 0.1 * Luck.FRandRange(-1.0f, 1.0f)), 0.0);
					}
					if (!IsOpen(Y - 1))
					{
						Put(Named(TEXT("cheek_right")), At(X, Y), 0.0);
					}
					if (!IsOpen(Y + 1))
					{
						Put(Named(TEXT("cheek_left")), At(X, Y + 1.0), 0.0);
					}
					if (!bTrench)
					{
						continue;
					}
					// ON THE BANK, in stretches: three baskets to a cell, or stakes, and between two stretches nothing.
					if (Bare > 0)
					{
						--Bare;
						continue;
					}
					if (bStakes)
					{
						Put(OneOf(EKind::Stakes, 1, 1), Middle + FVector(CrestBehindTheMiddleCm - 20.0, 0.0, -4.0), Luck.FRandRange(-4.0f, 4.0f), true);
					}
					else
					{
						for (int32 Basket = -1; Basket <= 1; ++Basket)
						{
							Put(OneOf(EKind::Basket, 0, 0), Middle + FVector(CrestBehindTheMiddleCm + Luck.FRandRange(-6.0f, 6.0f), 89.0 * Basket, -5.0), Luck.FRandRange(0.0f, 360.0f), true);
						}
					}
					if (--OnTheBank < 0)
					{
						OnTheBank = Luck.RandRange(0, 2);
						Bare = Luck.RandRange(1, 3);
						bStakes = Chance(0.3f);
					}
				}
				for (const int32 Way : Trench.WaysOver())
				{
					const double Middle = Way + 0.5 * FCataclysmFieldMaker::WayWide;
					if (KindAt(FIntPoint(Trench.X, Way)) == ECell::Boards)
					{
						// THREE OF 270 FOR EIGHT METRES.
						for (int32 Bridge = -1; Bridge <= 1; ++Bridge)
						{
							Put(OneOf(EKind::Bridge, 1, 1), At(X, Middle) + FVector(0.0, 266.0 * Bridge, 0.0), 0.0);
						}
					}
					else if (!Plan.Field.HasSword() || Plan.Field.Sword.Min.X != Trench.X || Plan.Field.Sword.Min.Y != Way)
					{
						for (int32 Cell = 0; Cell < FCataclysmFieldMaker::WayWide; ++Cell)
						{
							Put(OneOf(EKind::FilledWay, 1, 1), At(X, Way + Cell + 0.5), Luck.FRandRange(-5.0f, 5.0f));
						}
					}
				}
			}
		}

		/** How near the way from the arrival to the stairs comes to where an engine stands. */
		double FromTheWay(const FCataclysmFieldPieceRow& Row, const FVector& Where) const
		{
			double Least = 1.0e9;
			for (const FIntPoint& Cell : Made.Way)
			{
				const FVector Here = At(Cell.X + 0.5, Cell.Y + 0.5);
				const double X = FMath::Max3(Where.X + Row.Low.X - Here.X, Here.X - Where.X - Row.High.X, 0.0), Y = FMath::Max3(Where.Y + Row.Low.Y - Here.Y, Here.Y - Where.Y - Row.High.Y, 0.0);
				Least = FMath::Min(Least, FMath::Sqrt(X * X + Y * Y));
			}
			return Least;
		}

		/** The bank of a pit that one walks into, from its outer foot to `Thick` inside: bodies stop at it, shots pass over it. */
		void BlockTheBank(const FVector& Middle, double Thick)
		{
			constexpr double Out = 0.5 * CellCm * FCataclysmFieldMaker::PitSide, Half = 0.5 * FCataclysmSiege::GapCm;
			const double In = Out - Thick;
			const auto Side = [&](double FromX, double ToX, double FromY, double ToY)
			{
				FCataclysmFieldSolid Solid;
				Solid.Kind = ECell::Pit;
				Solid.Foot = Middle + FVector(0.5 * (FromX + ToX), 0.5 * (FromY + ToY), 0.0);
				Solid.Size = FVector(ToX - FromX, ToY - FromY, 75.0);
				Solid.bOnWalkedGround = true;
				Made.Blocked.Add(Solid);
			};
			Side(In, Out, -Out, Out);
			Side(-Out, In, -Out, -In);
			Side(-Out, In, In, Out);
			Side(-Out, -In, -In, -Half);
			Side(-Out, -In, Half, In);
		}

		void SetTheEngines()
		{
			const bool bToBeDestroyed = Plan.Field.Siege == ECataclysmSiegePart::Weapons;
			// EACH KIND ONCE, in an order of this floor's own.
			TArray<FString> Names = {TEXT("bombard"), TEXT("catapult"), TEXT("ram"), TEXT("trebuchet")};
			for (int32 Left = Names.Num() - 1; Left > 0; --Left)
			{
				const int32 Other = Luck.RandRange(0, Left);
				const FString Kept = Names[Left];
				Names[Left] = Names[Other];
				Names[Other] = Kept;
			}
			if (bToBeDestroyed)
			{
				// WHAT WAR'S SIEGE HAS TO BE DESTROYED: no ram, and one of the three twice.
				const TArray<ECataclysmSiegeWeapon> Weapons = FCataclysmSiege::WeaponsFor(Plan.Seed);
				for (int32 Pit = 0; Pit < Names.Num(); ++Pit)
				{
					Names[Pit] = FCataclysmSiege::PieceName(Weapons[Pit]);
				}
			}
			const auto MiddleOf = [this](const FIntRect& Pit) { return At(0.5 * (Pit.Min.X + Pit.Max.X), 0.5 * (Pit.Min.Y + Pit.Max.Y)); };
			const int32 Pits = FMath::Min(Plan.Field.Pits.Num(), Names.Num());
			// THE TREBUCHET, whole or broken, only where the way keeps away from it.
			const FCataclysmFieldPieceRow& Tall = Rows[Named(TEXT("trebuchet"))];
			for (int32 Pit = 0; Pit < Pits; ++Pit)
			{
				if (Names[Pit] == TEXT("trebuchet") && FromTheWay(Tall, MiddleOf(Plan.Field.Pits[Pit])) < FCataclysmFieldStanding::TrebuchetFromTheWayCm)
				{
					int32 Better = INDEX_NONE;
					for (int32 Other = 0; Other < Pits; ++Other)
					{
						// NOT ONE WHERE A TREBUCHET STANDS ALREADY: the siege can have two.
						Better = Names[Other] != TEXT("trebuchet") && FromTheWay(Tall, MiddleOf(Plan.Field.Pits[Other])) >= FCataclysmFieldStanding::TrebuchetFromTheWayCm ? Other : Better;
					}
					if (Better == INDEX_NONE)
					{
						Names[Pit] = TEXT("bombard");
					}
					else
					{
						const FString Kept = Names[Better];
						Names[Better] = Names[Pit];
						Names[Pit] = Kept;
					}
				}
			}
			for (int32 Pit = 0; Pit < Pits && bToBeDestroyed; ++Pit)
			{
				const FVector Middle = MiddleOf(Plan.Field.Pits[Pit]);
				FCataclysmFieldWeapon& Weapon = Made.Weapons.AddDefaulted_GetRef();
				Weapon.Kind = Names[Pit] == TEXT("trebuchet") ? ECataclysmSiegeWeapon::Trebuchet : Names[Pit] == TEXT("catapult") ? ECataclysmSiegeWeapon::Catapult : ECataclysmSiegeWeapon::Bombard;
				const bool bTall = Weapon.Kind == ECataclysmSiegeWeapon::Trebuchet;
				Weapon.Where = Middle;
				Made.Engines.Add(Named(*Names[Pit]));
				// WHERE ONE SEES THE BANK BEGIN, a hand before its foot. `CataclysmFieldTraces` heaps it up as thick.
				BlockTheBank(Middle, FCataclysmFieldStanding::OpenBankThickCm(bTall) - 20.0);
				for (const double Across : {-341.0, -258.0, -175.0, 175.0, 258.0, 341.0})
				{
					Put(OneOf(EKind::Basket, 0, 0), Middle + FVector(600.0 - 0.48 * FCataclysmFieldStanding::OpenBankThickCm(bTall) + Luck.FRandRange(-6.0f, 6.0f), Across, -5.0), Luck.FRandRange(0.0f, 360.0f), true);
				}
			}
			for (int32 Pit = 0; Pit < Pits && !bToBeDestroyed; ++Pit)
			{
				const FIntRect& Cells = Plan.Field.Pits[Pit];
				const FVector Middle = MiddleOf(Cells);
				// NO TWO WRECKS ALIKE: one may lie on the open mud already.
				const bool bBroken = Chance(0.45f) && !IsAGroup(Named(*(Names[Pit] + TEXT("_broken")))), bTall = Names[Pit] == TEXT("trebuchet"), bRam = Names[Pit] == TEXT("ram");
				const int32 Row = Named(*(bBroken ? Names[Pit] + TEXT("_broken") : Names[Pit]));
				// THE BROKEN RAM'S TORN SIDE looks to the camera and to the sun, and the trebuchet has no room to be turned in.
				PutSolid(Row, Middle, bTall || (bBroken && bRam) ? 0.0 : Luck.FRandRange(-5.0f, 5.0f), ECell::Pit);
				Made.Engines.Add(Row);
				// THE BANK ROUND IT, over which a shot passes.
				Block(Cells, ECell::Pit, 75.0);
				const double Crest = bTall ? 535.0 : 488.0;
				for (const double Across : {-341.0, -258.0, -175.0, 175.0, 258.0, 341.0})
				{
					Put(OneOf(EKind::Basket, 0, 0), Middle + FVector(Crest + Luck.FRandRange(-6.0f, 6.0f), Across, -5.0), Luck.FRandRange(0.0f, 360.0f), true);
				}
				// A FIRE for the men, where the engine leaves room beside it, and a standard at every other one.
				const double Aside = bTall ? 330.0 : 285.0;
				constexpr double FireRound = 65.0, StandardRound = 125.0;
				if (Row != INDEX_NONE && Rows[Row].High.Y < Aside - FireRound)
				{
					Put(Named(TEXT("fire_basket")), Middle + FVector(-190.0, Aside, 0.0), Luck.FRandRange(0.0f, 360.0f));
				}
				if (Row != INDEX_NONE && Rows[Row].Low.Y > StandardRound - Aside && Pit % 2 == 0)
				{
					Put(Named(Chance(0.5f) ? TEXT("standard_1") : TEXT("standard_2")), Middle + FVector(150.0, -Aside, 0.0), Luck.FRandRange(-15.0f, 15.0f));
				}
			}
		}

		void PitchTheCamp()
		{
			const TArray<const FCataclysmFieldPieceRow*> Tents = CataclysmFieldPieces::Fitting(EKind::Tent, FIntPoint(2, 2));
			const int32 First = Luck.RandRange(0, 1);
			for (int32 Which = 0; Which < Plan.Field.Tents.Num() && !Tents.IsEmpty(); ++Which)
			{
				const FIntRect& Cells = Plan.Field.Tents[Which];
				// TWO TENTS, and the third plot has a train of carts or a kitchen.
				const int32 Row = Which < 2 ? static_cast<int32>(Tents[(First + Which) % Tents.Num()] - &Rows[0]) : Named(IsAGroup(Named(TEXT("large_train"))) ? TEXT("large_kitchen") : TEXT("large_train"));
				PutSolid(Row, At(0.5 * (Cells.Min.X + Cells.Max.X), 0.5 * (Cells.Min.Y + Cells.Max.Y)), 0.0, ECell::Tent);
			}
		}

		void DriveTheStakes()
		{
			for (int32 Index = 0; Index < Plan.Field.Cells.Num(); ++Index)
			{
				if (Plan.Field.Cells[Index] != ECell::Stakes)
				{
					continue;
				}
				const FIntPoint Cell = Plan.CellAt(Index);
				const FVector Middle = At(Cell.X + 0.5, Cell.Y + 0.5);
				// TWO ROWS over the depth of the bank they stand in.
				for (const double Deep : {-88.0, 52.0})
				{
					Put(OneOf(EKind::Stakes, 1, 1), Middle + FVector(Deep, Luck.FRandRange(-12.0f, 12.0f), -16.0), Luck.FRandRange(-4.0f, 4.0f), true);
				}
				Block(FIntRect(Cell, Cell + FIntPoint(1, 1)), ECell::Stakes, 94.0);
			}
		}

		/** Palisade along a line from one place to another, as many pieces as come nearest to one for every cell. */
		void RaiseALine(EKind Kind, const FVector& From, const FVector& To, double Yaw)
		{
			const FVector Way = To - From;
			const int32 Many = FMath::Max(1, FMath::FloorToInt32(Way.Size2D() / CellCm + 0.3));
			for (int32 One = 0; One < Many; ++One)
			{
				PutSolid(OneOf(Kind, 1, 1), From + Way * ((One + 0.5) / Many), Yaw, ECell::Palisade);
			}
		}

		void RaiseThePalisade()
		{
			// ITS LINE lies that much outside the walked cells; a corner's two arms are half a cell long.
			constexpr double Aside = CataclysmFieldPieces::PalisadeAsideCm, Arm = 0.5 * CellCm;
			const double Right = Plan.Height - 1.0;
			const FVector CornerLeft = At(0.5, 0.5) + FVector(Aside, Aside, 0.0), CornerRight = At(0.5, Right + 0.5) + FVector(Aside, -Aside, 0.0);
			// LOW ON THE CAMERA'S SIDE, and a low corner at each of its ends.
			PutSolid(OneOf(EKind::PalisadeCornerLow, 1, 1), CornerLeft, 180.0, ECell::Palisade);
			PutSolid(OneOf(EKind::PalisadeCornerLow, 1, 1), CornerRight, 90.0, ECell::Palisade);
			RaiseALine(EKind::PalisadeLow, CornerLeft + FVector(0.0, Arm, 0.0), CornerRight - FVector(0.0, Arm, 0.0), 0.0);
			// THE GATE the army came in by: beside the arrival, in the side that is nearer to it, and shut with stakes, for nobody goes out.
			const bool bGateLeft = Plan.Entrance.Y < Plan.Height / 2;
			for (const bool bLeft : {true, false})
			{
				const double Yaw = bLeft ? -90.0 : 90.0;
				FVector From = (bLeft ? CornerLeft : CornerRight) + FVector(Arm, 0.0, 0.0);
				if (bLeft == bGateLeft)
				{
					// ITS POSTS ARE THICKER than the wood beside them, and stand back by that.
					const FVector Middle = From + FVector(CellCm, bLeft ? -5.0 : 5.0, 0.0);
					PutSolid(OneOf(EKind::Gate, 1, 2), Middle, Yaw, ECell::Palisade);
					PutSolid(OneOf(EKind::Stakes, 1, 1), Middle, Yaw, ECell::Palisade);
					From = From + FVector(2.0 * CellCm, 0.0, 0.0);
				}
				RaiseALine(EKind::Palisade, From, FVector(At(Plan.Width - 1.0, 0.0).X, From.Y, 0.0), Yaw);
			}
		}

		void SetTheRest()
		{
			if (Plan.Field.HasSword())
			{
				PutSolid(OneOf(EKind::GreatSword, 4, 2), At(Plan.Field.Sword.Min.X, CataclysmFieldStanding::CellOfTheSword(Plan).Y + 0.5) - FVector(FCataclysmFieldStanding::SwordBeforeTheBrimCm, 0.0, 0.0), 0.0, ECell::Mud);
			}
			const FIntPoint Table = CataclysmFieldStanding::CellOfTheTable(Plan);
			if (Plan.IsFloor(Table))
			{
				PutSolid(OneOf(EKind::Table, 1, 1), At(Table.X + 0.5, Table.Y + 0.5), Luck.FRandRange(-8.0f, 8.0f), ECell::Mud);
			}
			for (const FCataclysmFieldPlaced& Group : Made.Groups)
			{
				PutSolid(Group.Row, At(0.5 * (Group.Cells.Min.X + Group.Cells.Max.X), 0.5 * (Group.Cells.Min.Y + Group.Cells.Max.Y)), Group.YawDegrees, ECell::Mud);
			}
			// WHERE ONE LOOKS DOWN: at the brow before the stairs.
			Made.FarEnd = At(Plan.Width - 1, Plan.Exit.Y + 0.5);
			Put(OneOf(EKind::FarEnd, 0, 0), Made.FarEnd, 0.0);
		}

		/** What is the Siege Commander's own: the flags along his strips, and behind the trench his standard and the great weapon. NONE OF IT STOPS A BODY. */
		void SetTheCommandersOwn()
		{
			using Field = FCataclysmCommandersField;
			const FIntRect Open = Field::OpenGround();
			constexpr int32 CellsInAStrip = Field::Across / FCataclysmCommanderGround::Strips;
			for (int32 Border = 1; Border < FCataclysmCommanderGround::Strips; ++Border)
			{
				for (int32 Flag = 0; Flag < Field::FlagsInARow; ++Flag)
				{
					// IN A STRAIGHT ROW, each a little turned by the wind.
					const FVector Where = At(Open.Min.X, Open.Min.Y + Border * CellsInAStrip) + FVector(Field::FirstFlagCm + Flag * Field::FlagsApartCm, 0.0, 0.0);
					Put(Named((Flag + Border) % 2 == 0 ? TEXT("standard_1") : TEXT("standard_2")), Where, Luck.FRandRange(-14.0f, 14.0f), false, Field::FlagScale);
				}
			}
			for (const int32 Border : {1, 2})
			{
				Put(Named(Border == 1 ? TEXT("standard_1") : TEXT("standard_2")), At(Open.Max.X + Field::StandardsBehindTheEnd, Open.Min.Y + Border * CellsInAStrip), Border == 1 ? -8.0 : 8.0);
			}
			// THE STANDARD ON THE HILL before the weapon's mouth, which looks back over the field.
			const FIntRect Hill = Field::Hill();
			Put(Named(TEXT("standard_2")), At(Hill.Min.X + 0.45, 0.5 * (Hill.Min.Y + Hill.Max.Y) - 0.75), 0.0, true, Field::HillStandardScale);
			const FVector2D Weapon = Field::GreatWeapon();
			Put(Named(TEXT("bombard")), At(Weapon.X, Weapon.Y), 180.0, false, Field::GreatWeaponScale);
			for (const double Aside : {-1.0, 1.0})
			{
				Put(Named(TEXT("group_balls")), At(Weapon.X - 0.8, Weapon.Y + 1.6 * Aside), Luck.FRandRange(0.0f, 360.0f), false, 1.3);
			}
		}
	};
}

TArray<int32> CataclysmFieldStanding::PiecesOfKind(ECataclysmFieldGroup Kind)
{
	using namespace CataclysmFieldStandingPieces;
	const TConstArrayView<FCataclysmFieldPieceRow> Rows = CataclysmFieldPieces::All();
	TArray<int32> Found;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FCataclysmFieldPieceRow& Row = Rows[Index];
		const bool bOne = Row.Cells == FIntPoint(1, 1), bTwo = Row.Cells == FIntPoint(2, 2);
		const bool bBalls = IsNamed(Row, TEXT("group_balls")), bTall = IsNamed(Row, TEXT("group_standard")) || IsNamed(Row, TEXT("group_spears"));
		bool bServes = false;
		switch (Kind)
		{
		case ECataclysmFieldGroup::Camp: bServes = bTwo && (Row.Kind == EKind::Tent || Row.Kind == EKind::GroupUpright); break;
		case ECataclysmFieldGroup::Stores: bServes = bOne && Row.Kind == EKind::GroupUpright && !bBalls && !bTall; break;
		case ECataclysmFieldGroup::Stones: bServes = bBalls; break;
		case ECataclysmFieldGroup::Standard: bServes = bTall; break;
		// WITHOUT A PIT ROUND IT, and only what two cells by two hold.
		case ECataclysmFieldGroup::Wreck: bServes = Row.Kind == EKind::EngineBroken && Row.Low.X > -CellCm && Row.High.X < CellCm && Row.Low.Y > -CellCm && Row.High.Y < CellCm; break;
		case ECataclysmFieldGroup::FallenEngine: bServes = IsNamed(Row, TEXT("trodden_engine")); break;
		case ECataclysmFieldGroup::FallenCart: bServes = IsNamed(Row, TEXT("trodden_cart")); break;
		case ECataclysmFieldGroup::FallenStandard: bServes = IsNamed(Row, TEXT("trodden_standard")); break;
		case ECataclysmFieldGroup::Shields: bServes = IsNamed(Row, TEXT("trodden_shields")); break;
		default: break;
		}
		if (bServes)
		{
			Found.Add(Index);
		}
	}
	return Found;
}

FIntPoint CataclysmFieldStanding::CellOfTheSword(const FCataclysmFloorPlan& Plan)
{
	if (!Plan.Field.HasSword())
	{
		return FIntPoint(-1, -1);
	}
	// IN ONE OF ITS WAY'S TWO COLUMNS, so that the other leads straight on: in the one that ends at stakes; then in the one beside a pit or a tent, where there is one.
	const FIntPoint Left(Plan.Field.Sword.Min.X - 1, Plan.Field.Sword.Min.Y - 1), Right(Left.X, Plan.Field.Sword.Max.Y);
	const bool bLeftLeads = Plan.IsFloor(FIntPoint(Left.X - 2, Left.Y + 1)), bRightLeads = Plan.IsFloor(FIntPoint(Right.X - 2, Right.Y - 1));
	const bool bLeft = bLeftLeads != bRightLeads ? bRightLeads : Plan.IsFloor(Left) == Plan.IsFloor(Right) ? (Plan.Seed & 1) == 0 : !Plan.IsFloor(Left);
	return FIntPoint(Plan.Field.Sword.Min.X - 2, bLeft ? Plan.Field.Sword.Min.Y : Plan.Field.Sword.Max.Y - 1);
}

FIntPoint CataclysmFieldStanding::CellOfTheTable(const FCataclysmFloorPlan& Plan)
{
	constexpr int32 BesideTheStairs = 5;
	const bool bBoss = Plan.BossRoom.Area() > 0;
	return bBoss ? FIntPoint(Plan.Width - 2, Plan.Exit.Y + (Plan.Exit.Y < Plan.Height / 2 ? BesideTheStairs : -BesideTheStairs)) : FIntPoint(-1, -1);
}

void CataclysmFieldStanding::SetThePiecesDown(const FCataclysmFloorPlan& Plan, FCataclysmFieldStanding& Made)
{
	CataclysmFieldStandingPieces::FSetter Setter(Plan, Made);
	Setter.LineTheTrenches();
	Setter.SetTheEngines();
	Setter.PitchTheCamp();
	Setter.DriveTheStakes();
	Setter.RaiseThePalisade();
	Setter.SetTheRest();
	if (Plan.Field.bCommanders)
	{
		Setter.SetTheCommandersOwn();
	}
}
