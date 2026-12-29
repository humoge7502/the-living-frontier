#include "LFMissionComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Contract test for the authored Frontier Contracts chain (ULFMissionComponent::GetMissionDefs).
 *
 * These invariants are what the backend persistence relies on: mission ids are stored in the
 * character document (`missions`, validated as safe ids [A-Za-z0-9_-]{1,40}, no duplicates,
 * max 64) and the chain is strictly ordered by prerequisite. The test is pure: it reads the
 * static definitions and never needs a character or a world.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFMissionChainContractTest,
	"LivingFrontier.Missions.ChainContract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFMissionChainContractTest::RunTest(const FString& Parameters)
{
	const TArray<FLFMissionDef>& Defs = ULFMissionComponent::GetMissionDefs();
	TestTrue(TEXT("the chain has at least seven contracts"), Defs.Num() >= 7);

	TSet<FString> SeenIds;
	FString PreviousId;
	for (const FLFMissionDef& Def : Defs)
	{
		TestFalse(TEXT("mission id is not empty"), Def.Id.IsEmpty());
		TestFalse(FString::Printf(TEXT("mission id '%s' is unique"), *Def.Id), SeenIds.Contains(Def.Id));
		SeenIds.Add(Def.Id);

		// The same safe-id rule the backend's validatePayload applies to `missions`.
		bool bSafeId = Def.Id.Len() >= 1 && Def.Id.Len() <= 40;
		for (const TCHAR C : Def.Id)
		{
			if (!(FChar::IsAlnum(C) || C == TEXT('_') || C == TEXT('-')))
			{
				bSafeId = false;
				break;
			}
		}
		TestTrue(FString::Printf(TEXT("mission id '%s' is a safe persisted id"), *Def.Id), bSafeId);
		TestFalse(FString::Printf(TEXT("mission '%s' has a title"), *Def.Id), Def.Title.IsEmpty());
		TestFalse(FString::Printf(TEXT("mission '%s' has an objective"), *Def.Id), Def.Objective.IsEmpty());
		TestTrue(FString::Printf(TEXT("mission '%s' has a completion predicate"), *Def.Id), static_cast<bool>(Def.IsComplete));
		TestTrue(FString::Printf(TEXT("mission '%s' pays credits"), *Def.Id), Def.RewardCredits > 0);
		TestTrue(FString::Printf(TEXT("mission '%s' pays XP"), *Def.Id), Def.RewardXp > 0);

		if (PreviousId.IsEmpty())
		{
			TestTrue(TEXT("the first mission has no prerequisite"), Def.PrerequisiteId.IsEmpty());
		}
		else
		{
			TestEqual(FString::Printf(TEXT("mission '%s' follows the previous one in the chain"), *Def.Id),
				Def.PrerequisiteId, PreviousId);
		}
		PreviousId = Def.Id;
	}

	if (Defs.Num() > 0)
	{
		TestEqual(TEXT("the chain ends with The Whole Basin"), Defs.Last().Id, FString(TEXT("mission_whole_basin")));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
