#include "LFNakamaClient.h"

#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Contract tests for the Nakama persistence wire format.
 *
 * These are pure serialisation tests: they pin the exact JSON this client sends and the exact
 * interpretation it applies to server replies. The backend (Backend/nakama/index.js) validates
 * the same field names and ranges, so a change on either side that breaks the contract fails
 * here rather than silently in a live session.
 */
namespace
{
	FLFNakamaCharacterDoc MakeSampleDoc()
	{
		FLFNakamaCharacterDoc Doc;
		Doc.CharacterId = TEXT("char_test_01");
		Doc.IdempotencyKey = TEXT("key-abc123");
		Doc.Seq = 4;
		Doc.CharacterName = TEXT("Pathfinder");
		Doc.Level = 3;
		Doc.Xp = 250;
		Doc.bHasScanner = true;
		Doc.Position = FVector(100.0, -220.5, 96.0);

		FLFNakamaItemStack Ferrite;
		Ferrite.Id = TEXT("FerriteShard");
		Ferrite.Count = 7;
		Doc.Inventory.Add(Ferrite);

		FLFNakamaItemStack Fibre;
		Fibre.Id = TEXT("FibreWeave");
		Fibre.Count = 2;
		Doc.Inventory.Add(Fibre);
		return Doc;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFNakamaDocRoundTripTest,
	"LivingFrontier.Networking.NakamaDocumentRoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFNakamaDocRoundTripTest::RunTest(const FString& Parameters)
{
	const FLFNakamaCharacterDoc Original = MakeSampleDoc();
	const FString Json = ULFNakamaClient::SerializeCharacterDoc(Original);

	// The wire format must expose the exact field names the backend validates. Assert on the
	// parsed object rather than on substrings, so whitespace/ordering changes cannot mask a
	// real contract break (and cannot fail a correct payload either).
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		const bool bParsed = FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid();
		TestTrue(TEXT("payload is a JSON object"), bParsed);
		if (bParsed)
		{
			TestTrue(TEXT("payload has characterId"), Root->HasField(TEXT("characterId")));
			TestTrue(TEXT("payload has idempotencyKey"), Root->HasField(TEXT("idempotencyKey")));
			TestTrue(TEXT("payload has seq"), Root->HasField(TEXT("seq")));
			TestTrue(TEXT("payload has name"), Root->HasField(TEXT("name")));
			TestTrue(TEXT("payload has hasScanner"), Root->HasField(TEXT("hasScanner")));
			TestTrue(TEXT("payload has position"), Root->HasField(TEXT("position")));
			TestTrue(TEXT("payload has inventory"), Root->HasField(TEXT("inventory")));
			TestEqual(TEXT("characterId value"), Root->GetStringField(TEXT("characterId")), FString(TEXT("char_test_01")));
			TestTrue(TEXT("hasScanner value is a bool"), Root->GetBoolField(TEXT("hasScanner")));
		}
	}

	FLFNakamaCharacterDoc Parsed;
	TestTrue(TEXT("serialised document parses back"), ULFNakamaClient::DeserializeCharacterDoc(Json, Parsed));

	TestEqual(TEXT("character id survives"), Parsed.CharacterId, Original.CharacterId);
	TestEqual(TEXT("idempotency key survives"), Parsed.IdempotencyKey, Original.IdempotencyKey);
	TestEqual(TEXT("seq survives"), Parsed.Seq, Original.Seq);
	TestEqual(TEXT("name survives"), Parsed.CharacterName, Original.CharacterName);
	TestEqual(TEXT("level survives"), Parsed.Level, Original.Level);
	TestEqual(TEXT("xp survives"), Parsed.Xp, Original.Xp);
	TestEqual(TEXT("scanner flag survives"), Parsed.bHasScanner, Original.bHasScanner);
	TestEqual(TEXT("position survives"), Parsed.Position, Original.Position);
	TestEqual(TEXT("inventory entry count survives"), Parsed.Inventory.Num(), Original.Inventory.Num());
	if (Parsed.Inventory.Num() == 2)
	{
		TestEqual(TEXT("first stack id survives"), Parsed.Inventory[0].Id, FString(TEXT("FerriteShard")));
		TestEqual(TEXT("first stack count survives"), Parsed.Inventory[0].Count, 7);
		TestEqual(TEXT("second stack id survives"), Parsed.Inventory[1].Id, FString(TEXT("FibreWeave")));
		TestEqual(TEXT("second stack count survives"), Parsed.Inventory[1].Count, 2);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFNakamaSaveVerdictTest,
	"LivingFrontier.Networking.NakamaSaveVerdictParsing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFNakamaSaveVerdictTest::RunTest(const FString& Parameters)
{
	// Applied save.
	const FLFNakamaRpcResult Applied = ULFNakamaClient::ParseSaveResponse(
		TEXT("{\"ok\":true,\"applied\":true,\"duplicate\":false,\"seq\":5}"));
	TestTrue(TEXT("applied: transport ok"), Applied.bTransportOk);
	TestTrue(TEXT("applied: server ok"), Applied.bServerOk);
	TestTrue(TEXT("applied: applied flag"), Applied.bApplied);
	TestFalse(TEXT("applied: not a duplicate"), Applied.bDuplicate);
	TestEqual(TEXT("applied: seq"), Applied.StoredSeq, 5);

	// Idempotent replay: success but not applied.
	const FLFNakamaRpcResult Replay = ULFNakamaClient::ParseSaveResponse(
		TEXT("{\"ok\":true,\"applied\":false,\"duplicate\":true,\"seq\":5}"));
	TestTrue(TEXT("replay: server ok"), Replay.bServerOk);
	TestFalse(TEXT("replay: not applied"), Replay.bApplied);
	TestTrue(TEXT("replay: reported as duplicate"), Replay.bDuplicate);

	// Rejected save must surface the machine-readable reason.
	const FLFNakamaRpcResult Stale = ULFNakamaClient::ParseSaveResponse(
		TEXT("{\"ok\":false,\"error\":\"stale_sequence\",\"message\":\"seq must increase\"}"));
	TestFalse(TEXT("stale: server not ok"), Stale.bServerOk);
	TestFalse(TEXT("stale: not applied"), Stale.bApplied);
	TestEqual(TEXT("stale: error id"), Stale.Error, FString(TEXT("stale_sequence")));
	TestFalse(TEXT("stale: message captured"), Stale.Message.IsEmpty());

	// Garbage must not be mistaken for success.
	const FLFNakamaRpcResult Garbage = ULFNakamaClient::ParseSaveResponse(TEXT("not json"));
	TestFalse(TEXT("garbage: server not ok"), Garbage.bServerOk);
	TestEqual(TEXT("garbage: reported"), Garbage.Error, FString(TEXT("malformed_response")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFNakamaLoadVerdictTest,
	"LivingFrontier.Networking.NakamaLoadVerdictParsing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFNakamaLoadVerdictTest::RunTest(const FString& Parameters)
{
	// A stored character: seq lives inside the nested document, not at the root.
	const FString FoundJson = TEXT(
		"{\"ok\":true,\"found\":true,\"character\":{"
		"\"characterId\":\"char_test_01\",\"idempotencyKey\":\"key-abc123\",\"seq\":9,"
		"\"name\":\"Pathfinder\",\"level\":2,\"xp\":40,\"hasScanner\":true,"
		"\"position\":{\"x\":5,\"y\":6,\"z\":7},"
		"\"inventory\":[{\"id\":\"FerriteShard\",\"count\":11}]}}");

	FLFNakamaCharacterDoc Doc;
	const FLFNakamaRpcResult Found = ULFNakamaClient::ParseLoadResponse(FoundJson, Doc);
	TestTrue(TEXT("found: server ok"), Found.bServerOk);
	TestTrue(TEXT("found: found flag"), Found.bFound);
	TestEqual(TEXT("found: seq taken from document"), Found.StoredSeq, 9);
	TestEqual(TEXT("found: document parsed"), Doc.CharacterId, FString(TEXT("char_test_01")));
	TestEqual(TEXT("found: level"), Doc.Level, 2);
	TestEqual(TEXT("found: inventory"), Doc.Inventory.Num(), 1);
	if (Doc.Inventory.Num() == 1)
	{
		TestEqual(TEXT("found: stack count"), Doc.Inventory[0].Count, 11);
	}
	TestEqual(TEXT("found: position z"), Doc.Position.Z, 7.0);

	// A first-time character: no document, and no stale data left behind.
	FLFNakamaCharacterDoc Empty;
	Empty.CharacterId = TEXT("should_be_cleared");
	const FLFNakamaRpcResult Missing =
		ULFNakamaClient::ParseLoadResponse(TEXT("{\"ok\":true,\"found\":false}"), Empty);
	TestTrue(TEXT("missing: server ok"), Missing.bServerOk);
	TestFalse(TEXT("missing: not found"), Missing.bFound);
	TestEqual(TEXT("missing: no document written"), Empty.CharacterId, FString(TEXT("should_be_cleared")));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
