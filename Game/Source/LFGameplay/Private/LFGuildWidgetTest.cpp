#include "LFGuildWidget.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Unit test for the pure helpers of the Frontier Guilds panel (no widget is created, no RPC is
 * sent). The parsing mirrors what Backend/nakama/index.js returns for lf_guild_list / lf_guild_my
 * / lf_guild_create / lf_guild_join / lf_guild_leave (see Tests/Integration/nakama_guild_smoke.mjs).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFGuildWidgetHelpersTest,
	"LivingFrontier.Social.GuildWidgetHelpers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFGuildWidgetHelpersTest::RunTest(const FString& Parameters)
{
	// Name sanitation mirrors normalizeGuildText in the backend: control chars -> space, whitespace
	// collapsed, trimmed, 1..32 characters.
	TestEqual(TEXT("name trims"), ULFGuildWidget::SanitizeGuildName(TEXT("  Iron   Vanguard  ")), FString(TEXT("Iron Vanguard")));
	TestEqual(TEXT("control characters collapse to single spaces"), ULFGuildWidget::SanitizeGuildName(FString(TEXT("Iron\tVan\n guard"))), FString(TEXT("Iron Van guard")));
	TestEqual(TEXT("whitespace-only name rejected"), ULFGuildWidget::SanitizeGuildName(FString(TEXT("   \t  "))), FString());
	TestEqual(TEXT("33 characters rejected"), ULFGuildWidget::SanitizeGuildName(FString::ChrN(33, TEXT('A'))), FString());
	TestEqual(TEXT("32 characters accepted"), ULFGuildWidget::SanitizeGuildName(FString::ChrN(32, TEXT('A'))), FString::ChrN(32, TEXT('A')));

	// Tag normalisation: trim, upper-case, 2..5 ASCII letters/digits.
	TestEqual(TEXT("tag upper-cases and trims"), ULFGuildWidget::NormalizeGuildTag(TEXT(" lf ")), FString(TEXT("LF")));
	TestEqual(TEXT("two-character alnum tag accepted"), ULFGuildWidget::NormalizeGuildTag(TEXT("a1")), FString(TEXT("A1")));
	TestEqual(TEXT("one-character tag rejected"), ULFGuildWidget::NormalizeGuildTag(TEXT("L")), FString());
	TestEqual(TEXT("six-character tag rejected"), ULFGuildWidget::NormalizeGuildTag(TEXT("ABCDEF")), FString());
	TestEqual(TEXT("punctuation in a tag rejected"), ULFGuildWidget::NormalizeGuildTag(TEXT("L-F")), FString());

	// Guild id shape (used as the backend idempotency key).
	const FString GuildId = ULFGuildWidget::MakeGuildId(TEXT("LF"), TEXT("0123456789ABCDEF0123"));
	TestEqual(TEXT("guild id shape"), GuildId, FString(TEXT("gld_LF_0123456789ab")));
	TestTrue(TEXT("guild id within the 40-char backend id rule"), GuildId.Len() <= 40 && GuildId.StartsWith(TEXT("gld_")));

	// Payload builders produce real JSON; a quote in the name cannot break out.
	const FString CreatePayload = ULFGuildWidget::BuildCreatePayload(GuildId, TEXT("Iron \"Vanguard\""), TEXT("LF"), TEXT("char_Pilot-1"));
	TestTrue(TEXT("create payload has the guild id"), CreatePayload.Contains(TEXT("\"guildId\":\"gld_LF_0123456789ab\"")));
	TestTrue(TEXT("create payload escapes the quote in the name"), CreatePayload.Contains(TEXT("Iron \\\"Vanguard\\\"")));
	TestTrue(TEXT("create payload carries the character id"), CreatePayload.Contains(TEXT("\"characterId\":\"char_Pilot-1\"")));
	TestTrue(TEXT("join payload carries the character id"), ULFGuildWidget::BuildJoinPayload(TEXT("g1"), TEXT("c1")).Contains(TEXT("\"characterId\":\"c1\"")));
	TestEqual(TEXT("leave payload"), ULFGuildWidget::BuildLeavePayload(TEXT("g1")), FString(TEXT("{\"guildId\":\"g1\"}")));

	// Directory parsing (lf_guild_list reply shape from the guild smoke test).
	const FString DirectoryJson = TEXT("{\"ok\":true,\"total\":2,\"count\":2,\"guilds\":[{\"guildId\":\"gld_LF_1\",\"name\":\"Iron Vanguard\",\"tag\":\"LF\",\"leaderName\":\"Aria\",\"memberCount\":2,\"createdAt\":5},{\"guildId\":\"gld_OR_2\",\"name\":\"Orbit\",\"tag\":\"OR\",\"leaderName\":\"Bram\",\"memberCount\":1,\"createdAt\":6}]}");
	TMap<FString, FString> TagToId;
	TArray<FString> Lines;
	const FString Summary = ULFGuildWidget::ParseDirectory(DirectoryJson, TagToId, Lines);
	TestEqual(TEXT("directory summary"), Summary, FString(TEXT("2 guild(s) on record:")));
	TestEqual(TEXT("directory row count"), Lines.Num(), 2);
	TestEqual(TEXT("directory row text"), Lines[0], FString(TEXT("[LF] Iron Vanguard - leader Aria - 2/16 members")));
	TestEqual(TEXT("tag lookup maps OR to its id"), TagToId.FindRef(TEXT("OR")), FString(TEXT("gld_OR_2")));
	const FString EmptySummary = ULFGuildWidget::ParseDirectory(TEXT("{\"ok\":true,\"total\":0,\"guilds\":[]}"), TagToId, Lines);
	TestTrue(TEXT("empty directory text"), EmptySummary.Contains(TEXT("No guilds yet")) && TagToId.Num() == 0 && Lines.Num() == 0);

	// My-guild parsing (lf_guild_my reply shape, publicGuild()).
	FString MyId, MyTag;
	const FString MyJson = TEXT("{\"ok\":true,\"inGuild\":true,\"guild\":{\"guildId\":\"gld_LF_1\",\"tag\":\"LF\",\"name\":\"Iron Vanguard\",\"leaderName\":\"Aria\",\"memberCount\":2,\"maxMembers\":16,\"members\":[{\"userId\":\"u-ar\",\"name\":\"Aria\",\"role\":\"leader\"},{\"userId\":\"u-br\",\"name\":\"Bram\",\"role\":\"member\"}]}}");
	const FString MyText = ULFGuildWidget::ParseMyGuild(MyJson, MyId, MyTag);
	TestEqual(TEXT("my guild id"), MyId, FString(TEXT("gld_LF_1")));
	TestEqual(TEXT("my guild tag"), MyTag, FString(TEXT("LF")));
	TestTrue(TEXT("my guild header"), MyText.Contains(TEXT("Iron Vanguard [LF]")) && MyText.Contains(TEXT("2 / 16 members")));
	TestTrue(TEXT("my guild member lines are numbered"), MyText.Contains(TEXT("1. Aria  (leader)")) && MyText.Contains(TEXT("2. Bram  (member)")));
	TestTrue(TEXT("not-in-guild text clears the id"), ULFGuildWidget::ParseMyGuild(TEXT("{\"ok\":true,\"inGuild\":false}"), MyId, MyTag).Contains(TEXT("Not in a guild")) && MyId.IsEmpty());

	// Member list for the kick field: userId is the kick target exposed by publicGuild().
	TArray<ULFGuildWidget::FMember> Members;
	ULFGuildWidget::ParseMyGuildMembers(MyJson, Members);
	TestEqual(TEXT("member list count"), Members.Num(), 2);
	TestEqual(TEXT("member 1 is the leader with its userId"), Members[0].UserId + TEXT("/") + Members[0].Role, FString(TEXT("u-ar/leader")));
	TestEqual(TEXT("member 2 name and userId"), Members[1].Name + TEXT("/") + Members[1].UserId, FString(TEXT("Bram/u-br")));
	ULFGuildWidget::ParseMyGuildMembers(TEXT("{\"ok\":true,\"inGuild\":false}"), Members);
	TestTrue(TEXT("not in a guild clears the member list"), Members.Num() == 0);
	TestEqual(TEXT("kick payload"), ULFGuildWidget::BuildKickPayload(TEXT("gld_LF_1"), TEXT("u-br")), FString(TEXT("{\"guildId\":\"gld_LF_1\",\"targetUserId\":\"u-br\"}")));

	// Member-number field parsing: digits only, 1..Count.
	TestEqual(TEXT("member number 2 of 3"), ULFGuildWidget::ParseMemberNumber(TEXT("2"), 3), 2);
	TestEqual(TEXT("member number 0 rejected"), ULFGuildWidget::ParseMemberNumber(TEXT("0"), 3), -1);
	TestEqual(TEXT("member number above the list rejected"), ULFGuildWidget::ParseMemberNumber(TEXT("4"), 3), -1);
	TestEqual(TEXT("member number letters rejected"), ULFGuildWidget::ParseMemberNumber(TEXT("2x"), 3), -1);
	TestEqual(TEXT("member number with empty list rejected"), ULFGuildWidget::ParseMemberNumber(TEXT("1"), 0), -1);

	// Reply parsing: ok, backend error, transport failure, extra flags.
	FString Message;
	TestTrue(TEXT("ok reply accepted"), ULFGuildWidget::ParseGuildReply(TEXT("{\"ok\":true,\"applied\":true}"), true, Message) && Message.IsEmpty());
	TestFalse(TEXT("error reply refused"), ULFGuildWidget::ParseGuildReply(TEXT("{\"ok\":false,\"error\":\"tag_taken\",\"message\":\"guild tag LF is already in use\"}"), true, Message));
	TestEqual(TEXT("error message text"), Message, FString(TEXT("tag_taken: guild tag LF is already in use")));
	TestFalse(TEXT("transport failure refused"), ULFGuildWidget::ParseGuildReply(FString(), false, Message));
	TestEqual(TEXT("transport message text"), Message, FString(TEXT("Could not reach the backend.")));
	TestTrue(TEXT("duplicate flag read"), ULFGuildWidget::GuildReplyFlag(TEXT("{\"ok\":true,\"duplicate\":true}"), TEXT("duplicate")));
	TestEqual(TEXT("new leader name read"), ULFGuildWidget::GuildReplyString(TEXT("{\"ok\":true,\"left\":true,\"newLeaderName\":\"Bram\"}"), TEXT("newLeaderName")), FString(TEXT("Bram")));

	return true;
}

#endif
