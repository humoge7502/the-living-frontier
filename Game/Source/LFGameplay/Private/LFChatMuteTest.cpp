#include "LFChatWidget.h"
#include "LFChatRelay.h"
#include "LFGameHUDWidget.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Unit tests for the client-local chat commands (mute list) in ULFChatWidget.
 *
 * These exercise the pure static logic only: command parsing/feedback and the transcript
 * filter. They never create a widget, touch the relay or the network. "/mute <name>" is a
 * private display preference; the server-side relay is unchanged and still owns what is
 * published.
 */
namespace
{
	FLFChatLine MakeChatLine(const TCHAR* Speaker, const TCHAR* Text, int32 Seq)
	{
		FLFChatLine Line;
		Line.Speaker = Speaker;
		Line.Text = Text;
		Line.Seq = Seq;
		return Line;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFChatMuteCommandTest,
	"LivingFrontier.Chat.MuteLocalCommands",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFChatMuteCommandTest::RunTest(const FString& Parameters)
{
	TSet<FString> Muted;
	FString Notice;

	// Ordinary lines are not local commands and must still be sent to the server.
	TestFalse(TEXT("ordinary text is not a local command"), ULFChatWidget::ApplyLocalCommand(TEXT("hello world"), Muted, Notice));
	TestEqual(TEXT("ordinary text mutes nobody"), Muted.Num(), 0);

	// /mute is consumed locally and stored lower-case.
	TestTrue(TEXT("/mute is consumed locally"), ULFChatWidget::ApplyLocalCommand(TEXT("/mute Pathfinder"), Muted, Notice));
	TestTrue(TEXT("muted name is stored lower-case"), Muted.Contains(TEXT("pathfinder")));
	TestTrue(TEXT("notice says the speaker was muted"), Notice.Contains(TEXT("Muted")));

	// Case-insensitive command, surrounding spaces and optional quotes.
	TestTrue(TEXT("/MUTE with quotes is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("  /MUTE \"Pilot-X\"  "), Muted, Notice));
	TestTrue(TEXT("quoted name stored lower-case"), Muted.Contains(TEXT("pilot-x")));
	TestEqual(TEXT("two speakers muted"), Muted.Num(), 2);

	// World announcements cannot be muted.
	TestTrue(TEXT("/mute FRONTIER is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/mute FRONTIER"), Muted, Notice));
	TestFalse(TEXT("FRONTIER is not muted"), Muted.Contains(TEXT("frontier")));
	TestTrue(TEXT("notice explains FRONTIER cannot be muted"), Notice.Contains(TEXT("cannot be muted")));

	// Missing argument: usage message, no change.
	TestTrue(TEXT("/mute with no name is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/mute"), Muted, Notice));
	TestTrue(TEXT("usage notice for missing name"), Notice.Contains(TEXT("Usage")));
	TestEqual(TEXT("no speaker added by a usage error"), Muted.Num(), 2);

	// /muted lists both names (sorted, lower-case keys).
	TestTrue(TEXT("/muted is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/muted"), Muted, Notice));
	TestTrue(TEXT("list contains first name"), Notice.Contains(TEXT("pathfinder")));
	TestTrue(TEXT("list contains second name"), Notice.Contains(TEXT("pilot-x")));

	// /unmute restores; unknown names get a notice.
	TestTrue(TEXT("/unmute is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/unmute Pathfinder"), Muted, Notice));
	TestFalse(TEXT("speaker removed from the mute list"), Muted.Contains(TEXT("pathfinder")));
	TestEqual(TEXT("one speaker left muted"), Muted.Num(), 1);
	TestTrue(TEXT("/unmute of an unknown name is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/unmute Nobody"), Muted, Notice));
	TestTrue(TEXT("unknown unmute notice"), Notice.Contains(TEXT("not muted")));

	// Unknown commands and /help are consumed locally and never sent to the relay.
	TestTrue(TEXT("unknown slash command is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/dance"), Muted, Notice));
	TestTrue(TEXT("unknown command notice"), Notice.Contains(TEXT("Unknown command")));
	TestTrue(TEXT("/help is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/help"), Muted, Notice));
	TestTrue(TEXT("help mentions /mute"), Notice.Contains(TEXT("/mute")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFChatMuteTranscriptTest,
	"LivingFrontier.Chat.TranscriptMuteFilter",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFChatMuteTranscriptTest::RunTest(const FString& Parameters)
{
	TArray<FLFChatLine> Lines;
	Lines.Add(MakeChatLine(TEXT("Pathfinder"), TEXT("hello"), 1));
	Lines.Add(MakeChatLine(TEXT("FRONTIER"), TEXT("Aether Bloom has begun"), 2));
	Lines.Add(MakeChatLine(TEXT("pilot-x"), TEXT("spam"), 3));

	// No mutes: all three lines are shown.
	const FString All = ULFChatWidget::BuildTranscript(Lines, TSet<FString>());
	TestTrue(TEXT("all lines shown when nothing is muted"), All.Contains(TEXT("Pathfinder: hello")) && All.Contains(TEXT("FRONTIER: Aether Bloom has begun")) && All.Contains(TEXT("pilot-x: spam")));

	// Mute Pathfinder: its line is hidden, the announcement and the other player stay.
	TSet<FString> Muted;
	Muted.Add(TEXT("pathfinder"));
	const FString Filtered = ULFChatWidget::BuildTranscript(Lines, Muted);
	TestFalse(TEXT("muted speaker's line is hidden"), Filtered.Contains(TEXT("Pathfinder: hello")));
	TestTrue(TEXT("world announcement is never hidden"), Filtered.Contains(TEXT("FRONTIER: Aether Bloom has begun")));
	TestTrue(TEXT("unmuted speaker is still shown"), Filtered.Contains(TEXT("pilot-x: spam")));

	// Mute both players: the world announcement still shows.
	Muted.Add(TEXT("pilot-x"));
	const FString OnlySystem = ULFChatWidget::BuildTranscript(Lines, Muted);
	TestFalse(TEXT("second muted speaker hidden"), OnlySystem.Contains(TEXT("pilot-x: spam")));
	TestTrue(TEXT("announcement still shown with all players muted"), OnlySystem.Contains(TEXT("Aether Bloom has begun")));

	// Empty transcript message.
	TestTrue(TEXT("empty transcript text"), ULFChatWidget::BuildTranscript(TArray<FLFChatLine>(), TSet<FString>()).Contains(TEXT("No messages yet")));

	// Only player lines, all muted: explanatory message rather than a blank panel.
	TArray<FLFChatLine> OnlyPlayer;
	OnlyPlayer.Add(MakeChatLine(TEXT("Pathfinder"), TEXT("hello"), 1));
	const FString Hidden = ULFChatWidget::BuildTranscript(OnlyPlayer, Muted);
	TestTrue(TEXT("all-hidden message explains the mute"), Hidden.Contains(TEXT("hidden")));

	// A muted name containing spaces (stored lower-case) also filters correctly.
	TSet<FString> Spaced;
	Spaced.Add(TEXT("pilot x"));
	TArray<FLFChatLine> SpacedLines;
	SpacedLines.Add(MakeChatLine(TEXT("Pilot X"), TEXT("hi"), 4));
	SpacedLines.Add(MakeChatLine(TEXT("Pilot X2"), TEXT("still here"), 5));
	const FString SpacedOut = ULFChatWidget::BuildTranscript(SpacedLines, Spaced);
	TestFalse(TEXT("display name with a space is muted"), SpacedOut.Contains(TEXT("Pilot X: hi")));
	TestTrue(TEXT("a different name with the same prefix is not muted"), SpacedOut.Contains(TEXT("Pilot X2: still here")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFChatMutePersistenceTest,
	"LivingFrontier.Chat.MutePersistence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFChatMutePersistenceTest::RunTest(const FString& Parameters)
{
	// Serialization is sorted, newline-separated, lower-case and excludes FRONTIER.
	TSet<FString> Set;
	Set.Add(TEXT("beta"));
	Set.Add(TEXT("ALPHA"));
	Set.Add(TEXT("  spaced name  "));
	Set.Add(TEXT("FRONTIER"));
	const FString Stored = ULFChatWidget::SerializeMutedSpeakers(Set);
	TestEqual(TEXT("serialised names are sorted, trimmed, lower-case and exclude FRONTIER"),
		Stored, FString(TEXT("alpha\nbeta\nspaced name")));

	// Round trip restores exactly the storable set.
	TSet<FString> Parsed;
	ULFChatWidget::ParseMutedSpeakers(Stored, Parsed);
	TestEqual(TEXT("round trip keeps every muted name"), Parsed.Num(), 3);
	TestTrue(TEXT("alpha survives the round trip"), Parsed.Contains(TEXT("alpha")));
	TestTrue(TEXT("beta survives the round trip"), Parsed.Contains(TEXT("beta")));
	TestTrue(TEXT("spaced name survives the round trip"), Parsed.Contains(TEXT("spaced name")));

	// Tolerant parsing: blank lines, CRLF, extra spaces, mixed case; FRONTIER skipped.
	TSet<FString> Parsed2;
	ULFChatWidget::ParseMutedSpeakers(TEXT("  Beta \r\n\nALPHA\r\nFRONTIER\n\n   "), Parsed2);
	TestEqual(TEXT("two real names after tolerant parsing"), Parsed2.Num(), 2);
	TestTrue(TEXT("mixed case is normalised"), Parsed2.Contains(TEXT("beta")));
	TestFalse(TEXT("FRONTIER is never muted"), Parsed2.Contains(TEXT("frontier")));

	// Empty input clears the set; an empty set serialises to an empty string.
	TSet<FString> Cleared;
	Cleared.Add(TEXT("x"));
	ULFChatWidget::ParseMutedSpeakers(TEXT(""), Cleared);
	TestEqual(TEXT("empty stored value clears the set"), Cleared.Num(), 0);
	TestEqual(TEXT("empty set serialises to an empty string"), ULFChatWidget::SerializeMutedSpeakers(Cleared), FString());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFChatWhoCommandTest,
	"LivingFrontier.Chat.WhoCommand",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFChatWhoCommandTest::RunTest(const FString& Parameters)
{
	TSet<FString> Muted;
	FString Notice;

	// /who is a local command and formats the supplied player names: trimmed, de-duplicated.
	TArray<FString> Names;
	Names.Add(TEXT("Bob"));
	Names.Add(TEXT(" alice "));
	Names.Add(TEXT("Bob"));
	Names.Add(TEXT(""));
	TestTrue(TEXT("/who is consumed locally"), ULFChatWidget::ApplyLocalCommand(TEXT("/who"), Muted, Notice, &Names));
	TestTrue(TEXT("who line starts with the player count"), Notice.StartsWith(TEXT("Online (2):")));
	TestTrue(TEXT("who line contains both names"), Notice.Contains(TEXT("alice")) && Notice.Contains(TEXT("Bob")));
	{
		const FString Who = ULFChatWidget::FormatWhoLine(Names);
		TestTrue(TEXT("duplicates and blanks are dropped"), Who.StartsWith(TEXT("Online (2):")) && Who.Contains(TEXT("alice")) && Who.Contains(TEXT("Bob")));
	}
	TestEqual(TEXT("no names gives the empty message"), ULFChatWidget::FormatWhoLine(TArray<FString>()), FString(TEXT("No players online.")));

	// Without an online list (e.g. a caller that only parsed the command) the command is still
	// consumed locally and explains that the list is unavailable.
	TestTrue(TEXT("/who without a list is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/who"), Muted, Notice));
	TestTrue(TEXT("missing list notice"), Notice.Contains(TEXT("not available")));

	// The help text advertises /who, and a non-command line is still not consumed.
	TestTrue(TEXT("/help is consumed"), ULFChatWidget::ApplyLocalCommand(TEXT("/help"), Muted, Notice));
	TestTrue(TEXT("help mentions /who"), Notice.Contains(TEXT("/who")));
	TestFalse(TEXT("ordinary text is not a command"), ULFChatWidget::ApplyLocalCommand(TEXT("who is online?"), Muted, Notice));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFChatTellCommandTest,
	"LivingFrontier.Chat.TellCommand",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFChatTellCommandTest::RunTest(const FString& Parameters)
{
	FString Target;
	FString Message;
	FString Error;

	TestTrue(TEXT("/tell is a private-message command"), ULFChatWidget::ParseTellCommand(TEXT("/tell Bob meet at the beacon"), Target, Message, Error));
	TestEqual(TEXT("unquoted target"), Target, FString(TEXT("Bob")));
	TestEqual(TEXT("message keeps its spaces"), Message, FString(TEXT("meet at the beacon")));
	TestTrue(TEXT("valid /tell has no error"), Error.IsEmpty());

	TestTrue(TEXT("/whisper alias is accepted"), ULFChatWidget::ParseTellCommand(TEXT("/whisper \"Path Finder\" hold the ridge"), Target, Message, Error));
	TestEqual(TEXT("quoted name with spaces"), Target, FString(TEXT("Path Finder")));
	TestEqual(TEXT("quoted-name message"), Message, FString(TEXT("hold the ridge")));

	TestTrue(TEXT("/w alias is accepted case-insensitively"), ULFChatWidget::ParseTellCommand(TEXT("  /W alice on my way  "), Target, Message, Error));
	TestEqual(TEXT("/w target"), Target, FString(TEXT("alice")));
	TestEqual(TEXT("/w message"), Message, FString(TEXT("on my way")));

	TestTrue(TEXT("/tell without a message is consumed"), ULFChatWidget::ParseTellCommand(TEXT("/tell Bob"), Target, Message, Error));
	TestTrue(TEXT("missing message clears target"), Target.IsEmpty() && Message.IsEmpty());
	TestTrue(TEXT("missing message gives usage"), Error.Contains(TEXT("Usage")));

	TestTrue(TEXT("unterminated quote is consumed"), ULFChatWidget::ParseTellCommand(TEXT("/tell \"Bob meet me"), Target, Message, Error));
	TestTrue(TEXT("unterminated quote gives usage"), Error.Contains(TEXT("Usage")));

	TestTrue(TEXT("oversized recipient is refused locally"), ULFChatWidget::ParseTellCommand(TEXT("/tell abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz hi"), Target, Message, Error));
	TestTrue(TEXT("oversized recipient explains the limit"), Error.Contains(TEXT("too long")));

	TestFalse(TEXT("ordinary text is not a tell"), ULFChatWidget::ParseTellCommand(TEXT("tell Bob hello"), Target, Message, Error));
	TestFalse(TEXT("another slash command is not a tell"), ULFChatWidget::ParseTellCommand(TEXT("/who"), Target, Message, Error));

	const FString Outgoing = ULFChatWidget::FormatPrivateLine(TEXT("Bob"), TEXT("hello there"), true);
	TestTrue(TEXT("outgoing PM names the recipient and shows you"), Outgoing.Contains(TEXT("[PM] you -> Bob")) && Outgoing.Contains(TEXT("hello there")));
	const FString Incoming = ULFChatWidget::FormatPrivateLine(TEXT("Bob"), TEXT("hello there"), false);
	TestTrue(TEXT("incoming PM names the sender and shows you"), Incoming.Contains(TEXT("[PM] Bob -> you")) && Incoming.Contains(TEXT("hello there")));

	TSet<FString> Muted;
	FString Notice;
	TestTrue(TEXT("help mentions /tell"), ULFChatWidget::ApplyLocalCommand(TEXT("/help"), Muted, Notice) && Notice.Contains(TEXT("/tell")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFChatReplyCommandTest,
	"LivingFrontier.Chat.ReplyCommand",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFChatReplyCommandTest::RunTest(const FString& Parameters)
{
	FString Target;
	FString Message;
	FString Error;

	TestTrue(TEXT("/r uses the last private target"), ULFChatWidget::ParseReplyCommand(TEXT("/r on my way"), TEXT("Bob"), Target, Message, Error));
	TestEqual(TEXT("reply target"), Target, FString(TEXT("Bob")));
	TestEqual(TEXT("reply message"), Message, FString(TEXT("on my way")));
	TestTrue(TEXT("valid reply has no error"), Error.IsEmpty());

	TestTrue(TEXT("/reply alias is accepted"), ULFChatWidget::ParseReplyCommand(TEXT("/reply hold the ridge"), TEXT("Path Finder"), Target, Message, Error));
	TestEqual(TEXT("reply target keeps spaces"), Target, FString(TEXT("Path Finder")));
	TestEqual(TEXT("reply alias message"), Message, FString(TEXT("hold the ridge")));

	TestTrue(TEXT("/R is case-insensitive"), ULFChatWidget::ParseReplyCommand(TEXT("  /R meet at the beacon  "), TEXT("Bob"), Target, Message, Error));
	TestEqual(TEXT("case-insensitive reply target"), Target, FString(TEXT("Bob")));
	TestEqual(TEXT("case-insensitive reply message"), Message, FString(TEXT("meet at the beacon")));

	TestTrue(TEXT("/r without a prior counterparty is consumed"), ULFChatWidget::ParseReplyCommand(TEXT("/r hello"), TEXT(""), Target, Message, Error));
	TestTrue(TEXT("no prior counterparty explains the error"), Error.Contains(TEXT("No recent private conversation")) && Target.IsEmpty() && Message.IsEmpty());

	TestTrue(TEXT("/reply without a message is consumed"), ULFChatWidget::ParseReplyCommand(TEXT("/reply"), TEXT("Bob"), Target, Message, Error));
	TestTrue(TEXT("missing reply message gives usage"), Error.Contains(TEXT("Usage")) && Target.IsEmpty() && Message.IsEmpty());

	TestFalse(TEXT("ordinary text is not a reply"), ULFChatWidget::ParseReplyCommand(TEXT("r u there"), TEXT("Bob"), Target, Message, Error));
	TestFalse(TEXT("/tell is not a reply"), ULFChatWidget::ParseReplyCommand(TEXT("/tell Bob hi"), TEXT("Bob"), Target, Message, Error));

	TSet<FString> Muted;
	FString Notice;
	TestTrue(TEXT("help mentions /reply"), ULFChatWidget::ApplyLocalCommand(TEXT("/help"), Muted, Notice) && Notice.Contains(TEXT("/reply")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFPrivateMessageToastTest,
	"LivingFrontier.UI.PrivateMessageToast",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFPrivateMessageToastTest::RunTest(const FString& Parameters)
{
	const FString Toast = ULFGameHUDWidget::FormatPrivateMessageToast(TEXT("Bob"), TEXT("  meet at the beacon  "));
	TestTrue(TEXT("toast says a private message arrived from the sender"), Toast.Contains(TEXT("PRIVATE MESSAGE from Bob")));
	TestTrue(TEXT("toast includes the trimmed message"), Toast.Contains(TEXT("meet at the beacon")) && !Toast.Contains(TEXT("  meet")));
	TestTrue(TEXT("toast tells the player how to open chat"), Toast.Contains(TEXT("[Enter] opens chat")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
