#include "LFMissionComponent.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "LFChatRelay.h"
#include "LFDiscoverySite.h"
#include "LFGameplay.h"
#include "LFPersistenceComponent.h"
#include "LFStructure.h"
#include "LivingFrontierCharacter.h"

ULFMissionComponent::ULFMissionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = 0.5f;
	SetIsReplicatedByDefault(true);
}

ALivingFrontierCharacter* ULFMissionComponent::GetCharacter() const
{
	return Cast<ALivingFrontierCharacter>(GetOwner());
}

const TArray<FLFMissionDef>& ULFMissionComponent::GetMissionDefs()
{
	// Authored chain for the Landing Basin vertical slice. Each objective reads progress the
	// server already owns, so the mission system introduces no new client-trusted input.
	static const TArray<FLFMissionDef> Defs = {
		{
			TEXT("mission_first_light"), TEXT("First Light"), TEXT("Survey 1 discovery site"), FString(), 25, 40,
			[](const ALivingFrontierCharacter* C) { return C && C->GetDiscoveryCount() >= 1; }
		},
		{
			TEXT("mission_foothold"), TEXT("Foothold"), TEXT("Build 1 structure"), TEXT("mission_first_light"), 40, 60,
			[](const ALivingFrontierCharacter* C) { return C && C->GetStructuresBuilt() >= 1; }
		},
		{
			TEXT("mission_cartographer"), TEXT("Cartographer's Ledger"), TEXT("Survey 3 discovery sites"), TEXT("mission_foothold"), 50, 100,
			[](const ALivingFrontierCharacter* C) { return C && C->GetDiscoveryCount() >= 3; }
		},
		{
			TEXT("mission_frontier_steward"), TEXT("Frontier Steward"), TEXT("Build 3 structures and reach level 2"), TEXT("mission_cartographer"), 80, 150,
			[](const ALivingFrontierCharacter* C) { return C && C->GetStructuresBuilt() >= 3 && C->GetProgressionLevel() >= 2; }
		},
		{
			TEXT("mission_long_survey"), TEXT("The Long Survey"), TEXT("Survey 5 discovery sites and reach level 5"), TEXT("mission_frontier_steward"), 100, 200,
			[](const ALivingFrontierCharacter* C) { return C && C->GetDiscoveryCount() >= 5 && C->GetProgressionLevel() >= 5; }
		},
		{
			// T-252: a deeper survey step between The Long Survey and the Aether Beacon contract;
			// with 12 authored sites now in the basin, 8 is two thirds of the survey without
			// demanding the full completion (that stays The Whole Basin's job).
			TEXT("mission_deep_survey"), TEXT("Deep Survey"), TEXT("Survey 8 discovery sites"), TEXT("mission_long_survey"), 130, 220,
			[](const ALivingFrontierCharacter* C) { return C && C->GetDiscoveryCount() >= 8; }
		},
		{
			TEXT("mission_beacon_of_hope"), TEXT("Beacon of Hope"), TEXT("Build an Aether Beacon"), TEXT("mission_deep_survey"), 120, 250,
			[](const ALivingFrontierCharacter* C)
			{
				if (!C)
				{
					return false;
				}
				UWorld* World = C->GetWorld();
				if (!World)
				{
					return false;
				}
				const FString OwnerName = C->GetPlayerState() ? C->GetPlayerState()->GetPlayerName() : C->GetName();
				const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(OwnerName);
				for (TActorIterator<ALFStructure> It(World); It; ++It)
				{
					if (It->IsConstructionComplete() && It->GetStructureType() == ELFStructureType::Beacon
						&& It->GetOwnerId() == OwnerId)
					{
						return true;
					}
				}
				return false;
			}
		},
		{
			TEXT("mission_whole_basin"), TEXT("The Whole Basin"), TEXT("Survey every discovery site in the Basin"), TEXT("mission_beacon_of_hope"), 150, 300,
			[](const ALivingFrontierCharacter* C)
			{
				if (!C)
				{
					return false;
				}
				int32 TotalSites = 0;
				if (UWorld* World = C->GetWorld())
				{
					for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
					{
						++TotalSites;
					}
				}
				return TotalSites > 0 && C->GetDiscoveryCount() >= TotalSites;
			}
		}
	};
	return Defs;
}

void ULFMissionComponent::EvaluateNow()
{
	LastCompletedCount = 0;
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	ALivingFrontierCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	for (const FLFMissionDef& Def : GetMissionDefs())
	{
		if (Character->HasCompletedMission(Def.Id))
		{
			continue;
		}
		if (!Def.PrerequisiteId.IsEmpty() && !Character->HasCompletedMission(Def.PrerequisiteId))
		{
			continue; // the chain is strictly ordered; a later mission cannot be earned first
		}
		if (!Def.IsComplete || !Def.IsComplete(Character))
		{
			continue;
		}

		if (!Character->AddCompletedMission(Def.Id))
		{
			continue; // list full or already present - never double-pay
		}
		if (Def.RewardCredits > 0)
		{
			Character->AddCredits(Def.RewardCredits);
		}
		if (Def.RewardXp > 0)
		{
			Character->AwardXp(Def.RewardXp);
		}
		if (ULFPersistenceComponent* Persistence = Character->GetPersistence())
		{
			Persistence->MarkDirty();
		}
		++LastCompletedCount;
		UE_LOG(LogLFGameplay, Log, TEXT("LF Mission: '%s' (%s) completed by %s -> +%d credits, +%d XP."),
			*Def.Title, *Def.Id, *Character->GetName(), Def.RewardCredits, Def.RewardXp);
		if (ALFChatRelay* Relay = ALFChatRelay::Get(Character->GetWorld()))
		{
			const FString Completer = Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName();
			Relay->AnnounceSystem(FString::Printf(TEXT("%s completed the contract: %s."), *Completer, *Def.Title));
		}
	}
}

void ULFMissionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	EvaluateNow();
}
